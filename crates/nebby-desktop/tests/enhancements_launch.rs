//! Common launch boundary tests: no game data, DLL, or GPU required.
#[cfg(unix)]
#[test]
fn ordinary_child_receives_disabled_policy_not_inherited_fg_settings() {
    use nebby_core::CommandPlan;
    let stamp = std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).unwrap().as_nanos();
    let root = std::env::temp_dir().join(format!("nebby-global-launch-{}-{stamp}", std::process::id()));
    let desktop = nebby_desktop::Desktop::new(root.clone()).unwrap();
    let plan = CommandPlan {
        executable: "/usr/bin/env".into(), arguments: vec![],
        environment: [("NEBBY_RUNTIME".into(), "future_test".into()), ("LSFGVK_ENV".into(), "1".into()),
            ("LSFG_DLL_PATH".into(), "/must/not/inject.dll".into())].into(),
        unset_environment: vec![], working_directory: root.to_string_lossy().into_owned(),
    };
    assert!(desktop.command(&plan, "launch").unwrap().wait().unwrap().success());
    let log = std::fs::read_to_string(root.join("logs/launch.log")).unwrap();
    assert!(log.lines().any(|l| l == "DISABLE_LSFGVK=1"));
    assert!(log.lines().any(|l| l == "DISABLE_LSFG=1"));
    assert!(!log.lines().any(|l| l.starts_with("LSFGVK_ENV=")));
    assert!(!log.contains("/must/not/inject.dll"));
    assert!(root.join("builds/launch-plan.json").is_file());
    assert!(plan.environment.contains_key("LSFGVK_ENV"), "Original plan is not mutated");
    std::fs::remove_dir_all(root).unwrap();
}
