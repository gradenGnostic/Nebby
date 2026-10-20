//! Managed native build orchestration. Child-process mode keeps egui responsive.
use std::{path::{Path,PathBuf}};
use sha2::{Digest,Sha256};
use std::io::Read;

#[derive(serde::Serialize,serde::Deserialize)]
struct RecompStamp{identity:String,archive_sha256:String}
#[derive(serde::Serialize,serde::Deserialize)]
struct ArtifactSnapshot{path:PathBuf,len:u64,modified_ns:u128}
impl ArtifactSnapshot{
    fn capture(path:PathBuf)->Result<Self,String>{
        let metadata=path.metadata().map_err(|e|e.to_string())?;
        let modified_ns=metadata.modified().map_err(|e|e.to_string())?.duration_since(std::time::UNIX_EPOCH).map_err(|e|e.to_string())?.as_nanos();
        Ok(Self{path,len:metadata.len(),modified_ns})
    }
    fn changed(&self)->bool{Self::capture(self.path.clone()).map_or(true,|current|current.len!=self.len||current.modified_ns!=self.modified_ns)}
}
#[derive(serde::Serialize,serde::Deserialize)]
struct BuildRecord{identity:String,artifacts:Vec<ArtifactSnapshot>}
pub(crate) fn recorded_build_outdated(cache:&Path)->bool{
    std::fs::read(cache.join("build.json")).ok().and_then(|bytes|serde_json::from_slice::<BuildRecord>(&bytes).ok()).is_some_and(|record|record.artifacts.iter().any(ArtifactSnapshot::changed))
}
fn file_hash(path:&Path)->Result<String,String>{
    let mut file=std::fs::File::open(path).map_err(|e|format!("{}: {e}",path.display()))?;
    let mut hash=Sha256::new();let mut bytes=[0;65536];
    loop{let count=file.read(&mut bytes).map_err(|e|e.to_string())?;if count==0{break;}hash.update(&bytes[..count]);}
    Ok(format!("{:x}",hash.finalize()))
}
fn override_files(root:&Path)->Result<Vec<PathBuf>,String>{
    fn visit(path:&Path,files:&mut Vec<PathBuf>)->Result<(),String>{
        for entry in std::fs::read_dir(path).map_err(|e|e.to_string())?{
            let entry=entry.map_err(|e|e.to_string())?;let kind=entry.file_type().map_err(|e|e.to_string())?;
            if kind.is_symlink(){return Err("Override symlinks are not supported".into());}
            if kind.is_dir(){visit(&entry.path(),files)?;}else if kind.is_file(){files.push(entry.path());}
        }Ok(())
    }
    let mut files=Vec::new();visit(root,&mut files)?;files.sort();
    Ok(files)
}
fn override_hash(root:&Path)->Result<String,String>{
    let files=override_files(root)?;
    let mut hash=Sha256::new();
    for file in files{hash.update(file.strip_prefix(root).unwrap().to_string_lossy().as_bytes());hash.update([0]);hash.update(file_hash(&file)?.as_bytes());}
    Ok(format!("{:x}",hash.finalize()))
}
fn sdk_source_files(root: &Path, files: &mut Vec<PathBuf>) -> Result<(), String> {
    if !root.is_dir() { return Ok(()); }
    files.push(root.to_owned()); // Directory timestamps detect additions/removals.
    for entry in std::fs::read_dir(root).map_err(|e|e.to_string())? {
        let entry = entry.map_err(|e|e.to_string())?;
        let name = entry.file_name();
        let name = name.to_string_lossy();
        if name.starts_with('.') || name.starts_with("build") || matches!(name.as_ref(), "target" | "evidence" | "node_modules") { continue; }
        let kind = entry.file_type().map_err(|e|e.to_string())?;
        if kind.is_symlink() { continue; }
        if kind.is_dir() { sdk_source_files(&entry.path(), files)?; }
        else if matches!(name.as_ref(),"CMakeLists.txt"|"Cargo.toml"|"Cargo.lock") || matches!(entry.path().extension().and_then(|s|s.to_str()), Some("rs" | "c" | "cpp" | "cc" | "h" | "hpp" | "cmake" | "glsl" | "vert" | "frag")) {
            files.push(entry.path());
        }
    }
    Ok(())
}
fn current_archive(generated:&Path,identity:&str)->bool{
    std::fs::read(generated.join("nebby-recomp.json")).ok().and_then(|bytes|serde_json::from_slice::<RecompStamp>(&bytes).ok()).is_some_and(|stamp|stamp.identity==identity&&file_hash(&generated.join("code/librecomp.a")).is_ok_and(|hash|hash==stamp.archive_sha256))
}
fn stamp_archive(generated:&Path,identity:&str)->Result<(),String>{
    let stamp=RecompStamp{identity:identity.into(),archive_sha256:file_hash(&generated.join("code/librecomp.a"))?};
    std::fs::write(generated.join("nebby-recomp.json"),serde_json::to_vec(&stamp).map_err(|e|e.to_string())?).map_err(|e|e.to_string())
}

