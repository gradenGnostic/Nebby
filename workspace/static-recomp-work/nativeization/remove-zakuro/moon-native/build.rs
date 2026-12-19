fn main(){
    println!("cargo:rustc-check-cfg=cfg(nebby_alpha_mods)");
    println!("cargo:rustc-check-cfg=cfg(nebby_battle_test)");
    println!("cargo:rerun-if-env-changed=NEBBY_BATTLE_TEST_ROOT");
    println!("cargo:rustc-check-cfg=cfg(nebby_scene_projection)");
    println!("cargo:rustc-cfg=nebby_scene_projection");
    println!("cargo:rustc-check-cfg=cfg(nebby_modern_camera)");
    println!("cargo:rerun-if-env-changed=NEBBY_MODERN_CAMERA_ROOT");
    let root=std::path::PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap()).join("../../..");
    println!("cargo:rerun-if-env-changed=NEBBY_RECOMP_CODE_DIR");
    let code=std::env::var_os("NEBBY_RECOMP_CODE_DIR").map(std::path::PathBuf::from).unwrap_or_else(||root.join("native-input/pokemoon-recomp-native/code"));
    println!("cargo:rustc-link-search=native={}",code.display());
    println!("cargo:rustc-link-lib=static=recomp");println!("cargo:rustc-link-lib=m");
    println!("cargo:rerun-if-changed={}",code.join("librecomp.a").display());
    // Preserve verified game-side native input synchronization. Single-screen
    // UI overrides are deliberately not part of this dual-screen bootstrap.
    let source=root.join("single-screen/overrides/native_vector_sync.c");
    let object=std::path::PathBuf::from(std::env::var("OUT_DIR").unwrap()).join("native_vector_sync.o");
    let status=std::process::Command::new(std::env::var("CC").unwrap_or("cc".into())).args(["-O2","-fPIC","-c"]).arg(&source).arg("-I").arg(&code).arg("-o").arg(&object).status().expect("compile native input synchronization");
    assert!(status.success());println!("cargo:rustc-link-arg={}",object.display());
    for symbol in ["override_0x00498930","override_0x004989E4","override_0x001049C8","f_00346C98","override_0x004983E8","override_0x0049868C","override_0x0049869C","override_0x00498704","override_0x00498720","override_0x00498730","override_0x00498754","override_0x00498F08","override_0x001049F8","override_0x00498F40","override_0x00498F90","override_0x00498FD8"]{println!("cargo:rustc-link-arg=-Wl,--wrap={symbol}");}
    println!("cargo:rerun-if-changed={}",source.display());
    let projection=std::path::PathBuf::from(std::env::var_os("CARGO_MANIFEST_DIR").unwrap()).join("scene_projection.c");
    let projection_object=std::path::PathBuf::from(std::env::var_os("OUT_DIR").unwrap()).join("scene_projection.o");
    let status=std::process::Command::new(std::env::var("CC").unwrap_or("cc".into()))
        .args(["-O2","-fPIC","-Wall","-Wextra","-c"]).arg(&projection).arg("-I").arg(&code).arg("-o").arg(&projection_object).status().expect("compile Moon projection adapter");
    assert!(status.success());
    println!("cargo:rerun-if-changed={}",projection.display());
    println!("cargo:rustc-link-arg={}",projection_object.display());
    for symbol in ["f_004A3F38","f_00359BE0","f_00359DB0"] {println!("cargo:rustc-link-arg=-Wl,--wrap={symbol}");}
    let policy=projection.with_file_name("scene_projection_policy.cpp");
    let policy_object=projection_object.with_file_name("scene_projection_policy.o");
    let include=root.join("../tools/external/triaevum/runtime/three_ds_recomp/include");
    let status=std::process::Command::new(std::env::var("CXX").unwrap_or("c++".into()))
        .args(["-std=c++20","-O2","-fPIC","-fno-exceptions","-fno-rtti","-c"])
        .arg(&policy).arg("-I").arg(include).arg("-o").arg(&policy_object).status().expect("compile scene presentation policy");
    assert!(status.success());
    println!("cargo:rerun-if-changed={}",policy.display());
    println!("cargo:rerun-if-changed={}",policy.with_extension("h").display());
    println!("cargo:rustc-link-arg={}",policy_object.display());
    let ui_probe=projection.with_file_name("ui_projection.c");
    let ui_object=projection_object.with_file_name("ui_projection.o");
    let status=std::process::Command::new(std::env::var("CC").unwrap_or("cc".into()))
        .args(["-O2","-fPIC","-Wall","-Wextra","-c"])
        .arg(&ui_probe).arg("-I").arg(&code).arg("-o").arg(&ui_object).status().expect("compile native HUD projection adapter");
    assert!(status.success());
    println!("cargo:rerun-if-changed={}",ui_probe.display());
    println!("cargo:rustc-link-arg={}",ui_object.display());
    for symbol in ["f_003113F4","f_00350018","f_001091B0","f_002A79B8","f_002A0850","f_002A0900"] {println!("cargo:rustc-link-arg=-Wl,--wrap={symbol}");}
    let battle=projection.with_file_name("battle_ui.c");
    let battle_object=projection_object.with_file_name("battle_ui.o");
    let status=std::process::Command::new(std::env::var("CC").unwrap_or("cc".into()))
        .args(["-O2","-fPIC","-Wall","-Wextra","-c"])
        .arg(&battle).arg("-I").arg(&code).arg("-o").arg(&battle_object).status().expect("compile native battle UI routing");
    assert!(status.success());
    println!("cargo:rerun-if-changed={}",battle.display());
    println!("cargo:rerun-if-changed={}",battle.with_extension("h").display());
    println!("cargo:rerun-if-changed={}",battle.with_file_name("battle_pane.h").display());
    println!("cargo:rerun-if-changed={}",root.join("native-renderer/moon_adapter/battle_canvas.h").display());
    println!("cargo:rerun-if-changed={}",root.join("native-renderer/moon_adapter/battle_presentation.h").display());
    println!("cargo:rustc-link-arg={}",battle_object.display());
    for symbol in ["f_002E6C68","f_002E6D24","f_0030B5D0"] {println!("cargo:rustc-link-arg=-Wl,--wrap={symbol}");}
    if let Some(mod_root)=std::env::var_os("NEBBY_MODERN_CAMERA_ROOT") {
        println!("cargo:rustc-cfg=nebby_modern_camera");
        let mod_root=std::path::PathBuf::from(mod_root);
        let core=mod_root.join("core/modern_camera.c");
        let core_object=std::path::PathBuf::from(std::env::var_os("OUT_DIR").unwrap()).join("modern_camera_core.o");
        let status=std::process::Command::new(std::env::var("CC").unwrap_or("cc".into()))
            .args(["-O2","-fPIC","-Wall","-Wextra","-c"]).arg(&core).arg("-o").arg(&core_object).status().expect("compile camera core");
        assert!(status.success());
        println!("cargo:rerun-if-changed={}",core.display());
        println!("cargo:rerun-if-changed={}",mod_root.join("core/modern_camera.h").display());
        println!("cargo:rustc-link-arg={}",core_object.display());
        let source=mod_root.join("adapters/moon/camera_probe.c");
        let object=std::path::PathBuf::from(std::env::var_os("OUT_DIR").unwrap()).join("modern_camera_probe.o");
        let status=std::process::Command::new(std::env::var("CC").unwrap_or("cc".into()))
            .args(["-O2","-fPIC","-Wall","-Wextra","-c"]).arg(&source)
            .arg("-I").arg(&code).arg("-o").arg(&object).status().expect("compile camera probe");
        assert!(status.success());
        println!("cargo:rerun-if-changed={}",source.display());
        println!("cargo:rustc-link-arg={}",object.display());
        for symbol in ["f_0040D03C","f_0040D2F8","f_004A3CF4","f_004A5674","f_0036C140","m040_f_000338B0","m040_f_0005BCD0","m040_f_00035DEC","m040_f_0006FC94"] { println!("cargo:rustc-link-arg=-Wl,--wrap={symbol}"); }
    }
    println!("cargo:rustc-check-cfg=cfg(nebby_trainer)");
    println!("cargo:rerun-if-env-changed=NEBBY_TRAINER_ROOT");
    if let Some(root)=std::env::var_os("NEBBY_TRAINER_ROOT") {
        let source=std::path::PathBuf::from(root).join("adapters/moon/trainer.c");
        let object=std::path::PathBuf::from(std::env::var_os("OUT_DIR").unwrap()).join("trainer.o");
        let status=std::process::Command::new(std::env::var("CC").unwrap_or("cc".into()))
            .args(["-O2","-fPIC","-Wall","-Wextra","-c"]).arg(&source).arg("-I").arg(&code).arg("-o").arg(&object).status().expect("compile Moon trainer");
        assert!(status.success());
        println!("cargo:rustc-link-arg={}",object.display());
        println!("cargo:rerun-if-changed={}",source.display());
        println!("cargo:rustc-cfg=nebby_trainer");
    }

    if let Some(root)=std::env::var_os("NEBBY_BATTLE_TEST_ROOT") {
        let source=std::path::PathBuf::from(root).join("adapters/moon/battle_test.c");
        let object=std::path::PathBuf::from(std::env::var_os("OUT_DIR").unwrap()).join("battle_test.o");
        let status=std::process::Command::new(std::env::var("CC").unwrap_or("cc".into()))
            .args(["-O2","-fPIC","-Wall","-Wextra","-c"]).arg(&source).arg("-I").arg(&code).arg("-o").arg(&object).status().expect("compile Moon battle test hotkey");
        assert!(status.success());
        println!("cargo:rustc-link-arg={}",object.display());
        println!("cargo:rustc-link-arg=-Wl,--wrap=m040_f_00021E80");
        println!("cargo:rerun-if-changed={}",source.display());
        println!("cargo:rustc-cfg=nebby_battle_test");
    }
    println!("cargo:rustc-check-cfg=cfg(nebby_presence)");
    println!("cargo:rerun-if-env-changed=NEBBY_PRESENCE_ROOT");
    if let Some(root)=std::env::var_os("NEBBY_PRESENCE_ROOT") {
        let root=std::path::PathBuf::from(root);
        let source=root.join("adapters/moon/presence.c");
        let object=std::path::PathBuf::from(std::env::var_os("OUT_DIR").unwrap()).join("presence.o");
        let status=std::process::Command::new(std::env::var("CC").unwrap_or("cc".into()))
            .args(["-O2","-fPIC","-Wall","-Wextra","-c"]).arg(&source).arg("-I").arg(&code).arg("-o").arg(&object).status().expect("compile Moon presence");
        assert!(status.success());
        println!("cargo:rustc-link-arg={}",object.display());
        for symbol in ["f_00328640","f_003286C0","f_00328720","f_00410BCC","f_004B2E04","f_00334ED8","f_004142C0","f_0041460C","f_00414724","f_00415C2C","f_00411868"]{println!("cargo:rustc-link-arg=-Wl,--wrap={symbol}");}
        println!("cargo:rerun-if-changed={}",source.display());
        println!("cargo:rerun-if-changed={}",root.join("runtime/network.rs").display());
        println!("cargo:rustc-cfg=nebby_presence");
    }


    if std::env::var("CARGO_CFG_TARGET_OS").as_deref()==Ok("windows") {
        // Explicit mod objects are emitted after Rust's default CRT libraries.
        // Rescan the game/override archive and CRT after late object imports.
        for arg in ["-Wl,--start-group","-lrecomp","-lmingwex","-lmsvcrt","-lkernel32","-Wl,--end-group"] {
            println!("cargo:rustc-link-arg={arg}");
        }
    }
}
