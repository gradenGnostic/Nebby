fn main() {
    if std::env::var("CARGO_CFG_TARGET_OS").as_deref()!=Ok("android") { return; }
    let root=std::path::PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    let archive=root.join("../titles/pokemon_moon/arm64/librecomp.a");
    println!("cargo:rerun-if-changed={}",archive.display());
    println!("cargo:rustc-link-search=native={}",archive.parent().unwrap().display());
    println!("cargo:rustc-link-lib=static=recomp");
    println!("cargo:rustc-link-lib=m");
    let moon=root.join("../../../pokemonMoondecomp");
    let source=root.join("bridge/input_vectors.c");
    let object=std::path::PathBuf::from(std::env::var("OUT_DIR").unwrap()).join("native_vector_sync.o");
    let compiler=std::env::var("CC_aarch64_linux_android").or_else(|_|std::env::var("CC"))
        .expect("Set CC_aarch64_linux_android to NDK clang");
    let result=std::process::Command::new(compiler).args(["-O2","-fPIC","-c"])
        .arg(&source).arg("-I").arg(moon.join("static-recomp-work/native-input/pokemoon-recomp-native/code"))
        .arg("-I").arg(moon.join("static-recomp-work/single-screen/overrides"))
        .arg("-o").arg(&object).status().expect("Compile native input synchronization");
    assert!(result.success());
    println!("cargo:rustc-link-arg={}",object.display());
    println!("cargo:rerun-if-changed={}",source.display());
    println!("cargo:rerun-if-changed={}",moon.join("static-recomp-work/single-screen/overrides/native_vector_sync.c").display());
    for symbol in ["override_0x00498930","override_0x004989E4","override_0x001049C8","f_00346C98",
        "override_0x004983E8","override_0x0049868C","override_0x0049869C","override_0x00498704",
        "override_0x00498720","override_0x00498730","override_0x00498754","override_0x00498F08",
        "override_0x001049F8","override_0x00498F40","override_0x00498F90","override_0x00498FD8"]{
        println!("cargo:rustc-link-arg=-Wl,--wrap={symbol}");
    }
    println!("cargo:rustc-link-arg=-Wl,-z,max-page-size=16384");
}
