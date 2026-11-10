//! Separate-process Switch 2 static recompilation. Private content stays in the workspace.
use nebby_core::CommandPlan;
use std::{collections::BTreeMap, path::{Path, PathBuf}, process::Command};

pub const TITLE_ID: &str = "0400A3A01EE4C000";

pub fn project_root() -> PathBuf { super::app_root().join("workspace/pokopia") }

pub fn imported() -> bool { project_root().join("project.json").is_file() }

pub fn ready() -> bool { imported() && project_root().join("build/pokopia").is_file() }

pub fn plan(action: &str, data_root: &Path, extra: &[String]) -> Result<CommandPlan, String> {
    if !cfg!(all(target_os="linux", target_arch="x86_64")) {
        return Err("Pokopia currently requires Linux x86_64; Android is not implemented.".into());
    }
    if !["prepare", "status", "verify", "generate", "build", "launch"].contains(&action) {
        return Err("Use pokopia prepare | status | verify | generate | build | launch".into());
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
    let plan=plan(action,data_root,args.get(1..).unwrap_or_default())?;
    let mut cmd=Command::new(&plan.executable);
    for key in &plan.unset_environment { cmd.env_remove(key); }
    let status=cmd.args(&plan.arguments).envs(&plan.environment)
        .current_dir(&plan.working_directory).status().map_err(|e|e.to_string())?;
    if status.success() { Ok(()) } else { Err(format!("Pokopia {action} failed: {status}")) }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn static_plan_is_separate_from_nemo_and_preserves_spaced_arguments() {
        let p=plan("launch",Path::new("/tmp/Nebby data"),&["--".into(),"--profile".into(),"/tmp/My save".into()]).unwrap();
        assert_eq!(p.environment.get("NEBBY_RUNTIME").unwrap(),"pokopia_static");
        assert!(p.arguments.contains(&"/tmp/My save".into()));
        assert!(!p.arguments.iter().any(|s|s.contains("nemo-build-worker")));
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
