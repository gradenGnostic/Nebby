//! Violet's prepared update and FPS profile; never replaces the base install.
use super::{CpuBackend, Settings as SwitchSettings, graphics};
use nebby_core::CommandPlan;
use serde::{Deserialize, Serialize};
use std::{collections::BTreeMap, fs, path::{Path, PathBuf}, process::Command};

pub const TITLE_ID: &str = "01008F6008C5E000";
#[derive(Clone, Debug, Default, Serialize, Deserialize)]
#[serde(default)]
pub struct Settings {
    pub update_400: bool,
    pub fps_60: bool,
}
impl Settings {
    pub fn prepared(&self) -> bool { self.update_400 || self.fps_60 }
}
#[derive(Deserialize)]
struct PreparedConfig { root: PathBuf, archive: PathBuf }
#[derive(Deserialize)]
struct UpdateConfig { root: PathBuf }

pub fn launch_plan(settings: &SwitchSettings, storage: &Path, app: &Path) -> Result<CommandPlan, String> {
    if settings.cpu_backends.get(TITLE_ID).copied().unwrap_or_default() != CpuBackend::Hybrid {
        return Err("Violet 4.0.0 / 60 FPS requires the verified Suyu AOT + JIT backend".into());
    }
    let config: PreparedConfig = serde_json::from_slice(&fs::read(storage.join("configs/violet-fps.json"))
        .map_err(|_| "Prepared Violet profile missing: configure configs/violet-fps.json")?).map_err(|e| e.to_string())?;
    let update: UpdateConfig = serde_json::from_slice(&fs::read(storage.join("configs/violet-update.json"))
        .map_err(|_| "Prepared Violet 4.0.0 installation missing")?).map_err(|e| e.to_string())?;
    let script = app.join("scripts/run-violet-fps-mod.py");
    if !script.is_file() { return Err("Violet FPS launcher missing from Nebby installation".into()); }
    let mut plan = CommandPlan {
        executable: "python3".into(),
        arguments: vec![script.to_string_lossy().into_owned(), "--root".into(), config.root.to_string_lossy().into_owned(),
            "--update-root".into(), update.root.to_string_lossy().into_owned(),
            "--archive".into(), config.archive.to_string_lossy().into_owned(),
            "--mode".into(), if settings.violet.fps_60 { "dynamic" } else { "off" }.into()],
        environment: BTreeMap::from([("NEBBY_RUNTIME".into(), "nemo".into())]),
        unset_environment: vec![], working_directory: storage.to_string_lossy().into_owned(),
    };
    let controller = settings.controllers.get(TITLE_ID).cloned().unwrap_or_default();
    controller.apply(&mut plan)?;
    let graphics = settings.graphics.get(TITLE_ID).cloned().unwrap_or_default();
    graphics.apply(&mut plan)?;
    // Query the actual prepared runtime, not the unrelated base-game binary.
    for (needed, flag, marker) in [
        (controller.bindings != nebby_core::controller::Settings::default().bindings || controller.deadzone != nebby_core::controller::Settings::default().deadzone,
            "--controller-options", "NEBBY_CONTROLLER_OPTIONS=1"),
        (graphics != graphics::Settings::default(), "--graphics-options", "NEMO_GRAPHICS_OPTIONS=1"),
    ] {
        if needed {
            let output = Command::new(config.root.join("runtime/nemo")).arg(flag).output().map_err(|e| format!("Cannot query prepared Violet runtime: {e}"))?;
            if !output.status.success() || !String::from_utf8_lossy(&output.stdout).lines().any(|s| s == marker) {
                return Err(format!("Prepared Violet runtime does not support {flag}"));
            }
        }
    }
    for key in graphics::KEYS {
        if let Some(value) = plan.environment.remove(*key) {
            plan.arguments.extend(["--graphics-option".into(), (*key).into(), value]);
        }
    }
    // The Python launcher validates identities and clears all inherited probes.
    // Base-version camera addresses are intentionally never enabled for 4.0.0.
    Ok(plan)
}

