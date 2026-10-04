//! Platform-neutral manifests, profile state and execution plans. No process/filesystem APIs.
use serde::{Deserialize, Serialize};
use std::collections::BTreeMap;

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
}
impl Config {
    pub fn new(title: &Title, workspace: String, save_root: String) -> Self {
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
        }
    }
    pub fn enabled(&self, id: &str) -> bool {
        self.features.get(id).copied().unwrap_or(false)
    }
}
#[derive(Clone, Debug, Serialize, Deserialize)]
pub struct CommandPlan {
    pub executable: String,
    pub arguments: Vec<String>,
    pub environment: BTreeMap<String, String>,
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
    format!(
        "{}/{}",
        root.trim_end_matches('/'),
        relative.trim_start_matches('/')
    )
}
pub fn launch_plan(c: &Config, t: &Title, mods: &[ModDescriptor]) -> Result<CommandPlan, String> {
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
                "static-recomp-work/native-filesystem/build-bridge/libctr_native_filesystem.so",
            ),
        ),
        (
            "POKEMOON_TRIAEVUM_FRONTEND_LIB".into(),
            join(
                &c.workspace,
                "static-recomp-work/native-renderer/build-probe/libmoon_triaevum_frontend_native.so",
            ),
        ),
        ("ZAKURO_HID_GAMEPLAY_BYPASS".into(), "1".into()),
        ("OOT3D_GRAPHICS_VULKAN_ADAPTER".into(), "0".into()),
        ("OOT3D_GRAPHICS_PICA_DYNAMIC_RENDERING".into(), "0".into()),
        ("TRIAEVUM_NRI_SCANOUT".into(), "0".into()),
        ("TRIAEVUM_DUAL_SCREEN_SCANOUT".into(), "1".into()),
    ]);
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
        for (k, v) in &m.environment {
            if env.contains_key(k) {
                return Err(format!("Mod conflicts with runtime: {k}"));
            }
            env.insert(k.clone(), v.clone());
        }
    }
    let arguments=if let Some(profile)=&t.native_profile{
        if !c.enabled("renderer")||!c.enabled("filesystem"){return Err("Moon native runtime requires native renderer and filesystem".into());}
        vec![join(&c.workspace,&t.input),join(&c.workspace,profile),join(&c.workspace,"static-recomp-work/nativeization/stage1-gsp/build/libctr_native_gsp.so")]
    }else{vec!["--rasterizer".into(),"hardware".into(),"--resolution".into(),"1".into(),"--scale".into(),"1".into(),"--mute".into(),join(&c.workspace,&t.input)]};
    Ok(CommandPlan {
        executable: join(&c.workspace, &t.executable),
        arguments,
        environment: env,
        working_directory: c.workspace.clone(),
    })
}
pub fn build_plan(c: &Config, t: &Title) -> CommandPlan {
    CommandPlan {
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
#[cfg(test)]
mod tests {
    use super::*;
    fn title() -> Title {
        serde_json::from_str(include_str!("../../../titles/moon.json")).unwrap()
    }
    #[test]
    fn persistence_roundtrip() {
        let t = title();
        let c = Config::new(&t, "/workspace with spaces".into(), "/saves".into());
        let d: Config = serde_json::from_slice(&serde_json::to_vec(&c).unwrap()).unwrap();
        assert_eq!(d.workspace, c.workspace);
        assert_eq!(d.features, c.features);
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
            environment: BTreeMap::from([("RUST_LOG".into(), "debug".into())]),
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
