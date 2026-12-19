use nebby_core::*;
pub mod import;
pub mod recomp;
pub mod switch;
pub mod pokev;
pub mod nextendo;
pub mod local_wireless;
pub mod pokopia;
pub mod enhancements;
fn discover_app_root(executable:Option<&Path>,cwd:Option<&Path>)->Option<PathBuf>{
    if let Some(parent)=executable.and_then(Path::parent){
        for root in parent.ancestors(){
            if root.join("titles").is_dir(){return Some(root.to_path_buf());}
        }
    }
    if let Some(cwd)=cwd{
        for root in cwd.ancestors(){
            if root.join("titles").is_dir()&&root.join("Cargo.toml").is_file(){return Some(root.to_path_buf());}
        }
    }
    None
}
pub fn app_root()->PathBuf {
    fn normalized(path:PathBuf)->PathBuf{path.canonicalize().unwrap_or(path)}
    if let Some(path)=std::env::var_os("NEBBY_APP_ROOT"){return normalized(path.into());}
    let executable=std::env::current_exe().ok();
    let cwd=std::env::current_dir().ok();
    if let Some(root)=discover_app_root(executable.as_deref(),cwd.as_deref()){return normalized(root);}
    normalized(Path::new(env!("CARGO_MANIFEST_DIR")).join("../.."))
}
pub fn managed_tool(name:&str,development:&Path)->PathBuf {
    let override_name=if name=="zakuro"{"NEBBY_ZAKURO"}else{"NEBBY_3DSRECOMP"};
    if let Some(path)=std::env::var_os(override_name){return path.into();}
    let root=app_root();
    let binary=nebby_core::executable_path(name);
    let bundled=if name=="zakuro"{root.join("runtimes/zakuro").join(&binary)}else{root.join("tools/3dsrecomp").join(&binary)};
    if bundled.is_file(){bundled}else{development.join("tools/external").join(name).join("target/release").join(binary)}
}
pub fn log_tail(path:&Path)->String {
    use std::io::{Read,Seek,SeekFrom};
    let result=(||->std::io::Result<String>{let mut file=fs::File::open(path)?;let length=file.metadata()?.len();file.seek(SeekFrom::Start(length.saturating_sub(65536)))?;let mut bytes=Vec::new();file.take(65536).read_to_end(&mut bytes)?;Ok(String::from_utf8_lossy(&bytes).into_owned())})();
    result.unwrap_or_else(|_|"No log recorded yet.".into())
}
use std::{
    fs,
    path::{Path, PathBuf},
    process::{Child, Command, Stdio},
};
pub struct Desktop {
    pub root: PathBuf,
}

