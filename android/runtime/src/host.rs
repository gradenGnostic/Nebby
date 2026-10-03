use std::{ffi::{c_char,c_void,CStr}, sync::atomic::{AtomicBool,AtomicU32,Ordering}, time::{Duration,Instant}};
use jni::{JNIEnv,objects::{JClass,JString},sys::{jint,jfloat,jstring}};
static STOP:AtomicBool=AtomicBool::new(false);
static PAUSED:AtomicBool=AtomicBool::new(false);
static SURFACE:AtomicBool=AtomicBool::new(false);
static BUTTONS:AtomicU32=AtomicU32::new(0);
static BUTTON_PRESSES:AtomicU32=AtomicU32::new(0);
static CIRCLE_PRESSES:AtomicU32=AtomicU32::new(0);
static X:AtomicU32=AtomicU32::new(0);
static Y:AtomicU32=AtomicU32::new(0);
static TOUCH:AtomicU32=AtomicU32::new(0);
unsafe extern "C" {
    fn pc_input_reset_devices();
    fn pc_input_reset_vectors();
    static recomp_abi:u32;
    static recomp_entry_count:u32;
    static recomp_entries:u8;
    static recomp_module_count:u32;
    static recomp_modules:u8;
}
#[unsafe(no_mangle)]
pub extern "system" fn Java_org_nebby_android_NativeBridge_identify(mut env:JNIEnv,_:JClass,path:JString)->jstring {
    let result=env.get_string(&path).map(|v|String::from(v)).map_err(|e|e.to_string())
        .and_then(|p|crate::library::identify(std::path::Path::new(&p)))
        .and_then(|entry|serde_json::to_string(&entry).map_err(|e|e.to_string()));
    let text=match result { Ok(v)=>v,Err(e)=>serde_json::json!({"error":e}).to_string() };
    env.new_string(text).map(|v|v.into_raw()).unwrap_or(std::ptr::null_mut())
}
#[unsafe(no_mangle)]
pub extern "system" fn Java_org_nebby_android_NativeBridge_input(_:JNIEnv,_:JClass,buttons:jint,x:jfloat,y:jfloat,touch:jint) {
    let current=buttons as u32&0x0fff;
    let previous=BUTTONS.swap(current,Ordering::Relaxed);
    BUTTON_PRESSES.fetch_or(current&!previous,Ordering::Release);
    let mut x=if x.is_finite(){x.clamp(-1.,1.)}else{0.};
    let mut y=if y.is_finite(){y.clamp(-1.,1.)}else{0.};
    let magnitude=(x*x+y*y).sqrt();if magnitude>1.{x/=magnitude;y/=magnitude;}
    let old_x=f32::from_bits(X.swap(x.to_bits(),Ordering::Relaxed));
    let old_y=f32::from_bits(Y.swap(y.to_bits(),Ordering::Relaxed));
    let directions=|x:f32,y:f32| u32::from(x < -0.5)|(u32::from(x > 0.5)<<1)|(u32::from(y > 0.5)<<2)|(u32::from(y < -0.5)<<3);
    CIRCLE_PRESSES.fetch_or(directions(x,y)&!directions(old_x,old_y),Ordering::Release);
    TOUCH.store(touch as u32,Ordering::Relaxed);
}
#[unsafe(no_mangle)]
pub extern "system" fn Java_org_nebby_android_NativeBridge_pause(_:JNIEnv,_:JClass,paused:jint) {
    PAUSED.store(paused!=0,Ordering::Relaxed);if paused!=0{
        BUTTONS.store(0,Ordering::Relaxed);TOUCH.store(0,Ordering::Relaxed);
        BUTTON_PRESSES.store(0,Ordering::Relaxed);CIRCLE_PRESSES.store(0,Ordering::Relaxed);
        X.store(0,Ordering::Relaxed);Y.store(0,Ordering::Relaxed);
    }
}
#[unsafe(no_mangle)]
pub extern "system" fn Java_org_nebby_android_NativeBridge_stop(_:JNIEnv,_:JClass) {STOP.store(true,Ordering::Relaxed);}
#[unsafe(no_mangle)]
pub extern "system" fn Java_org_nebby_android_NativeBridge_surface(_:JNIEnv,_:JClass,ready:jint) {SURFACE.store(ready!=0,Ordering::Release);}
#[unsafe(no_mangle)]
pub extern "system" fn Java_org_nebby_android_NativeBridge_mapTouch(_:JNIEnv,_:JClass,x:jfloat,y:jfloat,width:jfloat,height:jfloat)->jint {unsafe{
    let handle=libc::dlopen(c"libmoon_triaevum_frontend_native.so".as_ptr(),libc::RTLD_NOW|libc::RTLD_NOLOAD);
    if handle.is_null(){return 0;}
    let symbol=libc::dlsym(handle,c"moon_triaevum_android_map_touch".as_ptr());
    let result=if symbol.is_null(){0}else{
        let map:unsafe extern "C" fn(f32,f32,f32,f32)->u32=std::mem::transmute(symbol);map(x,y,width,height)
    };
    libc::dlclose(handle);result as jint
}}

