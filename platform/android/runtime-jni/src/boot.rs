//! Android game boot composition: SDL_main entry running the same native
//! Moon bootstrap as `moon-native/src/main.rs` (process image, kernel pages,
//! linked AOT, CTR services, TriAevum frontend, frame pump).
//!
//! Differences from desktop, all deliberate:
//! - Arguments arrive via SDL_main argv (Java passes libDir/storage paths),
//!   not process argv/env.
//! - Shared PC camera/screen policy; Android gestures feed the same host hooks.
//! - Scene-projection observer calls are unconditional: the C symbols are
//!   linked into the same library on Android.
//! - Logging goes to a file (no stderr on Android) plus logcat-adjacent
//!   `eprintln!` for crashes the platform already captures.
//! - Panics are caught at the SDL_main boundary and reported; unwinding
//!   across `extern "C"` would be undefined behaviour.

use pokemon3ds_runtime::{
    execution::aot::{Linked, Stop},
    process::{
        image::{NativeProcessImage, TitleProfile},
        owner::{NativeProcess, ProcessLayout, ProcessServices},
        pages::KernelPages,
    },
    scheduler::ThreadProfile,
    services::{
        directory::ServiceNamespace,
        objects::ServiceObjects,
        router::ServiceRouter,
        hid::HidSession,
        dsp::DspSession,
        gsp::GspSession,
    },
};
use std::{
    ffi::{c_char, c_int, c_void, CStr},
    io::Write,
    path::{Path, PathBuf},
    ptr::addr_of,
    sync::Mutex,
};

unsafe extern "C" {
    static recomp_abi: u32;
    static recomp_entry_count: u32;
    static recomp_entries: u8;
    static recomp_module_count: u32;
    static recomp_modules: u8;
    fn moon_scene_projection_host_aspect(aspect: f32);
    fn moon_scene_projection_observer(observer: Option<unsafe extern "C" fn(f32)>);
    fn moon_battle_module(base:u32,size:u32);
    fn moon_battle_observer(observer:Option<unsafe extern "C" fn(u32)>);
    fn moon_battle_policy_query(query:Option<unsafe extern "C" fn()->u32>);
    fn moon_battle_page_observer(observer:Option<unsafe extern "C" fn(u32)>);
    fn moon_battle_touch_observer(observer:Option<unsafe extern "C" fn(u32)>);
    fn modern_camera_enabled()->u32;
    fn modern_camera_host_stick(x:f32,y:f32,recenter:u32,seconds:f64);
    fn modern_camera_host_mouse(x:f32,y:f32,captured:u32);
    fn modern_camera_capture_requested()->u32;
}
// The C++ boundary obtains JavaVM/activity with the NDK's typed JNI API.
unsafe extern "C" {
    fn moon_android_audio_context(vm:*mut *mut c_void, activity:*mut *mut c_void)->bool;
    fn moon_android_release_audio_context();
}
struct AudioContext;
impl AudioContext {
    fn open()->Result<Self,String> {
        let(mut vm,mut activity)=(std::ptr::null_mut(),std::ptr::null_mut());
        if !unsafe{moon_android_audio_context(&mut vm,&mut activity)} {
            return Err("SDL JavaVM/activity unavailable".into());
        }
        unsafe{ndk_context::initialize_android_context(vm,activity);}
        Ok(Self)
    }
}
impl Drop for AudioContext {
    fn drop(&mut self) {unsafe{ndk_context::release_android_context();moon_android_release_audio_context();}}
}

static LOG_PATH: Mutex<Option<PathBuf>> = Mutex::new(None);

unsafe extern "C" {
    fn dlopen(path: *const c_char, flags: i32) -> *mut c_void;
    fn dlerror() -> *const c_char;
    fn dlclose(handle: *mut c_void) -> i32;
    fn dlsym(handle: *mut c_void, name: *const c_char) -> *mut c_void;
}

struct SendPtr(*mut c_void);
unsafe impl Send for SendPtr {}
static FRONTEND_HANDLE: Mutex<SendPtr> = Mutex::new(SendPtr(std::ptr::null_mut()));