// Shared by the UI execution boundary and the standalone Pokopia CLI route.
pub(crate) fn prepare_runtime_libraries(command: &mut Command, plan: &CommandPlan) {
    if !plan.environment.get("NEBBY_RUNTIME").is_some_and(|v| v == "pokopia_static") { return; }
    let libraries = app_root().join("lib");
    command.env_remove("LD_LIBRARY_PATH");
    let mut paths = Vec::new();
    if let Some(parent) = Path::new(&plan.executable).parent() {
        let vendor = parent.join("lib"); if vendor.is_dir() && vendor != libraries { paths.push(vendor); }
        if let Some(grand) = parent.parent() {
            let vendor = grand.join("lib"); if vendor.is_dir() && vendor != libraries && !paths.contains(&vendor) { paths.push(vendor); }
        }
    }
    if let Some(existing) = std::env::var_os("LD_LIBRARY_PATH") {
        paths.extend(std::env::split_paths(&existing).filter(|p| *p != libraries));
    }
    if !paths.is_empty() { if let Ok(value) = std::env::join_paths(paths) { command.env("LD_LIBRARY_PATH", value); } }
}
impl Desktop {
    pub fn new(root: PathBuf) -> Result<Self, String> {
        for d in [
            "configs",
            "profiles",
            "builds",
            "shader-caches",
            "mods",
            "logs",
        ] {
            fs::create_dir_all(root.join(d)).map_err(|e| e.to_string())?;
        }
        let root = root.canonicalize().map_err(|e| e.to_string())?;
        Ok(Self { root })
    }
    pub fn load(&self) -> Result<Config, String> {
        let mut c: Config = serde_json::from_slice(&self.read("configs/settings.json")?)
            .map_err(|e| e.to_string())?;
        if let Ok(p) = Path::new(&c.workspace).canonicalize() {
            c.workspace = p.to_string_lossy().into_owned();
        } else if app_root().join("workspace/static-recomp-work/nativeization/remove-zakuro/moon-native/Cargo.toml").is_file(){
            c.workspace=default_workspace();
        }
        if std::env::var("NEBBY_PORTABLE").as_deref()==Ok("1"){
            c.workspace=default_workspace();
            c.relocate_default_save_root(self.root.join("profiles/alola/saves").to_string_lossy().into_owned());
        }
        Ok(c)
    }
    pub fn save(&self, c: &Config) -> Result<(), String> {
        self.write(
            "configs/settings.json",
            &serde_json::to_vec_pretty(c).map_err(|e| e.to_string())?,
        )
    }
    pub fn load_library(&self)->Result<nebby_core::library::Library,String> {
        let path=self.root.join("configs/library.json");
        if !path.exists(){return Ok(Default::default());}
        serde_json::from_slice(&fs::read(path).map_err(|e|e.to_string())?).map_err(|e|format!("Library metadata is invalid: {e}"))
    }
    pub fn save_library(&self,library:&nebby_core::library::Library)->Result<(),String> {
        self.write("configs/library.json",&serde_json::to_vec_pretty(library).map_err(|e|e.to_string())?)
    }
    /// Both frontends must resolve imported content before planning, checking,
    /// or building. Manifest input paths are development fallbacks only.
    pub fn resolve_titles(&self,config:&Config,titles:&mut[Title])->Result<nebby_core::library::Library,String>{
        let (library,issues)=self.resolve_titles_with_issues(config,titles)?;
        if let Some(error)=issues.into_values().next(){return Err(error);}
        Ok(library)
    }
    /// Library browsing must survive an incompatible import in another title.
    /// Invalid entries stay visible, but must not be launched or built by the UI.
    pub fn resolve_titles_with_issues(&self,config:&Config,titles:&mut[Title])->Result<(nebby_core::library::Library,std::collections::BTreeMap<String,String>),String>{
        let mut library=self.load_library()?;
        let mut changed=false;
        let mut issues=std::collections::BTreeMap::new();
        for title in titles {
            if let Some(game)=library.games.get(&title.id).cloned(){
                if game.title_id!=title.id{
                    issues.insert(title.id.clone(),format!("Library identity mismatch for {}",title.id));
                    continue;
                }
                let Some(policy)=nebby_core::library::catalog().into_iter().find(|entry|entry.title_id==title.id) else{
                    issues.insert(title.id.clone(),"Imported title has no compatibility policy".into());continue;
                };
                let game=if let Err(error)=policy.validate_import(&game){
                    // Older imports stored unknown labels and hashes of compressed code.
                    // Reinspect actual content; never infer compatibility from its filename.
                    match crate::import::inspect(Path::new(&game.content_path)){
                        Ok(mut refreshed) if policy.validate_import(&refreshed).is_ok()=>{
                            refreshed.last_played=game.last_played;
                            library.games.insert(title.id.clone(),refreshed.clone());changed=true;
                            refreshed
                        }
                        _=>{issues.insert(title.id.clone(),format!("{}: {error}. Re-import a supported dump.",title.name));continue;}
                    }
                }else{game};
                title.input=game.content_path;
            }else if let Ok(game)=crate::import::inspect(Path::new(&join(&config.workspace,&title.input))){
                if game.title_id!=title.id{continue;}
                title.input=game.content_path.clone();
                library.games.insert(game.title_id.clone(),game);changed=true;
            }
        }
        if changed{self.save_library(&library)?;}
        Ok((library,issues))
    }
    pub fn install_mod(&self, path: &Path) -> Result<ModDescriptor, String> {
        let m: ModDescriptor = serde_json::from_slice(&fs::read(path).map_err(|e| e.to_string())?)
            .map_err(|e| e.to_string())?;
        if m.id.is_empty()
            || !m.id.bytes().all(|b| b.is_ascii_alphanumeric() || b == b'-')
            || !m.available
            || m.environment.is_empty()
        {
            return Err(
                "Installed mod needs a safe id, available=true and real environment bindings"
                    .into(),
            );
        }
        let bytes = self
            .read("mods/installed.json")
            .unwrap_or_else(|_| b"[]".to_vec());
        let mut mods: Vec<ModDescriptor> =
            serde_json::from_slice(&bytes).map_err(|e| e.to_string())?;
        mods.retain(|old| old.id != m.id);
        mods.push(m.clone());
        self.write(
            "mods/installed.json",
            &serde_json::to_vec_pretty(&mods).map_err(|e| e.to_string())?,
        )?;
        Ok(m)
    }
    pub fn command(&self, p: &CommandPlan, kind: &str) -> Result<Child, String> {
        let mut enhanced = p.clone();
        if kind == "launch" {
            let settings = self.load().map(|c| c.global_enhancements).unwrap_or_default();
            let notes = enhancements::apply(&mut enhanced, &settings, &enhancements::detect());
            self.write("logs/enhancements.log", notes.join("\n").as_bytes())?;
        }
        let p = &enhanced;
        if kind=="launch" && p.environment.get("NEBBY_PRESENCE_ENABLED").is_some_and(|v|v=="1") {
            let output=Command::new(&p.executable).arg("--capabilities").output().map_err(|e|format!("Cannot check presence runtime: {e}"))?;
            if !output.status.success() || !String::from_utf8_lossy(&output.stdout).lines().any(|line|line=="presence=true") || !String::from_utf8_lossy(&output.stdout).lines().any(|line|line=="presence_protocol=2") {
                return Err("Multiplayer presence requires Build / Update Recomp before launch.".into());
            }
        }

        if kind=="launch" && p.environment.get("NEBBY_TRAINER_ENABLED").is_some_and(|v|v=="1") {
            let output=Command::new(&p.executable).arg("--capabilities").output().map_err(|e|format!("Cannot check trainer runtime: {e}"))?;
            if !output.status.success() || !String::from_utf8_lossy(&output.stdout).lines().any(|line|line=="trainer=true") {
                return Err("Trainer requires Build / Update Recomp before launch.".into());
            }
        }


        if kind=="launch"&&p.environment.get("NEBBY_CONTROLLER_CUSTOM").is_some_and(|v|v=="1")&&
            !p.environment.get("NEBBY_RUNTIME").is_some_and(|v|v=="pokev"){
            let output=Command::new(&p.executable).arg("--capabilities").output().map_err(|e|format!("Cannot check controller runtime: {e}"))?;
            if !output.status.success()||!String::from_utf8_lossy(&output.stdout).lines().any(|line|line=="controller_rebinding=true"){
                return Err("Controller rebinding needs an updated native build. Build / Update Recomp, or reset controller defaults.".into());
            }
        }
        if kind=="launch" && p.environment.get("NEBBY_SCENE_ASPECT").is_some_and(|v|v=="16:9") {
            let output=Command::new(&p.executable).arg("--capabilities").output().map_err(|e|format!("Cannot check widescreen runtime: {e}"))?;
            if !output.status.success() || !String::from_utf8_lossy(&output.stdout).lines().any(|line|line=="scene_projection=true") {
                return Err("Widescreen needs an updated native build. Choose Build / Update Recomp first.".into());
            }
        }
        if kind=="launch"&&p.environment.get("NEBBY_RUNTIME").is_some_and(|v|v=="pokev"){switch::ensure_single_instance()?;}
        if kind=="launch" && p.environment.get("NEBBY_MODERN_CAMERA_FOLLOW_PROBE").is_some_and(|v|v=="1") {
            let output=Command::new(&p.executable).arg("--capabilities").output().map_err(|e|format!("Cannot check Modern Camera runtime: {e}"))?;
            if !output.status.success() || !String::from_utf8_lossy(&output.stdout).lines().any(|line|line=="modern_camera=true") {
                return Err("Modern Camera needs a camera-enabled native build. Build / Update Recomp first.".into());
            }
            if p.environment.contains_key("NEBBY_MODERN_CAMERA_INVERT_X") &&
                !String::from_utf8_lossy(&output.stdout).lines().any(|line|line=="modern_camera_axes=true") {
                return Err("This camera build predates axis inversion controls. Build / Update Recomp once to enable Invert X/Y.".into());
            }
        }
        self.write(
            &format!("builds/{kind}-plan.json"),
            &serde_json::to_vec_pretty(p).map_err(|e| e.to_string())?,
        )?;
        let log = fs::OpenOptions::new()
            .create(true)
            .append(true)
            .open(self.root.join(format!("logs/{kind}.log")))
            .map_err(|e| e.to_string())?;
        if kind == "launch" {
            use std::io::Write;
            if let Ok(notes) = fs::read_to_string(self.root.join("logs/enhancements.log")) {
                writeln!(&log, "Nebby global graphics:\n{notes}").map_err(|e| e.to_string())?;
            }
        }
        let supervised = if kind == "launch" { enhancements::supervised_plan(p, &self.root)? } else { p.clone() };
        if let Some(reason) = supervised.environment.get("NEBBY_GRAPHICS_FALLBACK_REASON") {
            use std::io::Write;
            writeln!(&log, "Nebby graphics: {reason}; launching normally without FG.").map_err(|e| e.to_string())?;
        }
        let mut command = Command::new(&supervised.executable);
        for key in &supervised.unset_environment {
            command.env_remove(key);
        }
        command
            .args(&supervised.arguments)
            .envs(&supervised.environment)
            .current_dir(&supervised.working_directory)
            .stdin(Stdio::null())
            .stdout(log.try_clone().map_err(|e| e.to_string())?)
            .stderr(log)
            ;
        let libraries=app_root().join("lib");
        if kind == "build" {
            // Build tools (cmake, cargo, rustc, gcc) link against the system
            // OpenSSL in /usr/lib. Inheriting the bundled runtime lib/ (old
            // OpenSSL 3.0 with only OPENSSL_3.0.x symbols) via LD_LIBRARY_PATH
            // makes system cmake abort with:
            //   libcrypto.so.3: version `OPENSSL_3.3.0/3.4.0/3.6.0' not found
            // so builds must run with a sanitized library path.
            command.env_remove("LD_LIBRARY_PATH");
            if let Some(existing) = std::env::var_os("LD_LIBRARY_PATH") {
                let kept: Vec<PathBuf> = std::env::split_paths(&existing)
                    .filter(|p| *p != libraries)
                    .collect();
                if !kept.is_empty() {
                    if let Ok(value) = std::env::join_paths(kept) {
                        command.env("LD_LIBRARY_PATH", value);
                    }
                }
            }
        } else if p.environment.get("NEBBY_RUNTIME").is_some_and(|v|v=="pokopia_static") {
            prepare_runtime_libraries(&mut command, p);
        } else if p.environment.get("NEBBY_RUNTIME").is_some_and(|v|v=="pokev") {
            // The embedded Switch runtime is now linked into Nebby's Tauri
            // binary, which depends on the system WebKit/GStreamer stack.
            // Nebby's bundled lib/ carries an older libmpg123 that breaks
            // libopenmpt with `mpg123_open_handle64`; never inject it here.
            command.env_remove("LD_LIBRARY_PATH");
        } else if libraries.is_dir(){
            let mut paths=vec![libraries];
            let library_path=if cfg!(windows){"PATH"}else{"LD_LIBRARY_PATH"};
            if let Some(existing)=std::env::var_os(library_path){paths.extend(std::env::split_paths(&existing));}
            if let Ok(value)=std::env::join_paths(paths){command.env(library_path,value);}
        }
        command.spawn()
            .map_err(|e| e.to_string())
    }
    pub fn verify(&self, c: &Config, t: &Title) -> Vec<(String, bool)> {
        let runtime_ready = self.existing_build_available(c, t);
        let mut checks: Vec<(String, bool)> = [("Game data",t.input.as_str()),("Build project",t.build_manifest.as_str()),("Native filesystem library",nebby_core::native_filesystem_library(t)),("Renderer library",nebby_core::native_renderer_library(t)),("Native GSP library",nebby_core::native_service_library(t))].into_iter().map(|(n,p)|(n.into(),Path::new(&join(&c.workspace,p)).is_file())).collect();
        checks.insert(1, ("Native runtime build (includes audio and input)".into(), runtime_ready));
        checks
    }
    pub fn native_build_state(&self,c:&Config,t:&Title)->nebby_core::library::BuildState{
        use nebby_core::library::BuildState;
        if !Path::new(&join(&c.workspace,&t.input)).is_file(){return BuildState::NotImported;}
        if t.native_profile.is_some()&&[nebby_core::native_renderer_library(t),nebby_core::native_service_library(t),nebby_core::native_filesystem_library(t)].iter().any(|p|!Path::new(&join(&c.workspace,p)).is_file()){
            return BuildState::NeedsBuild;
        }
        if let Ok(error)=fs::read_to_string(self.root.join("builds").join(&t.id).join("build-error.txt")){
            if !error.trim().is_empty(){return BuildState::Failed(error);}
        }
        let executable=PathBuf::from(nebby_core::runtime_executable(c,t));
        let Ok(built)=executable.metadata().and_then(|m|m.modified()) else{return BuildState::NeedsBuild;};
        if crate::recomp::recorded_build_outdated(&self.root.join("builds").join(&t.id)){return BuildState::Outdated;}
        let source=PathBuf::from(join(&c.workspace,&t.build_manifest));
        // Unmanaged baselines have no dependency record. Inspect only the
        // owning package and genuinely shared bootstrap/runtime, not sibling
        // build caches or unrelated title projects.
        let mut roots=vec![source.parent().unwrap_or(&source).to_owned()];
        for relative in ["static-recomp-work/nativeization/remove-zakuro/runtime","static-recomp-work/nativeization/remove-zakuro/moon-native"]{roots.push(PathBuf::from(join(&c.workspace,relative)));}
        if roots.iter().any(|root|crate::recomp::project_sources_newer(root,built)){BuildState::Outdated}else{BuildState::Ready}
    }
    /// Updates and failed replacement builds do not invalidate the previous
    /// executable. Capability/identity checks still run at launch.
    pub fn existing_build_available(&self,c:&Config,t:&Title)->bool{
        if !Path::new(&join(&c.workspace,&t.input)).is_file()
            || !Path::new(&nebby_core::runtime_executable(c,t)).is_file(){return false;}
        t.native_profile.is_none() || [nebby_core::native_renderer_library(t),
            nebby_core::native_service_library(t),nebby_core::native_filesystem_library(t)]
            .iter().all(|p|Path::new(&join(&c.workspace,p)).is_file())
    }
    pub fn open_folder(&self, path: &Path) -> Result<(), String> {
        fs::create_dir_all(path).map_err(|e| e.to_string())?;
        Command::new(if cfg!(windows) {
            "explorer.exe"
        } else if cfg!(target_os = "macos") {
            "open"
        } else {
            "xdg-open"
        })
        .arg(path)
        .spawn()
        .map(|_| ())
        .map_err(|e| e.to_string())
    }
}
impl Storage for Desktop {
    fn read(&self, key: &str) -> Result<Vec<u8>, String> {
        if key.contains("..") || Path::new(key).is_absolute() {
            return Err("Invalid storage key".into());
        }
        fs::read(self.root.join(key)).map_err(|e| e.to_string())
    }
    fn write(&self, key: &str, bytes: &[u8]) -> Result<(), String> {
        if key.contains("..") || Path::new(key).is_absolute() {
            return Err("Invalid storage key".into());
        }
        let p = self.root.join(key);
        let temp = p.with_extension("json.tmp");
        let mut f = fs::File::create(&temp).map_err(|e| e.to_string())?;
        use std::io::Write;
        f.write_all(bytes)
            .and_then(|_| f.sync_all())
            .map_err(|e| e.to_string())?;
        fs::rename(temp, p).map_err(|e| e.to_string())
    }
}
impl Launcher for Desktop {
    type Handle = Child;
    fn launch(&self, p: &CommandPlan) -> Result<Child, String> {
        self.command(p, "launch")
    }
}
impl Builder for Desktop {
    type Handle = Child;
    fn build(&self, p: &CommandPlan) -> Result<Child, String> {
        self.command(p, "build")
    }
}
pub fn default_root() -> PathBuf {
    std::env::var_os("NEBBY_DATA_DIR")
        .map(PathBuf::from)
        .unwrap_or_else(|| app_root().join("data"))
}
pub fn default_workspace() -> String {
    std::env::var("POKEMOON_WORKSPACE").unwrap_or_else(|_| {
        let root=app_root();
        let packaged=root.join("workspace");
        let development=root.join("../pokemonMoondecomp");
        let selected=if packaged.is_dir()||!development.is_dir(){packaged}else{development};
        selected.canonicalize().unwrap_or(selected).to_string_lossy().into_owned()
    })
}
pub fn manifests() -> Result<(Vec<Title>, Vec<ModDescriptor>), String> {
    let root = app_root();
    let mut titles = Vec::new();
    for e in fs::read_dir(root.join("titles")).map_err(|e| e.to_string())? {
        let p = e.map_err(|e| e.to_string())?.path();
        if p.extension().is_some_and(|x| x == "json") {
            titles.push(
                serde_json::from_slice(&fs::read(p).map_err(|e| e.to_string())?)
                    .map_err(|e| e.to_string())?,
            );
        }
    }
    let mut mods: Vec<ModDescriptor> = serde_json::from_slice(
        &fs::read(root.join("mods/catalog.json")).map_err(|e| e.to_string())?,
    )
    .map_err(|e| e.to_string())?;
    for entry in fs::read_dir(root.join("mods")).map_err(|e| e.to_string())? {
        let path = entry.map_err(|e| e.to_string())?.path().join("mod.json");
        if path.is_file() {
            let m: ModDescriptor =
                serde_json::from_slice(&fs::read(path).map_err(|e| e.to_string())?)
                    .map_err(|e| e.to_string())?;
            mods.retain(|old| old.id != m.id);
            mods.push(m);
        }
    }
    let installed = default_root().join("mods/installed.json");
    if installed.exists() {
        let extras: Vec<ModDescriptor> =
            serde_json::from_slice(&fs::read(installed).map_err(|e| e.to_string())?)
                .map_err(|e| e.to_string())?;
        for m in extras {
            mods.retain(|old| old.id != m.id);
            mods.push(m);
        }
    }
    titles.sort_by(|a: &Title, b: &Title| a.name.cmp(&b.name));
    if titles.is_empty() {
        return Err("No title manifests found".into());
    }
    Ok((titles, mods))
}

