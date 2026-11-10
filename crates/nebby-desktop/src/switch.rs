//! Switch import and Nemo host bridge. No keys/assets are downloaded.
use nebby_core::{CommandPlan, library::ImportedGame};
use serde::{Deserialize,Serialize};
use sha2::{Digest,Sha256};
use std::{collections::BTreeMap,fs::{self,File},io::{Read,Seek,SeekFrom,Write},path::{Path,PathBuf},process::{Command,Stdio}};
#[path="switch_graphics.rs"]
pub mod graphics;
#[path="switch_violet.rs"]
pub mod violet;

#[derive(Clone,Debug,Serialize,Deserialize)]
#[serde(default)]
pub struct Settings { pub violet:violet::Settings, pub runtime:String, pub source:String, pub extractor:String, pub keys:String, pub mouse_look:MouseLookSettings, pub graphics:BTreeMap<String,graphics::Settings>, pub controllers:BTreeMap<String,nebby_core::controller::Settings>, pub cpu_backends:BTreeMap<String,CpuBackend>, pub wonder_bundle:String, pub pokopia_low_end:bool, pub pokopia_no_shadows:bool }
#[derive(Clone,Copy,Debug,Default,PartialEq,Eq,Serialize,Deserialize)]
pub enum CpuBackend { #[default] Hybrid, WonderStatic }
impl CpuBackend {
    pub fn label(self)->&'static str {match self{Self::Hybrid=>"Suyu AOT + JIT",Self::WonderStatic=>"Static native (precompiled, no JIT)"}}
    fn apply(self,bundle:Option<&Path>,plan:&mut CommandPlan)->Result<(),String>{
        for key in ["NEMO_CPU_BACKEND","NEMO_WONDER_BUNDLE"]{plan.unset_environment.push(key.into());plan.environment.remove(key);}
        plan.environment.insert("NEMO_CPU_BACKEND".into(),if self==Self::Hybrid{"hybrid"}else{"wonder-static"}.into());
        if self==Self::WonderStatic{
            let bundle=bundle.ok_or("Select a compiled WonderRecomp bundle for this game")?.canonicalize().map_err(|_|"WonderRecomp bundle missing; choose its compiled shared library")?;
            if !bundle.is_file(){return Err("WonderRecomp bundle must be a compiled shared library".into());}
            plan.environment.insert("NEMO_WONDER_BUNDLE".into(),bundle.to_string_lossy().into_owned());
        }
        Ok(())
    }
}
#[derive(Clone,Debug,Serialize,Deserialize)]
#[serde(default)]
pub struct MouseLookSettings { pub enabled:bool, pub sensitivity:f64, pub invert_y:bool }
impl Default for MouseLookSettings {
    fn default()->Self{Self{enabled:false,sensitivity:0.0025,invert_y:false}}
}
impl MouseLookSettings {
    pub fn apply(&self,title_id:&str,plan:&mut CommandPlan)->Result<(),String>{
        // Explicitly clear inherited probes and diagnostics, including on other
        // titles. Never enable the indoor reason-3 bypass in normal gameplay.
        for key in ["NEMO_VIOLET_CAMERA_PROBE","NEMO_VIOLET_CAMERA_PROBE_SET","NEMO_VIOLET_CAMERA_PROBE_MEMORY","NEMO_VIOLET_MOUSE_REASON3_TEST","NEMO_MOUSE_RADIANS_PER_COUNT","NEMO_MOUSE_INVERT_Y"] {
            plan.environment.remove(key);
            plan.unset_environment.push(key.into());
        }
        if !self.enabled||title_id!="01008F6008C5E000"{return Ok(());}
        if !self.sensitivity.is_finite()||self.sensitivity<=0.0{return Err("Mouse sensitivity must be positive and finite".into());}
        plan.environment.extend(BTreeMap::from([
            ("NEMO_VIOLET_CAMERA_PROBE".into(),"1".into()),
            ("NEMO_VIOLET_CAMERA_PROBE_SET".into(),"native-mouse".into()),
            ("NEMO_VIOLET_MOUSE_REASON3_TEST".into(),"0".into()),
            ("NEMO_MOUSE_RADIANS_PER_COUNT".into(),self.sensitivity.to_string()),
            ("NEMO_MOUSE_INVERT_Y".into(),if self.invert_y{"1"}else{"0"}.into()),
        ]));
        Ok(())
    }
}
impl Default for Settings {
    fn default()->Self {
        let root=crate::app_root();
        let candidates=[root.join("runtimes/nemo/nemo"),root.join("../Nemo/build/horizon-core/bin/nemo")];
        let runtime=std::env::var("NEBBY_NEMO").ok().or_else(||candidates.iter().find(|p|p.is_file()).map(|p|p.to_string_lossy().into_owned())).unwrap_or_default();
        let source=std::env::var("NEBBY_NEMO_SOURCE").unwrap_or_else(|_|find_source(&root).map(|p|p.to_string_lossy().into_owned()).unwrap_or_default());
        let managed=root.join("tools/hactool/hactool");
        Self{violet:Default::default(),runtime,source,extractor:std::env::var("NEBBY_HACTOOL").unwrap_or_else(|_|if managed.is_file(){managed.to_string_lossy().into_owned()}else{"hactool".into()}),keys:String::new(),mouse_look:MouseLookSettings::default(),graphics:Default::default(),controllers:Default::default(),cpu_backends:Default::default(),wonder_bundle:String::new(),pokopia_low_end:false,pokopia_no_shadows:false}
    }
}
fn find_source(root:&Path)->Option<PathBuf>{
    [root.join("runtimes/nemo/source"),root.join("../Nemo")].into_iter()
        .filter(|path|path.join("nemo/runtime/horizon/compose.cmake").is_file())
        .find_map(|path|path.canonicalize().ok())
}
fn read(file:&mut File,offset:u64,size:usize)->Result<Vec<u8>,String>{
    if offset.checked_add(size as u64).is_none_or(|end|end>file.metadata().map(|m|m.len()).unwrap_or(0)){return Err("Truncated Switch metadata".into());}
    let mut bytes=vec![0;size];file.seek(SeekFrom::Start(offset)).and_then(|_|file.read_exact(&mut bytes)).map_err(|e|e.to_string())?;Ok(bytes)
}
fn u32_at(bytes:&[u8],offset:usize)->u32{u32::from_le_bytes(bytes[offset..offset+4].try_into().unwrap())}
fn hash(path:&Path)->Result<String,String>{
    let mut file=File::open(path).map_err(|e|e.to_string())?;let mut digest=Sha256::new();let mut chunk=[0;65536];
    loop {let n=file.read(&mut chunk).map_err(|e|e.to_string())?;if n==0{break;}digest.update(&chunk[..n]);}Ok(format!("{:x}",digest.finalize()))
}
pub fn inspect_directory(path:&Path)->Result<ImportedGame,String>{
    let root=path.canonicalize().map_err(|e|e.to_string())?;
    let root=if root.file_name().is_some_and(|n|n=="exefs"){root.parent().ok_or("Missing title root")?.to_path_buf()}else{root};
    let exefs=root.join("exefs");
    if !root.join("romfs").is_dir(){return Err("Switch title needs sibling exefs/ and extracted romfs/ directories".into());}
    let mut meta=File::open(exefs.join("main.npdm")).map_err(|_|"Switch ExeFS main.npdm missing")?;
    let header=read(&mut meta,0,0x80)?;
    if &header[..4]!=b"META" {return Err("Invalid NPDM header".into());}
    let offset=u32_at(&header,0x70)as u64;let size=u32_at(&header,0x74)as u64;
    if size<0x40 || offset.checked_add(size).is_none_or(|end|end>meta.metadata().map(|m|m.len()).unwrap_or(0)){return Err("Invalid NPDM ACI0 range".into());}
    let aci=read(&mut meta,offset,0x40)?;
    if &aci[..4]!=b"ACI0" {return Err("NPDM ACI0 missing".into());}
    let id=u64::from_le_bytes(aci[0x10..0x18].try_into().unwrap());
    if id>>56!=1{return Err("Not a Switch application program ID".into());}
    let mut main=File::open(exefs.join("main")).map_err(|_|"Switch ExeFS main missing")?;
    let nso=read(&mut main,0,0x100)?;
    if &nso[..4]!=b"NSO0"{return Err("Plaintext NSO0 main required".into());}
    // Require the modules Nemo's normal retail bootstrap consumes.
    for module in ["rtld","sdk"] {let mut f=File::open(exefs.join(module)).map_err(|_|format!("Switch ExeFS {module} missing"))?;if read(&mut f,0,4)?!=b"NSO0"{return Err(format!("Invalid NSO module {module}"));}}
    let build=nso[0x40..0x60].iter().map(|b|format!("{b:02x}")).collect::<String>();
    let mut identity=Sha256::new();
    for module in ["main.npdm","rtld","main","subsdk0","subsdk1","subsdk2","subsdk3","subsdk4","subsdk5","subsdk6","subsdk7","subsdk8","subsdk9","sdk"]{
        if exefs.join(module).is_file(){identity.update(module.as_bytes());identity.update(hash(&exefs.join(module))?.as_bytes());}
    }
    Ok(ImportedGame{title_id:format!("{id:016X}"),content_path:root.to_string_lossy().into_owned(),region:"Switch".into(),revision:format!("NSO {}",&build[..16]),code_sha256:format!("{:x}",identity.finalize()),last_played:None})
}
fn safe_name(name:&str)->bool { !name.is_empty() && name!="." && name!=".." && !name.contains(['/', '\\', ':']) }
/// Bounded streaming PFS0 extraction; source is never modified.
fn unpack_pfs0(input:&Path,output:&Path)->Result<(),String>{
    let mut file=File::open(input).map_err(|e|e.to_string())?;let header=read(&mut file,0,16)?;
    if &header[..4]!=b"PFS0"{return Err("NSP PFS0 header missing".into());}
    let count=u32_at(&header,4)as usize;let strings=u32_at(&header,8)as usize;
    if count==0 || count>8192 || strings>8*1024*1024{return Err("Invalid PFS0 table size".into());}
    let table_size=count*24+strings;let table=read(&mut file,16,table_size)?;let data_offset=16+table_size as u64;
    let mut entries=Vec::new();let mut names=std::collections::BTreeSet::new();
    for entry in table[..count*24].chunks_exact(24){
        let start=u32_at(entry,16)as usize;let raw=table[count*24..].get(start..).ok_or("Invalid PFS0 name offset")?;
        let end=raw.iter().position(|b|*b==0).ok_or("Unterminated PFS0 filename")?;
        let name=std::str::from_utf8(&raw[..end]).map_err(|_|"Invalid PFS0 filename")?;
        if !safe_name(name)||!names.insert(name.to_owned()){return Err("Unsafe or duplicate PFS0 filename".into());}
        let offset=u64::from_le_bytes(entry[..8].try_into().unwrap()).checked_add(data_offset).ok_or("PFS0 offset overflow")?;
        let size=u64::from_le_bytes(entry[8..16].try_into().unwrap());
        if offset.checked_add(size).is_none_or(|end|end>file.metadata().map(|m|m.len()).unwrap_or(0)){return Err("Truncated PFS0 entry".into());}
        entries.push((name.to_owned(),offset,size));
    }
    fs::create_dir_all(output).map_err(|e|e.to_string())?;
    let mut ranges=entries.iter().map(|(_,offset,size)|(*offset,offset+size)).collect::<Vec<_>>();ranges.sort_unstable();
    if ranges.windows(2).any(|w|w[0].1>w[1].0){return Err("Overlapping PFS0 entries".into());}
    for(name,offset,size)in entries{
        file.seek(SeekFrom::Start(offset)).map_err(|e|e.to_string())?;
        let mut out=File::options().write(true).create_new(true).open(output.join(name)).map_err(|e|e.to_string())?;
        if std::io::copy(&mut (&mut file).take(size),&mut out).map_err(|e|e.to_string())?!=size{return Err("Truncated PFS0 extraction".into());}
        out.flush().map_err(|e|e.to_string())?;
    }Ok(())
}
fn extract(settings:&Settings,input:&Path,args:&[String])->Result<(),String>{
    let mut cmd=Command::new(&settings.extractor);cmd.args(["--extract","--disablekeywarns"]);
    if !settings.keys.is_empty(){cmd.arg("--keyset").arg(&settings.keys);}
    // hactool info output may contain key material. Never persist it in logs.
    let status=cmd.args(args).arg(input).stdin(Stdio::null()).stdout(Stdio::null()).stderr(Stdio::null()).status().map_err(|e|format!("Switch extractor unavailable: {e}. Install hactool or select its executable."))?;
    if !status.success(){return Err("Switch extraction failed: check your own prod.keys/title.keys and compatible base-game data. No keys were logged.".into());}Ok(())
}
pub fn import(input:&Path,storage:&Path,settings:&Settings)->Result<ImportedGame,String>{
    if input.is_dir(){return inspect_directory(input);}
    let input=input.canonicalize().map_err(|e|e.to_string())?;
    // Conservative Linux preflight: preserve space for unpacked NCAs + RomFS.
    #[cfg(target_os="linux")]
    {let probe=Command::new("df").args(["-B1","--output=avail"]).arg(storage).output();
     if let Ok(probe)=probe{if let Some(free)=String::from_utf8_lossy(&probe.stdout).lines().last().and_then(|s|s.trim().parse::<u64>().ok()){
       if free<input.metadata().map_err(|e|e.to_string())?.len().saturating_mul(3).saturating_add(256*1024*1024){return Err("Insufficient free space for Switch extraction; import an already extracted title folder instead".into());}
     }}}
    let stamp=std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).map_err(|e|e.to_string())?.as_nanos();
    let stage=storage.join("imports/switch").join(format!("{}-{stamp}",std::process::id()));
    fs::create_dir_all(&stage).map_err(|e|e.to_string())?;
    let result=(||{
        let mut f=File::open(&input).map_err(|e|e.to_string())?;let magic=read(&mut f,0,4)?;
        let ncas=stage.join("contents");
        if magic==b"PFS0"{unpack_pfs0(&input,&ncas)?;}
        else {let h=read(&mut f,0x100,4)?;
            if h==b"HEAD"{extract(settings,&input,&["--intype=xci".into(),format!("--securedir={}",ncas.display())])?;}
            else if input.extension().is_some_and(|e|e.eq_ignore_ascii_case("nca")){fs::create_dir_all(&ncas).map_err(|e|e.to_string())?;fs::copy(&input,ncas.join("program.nca")).map_err(|e|e.to_string())?;}
            else{return Err("Unsupported Switch container: use NSP, XCI, NCA or an extracted title root. NSZ/XCZ not supported.".into());}
        }
        let mut candidates=fs::read_dir(&ncas).map_err(|e|e.to_string())?.filter_map(Result::ok).map(|e|e.path()).filter(|p|p.extension().is_some_and(|e|e.eq_ignore_ascii_case("nca"))).collect::<Vec<_>>();candidates.sort();
        for (index,nca) in candidates.iter().enumerate(){
            let root=stage.join(format!("program-{index}"));fs::create_dir(&root).map_err(|e|e.to_string())?;
            let args=vec!["--intype=nca".into(),format!("--exefsdir={}",root.join("exefs").display()),format!("--romfsdir={}",root.join("romfs").display())];
            if extract(settings,nca,&args).is_ok(){if let Ok(game)=inspect_directory(&root){return Ok(game);}}
        }
        Err("No complete Switch program extracted. Supply matching base-game keys/data; updates/DLC alone cannot boot. Staging retained for inspection.".into())
    })();
    result.map_err(|e:String|format!("{e} (staging: {})",stage.display()))
}
pub fn ensure_single_instance()->Result<(),String>{
    #[cfg(target_os="linux")]
    if fs::read_dir("/proc").is_ok_and(|entries|entries.filter_map(Result::ok).any(|p|p.file_name().to_str().is_some_and(|s|s.bytes().all(|b|b.is_ascii_digit()))&&fs::read_to_string(p.path().join("comm")).is_ok_and(|s|s.trim()=="nemo")&&fs::read(p.path().join("cmdline")).is_ok_and(|s|s.split(|b|*b==0).any(|arg|arg==b"--launch")))){return Err("A Nemo game instance is already running. Close it before launching another.".into());}
    Ok(())
}
pub fn launch_plan(game:&ImportedGame,settings:&Settings,storage:&Path)->Result<CommandPlan,String>{
    let checked=inspect_directory(Path::new(&game.content_path))?;
    if checked.title_id!=game.title_id||checked.code_sha256!=game.code_sha256{return Err("Switch content changed; re-import before launch".into());}
    if checked.title_id==violet::TITLE_ID && settings.violet.prepared(){return violet::launch_plan(settings,storage,&crate::app_root());}
    let cached=storage.join("builds/nemo").join(&game.title_id);
    let cached_matches=fs::read_to_string(cached.join("code.sha256")).is_ok_and(|s|s.trim()==game.code_sha256);
    let runtime=if cached_matches{cached.join("runtime/bin/nemo")}else{PathBuf::from(&settings.runtime)};
    let executable=runtime.canonicalize().map_err(|_|"Select a built Nemo executable in Switch settings or Build Recomp")?;
    let mut plan=CommandPlan{executable:executable.to_string_lossy().into_owned(),arguments:vec!["--launch".into(),checked.content_path],environment:BTreeMap::from([("NEBBY_RUNTIME".into(),"nemo".into())]),unset_environment:vec![],working_directory:storage.to_string_lossy().into_owned()};
    let backend=settings.cpu_backends.get(&game.title_id).copied().unwrap_or_default();
    let discovered=Path::new(&settings.source).join("build/wonder-sdk-full-bundle/libnemo_wonder_static.so");
    let bundle=if settings.wonder_bundle.is_empty(){discovered.as_path()}else{Path::new(&settings.wonder_bundle)};
    backend.apply(Some(bundle),&mut plan)?;
    settings.mouse_look.apply(&checked.title_id,&mut plan)?;
    let controller=settings.controllers.get(&checked.title_id).cloned().unwrap_or_default();
    controller.apply(&mut plan)?;
    let defaults=nebby_core::controller::Settings::default();
    if controller.bindings!=defaults.bindings||controller.deadzone!=defaults.deadzone{
        let probe=Command::new(&plan.executable).arg("--controller-options").output().map_err(|e|format!("Cannot query controller support: {e}"))?;
        if !probe.status.success()||!String::from_utf8_lossy(&probe.stdout).lines().any(|s|s=="NEBBY_CONTROLLER_OPTIONS=1"){
            return Err("This Nemo runtime predates controller rebinding. Update/rebuild Nemo or reset controller defaults.".into());
        }
    }
    let graphics=settings.graphics.get(&checked.title_id).cloned().unwrap_or_default();
    graphics.apply(&mut plan)?;
    if graphics!=graphics::Settings::default(){
        let probe=Command::new(&plan.executable).arg("--graphics-options").output().map_err(|e|format!("Cannot query Nemo graphics support: {e}"))?;
        if !probe.status.success() || !String::from_utf8_lossy(&probe.stdout).lines().any(|s|s=="NEMO_GRAPHICS_OPTIONS=1"){
            return Err("This Nemo build lacks advanced graphics controls. Update/rebuild Nemo, or reset Graphics to defaults.".into());
        }
    }
    Ok(plan)
}
/// Dedicated per-title builds: never replace Nemo's known-good executable.
pub fn build(source:&Path,input:&Path,storage:&Path)->Result<(),String>{
    ensure_single_instance()?;
    let game=inspect_directory(input)?;
    let root=crate::app_root();
    let source=if source.join("nemo/runtime/horizon/compose.cmake").is_file(){source.canonicalize().map_err(|e|e.to_string())?}
        else{find_source(&root).ok_or("Nemo source missing: run git submodule update --init --recursive in Nebby")?};
    let tool=[source.join("build/nemo-recomp"),root.join("tools/nemo/nemo-recomp")].into_iter().find(|path|path.is_file())
        .ok_or("Nemo recompiler missing; build the nemo-recomp target in the bundled source checkout")?;
    let cache=storage.join("builds/nemo").join(&game.title_id);fs::create_dir_all(&cache).map_err(|e|e.to_string())?;
    let generated=cache.join(format!("generated-{}",&game.code_sha256[..16]));
    fn run(cmd:&mut Command)->Result<(),String>{let status=cmd.status().map_err(|e|e.to_string())?;if status.success(){Ok(())}else{Err(format!("Nemo build step failed ({status}); view build log"))}}
    if !source.join("external/suyu/src/core/CMakeLists.txt").is_file()||!source.join("external/dynarmic/CMakeLists.txt").is_file(){
        if source.join("external/suyu").exists()||source.join("external/dynarmic").exists(){return Err("Incomplete Nemo donor checkout preserved; see Nemo source preparation instructions".into());}
        run(Command::new("bash").arg(source.join("scripts/prepare-preview-sources.sh")).current_dir(&source))?;
    }
    if !["main","rtld","sdk"].iter().all(|m|generated.join(m).join("CMakeLists.txt").is_file()){run(Command::new(tool).args(["build-exefs"]).arg(Path::new(&game.content_path).join("exefs")).arg(&generated))?;}
    let cmake=source.join("external/deps/cmake/cmake/data/bin/cmake");let cmake=if cmake.is_file(){cmake}else{PathBuf::from("cmake")};
    let mut configure=Command::new(&cmake);
    configure.arg("-S").arg(source.join("external/suyu")).arg("-B").arg(cache.join("runtime")).args(["-G","Ninja","-DCMAKE_BUILD_TYPE=Release"])
      .arg(format!("-DCMAKE_PROJECT_suyu_INCLUDE={}",source.join("nemo/runtime/horizon/compose.cmake").display()))
      .arg(format!("-DCPM_SOURCE_CACHE={}",source.join("external/deps/cpm").display()))
      .arg(format!("-DNEMO_RECOMP_DIR={}",generated.display()));
    for lib in ["va","va-drm"]{let path=source.join(format!("external/deps/libva-install/lib/lib{lib}.so"));if path.is_file(){configure.arg(format!("-DNEMO_{lib}_LIBRARY={}",path.display()));}}
    run(&mut configure)?;let jobs=std::thread::available_parallelism().map(|n|n.get().min(16)).unwrap_or(4);
    run(Command::new(cmake).arg("--build").arg(cache.join("runtime")).args(["--target","nemo",]) .arg(format!("-j{jobs}")))?;
    fs::write(cache.join("code.sha256"),game.code_sha256).map_err(|e|e.to_string())?;Ok(())
}

