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
#[derive(Deserialize)]
struct StaticConfig { root: PathBuf, manifest: PathBuf }

pub fn static_build_plan(settings: &SwitchSettings, storage: &Path) -> Result<CommandPlan, String> {
    let config: StaticConfig = serde_json::from_slice(&fs::read(storage.join("configs/violet-static.json"))
        .map_err(|_| "Configure the separate Violet static profile before building")?).map_err(|e|e.to_string())?;
    let source=Path::new(&settings.source);
    let compiler=source.join("scripts/build-static-title.py");
    if !compiler.is_file() {return Err("Select the Nemo source containing its offline static builder".into());}
    let output=config.manifest.parent().ok_or("Invalid static manifest location")?;
    if config.manifest.file_name().and_then(|s|s.to_str())!=Some("static-title.json") {
        return Err("Static build manifest must be named static-title.json".into());
    }
    Ok(CommandPlan {
        executable:"python3".into(),
        arguments:vec![compiler.to_string_lossy().into_owned(),"--exefs".into(),config.root.join("updated/exefs").to_string_lossy().into_owned(),
            "--output".into(),output.to_string_lossy().into_owned(),"--jobs".into(),"2".into()],
        environment:Default::default(),unset_environment:vec![],working_directory:source.to_string_lossy().into_owned(),
    })
}

pub fn launch_plan(settings: &SwitchSettings, storage: &Path, app: &Path) -> Result<CommandPlan, String> {
    if settings.cpu_backends.get(TITLE_ID).copied().unwrap_or_default() != CpuBackend::Hybrid {
        return static_launch_plan(settings, storage, app);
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
    apply_profile_options(settings, &config.root, &mut plan)?;
    Ok(plan)
}

fn static_launch_plan(settings: &SwitchSettings, storage: &Path, app: &Path) -> Result<CommandPlan, String> {
    if settings.violet.fps_60 {
        return Err("The 60 FPS patch is not compiled into this static profile; disable it or rebuild the patched game offline".into());
    }
    let config: StaticConfig = serde_json::from_slice(&fs::read(storage.join("configs/violet-static.json"))
        .map_err(|_| "Static Violet requires a verified precompiled profile: configs/violet-static.json")?).map_err(|e|e.to_string())?;
    if !config.manifest.is_file() { return Err("Static Violet bundle is not built; finish the offline build before launching".into()); }
    let script=app.join("scripts/run-violet-update.py");
    if !script.is_file() { return Err("Violet update launcher missing".into()); }
    let mut plan=CommandPlan {
        executable:"python3".into(),
        arguments:vec![script.to_string_lossy().into_owned(),"--root".into(),config.root.to_string_lossy().into_owned(),
            "--static-manifest".into(),config.manifest.to_string_lossy().into_owned()],
        environment:BTreeMap::from([("NEBBY_RUNTIME".into(),"nemo".into())]),
        unset_environment:vec![],working_directory:storage.to_string_lossy().into_owned(),
    };
    apply_profile_options(settings, &config.root, &mut plan)?;
    Ok(plan)
}

fn apply_profile_options(settings: &SwitchSettings, root: &Path, plan: &mut CommandPlan) -> Result<(), String> {
    let controller = settings.controllers.get(TITLE_ID).cloned().unwrap_or_default();
    controller.apply(plan)?;
    let graphics = settings.graphics.get(TITLE_ID).cloned().unwrap_or_default();
    graphics.apply(plan)?;
    // Query the actual prepared runtime, not the unrelated base-game binary.
    for (needed, flag, marker) in [
        (controller.bindings != nebby_core::controller::Settings::default().bindings || controller.deadzone != nebby_core::controller::Settings::default().deadzone,
            "--controller-options", "NEBBY_CONTROLLER_OPTIONS=1"),
        (graphics != graphics::Settings::default(), "--graphics-options", "NEMO_GRAPHICS_OPTIONS=1"),
    ] {
        if needed {
            let output = Command::new(root.join("runtime/nemo")).arg(flag).output().map_err(|e| format!("Cannot query prepared Violet runtime: {e}"))?;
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
    if settings.mouse_look.enabled {
        if !settings.mouse_look.sensitivity.is_finite() || settings.mouse_look.sensitivity<=0.0 {
            return Err("Mouse sensitivity must be positive and finite".into());
        }
        plan.arguments.extend(["--mouse-look".into(),"--mouse-sensitivity".into(),settings.mouse_look.sensitivity.to_string()]);
        if settings.mouse_look.invert_y {plan.arguments.push("--mouse-invert-y".into());}
    }
    // The launcher clears inherited probes and selects the runtime's guarded
    // update-specific native mouse profile only through explicit arguments.
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn static_profile_loads_manifest_without_build_or_hybrid_fallback() {
        let root=fixture();
        fs::write(root.join("scripts/run-violet-update.py"),"# authored static launcher marker").unwrap();
        let manifest=root.join("static-title.json");fs::write(&manifest,"{}").unwrap();
        fs::write(root.join("configs/violet-static.json"),serde_json::json!({"root":root.join("static-profile"),"manifest":manifest}).to_string()).unwrap();
        let mut settings=SwitchSettings::default();settings.violet.update_400=true;
        settings.cpu_backends.insert(TITLE_ID.into(),CpuBackend::WonderStatic);
        let plan=launch_plan(&settings,&root,&root).unwrap();
        assert!(plan.arguments.contains(&"--static-manifest".into()));
        assert!(!plan.arguments.contains(&"--archive".into()));
        assert!(!plan.arguments.contains(&"--mode".into()));
        assert!(plan.arguments[0].ends_with("run-violet-update.py"));
        assert_eq!(settings.cpu_backends[TITLE_ID],CpuBackend::WonderStatic);
        settings.source=root.to_string_lossy().into_owned();
        fs::write(root.join("scripts/build-static-title.py"),"# offline compiler marker").unwrap();
        let build=static_build_plan(&settings,&root).unwrap();
        assert!(build.arguments[0].ends_with("build-static-title.py"));
        assert!(build.arguments.contains(&"--output".into()));
        assert!(!build.arguments.contains(&"--launch".into()));
        settings.violet.fps_60=true;
        assert!(launch_plan(&settings,&root,&root).unwrap_err().contains("not compiled"));
        fs::remove_dir_all(root).unwrap();
    }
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
    #[test] fn fps_toggle_selects_exactly_one_mode_and_explicit_update_mouse() {
        let root=fixture();let mut settings=SwitchSettings::default();settings.violet.fps_60=true;settings.mouse_look.enabled=true;
        let enabled=launch_plan(&settings,&root,&root).unwrap();
        assert!(enabled.arguments.windows(2).any(|p|p==["--mode","dynamic"]));
        assert!(enabled.arguments.contains(&"--update-root".into()));
        assert!(!enabled.environment.contains_key("NEMO_VIOLET_CAMERA_PROBE"));
        assert!(enabled.arguments.contains(&"--mouse-look".into()));
        assert!(enabled.arguments.windows(2).any(|p|p==["--mouse-sensitivity","0.0025"]));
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
