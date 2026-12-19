//! Horizon composition of Nebby's existing native Moon runtime.
//!
//! Reuses the desktop runtime's NativeProcess, scheduler, SVC dispatch, IPC and
//! CTR service objects. It does not implement a second kernel. Platform-only
//! desktop facilities (SDL window, host audio, GPU frontend) are not attached:
//! execution stops at the first service that genuinely needs them, and reports
//! the exact boundary instead of fabricating a result.
#![allow(clippy::missing_safety_doc)]
mod perf;
mod moon_screen_policy;
mod single_screen;
use perf::{Perf, Stage as PerfStage};

use std::ffi::{c_char, c_void, CStr};
use std::path::Path;
use std::time::{Duration, Instant};

use pokemon3ds_runtime::{
    execution::aot::{Linked, Stop},
    process::{
        image::{NativeProcessImage, TitleProfile},
        owner::{NativeProcess, ProcessLayout, ProcessServices},
        pages::KernelPages,
    },
    scheduler::{ThreadProfile, CPU_CLOCK_HZ},
    services::{
        directory::ServiceNamespace,
        dsp::DspSession,
        gsp::GspSession,
        hid::{HidInput, HidSession},
        objects::ServiceObjects,
        router::ServiceRouter,
    },
};

unsafe extern "C" {
    static recomp_abi: u32;
    static recomp_entry_count: u32;
    static recomp_entries: u8;
    static recomp_module_count: u32;
    static recomp_modules: u8;
    fn nebby_switch_log(text: *const c_char, length: usize);
    fn nebby_switch_pad(out: *mut NebbyPad);
    fn moon_triaevum_frontend_stats(out: *mut u64, count: u64);
    fn moon_triaevum_gpu_perf(out: *mut c_char, size: usize, host_frames: u64);
    fn moon_triaevum_dispatch_perf(out: *mut c_char, size: usize);
    fn nebby_switch_audio_push(interleaved_stereo: *const i16, frames: usize);
}

/// Mirrors platform/switch/runtime/main.c. Only values the 3DS HID service and
/// generated input overrides consume are exposed.
#[repr(C)]
#[derive(Default, Clone, Copy)]
pub struct NebbyPad {
    pub buttons: u32,
    pub pressed: u32,
    pub circle_x: f32,
    pub circle_y: f32,
    pub touch_down: u32,
    pub touch_x: u16,
    pub touch_y: u16,
}

fn emit(arguments: std::fmt::Arguments<'_>) {
    let text = arguments.to_string();
    unsafe { nebby_switch_log(text.as_ptr().cast(), text.len()) };
}

struct Log;
impl log::Log for Log {
    fn enabled(&self, metadata: &log::Metadata<'_>) -> bool {
        metadata.level() <= log::Level::Info
    }
    fn log(&self, record: &log::Record<'_>) {
        if self.enabled(record.metadata()) {
            let message = record.args().to_string();
            // Keep the actual guest error reply unchanged; only coalesce this
            // known repeated wireless warning in the performance build.
            static PERF: std::sync::OnceLock<bool> = std::sync::OnceLock::new();
            if *PERF.get_or_init(||std::env::var_os("NEBBY_MOON_PERFORMANCE").is_some()) &&
                message == "NATIVE_IPC_ERROR service=nwm::UDS request=001b0302 result=c9411002" {
                use std::sync::atomic::{AtomicU64, Ordering};
                static COUNT: AtomicU64 = AtomicU64::new(0);
                let count = COUNT.fetch_add(1, Ordering::Relaxed) + 1;
                if count > 4 && count % 64 != 0 { return; }
                emit(format_args!("[{}] {message} repeat_count={count}", record.level()));
            } else {
                emit(format_args!("[{}] {message}", record.level()));
            }
        }
    }
    fn flush(&self) {}
}

fn arg<'a>(pointer: *const c_char) -> Result<&'a str, String> {
    if pointer.is_null() {
        return Err("null native argument".into());
    }
    unsafe { CStr::from_ptr(pointer) }
        .to_str()
        .map_err(|_| "non-UTF-8 native argument".to_string())
}