#[cfg(test)]
mod tests {
    #[test]
    fn external_wrapper_does_not_pick_nebbys_bundled_libraries_as_vendor() {
        let mut command=std::process::Command::new("/usr/bin/true");
        let p=nebby_core::CommandPlan { executable:super::app_root().join("scripts/launch-pokopia-intel.sh").to_string_lossy().into_owned(),
            arguments:vec![], environment:[("NEBBY_RUNTIME".into(),"pokopia_static".into())].into(), unset_environment:vec![], working_directory:".".into() };
        super::prepare_runtime_libraries(&mut command,&p);
        for (key,value) in command.get_envs() {
            if key=="LD_LIBRARY_PATH" { if let Some(value)=value {
                assert!(std::env::split_paths(value).all(|p|p!=super::app_root().join("lib")));
            } }
        }
    }
    #[test]
    fn alpha_readiness_requires_its_own_sdk_libraries(){
        use super::*;
        let title:Title=serde_json::from_str(include_str!("../../../titles/alpha-sapphire.json")).unwrap();
        let moon:Title=serde_json::from_str(include_str!("../../../titles/moon.json")).unwrap();
        let root=std::env::temp_dir().join(format!("nebby-alpha-ready-{}-{}",std::process::id(),std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).unwrap().as_nanos()));
        let desktop=Desktop::new(root.clone()).unwrap();
        let workspace=root.join("sdk");
        let config=Config::new(&title,workspace.to_string_lossy().into_owned(),root.join("saves").to_string_lossy().into_owned());
        let file=|relative:&str|{let p=workspace.join(relative);fs::create_dir_all(p.parent().unwrap()).unwrap();fs::write(p,b"fixture only").unwrap();};
        let executable=nebby_core::executable_path(&title.executable);
        for relative in [&*title.input,executable.as_str(),nebby_core::native_renderer_library(&moon),nebby_core::native_service_library(&moon),nebby_core::native_filesystem_library(&moon)]{file(relative);}
        assert_eq!(desktop.native_build_state(&config,&title),nebby_core::library::BuildState::NeedsBuild);
        assert!(!desktop.existing_build_available(&config,&title));
        assert!(desktop.verify(&config,&title).iter().any(|(name,ready)|name=="Renderer library"&&!ready));
        file(nebby_core::native_renderer_library(&title));file(nebby_core::native_service_library(&title));file(nebby_core::native_filesystem_library(&title));
        assert_eq!(desktop.native_build_state(&config,&title),nebby_core::library::BuildState::Ready);
        assert!(desktop.existing_build_available(&config,&title));
        let errors=desktop.root.join("builds").join(&title.id);
        fs::create_dir_all(&errors).unwrap();
        fs::write(errors.join("build-error.txt"),"replacement build cancelled").unwrap();
        assert!(matches!(desktop.native_build_state(&config,&title),nebby_core::library::BuildState::Failed(_)));
        assert!(desktop.existing_build_available(&config,&title));
        assert!(desktop.verify(&config,&title).iter().find(|(name,_)|name=="Native runtime build (includes audio and input)").unwrap().1);
        fs::remove_dir_all(root).unwrap();
    }
    #[test]
    fn installed_resources_win_over_another_checkout_cwd(){
        let unique=std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).unwrap().as_nanos();
        let temporary=std::env::temp_dir().join(format!("nebby-roots-{}-{unique}",std::process::id()));
        let bundle=temporary.join("bundle");let other=temporary.join("other-checkout");
        std::fs::create_dir_all(bundle.join("titles")).unwrap();
        std::fs::create_dir_all(other.join("titles")).unwrap();
        std::fs::write(other.join("Cargo.toml"),b"fixture").unwrap();
        assert_eq!(super::discover_app_root(Some(&bundle.join("nebby-ui")),Some(&other)),Some(bundle));
        std::fs::remove_dir_all(temporary).unwrap();
    }
    use super::*;
    #[test]
    fn bundled_single_screen_mod_is_enableable(){
        let (_,mods)=manifests().unwrap();
        let single=mods.iter().find(|m|m.id=="single-screen").unwrap();
        assert!(single.available&&single.platforms.iter().any(|p|p=="desktop"));
        assert_eq!(single.environment["NEBBY_BATTLE_HUD"],"1");
        assert_eq!(single.environment["NEBBY_MOD_SINGLE_SCREEN"],"1");
    }
    #[test]
    fn missing_workspace_recovers_bundled_sdk() {
        let root=std::env::temp_dir().join(format!("nebby-sdk-recovery-{}",std::process::id()));
        let desktop=Desktop::new(root.clone()).unwrap();
        let (titles,_)=manifests().unwrap();
        let mut settings=Config::new(&titles[0],root.join("missing-sdk").to_string_lossy().into_owned(),root.join("saves").to_string_lossy().into_owned());
        let key=modern_camera::profile_key(&titles[0].id,&settings.profile);
        let mut camera=modern_camera::Settings::default();camera.distance=350.;camera.recenter_key="F8".into();
        settings.modern_camera.insert(key.clone(),camera);
        desktop.save(&settings).unwrap();
        let loaded=desktop.load().unwrap();
        assert_eq!(loaded.modern_camera[&key].distance,350.);
        assert_eq!(loaded.modern_camera[&key].recenter_key,"F8");
        assert_eq!(loaded.workspace,default_workspace());
        assert!(Path::new(&loaded.workspace).join("static-recomp-work/nativeization/remove-zakuro/moon-native/Cargo.toml").is_file());
        assert!(!app_root().to_string_lossy().contains("/../"));
        std::fs::remove_dir_all(root).unwrap();
    }
    #[test]
    fn storage_roundtrip_and_escape_rejection() {
        let root = std::env::temp_dir().join(format!(
            "nebby-test-{}-{}",
            std::process::id(),
            std::time::SystemTime::now()
                .duration_since(std::time::UNIX_EPOCH)
                .unwrap()
                .as_nanos()
        ));
        let d = Desktop::new(root.clone()).unwrap();
        d.write("configs/test.json", b"hello").unwrap();
        assert_eq!(d.read("configs/test.json").unwrap(), b"hello");
        assert!(d.write("../escape", b"bad").is_err());
        assert!(d.read("/absolute").is_err());
        std::fs::remove_dir_all(root).unwrap();
    }
    #[test]
    fn process_failure_is_reported() {
        let d = Desktop::new(
            std::env::temp_dir().join(format!("nebby-process-test-{}", std::process::id())),
        )
        .unwrap();
        let p = CommandPlan {
            unset_environment: vec![],
            executable: "/nonexistent/nebby-test-program".into(),
            arguments: vec![],
            environment: Default::default(),
            working_directory: "/".into(),
        };
        assert!(d.launch(&p).is_err());
        std::fs::remove_dir_all(d.root).unwrap();
    }
    #[test]
    fn custom_controller_bindings_reject_old_native_runtime(){
        let root=std::env::temp_dir().join(format!("nebby-controller-cap-{}",std::process::id()));
        let d=Desktop::new(root.clone()).unwrap();
        let p=CommandPlan{executable:std::env::current_exe().unwrap().to_string_lossy().into_owned(),arguments:vec![],
            environment:std::collections::BTreeMap::from([("NEBBY_CONTROLLER_CUSTOM".into(),"1".into())]),unset_environment:vec![],working_directory:root.to_string_lossy().into_owned()};
        assert!(d.command(&p,"launch").unwrap_err().contains("Controller rebinding needs an updated"));
        std::fs::remove_dir_all(root).unwrap();
    }
    #[test]
    fn imported_mod_is_persistent() {
        let d = Desktop::new(
            std::env::temp_dir().join(format!("nebby-mod-test-{}", std::process::id())),
        )
        .unwrap();
        let source = d.root.join("mods/source.json");
        let m = ModDescriptor {
            id: "trace-test".into(),
            name: "Trace".into(),
            description: "Diagnostics".into(),
            titles: vec!["0004000000175E00".into()],
            platforms: vec!["desktop".into()],
            available: true,
            required_features: vec![],
            revisions: vec![],
            conflicts: vec![],
            environment: std::collections::BTreeMap::from([("RUST_LOG".into(), "debug".into())]),
            content_image: None,
        };
        std::fs::write(&source, serde_json::to_vec(&m).unwrap()).unwrap();
        assert_eq!(d.install_mod(&source).unwrap().id, m.id);
        let saved: Vec<ModDescriptor> =
            serde_json::from_slice(&d.read("mods/installed.json").unwrap()).unwrap();
        assert_eq!(saved[0].environment["RUST_LOG"], "debug");
        std::fs::remove_dir_all(d.root).unwrap();
    }
}
