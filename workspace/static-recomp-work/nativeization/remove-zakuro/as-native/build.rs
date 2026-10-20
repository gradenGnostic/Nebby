fn main(){
    println!("cargo:rerun-if-env-changed=NEBBY_RECOMP_CODE_DIR");
    let code=std::env::var_os("NEBBY_RECOMP_CODE_DIR").map(std::path::PathBuf::from).expect("NEBBY_RECOMP_CODE_DIR must point at the Alpha Sapphire port code directory");
    println!("cargo:rustc-link-search=native={}",code.display());
    println!("cargo:rustc-link-lib=static=recomp");println!("cargo:rustc-link-lib=m");
    println!("cargo:rerun-if-changed={}",code.join("librecomp.a").display());
    // Alpha Sapphire has no game-side input-sync overrides yet (Moon's
    // GFL-device wraps are Moon-address-specific and do not exist in this
    // archive). Input flows through the generic hid:USER shared-memory
    // session; game-specific hooks can be added once AS sync points are
    // identified.
}
