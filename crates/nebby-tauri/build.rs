//! Build the vendored PokeV-Recomp runtime into Nebby.
//!
//! The runtime is not shipped as a separate PokeV launcher. Its C/C++ objects
//! are archived here and linked into the Nebby executable behind
//! `--pokev-runtime`; only PokeV's game runtime is embedded, not its launcher
//! UI or process entry point.
use std::{
    env, fs,
    path::{Path, PathBuf},
    process::{Command, Stdio},
};

fn run(command: &mut Command, what: &str) -> Result<(), String> {
    let status = command
        .stdin(Stdio::null())
        .stdout(Stdio::inherit())
        .stderr(Stdio::inherit())
        .status()
        .map_err(|e| format!("{what}: {e}"))?;
    if status.success() {
        Ok(())
    } else {
        Err(format!("{what} failed ({status})"))
    }
}

fn pkg_config(flag: &str, package: &str, fallback: &str) -> String {
    Command::new("pkg-config")
        .args([flag, package])
        .output()
        .ok()
        .filter(|output| output.status.success())
        .map(|output| String::from_utf8_lossy(&output.stdout).trim().to_owned())
        .filter(|value| !value.is_empty())
        .unwrap_or_else(|| fallback.to_owned())
}

fn walk_objects(root: &Path, out: &mut Vec<PathBuf>) {
    let Ok(entries) = fs::read_dir(root) else { return };
    for entry in entries.flatten() {
        let path = entry.path();
        if path.is_dir() {
            walk_objects(&path, out);
        } else if path.extension().is_some_and(|extension| extension == "o") {
            out.push(path);
        }
    }
}