fn sanitized_build_command(program:&Path,args:&[String],root:&Path)->std::process::Command{
    let mut command=std::process::Command::new(program);
    command.args(args).env("RECOMP3DS_JOBS","2").current_dir(root);
    // Defense in depth: the UI/launcher exports LD_LIBRARY_PATH pointing at
    // the bundled runtime lib/ (old OpenSSL 3.0). System cmake links against
    // /usr/lib/libssl.so.3 which needs OPENSSL_3.2/3.3/3.4/3.6, so it aborts
    // before configuring when the bundled libcrypto.so.3 shadows the system
    // one. Strip the bundled dir; keep any unrelated user entries.
    let bundled=crate::app_root().join("lib");
    if let Some(existing)=std::env::var_os("LD_LIBRARY_PATH"){
        let kept: Vec<PathBuf> = std::env::split_paths(&existing).filter(|p| *p != bundled).collect();
        command.env_remove("LD_LIBRARY_PATH");
        if !kept.is_empty(){
            if let Ok(value)=std::env::join_paths(kept){command.env("LD_LIBRARY_PATH",value);}
        }
    }else{
        command.env_remove("LD_LIBRARY_PATH");
    }
    command
}
fn run(program:&Path,args:&[String],root:&Path)->Result<(),String>{
    let mut command=sanitized_build_command(program,args,root);
    if cfg!(windows)&&program.file_stem().is_some_and(|name|name=="cmake"){
        // Recomp overrides use GNU --wrap. Avoid silently selecting Visual
        // Studio/MSVC, whose linker cannot consume the generated archive ABI.
        command.env("CMAKE_GENERATOR","Ninja");
        command.env("CC",std::env::var_os("CC").unwrap_or("gcc".into()));
        command.env("CXX",std::env::var_os("CXX").unwrap_or("g++".into()));
    }
    let status=command.status().map_err(|e|format!("Cannot start {}: {e}",program.display()))?;
    if !status.success(){return Err(format!("{} failed ({status}); view build log",program.display()));}
    Ok(())
}
fn build_renderer_sdk(workspace: &Path,title:&nebby_core::Title) -> Result<(), String> {
    let source = workspace.join("static-recomp-work/native-renderer/runtime-project");
    if !source.join("CMakeLists.txt").is_file() { return Ok(()); }
    println!("STAGE Building native renderer SDK");
    let build = std::env::var_os("NEBBY_RENDERER_BUILD_DIR").map(PathBuf::from).unwrap_or_else(||workspace.join(if title.id=="000400000011C500"{"static-recomp-work/alpha-sapphire/renderer-build"}else{"static-recomp-work/native-renderer/build-sdk"}));
    let mut configure_args = vec![
        "-S".into(), source.to_string_lossy().into_owned(),
        "-B".into(), build.to_string_lossy().into_owned(),
        "-DCMAKE_BUILD_TYPE=Release".into(),
        "-DCMAKE_BUILD_RPATH=$ORIGIN/../../../../lib".into(),
        "-DCMAKE_INSTALL_RPATH=$ORIGIN/../../../../lib".into(),
        "-DCMAKE_BUILD_WITH_INSTALL_RPATH=ON".into(),
    ];
    // Prefer system Vulkan headers; fall back to packaged vendor headers so
    // machines without vulkan-headers (e.g. minimal Arch) still configure.
    // Also clears a stale CMakeCache that cached Vulkan_INCLUDE_DIR-NOTFOUND
    // from a previous failed configure.
    let system_include = Path::new("/usr/include/vulkan/vulkan.h");
    let vendored_include = workspace.join("static-recomp-work/native-renderer/vendor/vulkan_headers/include");
    let hint = if system_include.is_file() {
        Some(Path::new("/usr/include").to_owned())
    } else if vendored_include.join("vulkan/vulkan.h").is_file() {
        Some(vendored_include)
    } else { None };
    if let Some(dir) = hint {
        configure_args.push(format!("-DVulkan_INCLUDE_DIR={}", dir.display()));
        let cache = build.join("CMakeCache.txt");
        if std::fs::read_to_string(&cache).is_ok_and(|text| text.contains("Vulkan_INCLUDE_DIR-NOTFOUND")) {
            let _ = std::fs::remove_file(&cache);
        }
    }
    run(Path::new("cmake"), &configure_args, workspace)?;
    run(Path::new("cmake"), &[
        "--build".into(), build.to_string_lossy().into_owned(),
        "--target".into(), "moon_triaevum_frontend_native".into(),
        "--parallel".into(), "2".into(),
    ], workspace)?;
    let destination = workspace.join(nebby_core::native_renderer_library(title));
    let compiled = build.join(nebby_core::shared_library_filename("moon_triaevum_frontend_native"));
    if !compiled.is_file() { return Err("Native renderer SDK output missing".into()); }
    std::fs::create_dir_all(destination.parent().ok_or("Renderer output directory missing")?).map_err(|e|e.to_string())?;
    // Preserve mtime on a warm build, so artifact readiness stays stable.
    if !destination.is_file() || file_hash(&compiled)? != file_hash(&destination)? {
        let pending = destination.with_extension("so.pending");
        std::fs::copy(compiled, &pending).map_err(|e|format!("Cannot stage native renderer: {e}"))?;
        std::fs::rename(pending, destination).map_err(|e|format!("Cannot install native renderer: {e}"))?;
    }
    Ok(())
}
fn build_service_sdk(workspace: &Path,title:&nebby_core::Title) -> Result<(), String> {
    // Packaged SDKs are source-built. Existing development baselines remain intact.
    if !workspace.join("static-recomp-work/native-renderer/runtime-project/CMakeLists.txt").is_file() { return Ok(()); }
    println!("STAGE Building native CTR service SDK");
    let source = workspace.join("static-recomp-work/nativeization/stage1-gsp");
    let build = std::env::var_os("NEBBY_SERVICE_BUILD_DIR").map(PathBuf::from).unwrap_or_else(||if title.id=="000400000011C500"{workspace.join("static-recomp-work/alpha-sapphire/services-build")}else{source.join("build-sdk")});
    let headers = workspace.join("static-recomp-work/native-renderer/deps/usr/include");
    let rpath=if title.id=="000400000011C500"{"$ORIGIN/../../../../lib"}else{"$ORIGIN/../../../../../lib"};
    let mut args = vec!["-S".into(), source.to_string_lossy().into_owned(), "-B".into(), build.to_string_lossy().into_owned(), "-DCMAKE_BUILD_TYPE=Release".into(),format!("-DCMAKE_BUILD_RPATH={rpath}")];
    args.extend([format!("-DCMAKE_INSTALL_RPATH={rpath}"), "-DCMAKE_BUILD_WITH_INSTALL_RPATH=ON".into()]);
    if headers.join("nlohmann/json.hpp").is_file() { args.push(format!("-DCTR_JSON_INCLUDE_DIR={}", headers.display())); }
    run(Path::new("cmake"), &args, workspace)?;
    run(Path::new("cmake"), &["--build".into(), build.to_string_lossy().into_owned(), "--target".into(), "ctr_native_gsp".into(), "--parallel".into(), "2".into()], workspace)?;
    let compiled = build.join(nebby_core::shared_library_filename("ctr_native_gsp"));
    let destination = workspace.join(nebby_core::native_service_library(title));
    if !compiled.is_file() { return Err("Native service SDK output missing".into()); }
    std::fs::create_dir_all(destination.parent().ok_or("Service output directory missing")?).map_err(|e|e.to_string())?;
    if !destination.is_file() || file_hash(&compiled)? != file_hash(&destination)? {
        let pending = destination.with_extension("so.pending");
        std::fs::copy(compiled, &pending).map_err(|e|e.to_string())?;
        std::fs::rename(pending, destination).map_err(|e|e.to_string())?;
    }
    Ok(())
}
fn build_filesystem_sdk(workspace: &Path,title:&nebby_core::Title) -> Result<(), String> {
    if !workspace.join("static-recomp-work/native-renderer/runtime-project/CMakeLists.txt").is_file() { return Ok(()); }
    println!("STAGE Building native filesystem SDK");
    let source = workspace.join("static-recomp-work/native-filesystem");
    let build = if title.id=="000400000011C500"{workspace.join("static-recomp-work/alpha-sapphire/filesystem-build")}else{source.join("build-sdk")};
    run(Path::new("cmake"), &["-S".into(), source.to_string_lossy().into_owned(), "-B".into(), build.to_string_lossy().into_owned(), "-DCMAKE_BUILD_TYPE=Release".into(), "-DCMAKE_INSTALL_RPATH=$ORIGIN/../../../../lib".into(), "-DCMAKE_BUILD_WITH_INSTALL_RPATH=ON".into()], workspace)?;
    run(Path::new("cmake"), &["--build".into(), build.to_string_lossy().into_owned(), "--target".into(), "ctr_native_filesystem".into(), "--parallel".into(), "2".into()], workspace)?;
    let compiled = build.join(nebby_core::shared_library_filename("ctr_native_filesystem"));
    let destination = workspace.join(nebby_core::native_filesystem_library(title));
    if !compiled.is_file() { return Err("Native filesystem SDK output missing".into()); }
    std::fs::create_dir_all(destination.parent().ok_or("Filesystem output directory missing")?).map_err(|e|e.to_string())?;
    if !destination.is_file() || file_hash(&compiled)? != file_hash(&destination)? {
        let pending = destination.with_extension("so.pending");
        std::fs::copy(compiled, &pending).map_err(|e|e.to_string())?;
        std::fs::rename(pending, destination).map_err(|e|e.to_string())?;
    }
    Ok(())
}
pub fn build_native(workspace:&Path,input:&Path,manifest:&Path,tool:&Path,cache:&Path)->Result<(),String>{
    println!("STAGE Preparing game");
    let game=crate::import::inspect(input)?;
    let title=nebby_core::library::catalog().into_iter().find(|t|t.title_id==game.title_id).ok_or("Unknown title")?;
    if title.backend!=nebby_core::library::RuntimeBackend::NativeRecomp{return Err("Native recompilation unavailable for selected title".into());}
    if !tool.is_file(){return Err("Managed 3dsrecomp executable missing".into());}
    std::fs::create_dir_all(cache).map_err(|e|e.to_string())?;
    let tool_hash=file_hash(tool)?;
    let analysis_stamp=cache.join("analysis.json");
    let identity=format!("{}:{}",game.code_sha256,tool_hash);
    if std::fs::read_to_string(&analysis_stamp).ok().as_deref()!=Some(identity.as_str()){
        println!("STAGE Analyzing executable");
        run(tool,&["analyze".into(),input.to_string_lossy().into_owned()],workspace)?;
        std::fs::write(&analysis_stamp,&identity).map_err(|e|e.to_string())?;
    }else{println!("STAGE Analysis cache current");}
    // Retail-address overrides belong to Moon, never to another title.
    let moon=game.title_id=="0004000000175E00";
    let native_title:nebby_core::Title=serde_json::from_slice(&std::fs::read(crate::app_root().join("titles").join(if moon{"moon.json"}else{"alpha-sapphire.json"})).map_err(|e|e.to_string())?).map_err(|e|e.to_string())?;
    if native_title.id!=game.title_id{return Err("Native title manifest does not match imported game".into());}
    let overrides=moon.then(||workspace.join("static-recomp-work/native-input/overrides"));
    let override_identity=match &overrides{Some(path)=>override_hash(path)?,None=>"no-title-overrides-v1".into()};
    let generation_identity=format!("{identity}:{override_identity}");
    let key=format!("{:x}",Sha256::digest(generation_identity.as_bytes()));
    let mut generated=std::env::var_os("NEBBY_RECOMP_DIR").map(PathBuf::from).unwrap_or_else(||cache.join("recomp").join(&key));
    if !current_archive(&generated,&generation_identity){
        println!("STAGE Generating recompilation");
        if overrides.as_ref().is_some_and(|path|!path.is_dir()){return Err("Native input overrides missing; cannot build correct native target".into());}
        // Never regenerate over an unverified/modified existing export.
        if generated.exists(){
            generated=cache.join("recomp").join(format!("{key}-{}",std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).map_err(|e|e.to_string())?.as_nanos()));
        }
        let mut args=vec!["port".into(),input.to_string_lossy().into_owned(),generated.to_string_lossy().into_owned()];
        if let Some(path)=&overrides{args.extend(["--overrides".into(),path.to_string_lossy().into_owned()]);}
        run(tool,&args,workspace)?;
        stamp_archive(&generated,&generation_identity)?;
    }else{println!("STAGE Recomp cache current (game, tool, overrides and archive verified)");}
    if !manifest.is_file(){return Err("Native runtime build project missing".into());}
    build_service_sdk(workspace,&native_title)?;
    build_filesystem_sdk(workspace,&native_title)?;
    build_renderer_sdk(workspace,&native_title)?;
    println!("STAGE Building native runtime");
    let target_dir=workspace.join("static-recomp-work/native-renderer/moon-target");
    let mut cargo=sanitized_build_command(Path::new("cargo"),&["build".into(),"--release".into(),"-j2".into(),"--manifest-path".into(),manifest.to_string_lossy().into_owned()],workspace);
    if cfg!(windows){
        // An MSVC-host rustup installation must still produce the GNU ABI
        // required by generated MinGW code and the --wrap mod overrides.
        cargo.args(["--target","x86_64-pc-windows-gnu"]);
        cargo.env("CC",std::env::var_os("CC").unwrap_or("gcc".into()));
        cargo.env("CXX",std::env::var_os("CXX").unwrap_or("g++".into()));
    }
    cargo.env("NEBBY_RECOMP_CODE_DIR",generated.join("code"))
        .env("NEBBY_MODERN_CAMERA_ROOT",crate::app_root().join("mods/modern-camera"))
        .env("NEBBY_TRAINER_ROOT",crate::app_root().join("mods/pokemon-trainer"))
        .env("NEBBY_PRESENCE_ROOT",crate::app_root().join("mods/overworld-presence"))
        .env("CARGO_TARGET_DIR",&target_dir);
    let status=cargo.status().map_err(|e|format!("Native compiler unavailable: {e}"))?;
    if !status.success(){return Err("Native build failed; view build log".into());}
    if cfg!(windows){
        let destination=workspace.join(nebby_core::executable_path(&native_title.executable));
        let built=target_dir.join("x86_64-pc-windows-gnu/release")
            .join(destination.file_name().ok_or("Native executable filename missing")?);
        let parent=destination.parent().ok_or("Native executable directory missing")?;
        std::fs::create_dir_all(parent).map_err(|e|e.to_string())?;
        let pending=destination.with_extension("exe.pending");
        std::fs::copy(&built,&pending).map_err(|e|format!("Cannot stage Windows runtime: {e}"))?;
        std::fs::rename(pending,&destination).map_err(|e|format!("Cannot install Windows runtime: {e}"))?;
    }
    println!("STAGE Finalizing");
    let mut artifacts=vec![input.to_owned(),tool.to_owned(),generated.join("code/librecomp.a")];
    if let Some(profile)=&native_title.native_profile{artifacts.push(workspace.join(profile));}
    if let Some(path)=&overrides{artifacts.extend(override_files(path)?);}
    sdk_source_files(&crate::app_root().join("mods/modern-camera"),&mut artifacts)?;
    sdk_source_files(&crate::app_root().join("mods/pokemon-trainer"),&mut artifacts)?;
    sdk_source_files(&crate::app_root().join("mods/overworld-presence"),&mut artifacts)?;
    for relative in ["static-recomp-work/native-filesystem", "static-recomp-work/nativeization/stage1-gsp", "static-recomp-work/nativeization/remove-zakuro/stage1-services", "static-recomp-work/nativeization/remove-zakuro/runtime", "static-recomp-work/nativeization/remove-zakuro/moon-native", "static-recomp-work/alpha-sapphire/native", "static-recomp-work/native-renderer/runtime-project", "static-recomp-work/native-renderer/moon_adapter", "tools/external/triaevum/runtime", "tools/external/triaevum/tools/oot3d"] {
        sdk_source_files(&workspace.join(relative), &mut artifacts)?;
    }
    for relative in [nebby_core::native_service_library(&native_title),nebby_core::native_filesystem_library(&native_title),nebby_core::native_renderer_library(&native_title)]{
        let path=workspace.join(relative);if path.is_file(){artifacts.push(path);}
    }
    let record=BuildRecord{identity,artifacts:artifacts.into_iter().map(ArtifactSnapshot::capture).collect::<Result<_,_>>()?};
    std::fs::write(cache.join("build.json"),serde_json::to_vec(&record).map_err(|e|e.to_string())?).map_err(|e|e.to_string())?;
    println!("STAGE Ready");Ok(())
}
pub fn worker(args:impl Iterator<Item=String>)->Result<(),String>{
    let paths:Vec<PathBuf>=args.map(PathBuf::from).collect();
    if paths.len()!=5{return Err("Internal build worker requires workspace, game, manifest, tool and cache".into());}
    std::fs::create_dir_all(&paths[4]).map_err(|e|e.to_string())?;
    let error_path=paths[4].join("build-error.txt");
    std::fs::write(&error_path,"").map_err(|e|e.to_string())?;
    let result=build_native(&paths[0],&paths[1],&paths[2],&paths[3],&paths[4]);
    if let Err(error)=&result{
        std::fs::write(&error_path,error).map_err(|e|format!("{error}; failed to save build status: {e}"))?;
    }
    result
}

