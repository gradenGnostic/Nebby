//! ARMv7 boot composition; same native process/services/AOT as the working port.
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
    static recomp_abi:u32;static recomp_entries:u8;static recomp_entry_count:u32;
    static recomp_modules:u8;static recomp_module_count:u32;
}
static LOG_PATH:Mutex<Option<PathBuf>>=Mutex::new(None);
fn log_line(s:&str){
    if let Some(p)=LOG_PATH.lock().unwrap().as_ref(){
        if let Ok(mut f)=std::fs::OpenOptions::new().create(true).append(true).open(p){let _=writeln!(f,"{s}");}
    }
}
struct GuestLogger;
impl log::Log for GuestLogger {
    fn enabled(&self,_:&log::Metadata)->bool{true}
    fn flush(&self){}
    fn log(&self,record:&log::Record){
        static COUNT:std::sync::atomic::AtomicU32=std::sync::atomic::AtomicU32::new(0);
        if COUNT.fetch_add(1,std::sync::atomic::Ordering::Relaxed)<300 { log_line(&format!("{} {}",record.level(),record.args())); }
    }
}
static GUEST_LOGGER:GuestLogger=GuestLogger;
fn boot(cxi:&Path,libs:&Path,root:&Path)->Result<(),String>{
    let profile=root.join("moon-profile.json");
    let backend=libs.join("libctr_native_gsp.so");
    let frontend=libs.join("libmoon_triaevum_frontend.so");
    let fs_root=root.join("moon-fs");let save_root=root.join("moon-saves");
    unsafe {
        std::env::set_var("POKEMOON_NATIVE_FS_LIB",libs.join("libctr_native_filesystem.so"));
        std::env::set_var("POKEMOON_NATIVE_FS_ROOT",&fs_root);
        std::env::set_var("POKEMOON_FILESYSTEM","native-strict");
        std::env::set_var("POKEMOON_RENDERER","triaevum");
        std::env::set_var("NEBBY_MOD_SINGLE_SCREEN","0");
        std::env::set_var("NEBBY_MODERN_CAMERA_FOLLOW_PROBE","0");
    }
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

    let _=log::set_logger(&GUEST_LOGGER);log::set_max_level(log::LevelFilter::Info);
    let mut svc_counts=[0u64;256];
    let draws=window.title_query_u32(c"moon_gles_draws").ok_or("draw counter missing")?;
    let frames=window.title_query_u32(c"moon_gles_frames").ok_or("frame counter missing")?;
    let started=std::time::Instant::now();
    let mut timing=pokemon3ds_runtime::execution::pump::ProcessTiming::new(
        pokemon3ds_runtime::scheduler::CPU_CLOCK_HZ/60,160*8192,8192);
    log_line(&format!("MOON_K01E_BOOT {}",process.recompiled.as_ref().unwrap().describe()));
    let mut last=std::time::Instant::now();
    let mut last_frames=0u32;
    loop {
        let tick=process.cpu.cycles;
        if tick>=timing.frame {
            if !window.running(){return Ok(());}
            let input=window.input();
            pokemon3ds_runtime::platform::input::update(
                pokemon3ds_runtime::platform::input::PcInputState::new(input.buttons,input.circle_x,input.circle_y)
                    .with_press_edges(input.pressed_buttons,input.pressed_circle));
            let p=&mut *process;
            let services=p.services.as_mut().unwrap();
            services.hid.sample(pokemon3ds_runtime::services::hid::HidInput {
                buttons:input.buttons | input.pressed_buttons,circle_x:input.circle_x,circle_y:input.circle_y,
                touch:(input.touch_down!=0).then_some((input.touch_x as u16,input.touch_y as u16)),
            },tick,&mut p.memory,&mut p.kernel).map_err(|e|e.to_string())?;
            services.gsp.vblank(&mut pokemon3ds_runtime::platform::gpu::GpuHost {
                memory:&mut p.memory,gpu:p.gpu.as_mut().unwrap(),
            },&mut p.kernel).map_err(|e|e.to_string())?;
            pages.update_clock(&mut p.memory,tick).map_err(|e|e.to_string())?;
            timing.frame_done(tick);
            if last.elapsed().as_secs()>=10 {
                log_line(&format!("MOON_K01E_PROGRESS tick={tick} lists={} svc={:?}",p.gpu.as_ref().unwrap().frontend.command_lists,pokemon3ds_runtime::process::svc::counters()));
                let presented=unsafe{frames()};
                let fps=presented.wrapping_sub(last_frames) as f64 / last.elapsed().as_secs_f64();
                log_line(&format!("MOON_K01E_GPU draws={} frames={} fps={fps:.2}",unsafe{draws()},presented));
                last_frames=presented;
                log_line(&format!("PC={:08x} current={:?} SVC_COUNTS={:?}",p.cpu.regs[15],p.kernel.current_thread,svc_counts.iter().enumerate().filter(|(_,n)|**n!=0).collect::<Vec<_>>()));
                for t in &p.kernel.threads {log_line(&format!("THREAD {} {:?} pc={:08x} lr={:08x} priority={} waits={:?}",t.id,t.status,t.context.regs[15],t.context.regs[14],t.priority,t.wait_objects));}
                last=std::time::Instant::now();
            }
            let delay=std::time::Duration::from_secs_f64(tick as f64/pokemon3ds_runtime::scheduler::CPU_CLOCK_HZ as f64).saturating_sub(started.elapsed());
            if !delay.is_zero(){std::thread::sleep(delay);}
        }
        while timing.audio_due(tick) {
            let p=&mut *process;
            let _=p.services.as_mut().unwrap().dsp.frame(&mut p.memory,&mut p.kernel);
        }
        if timing.preempt_due(tick){process.kernel.reschedule_pending=true;}
        let audio_running=process.services.as_ref().unwrap().dsp.running;
        if !pokemon3ds_runtime::execution::pump::prepare(&mut process.cpu,&mut process.kernel,&timing,None,audio_running){continue;}
        let budget=timing.execution_limit(None).saturating_sub(process.cpu.cycles).max(1);
        let stop=process.execute_slice(budget);
        if let Stop::Svc(n)=stop{if n<256{svc_counts[n as usize]+=1;}}
        match stop{
            Stop::Svc(0x32)=>{process.send_sync_request().map_err(|e|format!("IPC: {e}; GPU: {:?}",process.gpu.as_ref().and_then(|g|g.last_error.as_ref())))?;},
            Stop::Svc(number)=>{let tick=process.cpu.cycles;if !process.dispatch_kernel(number,tick){return Err(format!("Missing syscall {number:x}"));}},
            Stop::Left=>{},Stop::Exit(exit)=>return Err(format!("Guest exit: {exit:?}")),
        }
        if process.exited{return Ok(());}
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


#[unsafe(no_mangle)]
pub unsafe extern "C" fn moon_k01e_boot(cxi:*const c_char,libs:*const c_char,root:*const c_char)->c_int{
    let path=|p| PathBuf::from(unsafe{CStr::from_ptr(p)}.to_string_lossy().into_owned());
    let(cxi,libs,root)=(path(cxi),path(libs),path(root));
    *LOG_PATH.lock().unwrap()=Some(root.join("moon-boot.log"));
    log_line("MOON_K01E_ENTER audio=silent");
    match std::panic::catch_unwind(||boot(&cxi,&libs,&root)){
        Ok(Ok(()))=>{log_line("MOON_K01E_EXIT");0},
        Ok(Err(error))=>{log_line(&format!("MOON_K01E_FAILED {error}"));1},
        Err(payload)=>{let detail=payload.downcast_ref::<String>().map(String::as_str).or_else(||payload.downcast_ref::<&str>().copied()).unwrap_or("unknown panic");log_line(&format!("MOON_K01E_PANIC {detail}"));2},
    }
}