/// Best-effort load probe with the real loader error, before the engine's
/// own dlopen reports a bare failure.
fn probe_dlopen(path: &Path, label: &str) {
    use std::os::unix::ffi::OsStrExt;
    let bytes = path.as_os_str().as_bytes();
    let cpath = match std::ffi::CString::new(bytes) {
        Ok(path) => path,
        Err(_) => {
            log_line(&format!("MOON_ANDROID_DLOPEN {label} NUL in path"));
            return;
        }
    };
    unsafe {
        dlerror();
        // RTLD_NOW (2) | RTLD_GLOBAL (0x100): promote the frontend into the
        // global scope and retain the handle for counter queries. The engine
        // opens its own handle separately; both refer to the same object.
        let flags = if label == "frontend" { 2 | 0x100 } else { 2 };
        let handle = dlopen(cpath.as_ptr(), flags);
        if handle.is_null() {
            let error = dlerror();
            let text = if error.is_null() {
                "(no dlerror)".to_string()
            } else {
                CStr::from_ptr(error).to_string_lossy().into_owned()
            };
            log_line(&format!("MOON_ANDROID_DLOPEN {label} FAILED: {text}"));
        } else {
            log_line(&format!("MOON_ANDROID_DLOPEN {label} ok"));
            if label == "frontend" {
                *FRONTEND_HANDLE.lock().unwrap_or_else(|e| e.into_inner()) =
                    SendPtr(handle);
            } else {
                dlclose(handle);
            }
        }
    }
}

/// Query a uint64 C++ diagnostic counter from the retained frontend handle.
fn frontend_counter(name: &str) -> Option<u64> {
    let handle = FRONTEND_HANDLE
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .0;
    if handle.is_null() {
        return None;
    }
    let symbol = std::ffi::CString::new(name).ok()?;
    let pointer = unsafe { dlsym(handle, symbol.as_ptr()) };
    if pointer.is_null() {
        return None;
    }
    let function: unsafe extern "C" fn() -> u64 = unsafe { std::mem::transmute(pointer) };
    Some(unsafe { function() })
}

/// Query a C++ diagnostic string (copied immediately; callee-owned).
fn frontend_string(name: &str) -> Option<String> {
    let handle = FRONTEND_HANDLE
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .0;
    if handle.is_null() {
        return None;
    }
    let symbol = std::ffi::CString::new(name).ok()?;
    let pointer = unsafe { dlsym(handle, symbol.as_ptr()) };
    if pointer.is_null() {
        return None;
    }
    let function: unsafe extern "C" fn() -> *const c_char =
        unsafe { std::mem::transmute(pointer) };
    let text = unsafe { function() };
    if text.is_null() {
        return None;
    }
    unsafe { CStr::from_ptr(text).to_str().ok().map(str::to_owned) }
}

fn lock_log() -> std::sync::MutexGuard<'static, Option<PathBuf>> {
    LOG_PATH.lock().unwrap_or_else(|poisoned| poisoned.into_inner())
}

fn log_line(message: &str) {
    let guard = lock_log();
    if let Some(path) = guard.as_ref() {
        if let Ok(mut file) = std::fs::OpenOptions::new().create(true).append(true).open(path) {
            let _ = writeln!(file, "{message}");
        }
    }
    eprintln!("{message}");
}

fn flag_value(args: &[String], flag: &str) -> Result<String, String> {
    args.windows(2)
        .find(|pair| pair[0] == flag)
        .map(|pair| pair[1].clone())
        .ok_or_else(|| format!("missing {flag}"))
}