#[cfg(test)]
mod tests {
    #[test]
    fn sdk_snapshot_tracks_source_but_not_build_outputs() {
        let root=std::env::temp_dir().join(format!("nebby-sdk-snapshot-{}",std::process::id()));
        std::fs::create_dir_all(root.join("build-cache")).unwrap();
        std::fs::write(root.join("bridge.cpp"), b"source").unwrap();
        std::fs::write(root.join("service.rs"), b"pub fn native() {}").unwrap();
        std::fs::write(root.join("Cargo.toml"), b"[package]").unwrap();
        std::fs::write(root.join("build-cache/output.cpp"), b"generated").unwrap();
        let mut files=Vec::new();super::sdk_source_files(&root,&mut files).unwrap();
        assert!(files.contains(&root.join("bridge.cpp")));
        assert!(files.contains(&root.join("service.rs")));
        assert!(files.contains(&root.join("Cargo.toml")));
        assert!(!files.contains(&root.join("build-cache/output.cpp")));
        let snapshot=super::ArtifactSnapshot::capture(root.join("bridge.cpp")).unwrap();
        std::fs::write(root.join("bridge.cpp"),b"changed source").unwrap();
        assert!(snapshot.changed());
        std::fs::remove_dir_all(root).unwrap();
    }
    #[test]
    fn artifact_changes_mark_recorded_build_outdated(){
        let root=std::env::temp_dir().join(format!("nebby-artifact-state-{}-{}",std::process::id(),std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).unwrap().as_nanos()));
        std::fs::create_dir_all(&root).unwrap();let file=root.join("fixture");std::fs::write(&file,b"original").unwrap();
        let record=super::BuildRecord{identity:"fixture".into(),artifacts:vec![super::ArtifactSnapshot::capture(file.clone()).unwrap()]};
        std::fs::write(root.join("build.json"),serde_json::to_vec(&record).unwrap()).unwrap();
        assert!(!super::recorded_build_outdated(&root));
        std::fs::write(&file,b"different-length").unwrap();assert!(super::recorded_build_outdated(&root));
        std::fs::remove_file(&file).unwrap();assert!(super::recorded_build_outdated(&root));
        std::fs::remove_dir_all(root).unwrap();
    }
    #[test]
    fn recomp_cache_requires_matching_identity_and_unmodified_archive(){
        let root=std::env::temp_dir().join(format!("nebby-recomp-cache-{}-{}",std::process::id(),std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).unwrap().as_nanos()));
        std::fs::create_dir_all(root.join("code")).unwrap();
        let archive=root.join("code/librecomp.a");std::fs::write(&archive,b"fixture archive").unwrap();
        assert!(!super::current_archive(&root,"game:tool:overrides"));
        super::stamp_archive(&root,"game:tool:overrides").unwrap();
        assert!(super::current_archive(&root,"game:tool:overrides"));
        assert!(!super::current_archive(&root,"game:new-tool:overrides"));
        assert!(!super::current_archive(&root,"game:tool:new-overrides"));
        std::fs::write(&archive,b"changed archive").unwrap();
        assert!(!super::current_archive(&root,"game:tool:overrides"));
        std::fs::remove_dir_all(root).unwrap();
    }
    #[test]
    fn override_content_changes_invalidate_generation(){
        let root=std::env::temp_dir().join(format!("nebby-override-hash-{}-{}",std::process::id(),std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).unwrap().as_nanos()));
        std::fs::create_dir_all(&root).unwrap();
        std::fs::write(root.join("input.c"),b"first").unwrap();let before=super::override_hash(&root).unwrap();
        assert_eq!(before,super::override_hash(&root).unwrap());
        std::fs::write(root.join("input.c"),b"second").unwrap();assert_ne!(before,super::override_hash(&root).unwrap());
        std::fs::remove_dir_all(root).unwrap();
    }
    #[test]
    fn failed_worker_persists_actual_error() {
        let root=std::env::temp_dir().join(format!("nebby-build-error-{}-{}",std::process::id(),std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).unwrap().as_nanos()));
        let args=[root.clone(),root.join("missing.cxi"),root.join("Cargo.toml"),root.join("tool"),root.join("cache")];
        let error=super::worker(args.into_iter().map(|p|p.to_string_lossy().into_owned())).unwrap_err();
        assert_eq!(std::fs::read_to_string(root.join("cache/build-error.txt")).unwrap(),error);
        std::fs::remove_dir_all(root).unwrap();
    }
}
