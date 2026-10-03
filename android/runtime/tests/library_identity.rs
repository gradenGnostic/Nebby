use nebby_android_runtime::library::{identify,resolve_shortcut,save_directory,GameEntry};
use std::path::{Path,PathBuf};
fn entry()->GameEntry {GameEntry {
 title_id:"0004000000175E00".into(),display_name:"Pokémon Moon".into(),region:"EUR".into(),revision:"1.0".into(),
 game_path:PathBuf::from("/app/games/moon.cxi"),runtime_target:"pokemon_moon_arm64".into(),icon:None,profile:"default".into(),last_played:None,
}}
#[test]fn missing_dump_rejected(){assert!(identify(Path::new("/no/such/game")).is_err());}
#[test]fn shortcut_resolves_current_library_path(){let games=[entry()];assert_eq!(resolve_shortcut("nebby://launch/0004000000175E00",&games).unwrap().game_path,games[0].game_path);}
#[test]fn unknown_shortcut_rejected(){assert!(resolve_shortcut("nebby://launch/0000000000000000",&[entry()]).is_none());}
#[test]fn deterministic_saves(){assert_eq!(save_directory(Path::new("/app"),&entry()).unwrap(),PathBuf::from("/app/saves/0004000000175E00/default"));}
#[test]fn profile_traversal_rejected(){let mut e=entry();e.profile="../default".into();assert!(save_directory(Path::new("/app"),&e).is_err());}
#[test]fn persistent_entry_roundtrip(){let e=entry();let json=serde_json::to_string(&e).unwrap();assert_eq!(serde_json::from_str::<GameEntry>(&json).unwrap().game_path,e.game_path);}
#[test]fn new_session_drops_stale_input(){
    use nebby_android_runtime::native_input as input;
    input::reset_session();input::update(input::PcInputState::new(1,1.,0.));
    assert_eq!(input::pc_input_buttons(0),1);
    input::reset_session();
    for phase in 0..4 {assert_eq!(input::pc_input_buttons(phase),0);assert_eq!(input::pc_input_vector(1,phase),0);}
    assert_eq!(input::pc_input_axis(1,0),0.);
}
