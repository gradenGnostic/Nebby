use nebby_desktop::{local_wireless::LocalWireless, pokev};

fn main() -> Result<(), String> {
    let settings = pokev::Settings {
        local_wireless: true,
        keys: std::env::args().nth(1).unwrap_or_default(),
        ..Default::default()
    };
    let mut lw = LocalWireless::start(&settings)?.ok_or("local wireless was not enabled")?;
    println!("status: {}", lw.status());
    let mut plan = nebby_core::CommandPlan {
        executable: "true".into(),
        arguments: vec![],
        environment: Default::default(),
        unset_environment: vec![],
        working_directory: ".".into(),
    };
    lw.apply(&mut plan);
    for (k, v) in &plan.environment { println!("{k}={v}"); }
    lw.stop();
    println!("stopped");
    Ok(())
}