#[cfg(test)]
mod tests {
    use super::*;
    fn fixture() -> PathBuf {
        let root=std::env::temp_dir().join(format!("nebby-violet-settings-{}-{}",std::process::id(),std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).unwrap().as_nanos()));
        fs::create_dir_all(root.join("configs")).unwrap();fs::create_dir_all(root.join("scripts")).unwrap();
        fs::write(root.join("scripts/run-violet-fps-mod.py"),"# authored launcher marker").unwrap();
        fs::write(root.join("configs/violet-fps.json"),serde_json::json!({"root":root.join("prepared"),"archive":root.join("mods.zip")}).to_string()).unwrap();
        fs::write(root.join("configs/violet-update.json"),serde_json::json!({"root":root.join("update")}).to_string()).unwrap();root
    }
    #[test] fn legacy_settings_keep_original_launch() {
        let mut settings:SwitchSettings=serde_json::from_str("{}").unwrap();
        assert!(!settings.violet.prepared());settings.violet.fps_60=true;
        assert!(settings.violet.prepared());
        let loaded:SwitchSettings=serde_json::from_str(&serde_json::to_string(&settings).unwrap()).unwrap();
        assert!(loaded.violet.fps_60);assert!(!loaded.violet.update_400);
    }
    #[test] fn fps_toggle_selects_exactly_one_mode_and_excludes_base_camera() {
        let root=fixture();let mut settings=SwitchSettings::default();settings.violet.fps_60=true;settings.mouse_look.enabled=true;
        let enabled=launch_plan(&settings,&root,&root).unwrap();
        assert!(enabled.arguments.windows(2).any(|p|p==["--mode","dynamic"]));
        assert!(enabled.arguments.contains(&"--update-root".into()));
        assert!(!enabled.environment.contains_key("NEMO_VIOLET_CAMERA_PROBE"));
        assert!(!enabled.arguments.contains(&"--seconds".into()));
        settings.violet.fps_60=false;settings.violet.update_400=true;
        let disabled=launch_plan(&settings,&root,&root).unwrap();
        assert!(disabled.arguments.windows(2).any(|p|p==["--mode","off"]));
        assert_eq!(enabled.environment["NEBBY_CONTROLLER_BINDINGS"],disabled.environment["NEBBY_CONTROLLER_BINDINGS"]);
        fs::remove_dir_all(root).unwrap();
    }
    #[test] fn refuses_incompatible_backend_and_missing_setup() {
        let root=fixture();let mut settings=SwitchSettings::default();
        settings.cpu_backends.insert(TITLE_ID.into(),CpuBackend::WonderStatic);
        assert!(launch_plan(&settings,&root,&root).unwrap_err().contains("verified"));
        settings.cpu_backends.clear();fs::remove_file(root.join("configs/violet-fps.json")).unwrap();
        assert!(launch_plan(&settings,&root,&root).unwrap_err().contains("profile missing"));
        fs::remove_dir_all(root).unwrap();
    }
    #[cfg(unix)]
    #[test] fn graphics_and_custom_controller_reach_prepared_runtime() {
        use std::os::unix::fs::PermissionsExt;
        let root=fixture();let runtime=root.join("prepared/runtime/nemo");fs::create_dir_all(runtime.parent().unwrap()).unwrap();
        fs::write(&runtime,"#!/bin/sh\necho NEMO_GRAPHICS_OPTIONS=1\necho NEBBY_CONTROLLER_OPTIONS=1\n").unwrap();
        fs::set_permissions(&runtime,fs::Permissions::from_mode(0o755)).unwrap();
        let mut settings=SwitchSettings::default();settings.violet.fps_60=true;
        settings.graphics.entry(TITLE_ID.into()).or_default().render_percent=125;
        settings.controllers.entry(TITLE_ID.into()).or_default().deadzone=0.3;
        let plan=launch_plan(&settings,&root,&root).unwrap();
        assert!(plan.arguments.windows(3).any(|p|p==["--graphics-option","NEMO_RENDER_PERCENT","125"]));
        assert!(!plan.environment.contains_key("NEMO_RENDER_PERCENT"));
        assert_eq!(plan.environment["NEBBY_CONTROLLER_CUSTOM"],"1");
        assert_eq!(plan.environment["NEBBY_CONTROLLER_DEADZONE"],"0.3");
        fs::remove_dir_all(root).unwrap();
    }
}
