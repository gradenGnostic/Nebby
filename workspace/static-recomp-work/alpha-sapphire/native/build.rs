fn main() {
    println!("cargo:rustc-check-cfg=cfg(nebby_alpha_mods)");
    println!("cargo:rustc-cfg=nebby_alpha_mods");
    println!("cargo:rustc-check-cfg=cfg(nebby_scene_projection)");
    println!("cargo:rustc-check-cfg=cfg(nebby_modern_camera)");
    println!("cargo:rerun-if-env-changed=NEBBY_RECOMP_CODE_DIR");
    let code = std::path::PathBuf::from(std::env::var_os("NEBBY_RECOMP_CODE_DIR").expect("Alpha Sapphire needs its own generated code directory"));
    assert!(code.join("librecomp.a").is_file(), "missing Alpha Sapphire AOT archive");
    println!("cargo:rustc-link-search=native={}", code.display());
    println!("cargo:rustc-link-lib=static=recomp");
    println!("cargo:rustc-link-lib=m");
    println!("cargo:rerun-if-changed={}", code.join("librecomp.a").display());
    let source=std::path::PathBuf::from(std::env::var_os("CARGO_MANIFEST_DIR").unwrap()).join("alpha_mods.c");
    let object=std::path::PathBuf::from(std::env::var_os("OUT_DIR").unwrap()).join("alpha_mods.o");
    let status=std::process::Command::new(std::env::var("CC").unwrap_or("cc".into()))
        .args(["-O2","-fPIC","-Wall","-Wextra","-c"]).arg(&source).arg("-I").arg(&code).arg("-o").arg(&object).status().expect("compile Alpha title mod adapter");
    assert!(status.success());
    println!("cargo:rerun-if-changed={}",source.display());
    println!("cargo:rerun-if-changed={}",source.with_file_name("alpha_projection_policy.h").display());
    println!("cargo:rustc-link-arg={}",object.display());
    for symbol in ["f_00393740","f_001483A4","f_00315DD4","f_0030A700"]{println!("cargo:rustc-link-arg=-Wl,--wrap={symbol}");}
    let source=source.with_file_name("alpha_battle_ui.c");
    let object=object.with_file_name("alpha_battle_ui.o");
    assert!(std::process::Command::new(std::env::var("CC").unwrap_or("cc".into()))
        .args(["-O2","-fPIC","-Wall","-Wextra","-c"]).arg(&source).arg("-I").arg(&code).arg("-o").arg(&object).status().expect("compile Alpha battle UI").success());
    println!("cargo:rerun-if-changed={}",source.display());
    println!("cargo:rerun-if-changed={}",source.parent().unwrap().join("../../native-renderer/moon_adapter/battle_canvas.h").display());
    println!("cargo:rustc-link-arg={}",object.display());
    for symbol in ["f_0033B840","f_0014D060","f_0015EB30"]{println!("cargo:rustc-link-arg=-Wl,--wrap={symbol}");}
    println!("cargo:rerun-if-env-changed=NEBBY_MODERN_CAMERA_ROOT");
    if let Some(root)=std::env::var_os("NEBBY_MODERN_CAMERA_ROOT"){
        let root=std::path::PathBuf::from(root);
        for (name,source) in [("camera_core",root.join("core/modern_camera.c")),("alpha_camera",root.join("adapters/alpha-sapphire/camera_adapter.c"))]{
            let object=std::path::PathBuf::from(std::env::var_os("OUT_DIR").unwrap()).join(format!("{name}.o"));
            let status=std::process::Command::new(std::env::var("CC").unwrap_or("cc".into()))
                .args(["-O2","-fPIC","-Wall","-Wextra","-c"]).arg(&source).arg("-I").arg(&code).arg("-o").arg(&object).status().expect("compile Alpha camera adapter");
            assert!(status.success());println!("cargo:rustc-link-arg={}",object.display());println!("cargo:rerun-if-changed={}",source.display());
        }
        println!("cargo:rerun-if-changed={}",root.join("core/modern_camera.h").display());
        println!("cargo:rustc-cfg=nebby_modern_camera");
        println!("cargo:rustc-link-arg=-Wl,--wrap=f_00377984");
        println!("cargo:rustc-link-arg=-Wl,--wrap=m029_f_000D8E0C");
        println!("cargo:rustc-link-arg=-Wl,--wrap=f_0037797C");
    }
    if std::env::var("CARGO_CFG_TARGET_OS").as_deref()==Ok("windows") {
        for arg in ["-Wl,--start-group","-lrecomp","-lmingwex","-lmsvcrt","-lkernel32","-Wl,--end-group"] {
            println!("cargo:rustc-link-arg={arg}");
        }
    }
}
