//! Managed native build orchestration. Child-process mode keeps egui responsive.
use std::{path::{Path,PathBuf}, process::Command};
use sha2::{Digest,Sha256};
use std::io::Read;

#[derive(serde::Serialize,serde::Deserialize)]
struct RecompStamp{identity:String,archive_sha256:String}
#[derive(serde::Serialize,serde::Deserialize)]
struct ArtifactSnapshot{path:PathBuf,len:u64,modified_ns:u128,#[serde(default)]directory:Option<String>}
impl ArtifactSnapshot{
    fn capture(path:PathBuf)->Result<Self,String>{
        let metadata=path.metadata().map_err(|e|e.to_string())?;
        if metadata.is_dir(){
            return Ok(Self{directory:Some(directory_fingerprint(&path)?),path,len:0,modified_ns:0});
        }
        let modified_ns=metadata.modified().map_err(|e|e.to_string())?.duration_since(std::time::UNIX_EPOCH).map_err(|e|e.to_string())?.as_nanos();
        Ok(Self{path,len:metadata.len(),modified_ns,directory:None})
    }
    fn changed(&self)->bool{Self::capture(self.path.clone()).map_or(true,|current|current.len!=self.len||current.modified_ns!=self.modified_ns||current.directory!=self.directory)}
}
#[derive(serde::Serialize,serde::Deserialize)]
struct BuildRecord{#[serde(default)]version:u32,identity:String,artifacts:Vec<ArtifactSnapshot>}
pub(crate) fn recorded_build_outdated(cache:&Path)->bool{
    match std::fs::read(cache.join("build.json")){
        Err(error) if error.kind()==std::io::ErrorKind::NotFound=>false, // Unmanaged existing build.
        Err(_)=>true,
        Ok(bytes)=>serde_json::from_slice::<BuildRecord>(&bytes).map_or(true,|record|
            record.version!=2||record.artifacts.is_empty()||record.artifacts.iter().any(ArtifactSnapshot::changed)),
    }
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
fn source_entry(path:&Path)->Result<bool,String>{
    let name=path.file_name().unwrap_or_default().to_string_lossy();
    if path.is_dir(){return Ok(!(name.starts_with('.')&&name!=".cargo"||matches!(name.as_ref(),"target"|"evidence"|"node_modules"|"__pycache__")||path.join("CMakeCache.txt").is_file()||path.join("build.ninja").is_file()||path.join(".rustc_info.json").is_file()));}
    Ok(matches!(name.as_ref(),"CMakeLists.txt"|"Makefile"|"Cargo.lock")||
        matches!(path.extension().and_then(|s|s.to_str()),Some("rs"|"toml"|"c"|"cpp"|"cc"|"cxx"|"cppm"|"m"|"mm"|"h"|"hh"|"hpp"|"inl"|"inc"|"ipp"|"tpp"|"in"|"cmake"|"glsl"|"vert"|"frag"|"vs"|"fs"|"comp"|"geom"|"hlsl"|"wgsl"|"spv"|"S"|"s"|"asm"|"ld"|"def"|"rc"|"json"|"xml"|"py"|"sh"|"ps1"|"bat"|"a"|"lib"|"dll"|"so"))||name.contains(".so."))
}
fn directory_fingerprint(root:&Path)->Result<String,String>{
    let mut entries=Vec::new();
    for entry in std::fs::read_dir(root).map_err(|e|e.to_string())?{
        let entry=entry.map_err(|e|e.to_string())?;
        if source_entry(&entry.path())?{entries.push(entry.file_name());}
    }
    entries.sort();let mut digest=Sha256::new();
    for name in entries{digest.update(name.to_string_lossy().as_bytes());digest.update([0]);}
    Ok(format!("{:x}",digest.finalize()))
}
fn sdk_source_files(root: &Path, files: &mut Vec<PathBuf>) -> Result<(), String> {
    fn visit(root:&Path,files:&mut Vec<PathBuf>,seen:&mut std::collections::BTreeSet<PathBuf>)->Result<(),String>{
        if !root.is_dir(){return Ok(());}
        if !seen.insert(root.canonicalize().map_err(|e|e.to_string())?){return Ok(());}
        files.push(root.to_owned());
        for entry in std::fs::read_dir(root).map_err(|e|e.to_string())?{
            let path=entry.map_err(|e|e.to_string())?.path();
            if !source_entry(&path)?{continue;}
            if path.is_dir(){visit(&path,files,seen)?;}else if path.is_file(){files.push(path);}
        }
        Ok(())
    }
    visit(root,files,&mut std::collections::BTreeSet::new())
}
fn rust_dependency_sources(manifest:&Path,files:&mut Vec<PathBuf>)->Result<(),String>{
    let mut pending=vec![manifest.to_owned()];let mut seen=std::collections::BTreeSet::new();
    while let Some(manifest)=pending.pop(){
        let manifest=manifest.canonicalize().map_err(|e|e.to_string())?;
        if !seen.insert(manifest.clone()){continue;}
        // --no-deps avoids fetching unrelated target registry packages. Local
        // path edges are traversed explicitly, including the nested runtime.
        let output=Command::new("cargo").args(["metadata","--offline","--locked","--no-deps","--format-version","1","--manifest-path"])
            .arg(&manifest).output().map_err(|e|format!("Cannot inspect Rust build dependencies: {e}"))?;
        if !output.status.success(){return Err(format!("Cannot inspect {}: {}",manifest.display(),String::from_utf8_lossy(&output.stderr)));}
        let metadata:serde_json::Value=serde_json::from_slice(&output.stdout).map_err(|e|e.to_string())?;
        if let Some(root)=metadata["workspace_root"].as_str(){
            for name in ["Cargo.toml","Cargo.lock"]{let path=Path::new(root).join(name);if path.is_file(){files.push(path);}}
            sdk_source_files(&Path::new(root).join(".cargo"),files)?;
        }
        for package in metadata["packages"].as_array().ok_or("Cargo metadata packages missing")?{
            if !package["source"].is_null(){continue;}
            let path=Path::new(package["manifest_path"].as_str().ok_or("Cargo manifest path missing")?);
            sdk_source_files(path.parent().ok_or("Cargo package root missing")?,files)?;
            for dependency in package["dependencies"].as_array().ok_or("Cargo dependencies missing")?{
                if let Some(path)=dependency["path"].as_str(){pending.push(Path::new(path).join("Cargo.toml"));}
            }
        }
    }
    Ok(())
}
pub(crate) fn project_sources_newer(root:&Path,built:std::time::SystemTime)->bool{
    let mut files=Vec::new();
    if sdk_source_files(root,&mut files).is_err(){return true;}
    files.iter().filter(|p|p.is_file()).any(|p|p.metadata().and_then(|m|m.modified()).map_or(true,|time|time>built))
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
fn sdk_build_directory(path:PathBuf,windows:bool)->PathBuf{
    // A shared checkout may contain a Linux CMake cache. Keep its compiler,
    // generator, and ELF objects out of native Windows builds (and vice versa).
    if windows{path.join("windows-gnu")}else{path}
}
fn build_renderer_sdk(workspace: &Path,title:&nebby_core::Title) -> Result<(), String> {
    let source = workspace.join("static-recomp-work/native-renderer/runtime-project");
    if !source.join("CMakeLists.txt").is_file() { return Ok(()); }
    println!("STAGE Building native renderer SDK");
    let build = std::env::var_os("NEBBY_RENDERER_BUILD_DIR").map(PathBuf::from).unwrap_or_else(||sdk_build_directory(workspace.join(if title.id=="000400000011C500"{"static-recomp-work/alpha-sapphire/renderer-build"}else{"static-recomp-work/native-renderer/build-sdk"}),cfg!(windows)));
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
    let build = std::env::var_os("NEBBY_SERVICE_BUILD_DIR").map(PathBuf::from).unwrap_or_else(||sdk_build_directory(if title.id=="000400000011C500"{workspace.join("static-recomp-work/alpha-sapphire/services-build")}else{source.join("build-sdk")},cfg!(windows)));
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
    let build = sdk_build_directory(if title.id=="000400000011C500"{workspace.join("static-recomp-work/alpha-sapphire/filesystem-build")}else{source.join("build-sdk")},cfg!(windows));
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
    if moon{
        cargo.env("NEBBY_BATTLE_TEST_ROOT",crate::app_root().join("mods/battle-test"));
    }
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
    let mut artifacts=vec![input.to_owned(),tool.to_owned(),manifest.to_owned(),workspace.join(nebby_core::executable_path(&native_title.executable)),generated.join("code/librecomp.a"),crate::app_root().join("titles").join(if moon{"moon.json"}else{"alpha-sapphire.json"})];
    // Mod adapters compile against these headers even when the generated game
    // archive is reused. Never confuse their inputs with Linux/COFF .o output.
    artifacts.push(generated.join("code"));
    for entry in std::fs::read_dir(generated.join("code")).map_err(|e|e.to_string())?{
        let path=entry.map_err(|e|e.to_string())?.path();
        if matches!(path.extension().and_then(|s|s.to_str()),Some("h"|"hpp"|"inc")){artifacts.push(path);}
    }
    rust_dependency_sources(manifest,&mut artifacts)?;
    if let Some(profile)=&native_title.native_profile{artifacts.push(workspace.join(profile));}
    if let Some(path)=&overrides{artifacts.extend(override_files(path)?);}
    sdk_source_files(&crate::app_root().join("mods/modern-camera"),&mut artifacts)?;
    sdk_source_files(&crate::app_root().join("mods/pokemon-trainer"),&mut artifacts)?;
    sdk_source_files(&crate::app_root().join("mods/overworld-presence"),&mut artifacts)?;
    if moon{
        sdk_source_files(&crate::app_root().join("mods/battle-test"),&mut artifacts)?;
    }
    for relative in ["static-recomp-work/native-filesystem", "static-recomp-work/nativeization/stage1-gsp", "static-recomp-work/nativeization/remove-zakuro/stage1-services", "static-recomp-work/nativeization/remove-zakuro/runtime", "static-recomp-work/nativeization/remove-zakuro/moon-native", "static-recomp-work/alpha-sapphire/native", "static-recomp-work/native-renderer/runtime-project", "static-recomp-work/native-renderer/moon_adapter", "static-recomp-work/native-renderer/vendor", "static-recomp-work/native-renderer/deps/usr", "tools/external/triaevum/runtime", "tools/external/triaevum/tools/oot3d"] {
        sdk_source_files(&workspace.join(relative), &mut artifacts)?;
    }
    for relative in [nebby_core::native_service_library(&native_title),nebby_core::native_filesystem_library(&native_title),nebby_core::native_renderer_library(&native_title)]{
        let path=workspace.join(relative);if path.is_file(){artifacts.push(path);}
    }
    artifacts.sort();artifacts.dedup();
    let record=BuildRecord{version:2,identity,artifacts:artifacts.into_iter().map(ArtifactSnapshot::capture).collect::<Result<_,_>>()?};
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
        std::fs::write(root.join("build-cache/CMakeCache.txt"),b"generated cache").unwrap();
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
        let record=super::BuildRecord{version:2,identity:"fixture".into(),artifacts:vec![super::ArtifactSnapshot::capture(file.clone()).unwrap()]};
        std::fs::write(root.join("build.json"),serde_json::to_vec(&record).unwrap()).unwrap();
        assert!(!super::recorded_build_outdated(&root));
        std::fs::write(&file,b"different-length").unwrap();assert!(super::recorded_build_outdated(&root));
        std::fs::remove_file(&file).unwrap();assert!(super::recorded_build_outdated(&root));
        std::fs::remove_dir_all(root).unwrap();
    }
    #[test]
    fn source_inventory_tracks_build_scripts_headers_and_additions_not_outputs(){
        let root=std::env::temp_dir().join(format!("nebby-inventory-{}",std::process::id()));
        std::fs::create_dir_all(&root).unwrap();
        for name in ["build.rs","shader.hlsl","bridge.S","layout.inc"]{std::fs::write(root.join(name),b"source").unwrap();}
        let mut files=Vec::new();super::sdk_source_files(&root,&mut files).unwrap();
        for name in ["build.rs","shader.hlsl","bridge.S","layout.inc"]{assert!(files.contains(&root.join(name)));}
        let snapshot=super::ArtifactSnapshot::capture(root.clone()).unwrap();
        std::fs::create_dir(root.join("build-output")).unwrap();
        std::fs::write(root.join("build-output/CMakeCache.txt"),b"generated cache").unwrap();
        std::fs::write(root.join("build-output/compiled.cpp"),b"generated").unwrap();
        assert!(!snapshot.changed());
        std::fs::create_dir(root.join("build-support")).unwrap();
        std::fs::write(root.join("build-support/helper.rs"),b"real build input").unwrap();
        let mut files=Vec::new();super::sdk_source_files(&root,&mut files).unwrap();
        assert!(files.contains(&root.join("build-support/helper.rs")));
        std::fs::write(root.join("added.hpp"),b"new dependency").unwrap();
        assert!(snapshot.changed());
        std::fs::remove_dir_all(root).unwrap();
    }
    #[test]
    fn corrupt_and_old_dependency_records_are_not_reported_current(){
        let root=std::env::temp_dir().join(format!("nebby-invalid-record-{}",std::process::id()));
        std::fs::create_dir_all(&root).unwrap();
        assert!(!super::recorded_build_outdated(&root));
        for record in ["broken json",r#"{"identity":"old","artifacts":[]}"#,r#"{"version":2,"identity":"empty","artifacts":[]}"#]{
            std::fs::write(root.join("build.json"),record).unwrap();
            assert!(super::recorded_build_outdated(&root));
        }
        std::fs::remove_dir_all(root).unwrap();
    }
    #[test]
    fn cargo_graph_includes_nested_native_runtime_and_abi(){
        // Cross-built tests under Wine need the real Windows spelling of the
        // checkout; natively built tests use Cargo's own source location.
        let root=std::env::var_os("NEBBY_TEST_SOURCE_ROOT").map(std::path::PathBuf::from)
            .unwrap_or_else(||std::path::PathBuf::from(env!("CARGO_MANIFEST_DIR")).join("../.."));
        let manifest=root.join("workspace/static-recomp-work/alpha-sapphire/native/Cargo.toml");
        let mut files=Vec::new();super::rust_dependency_sources(&manifest,&mut files).unwrap();
        for suffix in ["remove-zakuro/runtime/Cargo.toml","remove-zakuro/runtime/src/lib.rs","3dsrecomp/abi/src/lib.rs","alpha-sapphire/native/build.rs"]{
            assert!(files.iter().any(|p|p.ends_with(std::path::Path::new(suffix))),"missing {suffix}");
        }
    }
    #[test]
    fn windows_sdk_cache_never_reuses_linux_build_directory(){
        let root=std::path::PathBuf::from("workspace").join("renderer-build");
        assert_eq!(super::sdk_build_directory(root.clone(),false),root);
        assert_eq!(super::sdk_build_directory(root.clone(),true),root.join("windows-gnu"));
        assert_ne!(super::sdk_build_directory(root.clone(),true),super::sdk_build_directory(root,false));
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