fn console_identity(root: &Path) -> std::io::Result<u64> {
    let path = root.join(".ctr-console-identity");
    let bytes = match std::fs::read(&path) {
        Ok(bytes) => bytes,
        Err(error) if error.kind() == std::io::ErrorKind::NotFound => {
            let mut random = [0u8; 8];
            pokemon3ds_runtime::platform::entropy::random_bytes(&mut random)?;
            let bytes = (u64::from_le_bytes(random) & 0xffff_0003_ffff_ffff).to_le_bytes();
            std::fs::write(&path, bytes)?;
            bytes.to_vec()
        }
        Err(error) => return Err(error),
    };
    bytes
        .try_into()
        .map(u64::from_le_bytes)
        .map_err(|_| std::io::Error::new(std::io::ErrorKind::InvalidData, "identity size"))
}

/// # Safety
/// Pointers must reference NUL-terminated strings valid for the call.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn nebby_switch_moon_run(
    game: *const c_char,
    profile: *const c_char,
    services_library: *const c_char,
    filesystem_root: *const c_char,
    seconds: u32,
) -> i32 {
    let _ = log::set_logger(&Log).map(|()| log::set_max_level(log::LevelFilter::Info));
    std::panic::set_hook(Box::new(|info| emit(format_args!("RUST_PANIC {info}"))));
    emit(format_args!(
        "SWITCH_MOON_RUNTIME start: existing Rust CTR kernel, no 3DS emulator"
    ));
    let (game, profile, library, root) = match (arg(game), arg(profile), arg(services_library), arg(filesystem_root)) {
        (Ok(a), Ok(b), Ok(c), Ok(d)) => (a, b, c, d),
        (Err(e), ..) | (_, Err(e), ..) | (_, _, Err(e), _) | (_, _, _, Err(e)) => {
            emit(format_args!("SWITCH_MOON_RUNTIME argument error: {e}"));
            return 2;
        }
    };
    // The runtime resolves its C service ABI by library basename; the Switch
    // static registry maps those names to linked implementations.
    unsafe {
        std::env::set_var("POKEMOON_NATIVE_FS_LIB", "libctr_native_filesystem.so");
        std::env::set_var("POKEMOON_NATIVE_FS_ROOT", root);
        std::env::set_var("POKEMOON_FILESYSTEM", "native-strict");
    }
    let image = match NativeProcessImage::open(Path::new(game), match TitleProfile::load(Path::new(profile)) {
        Ok(p) => p,
        Err(e) => {
            emit(format_args!("SWITCH_MOON_RUNTIME profile error: {e}"));
            return 2;
        }
    }) {
        Ok(image) => image,
        Err(e) => {
            emit(format_args!("SWITCH_MOON_RUNTIME image error: {e}"));
            return 2;
        }
    };
    emit(format_args!(
        "SWITCH_MOON_IMAGE program={:016X} entry={:08X} code={} bytes",
        image.title.program_id(),
        image.entry,
        image.code.len()
    ));
    let id = image.title.program_id();
    let mut process = match NativeProcess::create(
        image,
        Path::new(library),
        ProcessLayout {
            physical_bytes: 0x0800_0000,
            linear_base: 0x1400_0000,
            threads: ThreadProfile { tls_base: 0x1ff8_2000, tls_stride: 0x200, heap_base: 0x0800_0000 },
        },
    ) {
        Ok(process) => Box::new(process),
        Err(e) => {
            emit(format_args!("SWITCH_MOON_RUNTIME process error: {e}"));
            return 2;
        }
    };
    let clock = std::time::SystemTime::now()
        .duration_since(std::time::UNIX_EPOCH)
        .map(|d| d.as_millis() as u64)
        .unwrap_or(0)
        + 2_208_988_800_000;
    let pages = KernelPages {
        boot_clock_ms: clock,
        new3ds: false,
        slider: 0.,
        application_bytes: process.image.app_bytes,
        system_bytes: process.memory.region_size(1),
        base_bytes: process.memory.region_size(2),
        memory_type: process.image.system_mode as u32,
        mac: [0x40, 0xf4, 0x07, 0x00, 0x00, 0x01],
    };
    if let Err(e) = pages.install(&mut process.memory) {
        emit(format_args!("SWITCH_MOON_RUNTIME kernel pages error: {e}"));
        return 2;
    }
    let linked = unsafe {
        Linked::new(
            id,
            recomp_abi,
            std::ptr::addr_of!(recomp_entries).cast::<c_void>(),
            recomp_entry_count,
            std::ptr::addr_of!(recomp_modules).cast::<c_void>(),
            recomp_module_count,
        )
    };
    if let Err(e) = process.attach_linked(&linked) {
        emit(format_args!("SWITCH_MOON_RUNTIME linked code error: {e}"));
        return 2;
    }
    let root_path = Path::new(root);
    let identity = match console_identity(root_path) {
        Ok(value) => value,
        Err(e) => {
            emit(format_args!("SWITCH_MOON_RUNTIME identity error: {e}"));
            return 2;
        }
    };
    let namespace = ServiceNamespace::new([
        "cfg:u", "cfg:s", "cfg:i", "APT:A", "APT:U", "APT:S", "ndm:u", "fs:USER", "hid:USER",
        "hid:SPVR", "gsp::Gpu", "dsp::DSP", "y2r:u", "frd:u", "ssl:C", "nwm::UDS", "ldr:ro",
        "boss:U", "ptm:u",
    ]);
    let router = match ServiceRouter::new(Path::new(library), 2, 1, 0, identity) {
        Ok(router) => router,
        Err(e) => {
            emit(format_args!("SWITCH_MOON_RUNTIME service router error: {e}"));
            return 2;
        }
    };
    let hid = match HidSession::open(library) {
        Ok(session) => session,
        Err(e) => {
            emit(format_args!("SWITCH_MOON_RUNTIME HID error: {e}"));
            return 2;
        }
    };
    let dsp = match DspSession::open(library) {
        Ok(session) => session,
        Err(e) => {
            emit(format_args!("SWITCH_MOON_RUNTIME DSP error: {e}"));
            return 2;
        }
    };
    let gsp = match GspSession::open(library) {
        Ok(session) => session,
        Err(e) => {
            emit(format_args!("SWITCH_MOON_RUNTIME GSP error: {e}"));
            return 2;
        }
    };
    let frontend_path = std::env::var("POKEMOON_TRIAEVUM_FRONTEND_LIB")
        .unwrap_or_else(|_| "libmoon_deko_frontend.so".to_string());
    match pokemon3ds_runtime::platform::pica::PicaFrontend::open(Path::new(&frontend_path)) {
        Ok(frontend) => {
            process.gpu = Some(pokemon3ds_runtime::platform::gpu::NativeGpu::new(frontend));
            emit(format_args!("SWITCH_MOON_GPU attached frontend={frontend_path}"));
        }
        Err(e) => {
            emit(format_args!("SWITCH_MOON_GPU_ATTACH_FAILED {e}"));
            return 2;
        }
    }
    process.services = Some(ProcessServices {
        directory: namespace,
        objects: ServiceObjects::new(router),
        hid,
        dsp,
        gsp,
    });
    emit(format_args!(
        "SWITCH_MOON_RUNTIME kernel ready; entries={} modules={} (linked ABI)",
        recomp_entry_count, recomp_module_count
    ));
    let started = Instant::now();
    let performance = std::env::var_os("NEBBY_MOON_PERFORMANCE").is_some();
    let mut perf = Perf::new(performance);
    let mut pacer = pokemon3ds_runtime::execution::pump::HostPacer::default();
    let mut timing = pokemon3ds_runtime::execution::pump::ProcessTiming::new(
        CPU_CLOCK_HZ / 60,
        160 * 8192,
        8192,
    );
    let trace_svc = std::env::var_os("NEBBY_SWITCH_TRACE_SVC").is_some();
    let mut seen_svc = std::collections::BTreeSet::new();
    let mut stage = 0u32;
    let mut stage_seen = std::collections::BTreeSet::new();
    macro_rules! mark { ($n:expr) => { if stage != $n { stage = $n; if stage_seen.len() < 64 && stage_seen.insert(stage) { emit(format_args!("SWITCH_MOON_STAGE first={stage}")); } } } }
    let mut heartbeat = Instant::now();
    let mut svc_total = 0u64;
    loop {
        let tick = process.cpu.cycles;
        if perf.due() {
            let mut stats = [0u64; 16];
            unsafe { moon_triaevum_frontend_stats(stats.as_mut_ptr(), stats.len() as u64) };
            emit(format_args!("{} pc={:08X} stage={} rejected={} fallbacks={}",
                perf.report(stats[4], tick, CPU_CLOCK_HZ), process.cpu.regs[15], stage,
                stats[5], process.interpreter_fallback_entries));
            let mut report = [0 as c_char; 2048];
            unsafe {
                moon_triaevum_gpu_perf(report.as_mut_ptr(), report.len(), stats[4]);
                emit(format_args!("SWITCH_MOON_GPU_TIMING {}", CStr::from_ptr(report.as_ptr()).to_string_lossy()));
                moon_triaevum_dispatch_perf(report.as_mut_ptr(), report.len());
                emit(format_args!("SWITCH_MOON_DISPATCH_TIMING {}", CStr::from_ptr(report.as_ptr()).to_string_lossy()));
            }
        }
        if started.elapsed() > Duration::from_secs(seconds as u64) {
            emit(format_args!(
                "SWITCH_MOON_WATCHDOG elapsed_s={} svc_total={} cycles={} pc={:08X} current_thread={:?} threads={} reschedule={} fallbacks={}",
                started.elapsed().as_secs(), svc_total, tick, process.cpu.regs[15],
                process.kernel.current_thread, process.kernel.threads.len(),
                process.kernel.reschedule_pending, process.interpreter_fallback_entries
            ));
            return 7;
        }
        if tick >= timing.frame {
            let measure = perf.begin();
            single_screen::update(&process);
            let mut pad = NebbyPad::default();
            unsafe { nebby_switch_pad(&mut pad) };
            if let Some(gpu) = process.gpu.as_mut() {
                let mut host = pokemon3ds_runtime::platform::gpu::GpuHost {
                    memory: &mut process.memory,
                    gpu,
                };
                let services = process.services.as_mut().expect("services attached");
                if let Err(e) = services.gsp.vblank(&mut host, &mut process.kernel) {
                    emit(format_args!("SWITCH_MOON_GSP_VBLANK_ERROR {e}"));
                    return 3;
                }
            }
            let services = process.services.as_mut().expect("services attached");
            let input = HidInput {
                buttons: pad.buttons,
                circle_x: pad.circle_x,
                circle_y: pad.circle_y,
                touch: (pad.touch_down != 0).then_some((pad.touch_x, pad.touch_y)),
            };
            if let Err(e) = services.hid.sample(input, tick, &mut process.memory, &mut process.kernel) {
                emit(format_args!("SWITCH_MOON_HID_ERROR {e}"));
                return 3;
            }
            let services = process.services.as_ref().expect("services attached");
            let _ = &services.dsp;
            if let Err(e) = pages.update_clock(&mut process.memory, tick) {
                emit(format_args!("SWITCH_MOON_CLOCK_ERROR {e}"));
                return 3;
            }
            timing.frame_done(tick);
            perf.end(PerfStage::Vblank, measure);
            let elapsed = Duration::from_secs_f64(tick as f64 / CPU_CLOCK_HZ as f64);
            // A stalled guest that has no pending wakeup can jump its cycle
            // counter far ahead. Kap the host sleep so a deadlock is reported
            // by the watchdog instead of sleeping for emulated hours.
            let delay = pacer.delay(elapsed, started.elapsed()).min(Duration::from_millis(33));
            if !delay.is_zero() {
                let measure = perf.begin();
                std::thread::sleep(delay);
                perf.end(PerfStage::Sleep, measure);
            }
        }
        while timing.audio_due(tick) {
            let measure = perf.begin();
            mark!(1);
            let services = process.services.as_mut().expect("services attached");
            let pcm = match services.dsp.frame(&mut process.memory, &mut process.kernel) {
                Ok(pcm) => pcm,
                Err(e) => {
                    emit(format_args!("SWITCH_MOON_DSP_ERROR {e}"));
                    return 3;
                }
            };
            // Sink copies synchronously before this owned PCM vector drops.
            // A disabled/unavailable Switch sink is a no-op, never a GPU wait.
            unsafe { nebby_switch_audio_push(pcm.as_ptr().cast::<i16>(), pcm.len()); }
            perf.end(PerfStage::Audio, measure);
        }
        if timing.preempt_due(tick) {
            process.kernel.reschedule_pending = true;
        }
        let audio_running = process.services.as_ref().map(|s| s.dsp.running).unwrap_or(false);
        mark!(2);
        let measure = perf.begin();
        let prepared = pokemon3ds_runtime::execution::pump::prepare(
            &mut process.cpu,
            &mut process.kernel,
            &timing,
            None,
            audio_running,
        );
        perf.end(PerfStage::Scheduler, measure);
        if !prepared {
            continue;
        }
        let budget = timing.execution_limit(None).saturating_sub(process.cpu.cycles).max(1);
        mark!(3);
        let measure = perf.begin();
        let stop = process.execute_slice(budget);
        perf.end(PerfStage::Execute, measure);
        mark!(30);
        match stop {
            Stop::Svc(0x32) => {
                svc_total += 1;
                if trace_svc {
            emit(format_args!("SWITCH_MOON_IPC_ENTER cycle={} pc={:08X} lr={:08X} r0={:08X}",
                process.cpu.cycles, process.cpu.regs[15], process.cpu.regs[14], process.cpu.regs[0]));
        }
                mark!(4);
                let measure = perf.begin();
                if let Err(e) = process.send_sync_request() {
                    emit(format_args!(
                        "SWITCH_MOON_SERVICE_ERROR request={} pc={:08X} lr={:08X} detail={e}",
                        process.cpu.regs[0], process.cpu.regs[15], process.cpu.regs[14]
                    ));
                    // Rust dispatch errors do not guarantee a valid guest IPC
                    // reply. Do not continue with stale TLS/register contents.
                    return 3;
                }
                perf.end(PerfStage::Ipc, measure);
                if trace_svc {
                    emit(format_args!("SWITCH_MOON_IPC_EXIT cycle={} r0={:08X}",
                        process.cpu.cycles, process.cpu.regs[0]));
                }
            }
            Stop::Svc(number) => {
                svc_total += 1;
                if seen_svc.len() < 96 && seen_svc.insert(number) {
                    emit(format_args!(
                        "SWITCH_MOON_SVC first={:02X} pc={:08X} r0={:08X} r1={:08X} r2={:08X} r3={:08X} sp={:08X} lr={:08X}",
                        number, process.cpu.regs[15], process.cpu.regs[0], process.cpu.regs[1],
                        process.cpu.regs[2], process.cpu.regs[3], process.cpu.regs[13],
                        process.cpu.regs[14]
                    ));
                }
                mark!(5 + number);
                if trace_svc {
                    emit(format_args!("SWITCH_MOON_SVC_ENTER n={:02X} cycle={} pc={:08X} r0={:08X} r1={:08X}",
                        number, process.cpu.cycles, process.cpu.regs[15], process.cpu.regs[0], process.cpu.regs[1]));
                }
                let tick = process.cpu.cycles;
                let measure = perf.begin();
                if !process.dispatch_kernel(number, tick) {
                    emit(format_args!(
                        "SWITCH_MOON_SVC_MISSING number={:02X} pc={:08X} r0={:08X} r1={:08X}",
                        number, process.cpu.regs[15], process.cpu.regs[0], process.cpu.regs[1]
                    ));
                    return 4;
                }
                perf.end(PerfStage::Kernel, measure);
                if trace_svc {
                    emit(format_args!("SWITCH_MOON_SVC_EXIT n={:02X} cycle={} r0={:08X}",
                        number, process.cpu.cycles, process.cpu.regs[0]));
                }
                mark!(60);
            }
            Stop::Exit(exit) => {
                emit(format_args!("SWITCH_MOON_GUEST_EXIT {exit:?}"));
                return 6;
            }
            Stop::Left => {}
        }
        if !performance && heartbeat.elapsed() > Duration::from_millis(250) {
            heartbeat = Instant::now();
            let mut stats = [0u64; 16];
            unsafe { moon_triaevum_frontend_stats(stats.as_mut_ptr(), stats.len() as u64) };
            emit(format_args!(
                "SWITCH_MOON_HEARTBEAT stage={} cycles={} pc={:08X} svc_total={} calls={} thread={:?} frontend submit={} resolved={} draws={} transfers={} frames={} rejected={} init={} sub_addr={:08X} sub_size={} tr_out={:08X} tr_present={} cmd={:08X} flags={:08X} targets={} covering={:08X}",
                stage, process.cpu.cycles, process.cpu.regs[15], svc_total,
                process.recompiled.as_ref().map(|l| l.fallbacks()).unwrap_or(0),
                process.kernel.current_thread,
                stats[0], stats[1], stats[2], stats[3], stats[4], stats[5], stats[7],
                stats[8], stats[9], stats[10], stats[11], stats[12], stats[13], stats[14], stats[15]
            ));
        }
        if process.exited {
            emit(format_args!(
                "SWITCH_MOON_GUEST_EXITED cycles={} svc_total={svc_total} fallbacks={}",
                process.cpu.cycles, process.interpreter_fallback_entries
            ));
            return 0;
        }
    }
}