fn boot(argv: &[String]) -> Result<(), String> {
    let single=flag_value(argv,"--single-screen").as_deref()==Ok("1");
    let camera=flag_value(argv,"--modern-camera").as_deref()==Ok("1");
    crate::mod_input::LAYOUT.store(0,std::sync::atomic::Ordering::Release);
    crate::mod_input::CAMERA_ACTIVE.store(false,std::sync::atomic::Ordering::Release);
    crate::mod_input::reset();crate::overlay::clear();
    unsafe {
        for (key,enabled) in [("NEBBY_MOD_SINGLE_SCREEN",single),("NEBBY_BATTLE_HUD",single),
            ("NEBBY_MODERN_CAMERA_FOLLOW_PROBE",camera),("NEBBY_MODERN_CAMERA_COLLISION",true),
            ("NEBBY_MODERN_CAMERA_RELATIVE",true)] { std::env::set_var(key,if enabled {"1"}else{"0"}); }
        std::env::set_var("NEBBY_MODERN_CAMERA_TRACE","0");
        for (flag,key,default) in [("--camera-invert-x","NEBBY_MODERN_CAMERA_INVERT_X","0"),
            ("--camera-invert-y","NEBBY_MODERN_CAMERA_INVERT_Y","1")] {
            std::env::set_var(key,if flag_value(argv,flag).unwrap_or(default.into())=="1" {"1"}else{"0"});
        }
        let sensitivity=flag_value(argv,"--camera-sensitivity").ok().and_then(|v|v.parse::<f32>().ok())
            .filter(|v|v.is_finite()&&(0.25..=3.).contains(v)).unwrap_or(1.);
        std::env::set_var("NEBBY_MODERN_CAMERA_MOUSE",sensitivity.to_string());
    }
    log_line(&format!("MOON_ANDROID_MODS modern_camera={camera} single_screen={single}"));
    let cxi = PathBuf::from(flag_value(argv, "--cxi")?);
    let profile = PathBuf::from(flag_value(argv, "--profile")?);
    let backend = PathBuf::from(flag_value(argv, "--gsp")?);
    let frontend = PathBuf::from(flag_value(argv, "--frontend")?);
    let fs_root = flag_value(argv, "--fs-root")?;
    let save_root = PathBuf::from(flag_value(argv, "--save-root")?);
    // FS backend library + filesystem mode mirror the desktop launch env.
    unsafe {
        std::env::set_var(
            "POKEMOON_NATIVE_FS_LIB",
            flag_value(argv, "--fs-lib").unwrap_or_default(),
        );
        std::env::set_var("POKEMOON_NATIVE_FS_ROOT", &fs_root);
        std::env::set_var("POKEMOON_FILESYSTEM", "native-strict");
        // Backend selector read by EnsureBackend (moon_adapter): without it
        // the renderer never initializes, draws resolve, and nothing presents.
        std::env::set_var("POKEMOON_RENDERER", "triaevum");
    }
    for (label, path) in [
        ("cxi", cxi.as_os_str()),
        ("profile", profile.as_os_str()),
        ("backend", backend.as_os_str()),
        ("frontend", frontend.as_os_str()),
        ("save-root", save_root.as_os_str()),
    ] {
        match std::fs::metadata(Path::new(path)) {
            Ok(meta) => log_line(&format!(
                "MOON_ANDROID_PATH {label} bytes={} path={}",
                meta.len(),
                Path::new(path).display()
            )),
            Err(error) => log_line(&format!(
                "MOON_ANDROID_PATH_MISSING {label} error={error} path={}",
                Path::new(path).display()
            )),
        }
    }
    probe_dlopen(&backend, "backend");
    probe_dlopen(&frontend, "frontend");

    let image = NativeProcessImage::open(&cxi, TitleProfile::load(&profile).map_err(|e| e.0)?)
        .map_err(|e| e.0)?;
    let id = image.title.program_id();
    let mut process = Box::new(
        NativeProcess::create(
            image,
            &backend,
            ProcessLayout {
                physical_bytes: 0x08000000,
                linear_base: 0x14000000,
                threads: ThreadProfile {
                    tls_base: 0x1ff82000,
                    tls_stride: 0x200,
                    heap_base: 0x08000000,
                },
            },
        )
        .map_err(|e| e.0)?,
    );
    let clock = std::time::SystemTime::now()
        .duration_since(std::time::UNIX_EPOCH)
        .map_err(|e| e.to_string())?
        .as_millis() as u64
        + 2_208_988_800_000;
    let pages = KernelPages {
        boot_clock_ms: clock,
        new3ds: false,
        slider: 0.,
        application_bytes: process.image.app_bytes,
        system_bytes: process.memory.region_size(1),
        base_bytes: process.memory.region_size(2),
        memory_type: process.image.system_mode as u32,
        mac: [0x40, 0xf4, 7, 0, 0, 1],
    };
    pages
        .install(&mut process.memory)
        .map_err(|e| e.to_string())?;
    let linked = unsafe {
        Linked::new(
            id,
            recomp_abi,
            addr_of!(recomp_entries) as *const c_void,
            recomp_entry_count,
            addr_of!(recomp_modules) as *const c_void,
            recomp_module_count,
        )
    };
    process.attach_linked(&linked).map_err(|e| e.to_string())?;
    std::fs::create_dir_all(&save_root).map_err(|e| e.to_string())?;
    let identity = console_identity(&save_root)?;
    let backend_str = backend
        .to_str()
        .ok_or_else(|| "CTR backend path is not UTF-8".to_string())?;
    process.services = Some(ProcessServices {
        directory: ServiceNamespace::new([
            "cfg:u", "cfg:s", "cfg:i", "APT:A", "APT:U", "APT:S", "ndm:u",
            "fs:USER", "hid:USER", "hid:SPVR", "gsp::Gpu", "dsp::DSP", "y2r:u",
            "frd:u", "ssl:C", "nwm::UDS", "ldr:ro", "boss:U",
        ]),
        objects: ServiceObjects::new(
            ServiceRouter::new(&backend, 2, 1, 0, identity).map_err(|e| e.to_string())?,
        ),
        hid: HidSession::open(backend_str)?,
        dsp: DspSession::open(backend_str)?,
        gsp: GspSession::open(backend_str)?,
    });
    pokemon3ds_runtime::platform::input::configure();
    process.gpu = Some(pokemon3ds_runtime::platform::gpu::NativeGpu::new(
        pokemon3ds_runtime::platform::pica::PicaFrontend::open(&frontend)
            .map_err(|e| e.to_string())?,
    ));
    let window = pokemon3ds_runtime::platform::HostWindow::open(&frontend)
        .map_err(|e| e.to_string())?;
    unsafe { moon_scene_projection_observer(window.scene_projection_observer()) };
    unsafe {
        moon_battle_observer(window.title_observer_u32(c"moon_native_battle_route"));
        moon_battle_policy_query(window.title_query_u32(c"moon_native_battle_enabled"));
        moon_battle_page_observer(window.title_observer_u32(c"moon_battle_page_observed"));
        moon_battle_touch_observer(window.title_observer_u32(c"moon_battle_touch_observed"));
    }
    let screen_context=window.title_observer_u32(c"moon_single_screen_context");
    let set_layout=window.title_observer_u32(c"moon_android_layout").ok_or("Android layout bridge missing")?;
    let touch_symbol=unsafe{dlsym(FRONTEND_HANDLE.lock().unwrap_or_else(|e|e.into_inner()).0,c"moon_android_touch".as_ptr())};
    if touch_symbol.is_null(){return Err("Android touch bridge missing".into());}
    let touch_input:unsafe extern "C" fn(f32,f32,u32)=unsafe{std::mem::transmute(touch_symbol)};
    // Keep context alive until after the stream is dropped (reverse local order).
    let audio_context=AudioContext::open().map_err(|error|log_line(&format!("MOON_ANDROID_AUDIO_CONTEXT_FAILED {error}"))).ok();
    let audio=if audio_context.is_some() {
        pokemon3ds_runtime::platform::audio::Audio::open(32728.498)
            .map(|stream|{log_line("MOON_ANDROID_AUDIO backend=AAudio enabled=true");stream})
            .map_err(|error|log_line(&format!("MOON_ANDROID_AUDIO_FAILED {error}"))).ok()
    }else{None};
    let started = std::time::Instant::now();
    let mut gamepads = std::panic::catch_unwind(
        pokemon3ds_runtime::platform::gamepad::Gamepads::new,
    )
    .map_err(|_| log_line("native gamepads unavailable (init guarded)"))
    .ok();
    let mut timing = pokemon3ds_runtime::execution::pump::ProcessTiming::new(
        pokemon3ds_runtime::scheduler::CPU_CLOCK_HZ / 60,
        160 * 8192,
        8192,
    );
    log_line(&format!(
        "MOON_NATIVE_BOOTSTRAP zakuro_runtime_libraries=0 {}",
        process.recompiled.as_ref().unwrap().describe()
    ));
    loop {
        let tick = process.cpu.cycles;
        if tick >= timing.frame {
            let battle=process.loader.loader.registry.modules.iter().find(|m|m.name.eq_ignore_ascii_case("battle.cro")||m.name.eq_ignore_ascii_case("battle"));
            let(base,size)=battle.map_or((0,0),|m|(m.base,m.size));
            unsafe{moon_battle_module(base,size);}
            if let Some(publish)=screen_context {unsafe{publish(crate::screen_policy::context(&process));}}
            let mods=crate::mod_input::sample();
            unsafe {
                set_layout(crate::mod_input::LAYOUT.load(std::sync::atomic::Ordering::Acquire));
                touch_input(mods.touch_x,mods.touch_y,u32::from(mods.touch_down));
            }
            let p = &mut *process;
            let services = p.services.as_mut().unwrap();
            let mut input = window.input();
            if let Some(pads) = gamepads.as_mut() {
                pads.sample(&mut input);
            }
            if unsafe{modern_camera_enabled()!=0} {
                let(x,y,recenter)=gamepads.as_mut().map_or((0.,0.,false),|pads|pads.camera_input());
                unsafe {
                    modern_camera_host_stick(x,y,u32::from(recenter||mods.recenter),tick as f64/pokemon3ds_runtime::scheduler::CPU_CLOCK_HZ as f64);
                    let active=modern_camera_capture_requested()!=0;
                    if crate::mod_input::CAMERA_ACTIVE.swap(active,std::sync::atomic::Ordering::AcqRel)!=active {
                        log_line(&format!("MOON_ANDROID_CAMERA active={active}"));
                    }
                    if mods.dx!=0. || mods.dy!=0. || mods.recenter {
                        log_line(&format!("MOON_ANDROID_CAMERA_INPUT dx={} dy={} recenter={} active={active}",mods.dx,mods.dy,mods.recenter));
                    }
                    modern_camera_host_mouse(mods.dx,mods.dy,u32::from(active));
                }
            }
            let overlay = crate::overlay::sample();
            if overlay.pressed_buttons!=0 {log_line(&format!("MOON_ANDROID_BUTTONS pressed={:03x}",overlay.pressed_buttons));}
            input.buttons |= overlay.held;
            input.pressed_buttons |= overlay.pressed_buttons;
            if overlay.circle_x != 0. || overlay.circle_y != 0. {
                input.circle_x = overlay.circle_x;
                input.circle_y = overlay.circle_y;
            }
            unsafe { moon_scene_projection_host_aspect(window.scene_aspect()) };
            pokemon3ds_runtime::platform::input::update(
                pokemon3ds_runtime::platform::input::PcInputState::new(
                    input.buttons,
                    input.circle_x,
                    input.circle_y,
                )
                .with_press_edges(input.pressed_buttons, input.pressed_circle),
            );
            services
                .hid
                .sample(
                    pokemon3ds_runtime::services::hid::HidInput {
                        buttons: input.buttons,
                        circle_x: input.circle_x,
                        circle_y: input.circle_y,
                        touch: (input.touch_down != 0).then_some((
                            input.touch_x.clamp(0, 319) as u16,
                            input.touch_y.clamp(0, 239) as u16,
                        )),
                    },
                    tick,
                    &mut p.memory,
                    &mut p.kernel,
                )
                .unwrap();
            services
                .gsp
                .vblank(
                    &mut pokemon3ds_runtime::platform::gpu::GpuHost {
                        memory: &mut p.memory,
                        gpu: p.gpu.as_mut().unwrap(),
                    },
                    &mut p.kernel,
                )
                .unwrap();
            pages.update_clock(&mut p.memory, tick).unwrap();
            timing.frame_done(tick);
            // Periodic progress: guest tick + PICA submit count. On-device
            // stderr is invisible, so heartbeat to the boot log instead.
            {
                use std::time::{Duration, Instant};
                static LAST: Mutex<Option<Instant>> = Mutex::new(None);
                let mut last = LAST.lock().unwrap_or_else(|e| e.into_inner());
                let now = Instant::now();
                if last.map_or(true, |t| now.duration_since(t) >= Duration::from_secs(30)) {
                    *last = Some(now);
                    let lists = p
                        .gpu
                        .as_ref()
                        .map(|gpu| gpu.frontend.command_lists)
                        .unwrap_or(u64::MAX);
                    let (svc_calls, svc_missing) =
                        pokemon3ds_runtime::process::svc::counters();
                    let draws = frontend_counter("moon_triaevum_resolved_draws");
                    let rejected = frontend_counter("moon_triaevum_rejected_draws");
                    let views = frontend_counter("moon_triaevum_pica_views");
                    let textures = frontend_counter("moon_triaevum_textures");
                    let started = frontend_counter("moon_triaevum_frames_started");
                    let completed = frontend_counter("moon_triaevum_frames_completed");
                    let presented = frontend_counter("moon_triaevum_frames_presented");
                    let transfers = frontend_counter("moon_triaevum_transfer_count");
                    let bridge_errors = frontend_counter("moon_triaevum_bridge_errors");
                    let bridge_error = frontend_string("moon_triaevum_bridge_error");
                    let gating = frontend_counter("moon_triaevum_frame_gating");
                    let swapchain = frontend_counter("moon_triaevum_swapchain_extent");
                    let window = frontend_counter("moon_triaevum_window_extent");
                    let nri = frontend_counter("moon_triaevum_nri_active");
                    let fmt_extent = |value: Option<u64>| {
                        value.map(|v| format!("{}x{}", v >> 32, v & 0xffffffff))
                    };
                    log_line(&format!(
                        "MOON_ANDROID_HEARTBEAT tick={tick} command_lists={lists} svc={svc_calls}/{svc_missing} draws={draws:?} rejected={rejected:?} views={views:?} textures={textures:?} frames={started:?}/{completed:?}/{presented:?} transfers={transfers:?} bridge_errors={bridge_errors:?} bridge_error={bridge_error:?} gating={gating:?} swapchain={:?} window={:?} nri={nri:?}",
                        fmt_extent(swapchain),
                        fmt_extent(window)
                    ));
                }
            }
            if !window.running() {
                log_line(&format!(
                    "MOON_NATIVE_RUNTIME interpreter_fallback_entries={} native_svc_calls={} missing_svc_calls={}",
                    process.interpreter_fallback_entries,
                    pokemon3ds_runtime::process::svc::counters().0,
                    pokemon3ds_runtime::process::svc::counters().1
                ));
                return Ok(());
            }
            let elapsed = std::time::Duration::from_secs_f64(
                tick as f64 / pokemon3ds_runtime::scheduler::CPU_CLOCK_HZ as f64,
            );
            let delay = elapsed.saturating_sub(started.elapsed());
            if !delay.is_zero() {
                std::thread::sleep(delay);
            }
        }
        while timing.audio_due(tick) {
            let p = &mut *process;
            let pcm = p
                .services
                .as_mut()
                .unwrap()
                .dsp
                .frame(&mut p.memory, &mut p.kernel)
                .unwrap();
            if let Some(audio) = &audio {
                audio.push(&pcm);
            }
        }
        if timing.preempt_due(tick) {
            process.kernel.reschedule_pending = true;
        }
        let audio_running = process.services.as_ref().unwrap().dsp.running;
        if !pokemon3ds_runtime::execution::pump::prepare(
            &mut process.cpu,
            &mut process.kernel,
            &timing,
            None,
            audio_running,
        ) {
            continue;
        }
        let budget = timing
            .execution_limit(None)
            .saturating_sub(process.cpu.cycles)
            .max(1);
        match process.execute_slice(budget) {
            Stop::Svc(0x32) => {
                if let Err(error) = process.send_sync_request() {
                    log_line(&format!(
                        "MOON_ANDROID_IPC_FAILED: {error}; gpu_error={:?}; bridge_error={:?}",
                        process.gpu.as_ref().and_then(|gpu| gpu.last_error.as_ref()),
                        frontend_string("moon_triaevum_bridge_error"),
                    ));
                    return Err(error.to_string());
                }
            }
            Stop::Svc(number) => {
                let tick = process.cpu.cycles;
                if !process.dispatch_kernel(number, tick) {
                    panic!(
                        "native process syscall hook missing: svc={number:02x} pc={:08x} registers={:08x?}",
                        process.cpu.regs[15],
                        &process.cpu.regs[..5]
                    );
                }
            }
            Stop::Left => {}
            Stop::Exit(exit) => panic!("native process exit: {exit:?}"),
        }
        if process.exited {
            return Ok(());
        }
    }
}

