#[cfg(nebby_presence)]
mod presence_network { include!(concat!(env!("NEBBY_PRESENCE_ROOT"),"/runtime/network.rs")); }
// Native title composition, independent of any Zakuro application/runtime crate.
use pokemon3ds_runtime::{process::{image::{NativeProcessImage,TitleProfile},owner::{NativeProcess,ProcessLayout,ProcessServices},pages::KernelPages},execution::aot::{Linked,Stop},scheduler::ThreadProfile,services::{directory::ServiceNamespace,objects::ServiceObjects,router::ServiceRouter,hid::HidSession,dsp::DspSession,gsp::GspSession}};
use std::{ffi::c_void,ptr::addr_of,path::Path};
#[cfg(nebby_scene_projection)]
mod screen_policy;
#[cfg(nebby_battle_test)]
mod battle_test_profile;
unsafe extern "C"{static recomp_abi:u32;static recomp_entry_count:u32;static recomp_entries:u8;static recomp_module_count:u32;static recomp_modules:u8;}
fn console_identity(root:&Path)->std::io::Result<u64>{
    use std::io::Write;
    std::fs::create_dir_all(root)?;let path=root.join(".ctr-console-identity");
    let bytes=match std::fs::read(&path){
        Ok(bytes)=>bytes,
        Err(error)if error.kind()==std::io::ErrorKind::NotFound=>{
            let mut random=[0;8];pokemon3ds_runtime::platform::entropy::random_bytes(&mut random)?;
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
    if std::env::args().nth(1).as_deref()==Some("--capabilities") {
        let trainer={
            #[cfg(nebby_trainer)] {unsafe extern "C"{fn nebby_trainer_abi()->u32;} unsafe{nebby_trainer_abi()==1}}
            #[cfg(not(nebby_trainer))] {false}
        };
        println!("presence={}",cfg!(nebby_presence));
        println!("presence_protocol={}",if cfg!(nebby_presence){2}else{0});
        println!("trainer={trainer}");

        println!("controller_rebinding=true");
        println!("modern_camera={}",cfg!(nebby_modern_camera));
        println!("modern_camera_axes={}",cfg!(nebby_modern_camera));
        println!("scene_projection={}",cfg!(nebby_scene_projection)||cfg!(nebby_alpha_mods));return;
    }
    #[cfg(nebby_battle_test)]
    let battle_test_sandbox=if std::env::var("NEBBY_BATTLE_TEST").as_deref()==Ok("1") {
        let original=std::path::PathBuf::from(std::env::var_os("POKEMOON_NATIVE_FS_ROOT").expect("Battle Test requires an existing profile to copy"));
        let sandbox=battle_test_profile::create(&original,&std::env::temp_dir()).expect("Battle Test sandbox creation failed; original profile will not be used");
        eprintln!("MOON_BATTLE_TEST sandbox={} original={} (never copied back)",sandbox.display(),original.display());
        // Before opening native libraries, creating a process or starting host
        // workers; all filesystem consumers receive only the copied root.
        unsafe{std::env::set_var("POKEMOON_NATIVE_FS_ROOT",&sandbox);}
        Some(sandbox)
    }else{None};
    env_logger::init();
    let args:Vec<_>=std::env::args().collect();assert_eq!(args.len(),4,"pokemoon-native <game> <profile> <native CTR library>");
    let image=NativeProcessImage::open(Path::new(&args[1]),TitleProfile::load(Path::new(&args[2])).unwrap()).unwrap();
    let id=image.title.program_id();
    let mut process=Box::new(NativeProcess::create(image,Path::new(&args[3]),ProcessLayout{physical_bytes:0x08000000,linear_base:0x14000000,threads:ThreadProfile{tls_base:0x1ff82000,tls_stride:0x200,heap_base:0x08000000}}).unwrap());
    let clock=std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).unwrap().as_millis()as u64+2_208_988_800_000;
    let pages=KernelPages{boot_clock_ms:clock,new3ds:false,slider:0.,application_bytes:process.image.app_bytes,system_bytes:process.memory.region_size(1),base_bytes:process.memory.region_size(2),memory_type:process.image.system_mode as u32,mac:[0x40,0xf4,7,0,0,1]};pages.install(&mut process.memory).unwrap();
    let linked=unsafe{Linked::new(id,recomp_abi,addr_of!(recomp_entries)as *const c_void,recomp_entry_count,addr_of!(recomp_modules)as *const c_void,recomp_module_count)};
    process.attach_linked(&linked).unwrap();
    let save_root=std::path::PathBuf::from(std::env::var_os("POKEMOON_NATIVE_FS_ROOT").expect("native save profile required"));
    let identity=console_identity(&save_root).expect("native persistent console identity");
    process.services=Some(ProcessServices{directory:ServiceNamespace::new(["cfg:u","cfg:s","cfg:i","APT:A","APT:U","APT:S","ndm:u","fs:USER","hid:USER","hid:SPVR","gsp::Gpu","dsp::DSP","y2r:u","frd:u","ssl:C","nwm::UDS","ldr:ro","boss:U","ptm:u"]),objects:ServiceObjects::new(ServiceRouter::new(Path::new(&args[3]),2,1,0,identity).unwrap()),hid:HidSession::open(&args[3]).unwrap(),dsp:DspSession::open(&args[3]).unwrap(),gsp:GspSession::open(&args[3]).unwrap()});
    pokemon3ds_runtime::platform::input::configure();
    let frontend=std::env::var("POKEMOON_TRIAEVUM_FRONTEND_LIB").expect("native PICA frontend library required");
    process.gpu=Some(pokemon3ds_runtime::platform::gpu::NativeGpu::new(pokemon3ds_runtime::platform::pica::PicaFrontend::open(Path::new(&frontend)).unwrap()));
    let window=pokemon3ds_runtime::platform::HostWindow::open(Path::new(&frontend)).unwrap();
    window.install_error_presenter(&mut process.services.as_mut().unwrap().objects.router).unwrap();
    #[cfg(nebby_alpha_mods)]
    unsafe extern "C" {fn alpha_mod_host_frame(aspect:f32);fn alpha_mod_observer(observer:Option<unsafe extern "C" fn(f32)>);fn alpha_mod_field_module(base:u32,size:u32);}
    #[cfg(nebby_alpha_mods)]
    unsafe{alpha_mod_observer(window.scene_projection_observer());}
    #[cfg(nebby_alpha_mods)]
    unsafe extern "C" {
        fn alpha_battle_observers(route:Option<unsafe extern "C" fn(u32)>,page:Option<unsafe extern "C" fn(u32)>,policy:Option<unsafe extern "C" fn()->u32>);
        fn alpha_battle_module(base:u32,size:u32);
    }
    #[cfg(nebby_alpha_mods)]
    unsafe{alpha_battle_observers(window.title_observer_u32(c"moon_native_battle_route"),window.title_observer_u32(c"moon_battle_page_observed"),window.title_query_u32(c"moon_native_battle_enabled"));}
    #[cfg(nebby_scene_projection)]
    unsafe extern "C" {
        fn moon_scene_projection_host_aspect(aspect:f32);
        fn moon_scene_projection_observer(observer:Option<unsafe extern "C" fn(f32)>);
        fn moon_battle_module(base:u32,size:u32);
        fn moon_battle_observer(observer:Option<unsafe extern "C" fn(u32)>);
        fn moon_battle_policy_query(query:Option<unsafe extern "C" fn()->u32>);
        fn moon_battle_page_observer(observer:Option<unsafe extern "C" fn(u32)>);
        fn moon_battle_touch_observer(observer:Option<unsafe extern "C" fn(u32)>);
        fn moon_battle_z_observer(observer:Option<unsafe extern "C" fn(u32)>);
    }
    #[cfg(nebby_scene_projection)]
    unsafe{moon_scene_projection_observer(window.scene_projection_observer());}
    #[cfg(nebby_scene_projection)]
    unsafe{moon_battle_observer(window.title_observer_u32(c"moon_native_battle_route"));}
    #[cfg(nebby_scene_projection)]
    unsafe{moon_battle_policy_query(window.title_query_u32(c"moon_native_battle_enabled"));}
    #[cfg(nebby_scene_projection)]
    unsafe{moon_battle_page_observer(window.title_observer_u32(c"moon_battle_page_observed"));}
    #[cfg(nebby_scene_projection)]
    unsafe{moon_battle_touch_observer(window.title_observer_u32(c"moon_battle_touch_observed"));}
    #[cfg(nebby_scene_projection)]
    unsafe{moon_battle_z_observer(window.title_observer_u32(c"moon_battle_z_observed"));}
    #[cfg(nebby_scene_projection)]
    let screen_context=window.title_observer_u32(c"moon_single_screen_context");
    #[cfg(nebby_battle_test)]
    let battle_test_request=window.title_query_u32(c"moon_battle_test_request");
    let audio=pokemon3ds_runtime::platform::audio::Audio::open(32728.498).map_err(|error|{eprintln!("native host audio unavailable, continuing without host sound: {error}");error}).ok();
    let started=std::time::Instant::now();
    let mut host_pacer=pokemon3ds_runtime::execution::pump::HostPacer::default();
    let profiling=std::env::var_os("NEBBY_PROFILE_RUNTIME").is_some();
    let mut profile_since=std::time::Instant::now();
    let(mut phase_ns,mut profile_frames,mut profile_tick)=([0u128;4],0u64,0u64);
    #[cfg(nebby_presence)]
    let mut presence=match presence_network::Peer::from_env(){Ok(p)=>p,Err(e)=>{eprintln!("{e}");return;}};
    #[cfg(nebby_presence)]
    let mut presence_remote=presence_network::Pose::default();
    let mut gamepads=pokemon3ds_runtime::platform::gamepad::Gamepads::new();
    let mut timing=pokemon3ds_runtime::execution::pump::ProcessTiming::new(pokemon3ds_runtime::scheduler::CPU_CLOCK_HZ/60,160*8192,8192);
    eprintln!("MOON_NATIVE_BOOTSTRAP zakuro_runtime_libraries=0 {}",process.recompiled.as_ref().unwrap().describe());
    loop{
        let tick=process.cpu.cycles;
        if tick>=timing.frame{
            let frame_sample=profiling.then(std::time::Instant::now);
            #[cfg(nebby_scene_projection)]
            {
                let battle=process.loader.loader.registry.modules.iter().find(|m|m.name.eq_ignore_ascii_case("battle.cro")||m.name.eq_ignore_ascii_case("battle"));
                let (base,size)=battle.map_or((0,0),|m|(m.base,m.size));
                unsafe{moon_battle_module(base,size);}
                if let Some(publish)=screen_context { unsafe{publish(screen_policy::context(&process));} }
            }
            #[cfg(nebby_battle_test)]
            {
                unsafe extern "C" {fn moon_battle_test_frame(request:u32,allowed:u32,field:u32,battle:u32);}
                let modules=&process.loader.loader.registry.modules;
                let is=|name:&str,wanted:&str| name.strip_suffix(".cro").unwrap_or(name).eq_ignore_ascii_case(wanted);
                let field=modules.iter().find(|m|is(&m.name,"FieldRo"));
                let blocked=modules.iter().any(|m|["Battle","TitleMenu","MovieLib","Save"].iter().any(|wanted|is(&m.name,wanted)));
                let allowed=battle_test_sandbox.is_some()&&window.focused()&&!blocked&&screen_policy::context(&process)==6;
                let request=battle_test_request.map_or(0,|query|unsafe{query()});
                let battle=modules.iter().any(|m|is(&m.name,"Battle"));
                unsafe{moon_battle_test_frame(request,u32::from(allowed),field.map_or(0,|m|m.base),u32::from(battle));}
            }
            let p=&mut *process;let services=p.services.as_mut().unwrap();
            let mut input=window.input();gamepads.sample(&mut input,window.focused());
            #[cfg(nebby_alpha_mods)]
            {
                let module=p.loader.loader.registry.modules.iter().find(|m|m.name.eq_ignore_ascii_case("DllField"));
                let(base,size)=module.map_or((0,0),|m|(m.base,m.size));
                unsafe{alpha_mod_field_module(base,size);alpha_mod_host_frame(window.scene_aspect());}
                let battle=p.loader.loader.registry.modules.iter().find(|m|m.name.eq_ignore_ascii_case("DllBattle")||m.name.eq_ignore_ascii_case("DllBattle.cro"));
                let(base,size)=battle.map_or((0,0),|m|(m.base,m.size));
                unsafe{alpha_battle_module(base,size);}
            }
            #[cfg(nebby_scene_projection)]
            unsafe{moon_scene_projection_host_aspect(window.scene_aspect());}
            #[cfg(nebby_modern_camera)]
            {
                unsafe extern "C" {
                    fn modern_camera_enabled()->u32;
                    fn modern_camera_host_stick(x:f32,y:f32,recenter:u32,seconds:f64);
                    fn modern_camera_capture_requested()->u32;
                    fn modern_camera_host_mouse(x:f32,y:f32,captured:u32);
                    fn modern_camera_host_recenter(held:u32);
                }
                if unsafe { modern_camera_enabled()!=0 } {
                let (x,y,recenter)=gamepads.camera_input();
                unsafe { modern_camera_host_stick(x,y,u32::from(recenter),tick as f64/pokemon3ds_runtime::scheduler::CPU_CLOCK_HZ as f64); }
                let (x,y,captured)=window.relative_mouse(unsafe{modern_camera_capture_requested()!=0});
                unsafe { modern_camera_host_mouse(x,y,u32::from(captured)); }
                unsafe { modern_camera_host_recenter(u32::from(window.camera_recenter())); }
                }
            }
            #[cfg(all(nebby_alpha_mods,nebby_modern_camera))]
            unsafe {
                use pokemon3ds_runtime::execution::aot::AotMemory;
                unsafe extern "C" { fn alpha_camera_movement(pages:*const *mut u8,x:*mut f32,y:*mut f32); }
                let (pages,_)=p.memory.page_tables();
                alpha_camera_movement(pages,&mut input.circle_x,&mut input.circle_y);
            }
            #[cfg(nebby_presence)]
            if let Some(peer)=presence.as_mut(){
                use pokemon3ds_runtime::execution::aot::AotMemory;
                unsafe extern "C"{fn moon_presence_frame(reads:*const *mut u8,writes:*const *mut u8,seconds:f64,local:*mut presence_network::Pose,remote:*const presence_network::Pose);}
                let(reads,writes)=p.memory.page_tables();
                let mut local=presence_network::Pose::default();
                unsafe{moon_presence_frame(reads,writes,started.elapsed().as_secs_f64(),&mut local,&presence_remote);}
                match peer.poll(local){Ok(remote)=>presence_remote=remote,Err(e)=>{eprintln!("Presence stopped: {e}");presence_remote=Default::default();}}
            }
            #[cfg(nebby_trainer)]
            {
                use pokemon3ds_runtime::execution::aot::AotMemory;
                unsafe extern "C" {
                    fn moon_trainer_frame(reads:*const *mut u8,writes:*const *mut u8,battle:u32,buttons:*mut u32,x:*mut f32,y:*mut f32,camera_active:u32);
                }
                let battle=p.loader.loader.registry.modules.iter().find(|m|m.name.eq_ignore_ascii_case("Battle"));
                let base=battle.map_or(0,|m|m.base);
                let(reads,writes)=p.memory.page_tables();
                let active={
                    #[cfg(nebby_modern_camera)] {unsafe extern "C"{fn modern_camera_capture_requested()->u32;} unsafe{modern_camera_capture_requested()}}
                    #[cfg(not(nebby_modern_camera))] {0}
                };
                unsafe{moon_trainer_frame(reads,writes,base,&mut input.buttons,&mut input.circle_x,&mut input.circle_y,active);}
            }
            pokemon3ds_runtime::platform::input::update(pokemon3ds_runtime::platform::input::PcInputState::new(input.buttons,input.circle_x,input.circle_y).with_press_edges(input.pressed_buttons,input.pressed_circle));
            services.hid.sample(pokemon3ds_runtime::services::hid::HidInput{buttons:input.buttons,circle_x:input.circle_x,circle_y:input.circle_y,touch:(input.touch_down!=0).then_some((input.touch_x.clamp(0,319)as u16,input.touch_y.clamp(0,239)as u16))},tick,&mut p.memory,&mut p.kernel).unwrap();
            services.gsp.vblank(&mut pokemon3ds_runtime::platform::gpu::GpuHost{memory:&mut p.memory,gpu:p.gpu.as_mut().unwrap()},&mut p.kernel).unwrap();
            pages.update_clock(&mut p.memory,tick).unwrap();
            timing.frame_done(tick);
            if !window.running(){eprintln!("MOON_NATIVE_RUNTIME interpreter_fallback_entries={} aot_fallback_instructions={} native_svc_calls={} missing_svc_calls={}",process.interpreter_fallback_entries,process.recompiled.as_ref().unwrap().fallbacks(),pokemon3ds_runtime::process::svc::counters().0,pokemon3ds_runtime::process::svc::counters().1);return;}
            let elapsed=std::time::Duration::from_secs_f64(tick as f64/pokemon3ds_runtime::scheduler::CPU_CLOCK_HZ as f64);
            if let Some(sample)=frame_sample{phase_ns[3]+=sample.elapsed().as_nanos();}
            let delay=host_pacer.delay(elapsed,started.elapsed());if !delay.is_zero(){std::thread::sleep(delay);}
            if profiling {
                profile_frames+=1;
                let wall=profile_since.elapsed().as_secs_f64();
                if wall>=2. {
                    eprintln!("MOON_PERF host_vblanks_per_s={:.2} guest_speed={:.3} execute_ms={:.1} ipc_ms={:.1} kernel_ms={:.1} frame_ms={:.1} pacing_rebases={}",
                        profile_frames as f64/wall,(tick-profile_tick)as f64/pokemon3ds_runtime::scheduler::CPU_CLOCK_HZ as f64/wall,
                        phase_ns[0]as f64/1e6,phase_ns[1]as f64/1e6,phase_ns[2]as f64/1e6,phase_ns[3]as f64/1e6,host_pacer.rebases);
                    profile_since=std::time::Instant::now();phase_ns=[0;4];profile_frames=0;profile_tick=tick;
                }
            }
        }
        while timing.audio_due(tick){let p=&mut *process;let pcm=p.services.as_mut().unwrap().dsp.frame(&mut p.memory,&mut p.kernel).unwrap();if let Some(audio)=&audio{audio.push(&pcm);}}
        if timing.preempt_due(tick){process.kernel.reschedule_pending=true;}
        let audio_running=process.services.as_ref().unwrap().dsp.running;
        if !pokemon3ds_runtime::execution::pump::prepare(&mut process.cpu,&mut process.kernel,&timing,None,audio_running){continue;}
        let budget=timing.execution_limit(None).saturating_sub(process.cpu.cycles).max(1);
        let execute_sample=profiling.then(std::time::Instant::now);
        let stop=process.execute_slice(budget);
        if let Some(sample)=execute_sample{phase_ns[0]+=sample.elapsed().as_nanos();}
        let service_sample=profiling.then(std::time::Instant::now);
        let phase=if matches!(&stop,Stop::Svc(0x32)){1}else{2};
        match stop{
            Stop::Svc(0x32)=>{process.send_sync_request().unwrap();}
            Stop::Svc(number)=>{let tick=process.cpu.cycles;if !process.dispatch_kernel(number,tick){panic!("native process syscall hook missing: svc={number:02x} pc={:08x} registers={:08x?}",process.cpu.regs[15],&process.cpu.regs[..5]);}}
            Stop::Left=>{},Stop::Exit(exit)=>panic!("native process exit: {exit:?}"),
        }
        if let Some(sample)=service_sample{phase_ns[phase]+=sample.elapsed().as_nanos();}
        if process.exited{return;}
    }
}
