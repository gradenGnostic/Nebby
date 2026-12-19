use nebby_core::*;
use nebby_desktop::*;
fn main() {
    if let Err(e) = run() {
        eprintln!("Nebby: {e}");
        std::process::exit(1);
    }
}
fn run() -> Result<(), String> {
    let desktop = Desktop::new(default_root())?;
    let args:Vec<String>=std::env::args().skip(1).collect();
    if args.first().is_some_and(|s| s == "graphics") {
        let status = nebby_desktop::enhancements::detect();
        println!("{}\n{}\nDLL: {}\nLayer: {}", status.backend_version, status.diagnostic,
            status.dll_path.as_deref().unwrap_or(std::path::Path::new("missing")).display(),
            status.layer_path.as_deref().unwrap_or(std::path::Path::new("missing")).display());
        if args.get(1).is_some_and(|s| s == "check") {
            let settings = desktop.load().map(|c| c.global_enhancements).unwrap_or_default();
            let mut plan = CommandPlan { executable: "/usr/bin/true".into(), arguments: vec![],
                environment: [("NEBBY_RUNTIME".into(), args.get(2).cloned().unwrap_or_else(|| "pokopia_static".into()))].into(),
                unset_environment: vec![], working_directory: desktop.root.to_string_lossy().into_owned() };
            for note in nebby_desktop::enhancements::apply(&mut plan, &settings, &status) { println!("{note}"); }
            println!("{}", serde_json::to_string_pretty(&plan).map_err(|e| e.to_string())?);
            println!("Diagnostic plan only: no game launched; no scanout or pipeline performance measured.");
        }
        return Ok(());
    }
    if args.first().is_some_and(|s|s=="pokopia") {
        return nebby_desktop::pokopia::run_cli(&args[1..],&desktop.root);
    }
    let (mut titles, mods) = manifests()?;
    let c = if desktop.root.join("configs/settings.json").exists() {
        desktop.load()?
    } else {
        let c = Config::new(
            &titles[0],
            default_workspace(),
            desktop
                .root
                .join("profiles/alola/saves")
                .to_string_lossy()
                .into_owned(),
        );
        desktop.save(&c)?;
        c
    };
    desktop.resolve_titles(&c,&mut titles)?;
    let t = titles
        .iter()
        .find(|t| t.id == c.title)
        .ok_or("Selected title missing")?;
    match std::env::args().nth(1).as_deref().unwrap_or("status") {
        "status" => {
            println!("Build state: {}",desktop.native_build_state(&c,t).label());
            for (n, ok) in desktop.verify(&c, t) {
                println!("{n}: {}", if ok { "found" } else { "missing" });
            }
        }
        "plan" => println!(
            "{}",
            serde_json::to_string_pretty(&launch_plan(&c, t, &mods)?).map_err(|e| e.to_string())?
        ),
        "launch" => {
            let status = desktop
                .launch(&launch_plan(&c, t, &mods)?)?
                .wait()
                .map_err(|e| e.to_string())?;
            if !status.success() {
                return Err(format!("Runtime exit: {status}"));
            }
        }
        "build" => {
            recomp::worker([
                c.workspace.clone(),
                join(&c.workspace, &t.input),
                join(&c.workspace, &t.build_manifest),
                managed_tool("3dsrecomp", std::path::Path::new(&c.workspace)).to_string_lossy().into_owned(),
                desktop.root.join("builds").join(&c.title).to_string_lossy().into_owned(),
            ].into_iter())?;
        }
        _ => return Err("Use status | plan | launch | build".into()),
    }
    Ok(())
}