fn renderer_call(path:&CStr,name:&CStr){unsafe{
    let handle=libc::dlopen(path.as_ptr(),libc::RTLD_NOW|libc::RTLD_NOLOAD);
    if !handle.is_null(){
        let function=libc::dlsym(handle,name.as_ptr());
        if !function.is_null(){let callback:unsafe extern "C" fn()=std::mem::transmute(function);callback();}
        libc::dlclose(handle);
    }
}}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn SDL_main(argc:i32,argv:*const *const c_char)->i32 {
    if argc<4||argv.is_null(){return 1;}
    STOP.store(false,Ordering::Relaxed);
    let args:Vec<String>=(0..argc as usize).map(|i|unsafe{CStr::from_ptr(*argv.add(i)).to_string_lossy().into_owned()}).collect();
    let worker=std::thread::Builder::new().name("Moon runtime".into()).stack_size(8*1024*1024)
        .spawn(move||std::panic::catch_unwind(||run(args)));
    match worker.and_then(|worker|worker.join().map_err(|_|std::io::Error::other("Runtime thread panicked"))) {
        Ok(Ok(Ok(())))=>0,
        Ok(Ok(Err(e)))=>{eprintln!("NEBBY_ANDROID_RUNTIME_ERROR: {e}");1},
        _=>{eprintln!("NEBBY_ANDROID_RUNTIME_PANIC");1}
    }
}
fn run(args:Vec<String>)->Result<(),String> {
    if args.len()<4{return Err("Missing game, save and library arguments".into());}
    let game=args[1].clone();let saves=args[2].clone();let libs=args[3].clone();
    let mut graphics=nebby_core::GraphicsSettings::default();
    graphics.render_scale=args.get(4).and_then(|value|value.parse::<u32>().ok()).unwrap_or(graphics.render_scale).clamp(1,2);
    android_logger::init_once(android_logger::Config::default().with_tag("Nebby").with_max_level(log::LevelFilter::Info));
    std::fs::create_dir_all(&saves).map_err(|e|e.to_string())?;
    let files=std::path::Path::new(&saves).parent().and_then(|p|p.parent()).and_then(|p|p.parent())
        .ok_or("Invalid Android save root")?;
    let runtime_root=files.join("runtime/0004000000175E00");
    std::fs::create_dir_all(&runtime_root).map_err(|e|e.to_string())?;
    std::env::set_current_dir(&runtime_root).map_err(|e|e.to_string())?;
    let output=std::ffi::CString::new(format!("{saves}/runtime.log")).map_err(|e|e.to_string())?;
    // C++ renderer diagnostics share the app-owned runtime log, never game assets.
    unsafe {
        let fd=libc::open(output.as_ptr(),libc::O_WRONLY|libc::O_CREAT|libc::O_APPEND,0o600);
        if fd>=0 {libc::dup2(fd,1);libc::dup2(fd,2);libc::close(fd);}
    }
    // Startup executes before the guest/renderer worker starts reading configuration.
    unsafe {
        std::env::set_var("POKEMOON_RENDERER","triaevum");
        std::env::set_var("NEBBY_MOD_SINGLE_SCREEN","0");
        std::env::set_var("ZAKURO_HID_GAMEPLAY_BYPASS","1");
        std::env::set_var("POKEMOON_FILESYSTEM","native-strict");
        std::env::set_var("POKEMOON_NATIVE_FS_ROOT",&saves);
        std::env::set_var("POKEMOON_NATIVE_FS_LIB",format!("{libs}/libctr_native_filesystem.so"));
        std::env::set_var("POKEMOON_TRIAEVUM_FRONTEND_LIB",format!("{libs}/libmoon_triaevum_frontend_native.so"));
        std::env::set_var("TRIAEVUM_DUAL_SCREEN_SCANOUT","1");
        std::env::set_var("OOT3D_GRAPHICS_PICA_DYNAMIC_RENDERING","0");
        std::env::set_var("TRIAEVUM_NRI_SCANOUT","0");
        std::env::set_var("TRIAEVUM_PICA_RESOLUTION_SCALE",graphics.render_scale.to_string());
        std::env::set_var("SHIP_HOME",&runtime_root);
    }
    let linked=unsafe {zakuro_core::recompiled::Linked::new(0x0004000000175E00,recomp_abi,
        std::ptr::addr_of!(recomp_entries)as *const c_void,recomp_entry_count,
        std::ptr::addr_of!(recomp_modules)as *const c_void,recomp_module_count)};
    crate::native_input::reset_session();
    unsafe{pc_input_reset_devices();pc_input_reset_vectors();}
    struct RendererShutdown(std::ffi::CString);
    impl Drop for RendererShutdown {
        fn drop(&mut self){renderer_call(&self.0,c"moon_triaevum_android_shutdown");}
    }
    let _shutdown=RendererShutdown(std::ffi::CString::new(format!("{libs}/libmoon_triaevum_frontend_native.so")).map_err(|e|e.to_string())?);
    crate::library::identify(std::path::Path::new(&game))?;
    let mut system=crate::open_game(std::path::Path::new(&game),std::path::Path::new(&saves),linked)?;
    let mut surface_released=false;
    while !STOP.load(Ordering::Relaxed) {
        if PAUSED.load(Ordering::Relaxed)||!SURFACE.load(Ordering::Acquire){
            if !surface_released{renderer_call(&_shutdown.0,c"moon_triaevum_android_release_surface");surface_released=true;}
            std::thread::sleep(Duration::from_millis(20));continue;
        }
        surface_released=false;
        let start=Instant::now();
        crate::native_input::update(crate::native_input::PcInputState::new(BUTTONS.load(Ordering::Relaxed),
            f32::from_bits(X.load(Ordering::Relaxed)),f32::from_bits(Y.load(Ordering::Relaxed)))
            .with_press_edges(BUTTON_PRESSES.swap(0,Ordering::Acquire),CIRCLE_PRESSES.swap(0,Ordering::Acquire)));
        let touch=TOUCH.load(Ordering::Relaxed);
        let mut input=zakuro_core::services::hid::InputState::default();
        input.touch=if touch&0x80000000!=0{Some(((touch&0xffff)as u16,((touch>>16)&0x7fff)as u16))}else{None};
        system.set_input(input);
        match system.run_frame(){
            zakuro_core::FrameOutcome::Faulted=>return Err("Guest runtime fault".into()),
            zakuro_core::FrameOutcome::Exited=>break,
            zakuro_core::FrameOutcome::Completed=>{}
        }
        // Audio intentionally muted for initial Android bring-up; drain bounded output.
        let _=system.take_audio();
        if let Some(left)=Duration::from_nanos(16_666_667).checked_sub(start.elapsed()){std::thread::sleep(left);}
    }
    Ok(())
}
