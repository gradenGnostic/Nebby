//! Separate-process Switch 2 static recompilation. Private content stays in the workspace.
use nebby_core::CommandPlan;
use std::{collections::BTreeMap, path::{Path, PathBuf}, process::Command};

pub const TITLE_ID: &str = "0400A3A01EE4C000";

pub fn project_root() -> PathBuf { super::app_root().join("workspace/pokopia") }

pub fn imported() -> bool { project_root().join("project.json").is_file() }

fn external_runtime(data_root: &Path) -> Option<PathBuf> {
    let config: nebby_core::Config = serde_json::from_slice(&std::fs::read(data_root.join("configs/settings.json")).ok()?).ok()?;
    config.runtime_executables.get(TITLE_ID).map(PathBuf::from).filter(|p| p.is_file())
}

pub fn ready() -> bool { external_runtime(&super::default_root()).is_some() || (imported() && project_root().join("build/pokopia").is_file()) }

pub fn plan(action: &str, data_root: &Path, extra: &[String]) -> Result<CommandPlan, String> {
    if !cfg!(all(target_os="linux", target_arch="x86_64")) {
        return Err("Pokopia currently requires Linux x86_64; Android is not implemented.".into());
    }
    if !["prepare", "status", "verify", "generate", "build", "launch"].contains(&action) {
        return Err("Use pokopia prepare | status | verify | generate | build | launch".into());
    }
    // A user-selected existing runtime/wrapper is never rebuilt by this path.
    if action == "launch" {
        if let Some(executable) = external_runtime(data_root) {
            let mut environment = BTreeMap::from([("NEBBY_RUNTIME".into(), "pokopia_static".into())]);
            let mut arguments = Vec::new();
            for arg in extra {
                match arg.as_str() {
                    "--low-end" => { environment.insert("TOTK_LOW_END".into(), "1".into()); },
                    "--no-shadows" => { environment.insert("TOTK_NO_SHADOWS".into(), "1".into()); },
                    _ => arguments.push(arg.clone()),
                }
            }
            return Ok(CommandPlan { executable: executable.to_string_lossy().into_owned(), arguments, environment,
                unset_environment: vec![], working_directory: executable.parent().unwrap_or(Path::new(".")).to_string_lossy().into_owned() });
        }
    }
    let script=super::app_root().join("scripts/pokopia.py");
    if !script.is_file() { return Err("Pokopia pipeline script is missing.".into()); }
    let mut arguments=vec![script.to_string_lossy().into_owned(), "--project".into(),
        project_root().to_string_lossy().into_owned(), "--data-root".into(),
        data_root.to_string_lossy().into_owned(), action.into()];
    arguments.extend_from_slice(extra);
    Ok(CommandPlan { executable:"python3".into(), arguments,
        environment:BTreeMap::from([("NEBBY_RUNTIME".into(),"pokopia_static".into())]),
        unset_environment:vec!["LD_LIBRARY_PATH".into()],
        working_directory:super::app_root().to_string_lossy().into_owned() })
}

pub fn run_cli(args: &[String], data_root: &Path) -> Result<(), String> {
    let action=args.first().map(String::as_str).unwrap_or("status");
    let mut plan=plan(action,data_root,args.get(1..).unwrap_or_default())?;
    if action == "launch" {
        let desktop = super::Desktop::new(data_root.to_path_buf())?;
        let settings = desktop.load().map(|c| c.global_enhancements).unwrap_or_default();
        for note in super::enhancements::apply(&mut plan, &settings, &super::enhancements::detect()) { eprintln!("Nebby graphics: {note}"); }
    }
    let runtime_plan=plan;
    let plan=super::enhancements::supervised_plan(&runtime_plan,data_root)?;
    if let Some(reason)=plan.environment.get("NEBBY_GRAPHICS_FALLBACK_REASON"){eprintln!("Nebby graphics: {reason}; launching normally without FG.");}
    let mut cmd=Command::new(&plan.executable);
    for key in &plan.unset_environment { cmd.env_remove(key); }
    cmd.args(&plan.arguments).envs(&plan.environment).current_dir(&plan.working_directory);
    if action=="launch"{super::prepare_runtime_libraries(&mut cmd,&runtime_plan);}
    let status=cmd.status().map_err(|e|e.to_string())?;
    if status.success() { Ok(()) } else { Err(format!("Pokopia {action} failed: {status}")) }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn static_plan_is_separate_from_other_runtime_workers_and_preserves_spaced_arguments() {
        let p=plan("launch",Path::new("/tmp/Nebby data"),&["--".into(),"--profile".into(),"/tmp/My save".into()]).unwrap();
        assert_eq!(p.environment.get("NEBBY_RUNTIME").unwrap(),"pokopia_static");
        assert!(p.arguments.contains(&"/tmp/My save".into()));
        assert!(!p.arguments.iter().any(|s|s.contains("pokev") || s.contains("build-worker")));
        assert!(p.unset_environment.contains(&"LD_LIBRARY_PATH".into()));
        assert!(plan("unknown",Path::new("/tmp"),&[]).is_err());
    }
    #[test]
    fn no_shadows_flag_reaches_the_launch_plan() {
        let p=plan("launch",Path::new("/tmp"),&["--low-end".into(),"--no-shadows".into()]).unwrap();
        assert!(p.arguments.iter().any(|a|a=="--low-end"));
        assert_eq!(p.arguments.last().unwrap(),"--no-shadows");
    }
    #[test]
    fn low_end_flag_reaches_the_launch_plan() {
        let p=plan("launch",Path::new("/tmp"),&["--low-end".into()]).unwrap();
        assert!(p.arguments.iter().any(|a|a=="--low-end"));
        assert_eq!(p.arguments.last().unwrap(),"--low-end");
    }
}
