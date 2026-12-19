//! Platform-neutral manifests, profile state and execution plans. No process/filesystem APIs.
use serde::{Deserialize, Serialize};
use std::collections::BTreeMap;
pub mod library;
pub mod modern_camera;
pub mod trainer;
pub mod presence;

pub mod controller;
pub mod enhancements;

#[derive(Clone, Debug, Serialize, Deserialize)]
pub struct Feature {
    pub id: String,
    pub name: String,
    pub description: String,
    pub available: bool,
    pub configurable: bool,
    pub default: bool,
}
#[derive(Clone, Debug, Serialize, Deserialize)]
pub struct ModDescriptor {
    pub id: String,
    pub name: String,
    pub description: String,
    pub titles: Vec<String>,
    pub platforms: Vec<String>,
    pub available: bool,
    #[serde(default)]
    pub environment: BTreeMap<String, String>,
    /// Optional replacement content image for asset-only mods. It is used as
    /// the native runtime's image argument without changing the library entry.
    #[serde(default)]
    pub content_image: Option<String>,
    #[serde(default)]
    pub required_features: Vec<String>,
    #[serde(default)]
    pub revisions: Vec<String>,
    #[serde(default)]
    pub conflicts: Vec<String>,
}
#[derive(Clone, Debug, Serialize, Deserialize)]
pub struct Title {
    pub id: String,
    pub name: String,
    pub region: String,
    pub revision: String,
    pub executable: String,
    pub input: String,
    pub build_manifest: String,
    #[serde(default)]
    pub native_profile: Option<String>,
    pub features: Vec<Feature>,
}
#[derive(Clone, Debug, Serialize, Deserialize)]
pub struct Config {
    pub version: u32,
    pub workspace: String,
    pub title: String,
    pub profile: String,
    pub save_root: String,
    pub features: BTreeMap<String, bool>,
    pub mods: BTreeMap<String, bool>,
    #[serde(default)]
    pub graphics: GraphicsSettings,
    #[serde(default)]
    pub global_enhancements: enhancements::Settings,
    #[serde(default)]
    pub keybinds: BTreeMap<String,BTreeMap<String,String>>,
    #[serde(default)]
    pub controllers:BTreeMap<String,controller::Settings>,
    #[serde(default)]
    pub modern_camera: BTreeMap<String,modern_camera::Settings>,
    #[serde(default)]
    pub trainer: BTreeMap<String,trainer::Settings>,
    #[serde(default)]
    pub presence: BTreeMap<String,presence::Settings>,
    #[serde(default)]
    pub runtime_executables: BTreeMap<String,String>,
    #[serde(default)]
    pub per_title: BTreeMap<String,TitleSettings>,
    #[serde(default)]
    pub default_save_root: Option<String>,
}
#[derive(Clone, Debug, Serialize, Deserialize)]
pub struct TitleSettings {
    pub profile:String,
    pub save_root:String,
    pub features:BTreeMap<String,bool>,
    pub mods:BTreeMap<String,bool>,
    pub graphics:GraphicsSettings,
}
#[derive(Clone, Debug, Serialize, Deserialize)]
#[serde(default)]
pub struct GraphicsSettings {
    pub render_scale: u32,
    pub window_width: u32,
    pub window_height: u32,
}
impl Default for GraphicsSettings {
    fn default()->Self{Self{render_scale:1,window_width:1280,window_height:720}}
}
impl Config {
    pub fn new(title: &Title, workspace: String, save_root: String) -> Self {
        let default_save_root=Some(save_root.clone());
        Self {
            version: 1,
            workspace,
            title: title.id.clone(),
            profile: "Alola".into(),
            save_root,
            features: title
                .features
                .iter()
                .map(|f| (f.id.clone(), f.default))
                .collect(),
            mods: BTreeMap::new(),
            graphics: GraphicsSettings::default(),
            global_enhancements: enhancements::Settings::default(),
            keybinds:BTreeMap::new(),
            controllers:BTreeMap::new(),
            modern_camera:BTreeMap::new(),
            trainer:BTreeMap::new(),
            presence:BTreeMap::new(),
            runtime_executables:BTreeMap::new(),
            per_title:BTreeMap::new(),
            default_save_root,
        }
    }
    pub fn enabled(&self, id: &str) -> bool {
        self.features.get(id).copied().unwrap_or(false)
    }
    /// Top-level fields remain the selected title's editable settings. Old
    /// configs migrate lazily: shared legacy settings belong only to that
    /// selected title, never to every game supporting the same mod ID.
    pub fn select_title(&mut self,title:&Title){
        if self.title==title.id{return;}
        let default_root=self.default_save_root.get_or_insert_with(||self.save_root.clone()).clone();
        self.per_title.insert(self.title.clone(),TitleSettings{
            profile:self.profile.clone(),save_root:self.save_root.clone(),
            features:self.features.clone(),mods:self.mods.clone(),graphics:self.graphics.clone(),
        });
        let settings=self.per_title.get(&title.id).cloned().unwrap_or_else(||TitleSettings{
            profile:"Alola".into(),save_root:default_root,
            features:title.features.iter().map(|f|(f.id.clone(),f.default)).collect(),
            mods:BTreeMap::new(),graphics:GraphicsSettings::default(),
        });
        self.title=title.id.clone();self.profile=settings.profile;self.save_root=settings.save_root;
        self.features=settings.features;self.mods=settings.mods;self.graphics=settings.graphics;
    }
    pub fn for_title(&self,title:&Title)->Self{
        let mut config=self.clone();config.select_title(title);config
    }
    pub fn relocate_default_save_root(&mut self,new_root:String){
        let old_root=self.default_save_root.as_ref().unwrap_or(&self.save_root).clone();
        if self.save_root==old_root{self.save_root=new_root.clone();}
        for settings in self.per_title.values_mut(){
            if settings.save_root==old_root{settings.save_root=new_root.clone();}
        }
        self.default_save_root=Some(new_root);
    }
}
#[derive(Clone, Debug, Serialize, Deserialize)]
pub struct CommandPlan {
    pub executable: String,
    pub arguments: Vec<String>,
    pub environment: BTreeMap<String, String>,
    #[serde(default)]
    pub unset_environment: Vec<String>,
    pub working_directory: String,
}
pub trait Storage {
    fn read(&self, key: &str) -> Result<Vec<u8>, String>;
    fn write(&self, key: &str, bytes: &[u8]) -> Result<(), String>;
}
pub trait Launcher {
    type Handle;
    fn launch(&self, plan: &CommandPlan) -> Result<Self::Handle, String>;
}
pub trait Builder {
    type Handle;
    fn build(&self, plan: &CommandPlan) -> Result<Self::Handle, String>;
}
pub fn join(root: &str, relative: &str) -> String {
    if relative.starts_with('/')||std::path::Path::new(relative).is_absolute() {return relative.into();}
    format!(
        "{}/{}",
        root.trim_end_matches('/'),
        relative.trim_start_matches('/')
    )
}
pub fn native_renderer_library(t:&Title)->&'static str{
    if cfg!(windows){return if t.id=="000400000011C500"{"static-recomp-work/alpha-sapphire/renderer-build/alpha_shared_pica.dll"}else{"static-recomp-work/native-renderer/build-wide/moon_triaevum_frontend_native.dll"};}
    if t.id=="000400000011C500"{"static-recomp-work/alpha-sapphire/renderer-build/libalpha_shared_pica.so"}
    else{"static-recomp-work/native-renderer/build-wide/libmoon_triaevum_frontend_native.so"}
}
pub fn native_service_library(t:&Title)->&'static str{
    if cfg!(windows){return if t.id=="000400000011C500"{"static-recomp-work/alpha-sapphire/services-build/ctr_native_gsp.dll"}else{"static-recomp-work/nativeization/stage1-gsp/build/ctr_native_gsp.dll"};}
    if t.id=="000400000011C500"{"static-recomp-work/alpha-sapphire/services-build/libctr_native_gsp.so"}
    else{"static-recomp-work/nativeization/stage1-gsp/build/libctr_native_gsp.so"}
}
pub fn native_filesystem_library(t:&Title)->&'static str{
    if cfg!(windows){return if t.id=="000400000011C500"{"static-recomp-work/alpha-sapphire/filesystem-build/ctr_native_filesystem.dll"}else{"static-recomp-work/native-filesystem/build-bridge/ctr_native_filesystem.dll"};}
    if t.id=="000400000011C500"{"static-recomp-work/alpha-sapphire/filesystem-build/libctr_native_filesystem.so"}
    else{"static-recomp-work/native-filesystem/build-bridge/libctr_native_filesystem.so"}
}
pub fn runtime_executable(c:&Config,t:&Title)->String{
    let path=join(&c.workspace,c.runtime_executables.get(&t.id).unwrap_or(&t.executable));
    executable_path(&path)
}
pub fn executable_path(path:&str)->String{
    if cfg!(windows)&&!path.to_ascii_lowercase().ends_with(".exe"){format!("{path}.exe")}else{path.into()}
}
pub fn shared_library_filename(stem:&str)->String{
    if cfg!(windows){format!("{stem}.dll")}else{format!("lib{stem}.so")}
}
pub fn launch_plan(c: &Config, t: &Title, mods: &[ModDescriptor]) -> Result<CommandPlan, String> {
    let scoped=c.for_title(t);
    let c=&scoped;
    if c.version != 1 {
        return Err("Unsupported config version".into());
    }
    for f in &t.features {
        if c.enabled(&f.id) && !f.available {
            return Err(format!("{} is not implemented", f.name));
        }
        if !f.configurable && c.enabled(&f.id) != f.default {
            return Err(format!("{} is required by this build", f.name));
        }
    }
    let mut env = BTreeMap::from([
        (
            "POKEMOON_RENDERER".into(),
            if c.enabled("renderer") {
                "triaevum"
            } else {
                "zakuro"
            }
            .into(),
        ),
        (
            "POKEMOON_FILESYSTEM".into(),
            if c.enabled("filesystem") {
                "native-strict"
            } else {
                "zakuro"
            }
            .into(),
        ),
        ("POKEMOON_NATIVE_FS_ROOT".into(), c.save_root.clone()),
        (
            "POKEMOON_NATIVE_FS_LIB".into(),
            join(
                &c.workspace,
                native_filesystem_library(t),
            ),
        ),
        (
            "POKEMOON_TRIAEVUM_FRONTEND_LIB".into(),
            join(
                &c.workspace,
                native_renderer_library(t),
            ),
        ),
        ("ZAKURO_HID_GAMEPLAY_BYPASS".into(), "1".into()),
        ("OOT3D_GRAPHICS_VULKAN_ADAPTER".into(), "0".into()),
        ("OOT3D_GRAPHICS_PICA_DYNAMIC_RENDERING".into(), "0".into()),
        // Two distinct scanout switches: the runtime one selects the legacy
        // scanout copy, and the pass one skips the NRI scanout pass entirely.
        // Both are needed on Intel Haswell: NRI scanout hangs the render engine.
        ("TRIAEVUM_NRI_SCANOUT".into(), "0".into()),
        ("OOT3D_GRAPHICS_NRI_SCANOUT".into(), "0".into()),
        ("TRIAEVUM_DUAL_SCREEN_SCANOUT".into(), "1".into()),
        // Remote desktops may coalesce down/up between guest menu samples.
        ("NEBBY_REMOTE_INPUT".into(), "1".into()),
    ]);
    let bindings=c.keybinds.get(&t.id).cloned().unwrap_or_else(default_keybinds);
    if bindings.keys().any(|action|!default_keybinds().contains_key(action))||bindings.values().any(|key|!keyboard_keys().contains(&key.as_str())){return Err("Invalid keyboard binding".into());}
    env.insert("NEBBY_KEYBINDS".into(),bindings.iter().map(|(action,key)|format!("{action}={key}")).collect::<Vec<_>>().join(";"));
    for (id, enabled) in &c.mods {
        if !enabled {
            continue;
        }
        let m = mods
            .iter()
            .find(|m| &m.id == id)
            .ok_or_else(|| format!("Unknown mod: {id}"))?;
        if !m.available || !m.titles.contains(&t.id) || !m.platforms.iter().any(|p| p == "desktop")
        {
            return Err(format!("{} is unavailable for this title/platform", m.name));
        }
        if !m.revisions.is_empty() && !m.revisions.contains(&t.revision) {
            return Err(format!(
                "{} does not support revision {}",
                m.name, t.revision
            ));
        }
        for other in mods.iter().filter(|other|other.id!=m.id&&c.mods.get(&other.id).copied().unwrap_or(false)){
            if m.conflicts.contains(&other.id)||other.conflicts.contains(&m.id){
                return Err(format!("{} and {} cannot be enabled together",m.name,other.name));
            }
        }
        for feature in &m.required_features {
            if !c.enabled(feature) {
                return Err(format!("{} requires runtime feature: {}", m.name, feature));
            }
        }
        for (k, v) in &m.environment {
            if env.contains_key(k) {
                return Err(format!("Mod conflicts with runtime: {k}"));
            }
            env.insert(k.clone(), v.clone());
        }
    }
    let unset_environment = mods
        .iter()
        .flat_map(|m| m.environment.keys())
        .filter(|key| !env.contains_key(*key))
        .cloned()
        .collect();
    env.insert("NEBBY_PRESENCE_ENABLED".into(),"0".into());
    if c.mods.get(presence::MOD_ID).copied().unwrap_or(false) {
        if t.id!=trainer::MOON || t.revision!="1.0" {return Err("No presence adapter for this game revision".into());}
        let key=modern_camera::profile_key(&t.id,&c.profile);
        env.extend(c.presence.get(&key).cloned().unwrap_or_default().environment()?);
    }
    env.insert("NEBBY_TRAINER_ENABLED".into(),"0".into());
    if c.mods.get(trainer::MOD_ID).copied().unwrap_or(false) {
        if t.id!=trainer::MOON || t.revision!="1.0" { return Err("No trainer adapter for this game revision".into()); }
        let key=modern_camera::profile_key(&t.id,&c.profile);
        env.extend(c.trainer.get(&key).cloned().unwrap_or_default().environment()?);
    }
    let modern=c.mods.get("modern-camera").copied().unwrap_or(false);
    env.insert("NEBBY_MODERN_CAMERA_FOLLOW_PROBE".into(),u8::from(modern).to_string());
    env.insert("NEBBY_MODERN_CAMERA_TRACE".into(),"0".into());
    if modern {
        let key=modern_camera::profile_key(&t.id,&c.profile);
        let settings=c.modern_camera.get(&key).cloned().unwrap_or_else(||modern_camera::Settings::for_title(&t.id));
        env.extend(settings.environment()?);
        if t.id=="000400000011C500"{
            env.remove("NEBBY_MODERN_CAMERA_FOV");
        }
        if c.keybinds.get(&t.id).is_none_or(|bindings|*bindings==default_keybinds()) {
            let mut bindings=default_keybinds();
            for (action,key) in [("circle_up","W"),("circle_down","S"),("circle_left","A"),("circle_right","D"),("x","C"),("y","V")] {bindings.insert(action.into(),key.into());}
            env.insert("NEBBY_KEYBINDS".into(),bindings.iter().map(|(action,key)|format!("{action}={key}")).collect::<Vec<_>>().join(";"));
        }
    }
    env.insert("TRIAEVUM_PICA_RESOLUTION_SCALE".into(),c.graphics.render_scale.clamp(1,6).to_string());
    env.insert("POKEMOON_WINDOW_WIDTH".into(),c.graphics.window_width.clamp(320,3840).to_string());
    env.insert("POKEMOON_WINDOW_HEIGHT".into(),c.graphics.window_height.clamp(240,2160).to_string());
    // Leave Moon's known-good adapter override alone. Alpha uses production
    // device capability selection rather than forcing the first adapter.
    if t.id=="000400000011C500"{env.remove("OOT3D_GRAPHICS_VULKAN_ADAPTER");}
    let content_path = mods
        .iter()
        .find(|m| m.content_image.is_some() && c.mods.get(&m.id).copied().unwrap_or(false))
        .and_then(|m| m.content_image.as_ref())
        .map(|path| join(&c.workspace, path))
        .unwrap_or_else(|| join(&c.workspace, &t.input));
    let arguments=if let Some(profile)=&t.native_profile{
        // The canonical native PICA backend owns a Vulkan swapchain; this is
        // distinct from Nebby's own Glow UI and Zakuro's unverified API.
        env.insert("NEBBY_GRAPHICS_API".into(),"vulkan".into());
        env.insert("NEBBY_RUNTIME".into(),"native_pica".into());
        env.insert("POKEMON3DS_WINDOW_TITLE".into(),t.name.clone());
        if !c.enabled("renderer")||!c.enabled("filesystem"){return Err("Native runtime requires native renderer and filesystem".into());}
        vec![content_path,join(&c.workspace,profile),join(&c.workspace,native_service_library(t))]
    }else{vec!["--rasterizer".into(),"hardware".into(),"--resolution".into(),c.graphics.render_scale.clamp(1,4).to_string(),"--scale".into(),"1".into(),join(&c.workspace,&t.input)]};
    let mut plan=CommandPlan {
        unset_environment,
        executable: runtime_executable(c,t),
        arguments,
        environment: env,
        working_directory: c.workspace.clone(),
    };
    c.controllers.get(&t.id).cloned().unwrap_or_default().apply(&mut plan)?;
    Ok(plan)
}
pub fn build_plan(c: &Config, t: &Title) -> CommandPlan {
    CommandPlan {
        unset_environment: vec![],
        executable: "cargo".into(),
        arguments: vec![
            "build".into(),
            "--release".into(),
            "-j2".into(),
            "--manifest-path".into(),
            join(&c.workspace, &t.build_manifest),
        ],
        environment: BTreeMap::from([(
            "CARGO_TARGET_DIR".into(),
            join(
                &c.workspace,
                "static-recomp-work/native-renderer/moon-target",
            ),
        )]),
        working_directory: c.workspace.clone(),
    }
}
pub fn default_keybinds()->BTreeMap<String,String>{[("a","X"),("b","Z"),("x","S"),("y","A"),("l","Q"),("r","E"),("start","Return"),("select","Backspace"),("dpad_up","Up"),("dpad_down","Down"),("dpad_left","Left"),("dpad_right","Right"),("circle_up","I"),("circle_down","K"),("circle_left","J"),("circle_right","L")].into_iter().map(|(a,k)|(a.into(),k.into())).collect()}
pub fn keyboard_keys()->&'static [&'static str]{&["A","B","C","D","E","F","G","H","I","J","K","L","M","N","O","P","Q","R","S","T","U","V","W","X","Y","Z","0","1","2","3","4","5","6","7","8","9","Return","Backspace","Space","Tab","Up","Down","Left","Right","Left Shift","Right Shift","Left Ctrl","Right Ctrl"]}
#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn game_settings_survive_switches_and_restart_without_leaking(){
        let moon=title();
        let alpha:Title=serde_json::from_str(include_str!("../../../titles/alpha-sapphire.json")).unwrap();
        let mut c=Config::new(&moon,"/workspace".into(),"/default-saves".into());
        c.mods.insert("modern-camera".into(),true);
        c.mods.insert("detached-screens".into(),true);
        c.graphics=GraphicsSettings{render_scale:3,window_width:1920,window_height:1080};
        c.profile="Moon profile".into();c.save_root="/moon-saves".into();
        c.features.insert("diagnostic".into(),true);
        c.select_title(&alpha);
        assert!(c.mods.is_empty());assert_eq!(c.graphics.render_scale,1);
        assert_eq!((c.graphics.window_width,c.graphics.window_height),(1280,720));
        assert_eq!(c.save_root,"/default-saves");assert_eq!(c.profile,"Alola");
        assert!(!c.enabled("diagnostic"));
        c.mods.insert("alpha-single-screen".into(),true);
        c.graphics=GraphicsSettings{render_scale:2,window_width:960,window_height:540};
        c.profile="Alpha profile".into();c.save_root="/alpha-saves".into();
        let mut c:Config=serde_json::from_slice(&serde_json::to_vec(&c).unwrap()).unwrap();
        c.select_title(&moon);
        assert_eq!(c.mods.get("modern-camera"),Some(&true));
        assert!(!c.mods.contains_key("alpha-single-screen"));
        assert_eq!(c.graphics.render_scale,3);assert!(c.enabled("diagnostic"));
        assert_eq!((c.graphics.window_width,c.graphics.window_height),(1920,1080));
        assert_eq!(c.save_root,"/moon-saves");assert_eq!(c.profile,"Moon profile");
        c.select_title(&alpha);
        assert_eq!(c.mods.get("alpha-single-screen"),Some(&true));
        assert_eq!(c.graphics.render_scale,2);assert_eq!(c.save_root,"/alpha-saves");
        assert_eq!((c.graphics.window_width,c.graphics.window_height),(960,540));
        assert_eq!(c.profile,"Alpha profile");
    }
    #[test]
    fn legacy_settings_and_launch_plans_are_title_scoped(){
        let moon=title();
        let alpha:Title=serde_json::from_str(include_str!("../../../titles/alpha-sapphire.json")).unwrap();
        let mut c=Config::new(&moon,"/workspace".into(),"/saves".into());
        c.mods.insert("detached-screens".into(),true);c.graphics.render_scale=4;
        let mut json=serde_json::to_value(c).unwrap();
        json.as_object_mut().unwrap().remove("per_title");
        json.as_object_mut().unwrap().remove("default_save_root");
        let mut c:Config=serde_json::from_value(json).unwrap();
        let m:ModDescriptor=serde_json::from_str(include_str!("../../../mods/detached-screens/mod.json")).unwrap();
        let plan=launch_plan(&c,&alpha,&[m.clone()]).unwrap();
        assert!(!plan.environment.contains_key("NEBBY_DETACHED_SCREENS"));
        assert!(plan.unset_environment.iter().any(|key|key=="NEBBY_DETACHED_SCREENS"));
        assert_eq!(plan.environment["TRIAEVUM_PICA_RESOLUTION_SCALE"],"1");
        assert_eq!(c.title,moon.id); // Planning another game is non-mutating.
        c.select_title(&alpha);c.select_title(&moon);
        let plan=launch_plan(&c,&moon,&[m]).unwrap();
        assert_eq!(plan.environment["NEBBY_DETACHED_SCREENS"],"1");
        assert_eq!(plan.environment["TRIAEVUM_PICA_RESOLUTION_SCALE"],"4");
    }
    #[test]
    fn portable_relocation_preserves_custom_per_game_save_paths(){
        let moon=title();
        let alpha:Title=serde_json::from_str(include_str!("../../../titles/alpha-sapphire.json")).unwrap();
        let mut c=Config::new(&moon,"/workspace".into(),"/old/default".into());
        c.select_title(&alpha);c.save_root="/custom/alpha".into();
        c.relocate_default_save_root("/new/default".into());
        assert_eq!(c.save_root,"/custom/alpha");
        c.select_title(&moon);assert_eq!(c.save_root,"/new/default");
        c.select_title(&alpha);assert_eq!(c.save_root,"/custom/alpha");
    }
    #[test]
    fn existing_runtime_selection_is_persisted_and_launch_only(){
        let t=title();let mut c=Config::new(&t,"/workspace".into(),"/saves".into());
        c.runtime_executables.insert(t.id.clone(),"/existing/pokemoon-native".into());
        let loaded:Config=serde_json::from_slice(&serde_json::to_vec(&c).unwrap()).unwrap();
        let launch=launch_plan(&loaded,&t,&[]).unwrap();
        assert_eq!(launch.executable,executable_path("/existing/pokemoon-native"));
        assert_eq!(build_plan(&loaded,&t).executable,"cargo");
        let other:Title=serde_json::from_str(include_str!("../../../titles/alpha-sapphire.json")).unwrap();
        assert_eq!(runtime_executable(&loaded,&other),executable_path(&join(&loaded.workspace,&other.executable)));
    }
    #[test]
    fn native_pica_launch_uses_hardware_adapter_and_both_scanout_switches(){
        // Regression: the NRI scanout pass hangs Intel Haswell (rcs0 reset), and
        // lavapipe outscores the HD 4600 unless adapter 0 is pinned. Both scanout
        // switches must stay, since the renderer reads two separate names.
        let t=title();
        let c=Config::new(&t,"/workspace".into(),"/saves".into());
        let plan=launch_plan(&c,&t,&[]).unwrap();
        assert_eq!(plan.environment["OOT3D_GRAPHICS_VULKAN_ADAPTER"],"0");
        assert_eq!(plan.environment["OOT3D_GRAPHICS_PICA_DYNAMIC_RENDERING"],"0");
        assert_eq!(plan.environment["TRIAEVUM_NRI_SCANOUT"],"0");
        assert_eq!(plan.environment["OOT3D_GRAPHICS_NRI_SCANOUT"],"0");
        assert_eq!(plan.environment["TRIAEVUM_DUAL_SCREEN_SCANOUT"],"1");
    }
    #[test]
    fn experimental_screen_mods_persist_and_toggle_environment(){
        let t=title();let mut c=Config::new(&t,"/workspace".into(),"/saves".into());
        let mods:Vec<ModDescriptor>=[include_str!("../../../mods/detached-screens/mod.json"),include_str!("../../../mods/widescreen/mod.json")]
            .into_iter().map(|json|serde_json::from_str(json).unwrap()).collect();
        for m in &mods{assert!(m.available);c.mods.insert(m.id.clone(),true);}
        let loaded:Config=serde_json::from_slice(&serde_json::to_vec(&c).unwrap()).unwrap();
        let plan=launch_plan(&loaded,&t,&mods).unwrap();
        assert_eq!(plan.environment["NEBBY_DETACHED_SCREENS"],"1");
        assert_eq!(plan.environment["NEBBY_SCENE_ASPECT"],"16:9");
        c.mods.clear();let plan=launch_plan(&c,&t,&mods).unwrap();
        for key in ["NEBBY_DETACHED_SCREENS","NEBBY_SCENE_ASPECT"]{
            assert!(!plan.environment.contains_key(key));assert!(plan.unset_environment.iter().any(|v|v==key));
        }
    }
    #[test]
    fn alpha_single_screen_routes_native_battle_layouts_without_moon_hooks(){
        let t:Title=serde_json::from_str(include_str!("../../../titles/alpha-sapphire.json")).unwrap();
        let m:ModDescriptor=serde_json::from_str(include_str!("../../../mods/alpha-single-screen/mod.json")).unwrap();
        let mut c=Config::new(&t,"/workspace".into(),"/saves".into());
        c.mods.insert(m.id.clone(),true);
        let plan=launch_plan(&c,&t,&[m.clone()]).unwrap();
        assert_eq!(plan.environment["NEBBY_ALPHA_BATTLE_UI"],"1");
        assert_eq!(plan.environment["NEBBY_MOD_SINGLE_SCREEN"],"1");
        assert!(!plan.environment.contains_key("NEBBY_BATTLE_HUD"));
        c.mods.insert(m.id.clone(),false);
        let plan=launch_plan(&c,&t,&[m]).unwrap();
        assert!(plan.unset_environment.iter().any(|v|v=="NEBBY_ALPHA_BATTLE_UI"));
    }
    #[test]
    fn single_screen_enables_native_battle_art_and_clears_flags_when_disabled(){
        let t=title();let mut c=Config::new(&t,"/workspace".into(),"/saves".into());
        let m:ModDescriptor=serde_json::from_str(include_str!("../../../mods/single-screen/mod.json")).unwrap();
        assert!(m.available);c.mods.insert(m.id.clone(),true);
        let mut loaded:Config=serde_json::from_slice(&serde_json::to_vec(&c).unwrap()).unwrap();
        let plan=launch_plan(&loaded,&t,&[m.clone()]).unwrap();
        for key in ["NEBBY_MOD_SINGLE_SCREEN","NEBBY_BATTLE_HUD"]{assert_eq!(plan.environment[key],"1");}
        loaded.mods.insert(m.id.clone(),false);
        let off=launch_plan(&loaded,&t,&[m.clone()]).unwrap();
        for key in ["NEBBY_MOD_SINGLE_SCREEN","NEBBY_BATTLE_HUD"]{
            assert!(!off.environment.contains_key(key));assert!(off.unset_environment.iter().any(|k|k==key));
        }
        let detached:ModDescriptor=serde_json::from_str(include_str!("../../../mods/detached-screens/mod.json")).unwrap();
        loaded.mods.insert(m.id.clone(),true);loaded.mods.insert(detached.id.clone(),true);
        assert!(launch_plan(&loaded,&t,&[detached,m]).unwrap_err().contains("cannot be enabled together"));
    }
    #[test]
    fn battle_test_hotkey_is_opt_in_and_clears_its_launch_flag(){
        let t=title();let mut c=Config::new(&t,"/workspace".into(),"/saves".into());
        let m:ModDescriptor=serde_json::from_str(include_str!("../../../mods/battle-test/mod.json")).unwrap();
        assert!(m.available);assert_eq!(m.titles,vec![t.id.clone()]);
        let off=launch_plan(&c,&t,&[m.clone()]).unwrap();
        assert!(!off.environment.contains_key("NEBBY_BATTLE_TEST"));
        assert!(off.unset_environment.iter().any(|key|key=="NEBBY_BATTLE_TEST"));
        c.mods.insert(m.id.clone(),true);
        let on=launch_plan(&c,&t,&[m.clone()]).unwrap();
        assert_eq!(on.environment["NEBBY_BATTLE_TEST"],"1");
        assert!(!on.environment.contains_key("NEBBY_MOD_SINGLE_SCREEN"));
        c.mods.insert(m.id.clone(),false);
        let off=launch_plan(&c,&t,&[m]).unwrap();
        assert!(!off.environment.contains_key("NEBBY_BATTLE_TEST"));
    }
    #[test]fn per_title_keybinds_persist_and_reach_native_host(){
        let t=title();let mut c=Config::new(&t,"/w".into(),"/s".into());
        let mut keys=default_keybinds();keys.insert("a".into(),"C".into());c.keybinds.insert(t.id.clone(),keys);
        c.keybinds.insert("other-game".into(),BTreeMap::from([("a".into(),"V".into())]));
        let loaded:Config=serde_json::from_slice(&serde_json::to_vec(&c).unwrap()).unwrap();
        assert!(launch_plan(&loaded,&t,&[]).unwrap().environment["NEBBY_KEYBINDS"].contains("a=C"));
        c.keybinds.get_mut(&t.id).unwrap().insert("a".into(),"INVALID;KEY".into());assert!(launch_plan(&c,&t,&[]).is_err());
    }
    #[test]fn per_title_controllers_persist_and_reach_native_host(){
        let t=title();let mut c=Config::new(&t,"/w".into(),"/s".into());
        let mut pad=controller::Settings::default();pad.bind("a","south");
        c.controllers.insert(t.id.clone(),pad);c.controllers.insert("other".into(),controller::Settings::default());
        let loaded:Config=serde_json::from_slice(&serde_json::to_vec(&c).unwrap()).unwrap();
        let plan=launch_plan(&loaded,&t,&[]).unwrap();assert!(plan.environment["NEBBY_CONTROLLER_BINDINGS"].contains("a=south"));
        assert!(plan.unset_environment.contains(&"NEBBY_CONTROLLER_BINDINGS".into()));
        assert_eq!(loaded.controllers["other"].bindings["a"],"east");
    }
    fn title() -> Title {
        serde_json::from_str(include_str!("../../../titles/moon.json")).unwrap()
    }
    #[test]
    fn alpha_uses_own_native_profile_and_executable(){
        let t:Title=serde_json::from_str(include_str!("../../../titles/alpha-sapphire.json")).unwrap();
        let c=Config::new(&t,"/workspace".into(),"/alpha-saves".into());
        let plan=launch_plan(&c,&t,&[]).unwrap();
        assert!(plan.executable.ends_with(&executable_path("/oras-native")));
        assert!(plan.arguments[1].ends_with("/alpha-sapphire/profile.json"));
        assert_eq!(plan.environment["POKEMON3DS_WINDOW_TITLE"],"Pokémon Alpha Sapphire");
        assert!(plan.environment["POKEMOON_TRIAEVUM_FRONTEND_LIB"].contains("/alpha-sapphire/renderer-build/"));
        assert!(plan.arguments[2].contains("/alpha-sapphire/services-build/"));
        assert!(!plan.environment.contains_key("OOT3D_GRAPHICS_VULKAN_ADAPTER"));
        assert_ne!(native_renderer_library(&t),native_renderer_library(&title()));
        assert_ne!(native_service_library(&t),native_service_library(&title()));
        assert_ne!(native_filesystem_library(&t),native_filesystem_library(&title()));
        assert!(!plan.arguments.iter().any(|a|a=="--rasterizer"));
    }
    #[test]
    fn alpha_camera_uses_own_defaults_and_ground_guard(){
        let t:Title=serde_json::from_str(include_str!("../../../titles/alpha-sapphire.json")).unwrap();
        let m:ModDescriptor=serde_json::from_str(include_str!("../../../mods/modern-camera/mod.json")).unwrap();
        let mut config=Config::new(&t,"/workspace".into(),"/alpha-saves".into());
        config.mods.insert(m.id.clone(),true);
        let plan=launch_plan(&config,&t,&[m.clone()]).unwrap();
        assert_eq!(plan.environment["NEBBY_MODERN_CAMERA_DISTANCE"],"180");
        assert_eq!(plan.environment["NEBBY_MODERN_CAMERA_RELATIVE"],"1");
        assert_eq!(plan.environment["NEBBY_MODERN_CAMERA_COLLISION"],"1");
        assert_eq!(plan.environment["NEBBY_MODERN_CAMERA_FOLLOW_PROBE"],"1");
        assert!(!plan.environment.contains_key("NEBBY_MODERN_CAMERA_FOV"));
        assert!(plan.environment["NEBBY_KEYBINDS"].contains("circle_up=W"));
        let mut wrong=t.clone();wrong.revision="unverified".into();
        assert!(launch_plan(&config,&wrong,&[m.clone()]).is_err());
        let mut settings=modern_camera::Settings::for_title(&t.id);settings.collision=true;
        config.modern_camera.insert(modern_camera::profile_key(&t.id,&config.profile),settings);
        assert_eq!(launch_plan(&config,&t,&[m]).unwrap().environment["NEBBY_MODERN_CAMERA_COLLISION"],"1");
    }
    #[test]
    fn persistence_roundtrip() {
        let t = title();
        let c = Config::new(&t, "/workspace with spaces".into(), "/saves".into());
        let d: Config = serde_json::from_slice(&serde_json::to_vec(&c).unwrap()).unwrap();
        assert_eq!(d.workspace, c.workspace);
        assert_eq!(d.features, c.features);
        assert_eq!(d.graphics.render_scale,1);
    }
    #[test]
    fn graphics_settings_reach_both_renderers_and_persist(){
        let t=title();let mut c=Config::new(&t,"/w".into(),"/s".into());
        c.graphics=GraphicsSettings{render_scale:2,window_width:1920,window_height:1080};
        let d:Config=serde_json::from_slice(&serde_json::to_vec(&c).unwrap()).unwrap();
        let plan=launch_plan(&d,&t,&[]).unwrap();
        assert_eq!(plan.environment["TRIAEVUM_PICA_RESOLUTION_SCALE"],"2");
        assert_eq!(plan.environment["POKEMOON_WINDOW_WIDTH"],"1920");
        assert_eq!(plan.environment["POKEMOON_WINDOW_HEIGHT"],"1080");
        assert_eq!(plan.arguments.len(),3);
        let mut legacy=t.clone();legacy.native_profile=None;
        let legacy_plan=launch_plan(&d,&legacy,&[]).unwrap();
        let position=legacy_plan.arguments.iter().position(|a|a=="--resolution").unwrap();
        assert_eq!(legacy_plan.arguments[position+1],"2");
        let mut old=serde_json::to_value(&c).unwrap();old.as_object_mut().unwrap().remove("graphics");
        let old:Config=serde_json::from_value(old).unwrap();assert_eq!(old.graphics.render_scale,1);
        c.graphics.render_scale=999;
        assert_eq!(launch_plan(&c,&t,&[]).unwrap().environment["TRIAEVUM_PICA_RESOLUTION_SCALE"],"6");
    }
    #[test]
    fn real_plan_preserves_paths() {
        let t = title();
        let c = Config::new(&t, "/w space".into(), "/s".into());
        let p = launch_plan(&c, &t, &[]).unwrap();
        assert!(p.executable.starts_with("/w space/"));
        assert_eq!(p.environment["POKEMOON_RENDERER"], "triaevum");
        assert_eq!(p.environment["ZAKURO_HID_GAMEPLAY_BYPASS"], "1");
    }
    #[test]
    fn modern_camera_plan_and_original_mode() {
        let t=title();let mut c=Config::new(&t,"/sdk".into(),"/saves".into());
        let descriptor:ModDescriptor=serde_json::from_str(include_str!("../../../mods/modern-camera/mod.json")).unwrap();
        let off=launch_plan(&c,&t,&[descriptor.clone()]).unwrap();
        assert_eq!(off.environment["NEBBY_MODERN_CAMERA_FOLLOW_PROBE"],"0");
        c.mods.insert("modern-camera".into(),true);
        let mut settings=modern_camera::Settings::default();settings.fov_degrees=50.;
        c.modern_camera.insert(modern_camera::profile_key(&t.id,&c.profile),settings);
        let on=launch_plan(&c,&t,&[descriptor]).unwrap();
        assert_eq!(on.environment["NEBBY_MODERN_CAMERA_FOLLOW_PROBE"],"1");
        assert_eq!(on.environment["NEBBY_MODERN_CAMERA_FOV"],"50");
        assert!(on.environment["NEBBY_KEYBINDS"].contains("circle_up=W"));
    }
    #[test]
    fn unavailable_mod_rejected() {
        let t = title();
        let mut c = Config::new(&t, "/w".into(), "/s".into());
        c.mods.insert("single-screen".into(), true);
        assert!(launch_plan(&c, &t, &[]).is_err());
    }
    #[test]
    fn locked_features_enforced() {
        let t = title();
        let mut c = Config::new(&t, "/w".into(), "/s".into());
        c.features.insert("input".into(), false);
        assert!(launch_plan(&c, &t, &[]).is_err());
    }
    #[test]
    fn installed_binding_is_applied_and_conflicts_rejected() {
        let t = title();
        let mut c = Config::new(&t, "/w".into(), "/s".into());
        let mut m = ModDescriptor {
            id: "trace".into(),
            name: "Trace".into(),
            description: "".into(),
            titles: vec![t.id.clone()],
            platforms: vec!["desktop".into()],
            available: true,
            required_features: vec![],
            revisions: vec![],
            conflicts: vec![],
            environment: BTreeMap::from([("RUST_LOG".into(), "debug".into())]),
            content_image: None,
        };
        c.mods.insert(m.id.clone(), true);
        assert_eq!(
            launch_plan(&c, &t, &[m.clone()]).unwrap().environment["RUST_LOG"],
            "debug"
        );
        m.environment
            .insert("POKEMOON_RENDERER".into(), "other".into());
        assert!(launch_plan(&c, &t, &[m]).is_err());
    }
}