fn console_identity(root: &Path) -> Result<u64, String> {
    use std::io::{Read, Write};
    std::fs::create_dir_all(root).map_err(|e| e.to_string())?;
    let path = root.join(".ctr-console-identity");
    let bytes = match std::fs::read(&path) {
        Ok(bytes) => bytes,
        Err(error) if error.kind() == std::io::ErrorKind::NotFound => {
            let mut random = [0; 8];
            std::fs::File::open("/dev/urandom")
                .map_err(|e| e.to_string())?
                .read_exact(&mut random)
                .map_err(|e| e.to_string())?;
            let bytes = (u64::from_le_bytes(random) & 0xffff0003ffffffff).to_le_bytes();
            match std::fs::OpenOptions::new()
                .write(true)
                .create_new(true)
                .open(&path)
            {
                Ok(mut file) => {
                    file.write_all(&bytes).map_err(|e| e.to_string())?;
                    file.sync_all().map_err(|e| e.to_string())?;
                    bytes.to_vec()
                }
                Err(error) if error.kind() == std::io::ErrorKind::AlreadyExists => {
                    std::fs::read(&path).map_err(|e| e.to_string())?
                }
                Err(error) => return Err(error.to_string()),
            }
        }
        Err(error) => return Err(error.to_string()),
    };
    Ok(u64::from_le_bytes(
        bytes
            .try_into()
            .map_err(|_| "console identity must contain eight bytes".to_string())?,
    ))
}