#[cfg(test)]mod tests{
    use super::*;
    #[test]fn cpu_backends_are_per_title_and_old_settings_default_to_hybrid(){
        let mut settings:Settings=serde_json::from_str("{}").unwrap();
        settings.cpu_backends.insert("violet".into(),CpuBackend::WonderStatic);
        let restored:Settings=serde_json::from_str(&serde_json::to_string(&settings).unwrap()).unwrap();
        assert_eq!(restored.cpu_backends["violet"],CpuBackend::WonderStatic);
        assert_eq!(restored.cpu_backends.get("scarlet").copied().unwrap_or_default(),CpuBackend::Hybrid);
    }
    #[test]fn cpu_selection_sets_explicit_backend_and_refuses_missing_static_bundle(){
        let root=fixture();let game=inspect_directory(&root).unwrap();
        let mut settings=Settings{runtime:std::env::current_exe().unwrap().to_string_lossy().into_owned(),..Settings::default()};
        let hybrid=launch_plan(&game,&settings,&root).unwrap();
        assert_eq!(hybrid.environment["NEMO_CPU_BACKEND"],"hybrid");
        assert!(!hybrid.environment.contains_key("NEMO_WONDER_BUNDLE"));
        assert!(hybrid.unset_environment.contains(&"NEMO_WONDER_BUNDLE".into()));
        settings.cpu_backends.insert(game.title_id.clone(),CpuBackend::WonderStatic);
        settings.wonder_bundle=root.join("missing.so").to_string_lossy().into_owned();
        assert!(launch_plan(&game,&settings,&root).unwrap_err().contains("bundle missing"));
        // Planning test only: production Nemo validates the DSO ABI and module IDs.
        settings.wonder_bundle=settings.runtime.clone();
        let strict=launch_plan(&game,&settings,&root).unwrap();
        assert_eq!(strict.environment["NEMO_CPU_BACKEND"],"wonder-static");
        assert_eq!(strict.environment["NEMO_WONDER_BUNDLE"],fs::canonicalize(&settings.runtime).unwrap().to_string_lossy());
        fs::remove_dir_all(root).unwrap();
    }
    #[test]fn bundled_nemo_source_preferred_and_sibling_supported(){
        let base=std::env::temp_dir().join(format!("nebby-nemo-source-{}-{}",std::process::id(),std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).unwrap().as_nanos()));
        let root=base.join("Nebby");fs::create_dir_all(&root).unwrap();
        assert!(find_source(&root).is_none());
        let sibling=base.join("Nemo");let marker=Path::new("nemo/runtime/horizon/compose.cmake");
        fs::create_dir_all(sibling.join(marker).parent().unwrap()).unwrap();fs::write(sibling.join(marker),"").unwrap();
        assert_eq!(find_source(&root),Some(sibling.canonicalize().unwrap()));
        let bundled=root.join("runtimes/nemo/source");
        fs::create_dir_all(bundled.join(marker).parent().unwrap()).unwrap();fs::write(bundled.join(marker),"").unwrap();
        assert_eq!(find_source(&root),Some(bundled.canonicalize().unwrap()));
        fs::remove_dir_all(base).unwrap();
    }
    #[test]fn rejects_path_traversal(){for name in ["../main","/main","a\\b",".","..","C:main"]{assert!(!safe_name(name));}assert!(safe_name("main.npdm"));}
    #[test]fn missing_content_rejected(){assert!(inspect_directory(Path::new("/missing/switch-title")).is_err());}
    #[test]
    #[ignore="requires a built Nemo executable in NEBBY_TEST_NEMO"]
    fn graphics_real_runtime_capabilities(){
        let root=fixture();let game=inspect_directory(&root).unwrap();
        let mut settings=Settings::default();settings.runtime=std::env::var("NEBBY_TEST_NEMO").unwrap();
        settings.graphics.insert(game.title_id.clone(),graphics::Settings{render_percent:75,texture_detail:1,anisotropy:4,antialiasing:"fxaa".into(),..Default::default()});
        let plan=launch_plan(&game,&settings,&root).unwrap();
        assert_eq!(plan.environment["NEMO_RENDER_PERCENT"],"75");
        assert_eq!(plan.environment["NEMO_TEXTURE_MIP_BIAS"],"1");
        assert_eq!(plan.environment["NEMO_ANTIALIASING"],"fxaa");
        fs::remove_dir_all(root).unwrap();
    }
    fn fixture()->PathBuf{
        let path=std::env::temp_dir().join(format!("nebby-switch-{}-{}",std::process::id(),std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).unwrap().as_nanos()));
        fs::create_dir_all(path.join("exefs")).unwrap();fs::create_dir(path.join("romfs")).unwrap();
        let mut npdm=vec![0;0xc0];npdm[..4].copy_from_slice(b"META");npdm[0x70..0x74].copy_from_slice(&0x80u32.to_le_bytes());npdm[0x74..0x78].copy_from_slice(&0x40u32.to_le_bytes());npdm[0x80..0x84].copy_from_slice(b"ACI0");npdm[0x90..0x98].copy_from_slice(&0x01008F6008C5E000u64.to_le_bytes());fs::write(path.join("exefs/main.npdm"),npdm).unwrap();
        let mut nso=vec![0;256];nso[..4].copy_from_slice(b"NSO0");nso[0x40..0x60].fill(0x33);
        for name in ["main","rtld","sdk"]{fs::write(path.join("exefs").join(name),&nso).unwrap();}path
    }
    #[test]fn identity_from_metadata_and_all_modules(){
        let root=fixture();let game=inspect_directory(&root).unwrap();assert_eq!(game.title_id,"01008F6008C5E000");
        assert_eq!(inspect_directory(&root.join("exefs")).unwrap().content_path,game.content_path);
        fs::write(root.join("exefs/sdk"),b"NSO0altered").unwrap();assert_ne!(inspect_directory(&root).unwrap().code_sha256,game.code_sha256);
        fs::remove_dir_all(root).unwrap();
    }
    #[test]fn metadata_bounds_and_missing_romfs_fail_closed(){
        let root=fixture();let mut meta=fs::read(root.join("exefs/main.npdm")).unwrap();meta[0x70..0x74].copy_from_slice(&u32::MAX.to_le_bytes());fs::write(root.join("exefs/main.npdm"),meta).unwrap();assert!(inspect_directory(&root).is_err());fs::remove_dir_all(root).unwrap();
        let root=fixture();fs::remove_dir(root.join("romfs")).unwrap();assert!(inspect_directory(&root).is_err());fs::remove_dir_all(root).unwrap();
    }
    fn pfs(name:&str,data:&[u8])->Vec<u8>{
        let mut bytes=vec![0;40];bytes[..4].copy_from_slice(b"PFS0");bytes[4..8].copy_from_slice(&1u32.to_le_bytes());bytes[8..12].copy_from_slice(&(name.len()as u32+1).to_le_bytes());bytes[24..32].copy_from_slice(&(data.len()as u64).to_le_bytes());bytes.extend_from_slice(name.as_bytes());bytes.push(0);bytes.extend_from_slice(data);bytes
    }
    #[test]fn streaming_pfs_extract_and_truncation(){
        let root=fixture();let input=root.join("owned.nsp");let bytes=pfs("owned.nca",b"authored fixture");fs::write(&input,&bytes).unwrap();
        unpack_pfs0(&input,&root.join("out")).unwrap();assert_eq!(fs::read(root.join("out/owned.nca")).unwrap(),b"authored fixture");assert_eq!(fs::read(&input).unwrap(),bytes);
        fs::write(&input,&bytes[..bytes.len()-1]).unwrap();assert!(unpack_pfs0(&input,&root.join("bad")).is_err());
        fs::write(&input,pfs("../escape",b"x")).unwrap();assert!(unpack_pfs0(&input,&root.join("unsafe")).is_err());assert!(!root.join("escape").exists());fs::remove_dir_all(root).unwrap();
    }
    #[test]fn overlapping_pfs_entries_rejected(){
        let root=fixture();let input=root.join("overlap.nsp");let mut bytes=vec![0;69];bytes[..4].copy_from_slice(b"PFS0");bytes[4..8].copy_from_slice(&2u32.to_le_bytes());bytes[8..12].copy_from_slice(&4u32.to_le_bytes());bytes[24..32].copy_from_slice(&1u64.to_le_bytes());bytes[48..56].copy_from_slice(&1u64.to_le_bytes());bytes[56..60].copy_from_slice(&2u32.to_le_bytes());bytes[64..68].copy_from_slice(b"a\0b\0");fs::write(&input,bytes).unwrap();assert!(unpack_pfs0(&input,&root.join("out")).unwrap_err().contains("Overlapping"));fs::remove_dir_all(root).unwrap();
    }
    #[test]
    #[ignore="requires managed hactool"]
    fn managed_hactool_extracts_owned_pfs(){
        let root=fixture();let input=root.join("owned.nsp");let bytes=pfs("owned.txt",b"independent authored content");fs::write(&input,&bytes).unwrap();let output=root.join("hactool-out");fs::create_dir(&output).unwrap();
        let settings=Settings::default();extract(&settings,&input,&["--intype=pfs0".into(),format!("--pfs0dir={}",output.display())]).unwrap();assert_eq!(fs::read(output.join("owned.txt")).unwrap(),b"independent authored content");assert_eq!(fs::read(&input).unwrap(),bytes);fs::remove_dir_all(root).unwrap();
    }
    #[test]fn launch_is_not_moon_and_rejects_changed_modules(){
        let root=fixture();let game=inspect_directory(&root).unwrap();let settings=Settings{runtime:std::env::current_exe().unwrap().to_string_lossy().into_owned(),..Settings::default()};
        let plan=launch_plan(&game,&settings,&root).unwrap();assert_eq!(plan.arguments,vec!["--launch".to_string(),game.content_path.clone()]);assert!(!plan.environment.contains_key("POKEMOON_RENDERER"));assert_eq!(plan.environment["NEBBY_RUNTIME"],"nemo");
        fs::write(root.join("exefs/sdk"),b"NSO0modified").unwrap();assert!(launch_plan(&game,&settings,&root).is_err());fs::remove_dir_all(root).unwrap();
    }
    #[test]fn settings_roundtrip(){let mut settings=Settings::default();settings.pokopia_low_end=true;settings.pokopia_no_shadows=true;let bytes=serde_json::to_vec(&settings).unwrap();let restored:Settings=serde_json::from_slice(&bytes).unwrap();assert_eq!(settings.extractor,restored.extractor);assert!(restored.pokopia_low_end);assert!(restored.pokopia_no_shadows);assert!(!serde_json::from_str::<Settings>("{}").unwrap().pokopia_no_shadows);}
    #[test]fn controller_profiles_are_isolated_and_old_runtime_rejects_custom_bindings(){
        let root=fixture();let game=inspect_directory(&root).unwrap();
        let mut settings=Settings{runtime:std::env::current_exe().unwrap().to_string_lossy().into_owned(),..Settings::default()};
        let mut custom=nebby_core::controller::Settings::default();custom.bind("a","south");
        settings.controllers.insert("other-game".into(),custom.clone());
        assert!(launch_plan(&game,&settings,&root).unwrap().environment["NEBBY_CONTROLLER_BINDINGS"].contains("a=east"));
        settings.controllers.insert(game.title_id.clone(),custom);
        let restored:Settings=serde_json::from_slice(&serde_json::to_vec(&settings).unwrap()).unwrap();
        assert!(launch_plan(&game,&restored,&root).unwrap_err().contains("predates controller rebinding"));
        fs::remove_dir_all(root).unwrap();
    }
    #[test]#[ignore="requires built Nemo in NEBBY_TEST_NEMO"]
    fn controller_real_runtime_capability(){
        let root=fixture();let game=inspect_directory(&root).unwrap();
        let mut settings=Settings{runtime:std::env::var("NEBBY_TEST_NEMO").unwrap(),..Settings::default()};
        let mut custom=nebby_core::controller::Settings::default();custom.bind("a","south");settings.controllers.insert(game.title_id.clone(),custom);
        assert!(launch_plan(&game,&settings,&root).unwrap().environment["NEBBY_CONTROLLER_BINDINGS"].contains("a=south"));
        fs::remove_dir_all(root).unwrap();
    }
    #[test]fn native_mouse_mod_launch_and_persistence(){
        let root=fixture();let game=inspect_directory(&root).unwrap();
        let mut settings=Settings{runtime:std::env::current_exe().unwrap().to_string_lossy().into_owned(),..Settings::default()};
        settings.mouse_look=MouseLookSettings{enabled:true,sensitivity:0.004,invert_y:true};
        let saved=serde_json::to_vec(&settings).unwrap();let restored:Settings=serde_json::from_slice(&saved).unwrap();
        let plan=launch_plan(&game,&restored,&root).unwrap();
        assert_eq!(plan.environment["NEMO_VIOLET_CAMERA_PROBE_SET"],"native-mouse");
        assert_eq!(plan.environment["NEMO_MOUSE_RADIANS_PER_COUNT"],"0.004");
        assert_eq!(plan.environment["NEMO_MOUSE_INVERT_Y"],"1");
        assert_eq!(plan.environment["NEMO_VIOLET_MOUSE_REASON3_TEST"],"0");
        settings.mouse_look.enabled=false;
        let off=launch_plan(&game,&settings,&root).unwrap();
        assert!(!off.environment.contains_key("NEMO_VIOLET_CAMERA_PROBE"));
        assert!(off.unset_environment.contains(&"NEMO_VIOLET_CAMERA_PROBE".into()));
        let legacy:Settings=serde_json::from_str("{}").unwrap();assert!(!legacy.mouse_look.enabled);
        let mut other=off.clone();restored.mouse_look.apply("0100000000000000",&mut other).unwrap();
        assert!(!other.environment.contains_key("NEMO_VIOLET_CAMERA_PROBE"));
        let mut enabled=plan.clone();restored.mouse_look.apply("0100000000000000",&mut enabled).unwrap();
        assert!(!enabled.environment.contains_key("NEMO_VIOLET_CAMERA_PROBE"));
        let manifest:nebby_core::ModDescriptor=serde_json::from_str(include_str!("../../../mods/violet-native-mouse/mod.json")).unwrap();
        assert_eq!(manifest.titles,vec![game.title_id.clone()]);
        assert_eq!(manifest.environment["NEMO_VIOLET_MOUSE_REASON3_TEST"],"0");
        settings.mouse_look.enabled=true;settings.mouse_look.sensitivity=f64::NAN;
        assert!(launch_plan(&game,&settings,&root).is_err());
        fs::remove_dir_all(root).unwrap();
    }
    #[test]
    #[ignore="requires user-owned Switch dump"]
    fn local_violet_identity(){let root=std::env::var("NEBBY_SWITCH_INPUT").unwrap();let game=inspect_directory(Path::new(&root)).unwrap();assert_eq!(game.title_id,"01008F6008C5E000");assert_eq!(game.code_sha256.len(),64);}
}
