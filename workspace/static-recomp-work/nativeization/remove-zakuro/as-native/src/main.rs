//! Alpha Sapphire title composition, independent of any Zakuro application/runtime crate.
use pokemon3ds_runtime::{process::{image::{NativeProcessImage,TitleProfile},owner::{NativeProcess,ProcessLayout,ProcessServices},pages::KernelPages},execution::aot::{Linked,Stop},scheduler::ThreadProfile,services::{directory::ServiceNamespace,objects::ServiceObjects,router::ServiceRouter,hid::HidSession,dsp::DspSession,gsp::GspSession}};
use std::{ffi::c_void,ptr::addr_of,path::Path};
unsafe extern "C"{static recomp_abi:u32;static recomp_entry_count:u32;static recomp_entries:u8;static recomp_module_count:u32;static recomp_modules:u8;}
fn console_identity(root:&Path)->std::io::Result<u64>{
    use std::io::{Read,Write};
    std::fs::create_dir_all(root)?;let path=root.join(".ctr-console-identity");
    let bytes=match std::fs::read(&path){
        Ok(bytes)=>bytes,
        Err(error)if error.kind()==std::io::ErrorKind::NotFound=>{
            let mut random=[0;8];std::fs::File::open("/dev/urandom")?.read_exact(&mut random)?;
            let bytes=(u64::from_le_bytes(random)&0xffff0003ffffffff).to_le_bytes();
            match std::fs::OpenOptions::new().write(true).create_new(true).open(&path){
                Ok(mut file)=>{file.write_all(&bytes)?;file.sync_all()?;bytes.to_vec()},
                Err(error)if error.kind()==std::io::ErrorKind::AlreadyExists=>std::fs::read(&path)?,
                Err(error)=>return Err(error),
            }
        }
        Err(error)=>return Err(error),
    };
    Ok(u64::from_le_bytes(bytes.try_into().map_err(|_|std::io::Error::new(std::io::ErrorKind::InvalidData,"console identity must contain eight bytes"))?))
}
fn main(){
    env_logger::init();
    let args:Vec<_>=std::env::args().collect();assert_eq!(args.len(),4,"pokeas-native <game> <profile> <native CTR library>");
    let image=NativeProcessImage::open(Path::new(&args[1]),TitleProfile::load(Path::new(&args[2])).unwrap()).unwrap();
    let id=image.title.program_id();
    let mut process=Box::new(NativeProcess::create(image,Path::new(&args[3]),ProcessLayout{physical_bytes:0x08000000,linear_base:0x14000000,threads:ThreadProfile{tls_base:0x1ff82000,tls_stride:0x200,heap_base:0x08000000}}).unwrap());
    let clock=std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).unwrap().as_millis()as u64+2_208_988_800_000;
    let pages=KernelPages{boot_clock_ms:clock,new3ds:false,slider:0.,application_bytes:process.image.app_bytes,system_bytes:process.memory.region_size(1),base_bytes:process.memory.region_size(2),memory_type:process.image.system_mode as u32,mac:[0x40,0xf4,7,0,0,1]};pages.install(&mut process.memory).unwrap();
    let linked=unsafe{Linked::new(id,recomp_abi,addr_of!(recomp_entries)as *const c_void,recomp_entry_count,addr_of!(recomp_modules)as *const c_void,recomp_module_count)};
    process.attach_linked(&linked).unwrap();
    let save_root=std::path::PathBuf::from(std::env::var_os("POKEMOON_NATIVE_FS_ROOT").expect("native save profile required"));
    let identity=console_identity(&save_root).expect("native persistent console identity");
    process.services=Some(ProcessServices{directory:ServiceNamespace::new(["cfg:u","cfg:s","cfg:i","APT:A","APT:U","APT:S","ndm:u","fs:USER","hid:USER","hid:SPVR","gsp::Gpu","dsp::DSP","y2r:u","frd:u","ssl:C","nwm::UDS","ldr:ro","boss:U"]),objects:ServiceObjects::new(ServiceRouter::new(Path::new(&args[3]),2,1,0,identity).unwrap()),hid:HidSession::open(&args[3]).unwrap(),dsp:DspSession::open(&args[3]).unwrap(),gsp:GspSession::open(&args[3]).unwrap()});
    // Alpha Sapphire reads the system shared font through APT GetSharedFont
    // (0x44). The native backend has no font service yet, so back the block
    // with a zeroed guest region; the service layer hands the game a handle
    // it can MapMemoryBlock. Glyphs render blank until a real font ships.
    {
        use pokemon3ds_runtime::process::svc::SharedMapping;
        let physical=process.memory.allocate(2,0x9000).expect("native shared-font allocation");
        // Pre-map the font where the game's GetSharedFont reader expects
        // font data; the reply below hands out this address plus the block
        // handle for MapMemoryBlock.
        process.memory.map_shared(0x10001000,physical,0x9000,3).expect("native shared-font mapping");
        // Font bytes captured from a healthy emulator boot (relocated
        // FINF/TGLP/CWDH/CMAP sections); the boot wait loop polls this
        // region and only proceeds once its parser accepts the data.
        // Zeroed bytes spin forever, so real sections are required here.
        const FONT: &[u8] = include_bytes!("../../../../../../data/games/alpha-sapphire/font.bin");
        assert_eq!(FONT.len(), 0x9000);
        if !pokemon3ds_runtime::memory::address_space::AddressSpace::write_bytes(&mut process.memory,0x10001000,FONT){panic!("native shared-font install failed");}
        let object=process.kernel.objects.insert(pokemon3ds_runtime::kernel::KObject::SharedMemory(pokemon3ds_runtime::kernel::SharedMemory{name:"SharedFont".into(),address:0x10001000,size:0x9000,paddr:physical,mapped_at:Some(0x10001000)}));
        let handle=process.kernel.handles.create(&mut process.kernel.objects,object,"SharedFont");
        eprintln!("AS_NATIVE_FONT handle={handle:#010x} mapped at 0x10001000");
        process.services.as_mut().unwrap().objects.set_shared_font(handle);
    }
    pokemon3ds_runtime::platform::input::configure();
    let frontend=std::env::var("POKEMOON_TRIAEVUM_FRONTEND_LIB").expect("native PICA frontend library required");
    process.gpu=Some(pokemon3ds_runtime::platform::gpu::NativeGpu::new(pokemon3ds_runtime::platform::pica::PicaFrontend::open(Path::new(&frontend)).unwrap()));
    let window=pokemon3ds_runtime::platform::HostWindow::open(Path::new(&frontend)).unwrap();
    let audio=pokemon3ds_runtime::platform::audio::Audio::open(32728.498).map_err(|error|{log::warn!("native host audio unavailable, continuing without host sound: {error}");error}).ok();
    let started=std::time::Instant::now();
    let mut last_watch=std::time::Instant::now();
    let mut gamepads=pokemon3ds_runtime::platform::gamepad::Gamepads::new();
    let mut timing=pokemon3ds_runtime::execution::pump::ProcessTiming::new(pokemon3ds_runtime::scheduler::CPU_CLOCK_HZ/60,160*8192,8192);
    eprintln!("AS_NATIVE_BOOTSTRAP zakuro_runtime_libraries=0 {}",process.recompiled.as_ref().unwrap().describe());
    loop{
        if last_watch.elapsed().as_secs()>=5{
            last_watch=std::time::Instant::now();
            eprintln!("AS_NATIVE_WATCH pc={:08x} lr={:08x} sp={:08x} r0={:08x} r1={:08x} r2={:08x} cycles={} frame_target={} fallback_entries={}",process.cpu.regs[15],process.cpu.regs[14],process.cpu.regs[13],process.cpu.regs[0],process.cpu.regs[1],process.cpu.regs[2],process.cpu.cycles,timing.frame,process.interpreter_fallback_entries);
            {
                let states:Vec<String>=process.kernel.threads.iter().map(|t|format!("{}:{:?}:wait{:?}",t.name,t.status,t.wait_objects)).collect();
                eprintln!("AS_NATIVE_THREADS current={:?} {}",process.kernel.current_thread,states.join(" "));
            }
            {
                use pokemon3ds_runtime::memory::address_space::AddressSpace;
                fn word(memory:&AddressSpace,address:u32)->u32{let mut b=[0;4];if AddressSpace::read_bytes(memory,address,&mut b){u32::from_le_bytes(b)}else{0xdead0000}}
                let g1=word(&process.memory,0x0010ef54);
                let inner=word(&process.memory,g1);
                let g2=word(&process.memory,0x00108a44);
                eprintln!("AS_NATIVE_GLOBALS flag_ptr={g1:#010x} flag_inner={inner:#010x} poll_obj={g2:#010x}");
                // The polled flag is **flag_ptr; when the game stores our
                // font address there, dump the first font words to see
                // whether its parser is rewriting them.
                if inner==0x10001000{
                    eprintln!("AS_NATIVE_FONTHEAD {:08x} {:08x} {:08x} {:08x}",word(&process.memory,0x10001000),word(&process.memory,0x10001004),word(&process.memory,0x10001008),word(&process.memory,0x1000100c));
                }
            }
        }
        let tick=process.cpu.cycles;
        if tick>=timing.frame{
            let p=&mut *process;let services=p.services.as_mut().unwrap();
            let mut input=window.input();gamepads.sample(&mut input,window.focused());
            pokemon3ds_runtime::platform::input::update(pokemon3ds_runtime::platform::input::PcInputState::new(input.buttons,input.circle_x,input.circle_y).with_press_edges(input.pressed_buttons,input.pressed_circle));
            services.hid.sample(pokemon3ds_runtime::services::hid::HidInput{buttons:input.buttons,circle_x:input.circle_x,circle_y:input.circle_y,touch:(input.touch_down!=0).then_some((input.touch_x.clamp(0,319)as u16,input.touch_y.clamp(0,239)as u16))},tick,&mut p.memory,&mut p.kernel).unwrap();
            services.gsp.vblank(&mut pokemon3ds_runtime::platform::gpu::GpuHost{memory:&mut p.memory,gpu:p.gpu.as_mut().unwrap()},&mut p.kernel).unwrap();
            pages.update_clock(&mut p.memory,tick).unwrap();
            timing.frame_done(tick);
            if !window.running(){eprintln!("AS_NATIVE_RUNTIME interpreter_fallback_entries={} aot_fallback_instructions={} native_svc_calls={} missing_svc_calls={}",process.interpreter_fallback_entries,process.recompiled.as_ref().unwrap().fallbacks(),pokemon3ds_runtime::process::svc::counters().0,pokemon3ds_runtime::process::svc::counters().1);return;}
            let elapsed=std::time::Duration::from_secs_f64(tick as f64/pokemon3ds_runtime::scheduler::CPU_CLOCK_HZ as f64);
            let delay=elapsed.saturating_sub(started.elapsed());if !delay.is_zero(){std::thread::sleep(delay);}
        }
        while timing.audio_due(tick){let p=&mut *process;let pcm=p.services.as_mut().unwrap().dsp.frame(&mut p.memory,&mut p.kernel).unwrap();if let Some(audio)=&audio{audio.push(&pcm);}}
        if timing.preempt_due(tick){process.kernel.reschedule_pending=true;}
        let audio_running=process.services.as_ref().unwrap().dsp.running;
        if !pokemon3ds_runtime::execution::pump::prepare(&mut process.cpu,&mut process.kernel,&timing,None,audio_running){continue;}
        let budget=timing.execution_limit(None).saturating_sub(process.cpu.cycles).max(1);
        match process.execute_slice(budget){
            Stop::Svc(0x32)=>{process.send_sync_request().unwrap();}
            Stop::Svc(number)=>{let tick=process.cpu.cycles;if !process.dispatch_kernel(number,tick){panic!("native process syscall hook missing: svc={number:02x} pc={:08x} registers={:08x?}",process.cpu.regs[15],&process.cpu.regs[..5]);}}
            Stop::Left=>{},Stop::Exit(exit)=>panic!("native process exit: {exit:?}"),
        }
        if process.exited{return;}
    }
}