fn main() {
    tauri_build::build();
    println!("cargo::rustc-check-cfg=cfg(nebby_embedded_pokev)");
    println!("cargo:rerun-if-changed=build.rs");
    println!("cargo:rerun-if-changed=../../vendor/pokev-recomp/Makefile");
    println!("cargo:rerun-if-changed=../../vendor/pokev-recomp/runtime/paths.c");
    println!("cargo:rerun-if-changed=../../vendor/pokev-recomp/runtime/services/ldn.c");
    println!("cargo:rerun-if-changed=../../vendor/pokev-recomp/runtime/services/nifm.c");
    println!("cargo:rerun-if-changed=../../vendor/pokev-recomp/runtime/services/bsd.c");
    println!("cargo:rerun-if-changed=../../vendor/pokev-recomp/runtime/services/net_common.c");
    println!("cargo:rerun-if-changed=../../vendor/pokev-recomp/runtime/services/net_common.h");
    println!("cargo:rerun-if-changed=../../vendor/pokev-recomp/runtime/nvn/vulkan/device.c");
    println!("cargo:rerun-if-changed=../../vendor/pokev-nebby/vk_mem_alloc.h");
    println!("cargo:rerun-if-changed=../../vendor/pokev-nebby/nebby-window.patch");
    println!("cargo:rerun-if-changed=../../vendor/pokev-nebby/nebby-network.patch");
    if env::var("NEBBY_SKIP_EMBEDDED_POKEV").is_ok_and(|value| value == "1") {
        println!("cargo:warning=embedded PokeV runtime skipped (NEBBY_SKIP_EMBEDDED_POKEV=1)");
        return;
    }
    if !cfg!(target_os = "linux") {
        println!("cargo:warning=embedded PokeV runtime is currently built on Linux only");
        return;
    }
    let manifest = PathBuf::from(env::var_os("CARGO_MANIFEST_DIR").unwrap());
    let root = manifest.join("../..").canonicalize().unwrap_or_else(|_| manifest.join("../.."));
    let source = root.join("vendor/pokev-recomp");
    let vma = root.join("vendor/pokev-nebby");
    if !source.join("Makefile").is_file() {
        println!("cargo:warning=PokeV-Recomp source is missing; run git submodule update --init");
        return;
    }
    for (patch_name, label) in [
        ("nebby-window.patch", "window"),
        ("nebby-network.patch", "network"),
    ] {
        let patch = root.join("vendor/pokev-nebby").join(patch_name);
        let already = Command::new("git")
            .current_dir(&source)
            .args(["apply", "--reverse", "--check"])
            .arg(&patch)
            .status()
            .is_ok_and(|status| status.success());
        if !already {
            run(
                Command::new("git")
                    .current_dir(&source)
                    .args(["apply", "--check"])
                    .arg(&patch),
                &format!("check embedded runtime {label} patch"),
            )
            .unwrap();
            run(
                Command::new("git")
                    .current_dir(&source)
                    .args(["apply"])
                    .arg(&patch),
                &format!("apply embedded runtime {label} patch"),
            )
            .unwrap();
        }
    }
    let out = PathBuf::from(env::var_os("OUT_DIR").unwrap()).join("pokev-embedded");
    let build = out.join("build");
    fs::create_dir_all(&build).unwrap();
    let jobs = std::thread::available_parallelism().map(|n| n.get()).unwrap_or(4).to_string();
    let shaderc = pkg_config("--libs", "shaderc", "-lshaderc_shared");
    let openssl = pkg_config("--libs", "openssl", "-lssl -lcrypto");
    let link = format!(
        "-fuse-ld=lld -rdynamic -lSDL3 -lavformat -lavcodec -lavutil -lswscale -lopus -lvulkan {shaderc} -lpthread -ldl -lm {openssl}"
    );
    let mut make = Command::new("make");
    make.current_dir(&source)
        .arg(format!("-j{jobs}"))
        .arg(format!("B={}", build.display()))
        .arg(format!("DEPINC=-I{}", vma.display()))
        .arg("RTEXTRA=-DNEXTENDO_AUTH_TESTING")
        .arg(format!("LDFLAGS={link}"));
    if let Err(error) = run(&mut make, "PokeV-Recomp runtime build") {
        panic!("{error}");
    }

    let mut objects = Vec::new();
    for dir in ["rt", "imgui", "fsr2"] {
        walk_objects(&build.join(dir), &mut objects);
    }
    objects.sort();
    let Some(main_index) = objects.iter().position(|path| {
        path.file_name().is_some_and(|name| name == "main.o")
            && path.parent().is_some_and(|parent| parent.ends_with("rt"))
    }) else {
        panic!("PokeV runtime main.o was not produced");
    };
    let main_object = objects.remove(main_index);
    let renamed = out.join("main-pokev-runtime.o");
    run(
        Command::new("objcopy")
            .arg("--redefine-sym")
            .arg("main=pokev_nebby_main")
            .arg(&main_object)
            .arg(&renamed),
        "rename PokeV runtime entry point",
    )
    .unwrap();
    objects.push(renamed);

    let archive = out.join("libpokev_embedded.a");
    let _ = fs::remove_file(&archive);
    let mut ar = Command::new("ar");
    ar.arg("rcs").arg(&archive);
    for object in &objects {
        ar.arg(object);
    }
    run(&mut ar, "archive PokeV runtime").unwrap();

    println!("cargo:rustc-link-arg=-Wl,--whole-archive");
    println!("cargo:rustc-link-arg={}", archive.display());
    println!("cargo:rustc-link-arg=-Wl,--no-whole-archive");
    println!("cargo:rustc-link-arg=-Wl,-z,nostart-stop-gc");
    println!("cargo:rustc-link-arg=-rdynamic");
    for library in [
        "SDL3",
        "avformat",
        "avcodec",
        "avutil",
        "swscale",
        "opus",
        "vulkan",
        "stdc++",
        "pthread",
        "dl",
        "m",
        "ssl",
        "crypto",
    ] {
        println!("cargo:rustc-link-lib=dylib={library}");
    }
    if shaderc.contains("shaderc_shared") {
        println!("cargo:rustc-link-lib=dylib=shaderc_shared");
    } else {
        println!("cargo:rustc-link-lib=dylib=shaderc");
    }
    println!("cargo:rustc-cfg=nebby_embedded_pokev");
}
