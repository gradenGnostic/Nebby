//! Synthetic library metadata, not a retail dump or game-boot test.
use nebby_core::{Config,Storage,library::{Library,ImportedGame}};
use nebby_desktop::Desktop;
use std::{path::PathBuf,process::Command};

#[test]
fn cli_and_ui_resolver_use_imported_path_not_manifest_fallback(){
    let repo=PathBuf::from(env!("CARGO_MANIFEST_DIR")).join("../..").canonicalize().unwrap();
    let root=std::env::temp_dir().join(format!("nebby-cli-import-{}",std::process::id()));
    let desktop=Desktop::new(root.clone()).unwrap();
    let mut titles=vec![serde_json::from_slice::<nebby_core::Title>(&std::fs::read(repo.join("titles/moon.json")).unwrap()).unwrap()];
    let config=Config::new(&titles[0],root.join("sdk").to_string_lossy().into_owned(),root.join("saves").to_string_lossy().into_owned());
    desktop.save(&config).unwrap();
    let input=root.join("Pokémon imported elsewhere.cxi");
    std::fs::write(&input,b"synthetic metadata fixture; not a game").unwrap();
    let policy=nebby_core::library::catalog().into_iter().find(|t|t.title_id==config.title).unwrap();
    let game=ImportedGame{title_id:config.title.clone(),content_path:input.to_string_lossy().into_owned(),region:policy.compatible_region.unwrap(),revision:policy.compatible_revision.unwrap(),code_sha256:policy.native_code_sha256.unwrap(),last_played:None};
    let library=Library{games:std::collections::BTreeMap::from([(game.title_id.clone(),game.clone())])};
    desktop.save_library(&library).unwrap();
    desktop.resolve_titles(&config,&mut titles).unwrap();
    assert_eq!(titles[0].input,game.content_path); // Same resolver used by UI.
    let output=Command::new(env!("CARGO_BIN_EXE_nebby-cli")).arg("plan")
        .env("NEBBY_APP_ROOT",&repo).env("NEBBY_DATA_DIR",&root).env_remove("NEBBY_PORTABLE")
        .output().unwrap();
    assert!(output.status.success(),"{}",String::from_utf8_lossy(&output.stderr));
    let plan:nebby_core::CommandPlan=serde_json::from_slice(&output.stdout).unwrap();
    assert_eq!(plan.arguments[0],game.content_path);
    let mut wrong=game;wrong.title_id="000400000011C500".into();
    let mut library=library;library.games.insert(config.title.clone(),wrong);desktop.save_library(&library).unwrap();
    assert!(desktop.resolve_titles(&config,&mut titles).unwrap_err().contains("identity mismatch"));
    assert!(!desktop.read("configs/settings.json").unwrap().is_empty());
    std::fs::remove_dir_all(root).unwrap();
}

#[test]
fn incompatible_other_title_does_not_block_library_browsing(){
    let repo=PathBuf::from(env!("CARGO_MANIFEST_DIR")).join("../..");
    let root=std::env::temp_dir().join(format!("nebby-invalid-import-{}",std::process::id()));
    let desktop=Desktop::new(root.clone()).unwrap();
    let mut titles:Vec<nebby_core::Title>=["moon","alpha-sapphire"].iter().map(|name|
        serde_json::from_slice(&std::fs::read(repo.join(format!("titles/{name}.json"))).unwrap()).unwrap()).collect();
    let config=Config::new(&titles[0],root.join("sdk").to_string_lossy().into_owned(),root.join("saves").to_string_lossy().into_owned());
    let mut library=Library::default();
    for title in &titles{
        let policy=nebby_core::library::catalog().into_iter().find(|p|p.title_id==title.id).unwrap();
        library.games.insert(title.id.clone(),ImportedGame{title_id:title.id.clone(),content_path:root.join(format!("{}.cxi",title.id)).to_string_lossy().into_owned(),region:policy.compatible_region.unwrap(),revision:policy.compatible_revision.unwrap(),code_sha256:policy.native_code_sha256.unwrap(),last_played:Some(42)});
    }
    let alpha=library.games.get_mut("000400000011C500").unwrap();
    alpha.region="Unknown (metadata pending)".into();alpha.revision="Unknown".into();alpha.code_sha256="old compressed hash".into();
    desktop.save_library(&library).unwrap();
    let original=desktop.read("configs/library.json").unwrap();
    let (resolved,issues)=desktop.resolve_titles_with_issues(&config,&mut titles).unwrap();
    assert_eq!(issues.len(),1);
    assert!(issues["000400000011C500"].contains("Unsupported region"));
    assert_eq!(titles[0].input,resolved.games[&titles[0].id].content_path);
    assert_eq!(desktop.read("configs/library.json").unwrap(),original);
    assert!(desktop.resolve_titles(&config,&mut titles).is_err()); // Strict callers still reject it.
    std::fs::remove_dir_all(root).unwrap();
}
