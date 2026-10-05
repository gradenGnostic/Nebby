fn main(){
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
}
