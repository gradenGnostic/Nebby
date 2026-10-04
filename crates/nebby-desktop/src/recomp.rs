//! Managed native build orchestration. Child-process mode keeps egui responsive.
use std::{path::{Path,PathBuf},process::Command};
use sha2::{Digest,Sha256};

fn run(program:&Path,args:&[String],root:&Path)->Result<(),String>{
    let status=Command::new(program).args(args).env("RECOMP3DS_JOBS","2").current_dir(root).status().map_err(|e|format!("Cannot start {}: {e}",program.display()))?;
    if !status.success(){return Err(format!("{} failed ({status}); view build log",program.display()));}
    Ok(())
}
pub fn build_native(workspace:&Path,input:&Path,manifest:&Path,tool:&Path,cache:&Path)->Result<(),String>{
    println!("STAGE Preparing game");
    let game=crate::import::inspect(input)?;
    let title=nebby_core::library::catalog().into_iter().find(|t|t.title_id==game.title_id).ok_or("Unknown title")?;
    if title.backend!=nebby_core::library::RuntimeBackend::NativeRecomp{return Err("Native recompilation unavailable for selected title".into());}
    if !tool.is_file(){return Err("Managed 3dsrecomp executable missing".into());}
    std::fs::create_dir_all(cache).map_err(|e|e.to_string())?;
    let tool_hash=format!("{:x}",Sha256::digest(std::fs::read(tool).map_err(|e|e.to_string())?));
    let analysis_stamp=cache.join("analysis.json");
    let identity=format!("{}:{}",game.code_sha256,tool_hash);
    if std::fs::read_to_string(&analysis_stamp).ok().as_deref()!=Some(identity.as_str()){
        println!("STAGE Analyzing executable");
        run(tool,&["analyze".into(),input.to_string_lossy().into_owned()],workspace)?;
        std::fs::write(&analysis_stamp,&identity).map_err(|e|e.to_string())?;
    }else{println!("STAGE Analysis cache current");}
    let generated=std::env::var_os("NEBBY_RECOMP_DIR").map(PathBuf::from).unwrap_or_else(||workspace.join("static-recomp-work/native-input/pokemoon-recomp-native"));
    let archive=generated.join("code/librecomp.a");
    if !archive.is_file(){
        println!("STAGE Generating recompilation");
        let overrides=workspace.join("static-recomp-work/native-input/overrides");
        if !overrides.is_dir(){return Err("Native input overrides missing; cannot build correct native target".into());}
        run(tool,&["port".into(),input.to_string_lossy().into_owned(),generated.to_string_lossy().into_owned(),"--overrides".into(),overrides.to_string_lossy().into_owned()],workspace)?;
    }else{println!("STAGE Reusing verified Moon EUR v1.0 recomp archive");}
    if !manifest.is_file(){return Err("Native runtime build project missing".into());}
    println!("STAGE Building native runtime");
    let status=Command::new("cargo").args(["build","--release","-j2","--manifest-path"]).arg(manifest)
        .env("NEBBY_RECOMP_CODE_DIR",generated.join("code"))
        .env("CARGO_TARGET_DIR",workspace.join("static-recomp-work/native-renderer/moon-target")).current_dir(workspace).status().map_err(|e|format!("Native compiler unavailable: {e}"))?;
    if !status.success(){return Err("Native build failed; view build log".into());}
    println!("STAGE Finalizing");
    std::fs::write(cache.join("build.json"),identity).map_err(|e|e.to_string())?;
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
    fn failed_worker_persists_actual_error() {
        let root=std::env::temp_dir().join(format!("nebby-build-error-{}-{}",std::process::id(),std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).unwrap().as_nanos()));
        let args=[root.clone(),root.join("missing.cxi"),root.join("Cargo.toml"),root.join("tool"),root.join("cache")];
        let error=super::worker(args.into_iter().map(|p|p.to_string_lossy().into_owned())).unwrap_err();
        assert_eq!(std::fs::read_to_string(root.join("cache/build-error.txt")).unwrap(),error);
        std::fs::remove_dir_all(root).unwrap();
    }
}
