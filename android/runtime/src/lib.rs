//! Android owns the surface and lifecycle; the runtime owns guest execution.
//! This intentionally excludes Zakuro's desktop frontend and process launcher.
pub use zakuro_core::{Config, FrameOutcome, System, loader};
pub mod library;
#[cfg(target_os="android")]
mod host;

#[path = "../../../../pokemonMoondecomp/tools/external/zakuro/crates/zakuro/src/native_input.rs"]
pub mod native_input;

pub fn open_game(path: &std::path::Path, save_root: &std::path::Path,
                 linked: zakuro_core::recompiled::Linked) -> Result<System, String> {
    native_input::configure();
    loader::load(path, Config {
        region: 2,
        linked: Some(linked),
        find_recompiled: false,
        hardware_renderer: true,
        resolution: 1,
        data_dir: Some(save_root.to_owned()),
        ..Config::default()
    }).map_err(|e| e.to_string())
}