/// SDL entry point (called on SDL's thread). Arguments carry libDir and
/// app-storage paths from the game activity; see MoonGameActivity.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn SDL_main(argc: c_int, argv: *mut *mut c_char) -> c_int {
    let args: Vec<String> = (0..argc.max(0) as isize)
        .filter_map(|i| unsafe {
            CStr::from_ptr(*argv.offset(i))
                .to_str()
                .ok()
                .map(str::to_owned)
        })
        .collect();
    if let Some(log) = args.windows(2).find_map(|pair| {
        (pair[0] == "--log").then(|| pair[1].clone())
    }) {
        *LOG_PATH.lock().unwrap() = Some(PathBuf::from(&log));
    }
    log_line("MOON_ANDROID_SDL_MAIN enter");
    let result = std::panic::catch_unwind(|| boot(&args));
    match result {
        Ok(Ok(())) => {
            log_line("MOON_ANDROID_SDL_MAIN clean exit");
            0
        }
        Ok(Err(error)) => {
            log_line(&format!("MOON_ANDROID_BOOT_FAILED: {error}"));
            1
        }
        Err(payload) => {
            let detail = payload
                .downcast_ref::<String>()
                .cloned()
                .or_else(|| payload.downcast_ref::<&str>().map(|s| s.to_string()))
                .unwrap_or_else(|| "(non-string panic payload)".to_string());
            log_line(&format!("MOON_ANDROID_BOOT_PANIC: {detail}"));
            1
        }
    }
}
