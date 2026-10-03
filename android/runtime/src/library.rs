//! Shared library/import identity; Android SAF supplies an app-owned file.
use serde::{Deserialize, Serialize};
use sha2::{Digest, Sha256};
use std::path::{Path, PathBuf};

#[derive(Clone, Debug, Serialize, Deserialize)]
pub struct GameEntry {
    pub title_id: String,
    pub display_name: String,
    pub region: String,
    pub revision: String,
    pub game_path: PathBuf,
    pub runtime_target: String,
    pub icon: Option<String>,
    pub profile: String,
    pub last_played: Option<u64>,
}

pub fn identify(path: &Path) -> Result<GameEntry, String> {
    // Validate the container before invoking parsers that expect complete spans.
    let image = zakuro_fs::RomImage::open(path).map_err(|e| e.to_string())?;
    let data = image.data();
    if data.len() < 0x200 { return Err("Game dump is truncated".into()); }
    let offset = if zakuro_fs::Ncsd::detect(data) {
        let cartridge = zakuro_fs::Ncsd::parse(data).map_err(|e| e.to_string())?;
        cartridge.executable_partition().map_err(|e| e.to_string())?.offset
    } else if zakuro_fs::NcchHeader::detect(data) { 0 }
    else { return Err("Requires a compatible decrypted CXI or 3DS dump".into()); };
    let partition = data.get(usize::try_from(offset).map_err(|_| "Invalid offset")?..)
        .ok_or("Invalid partition offset")?;
    if partition.len() < 0x800 { return Err("Executable partition is truncated".into()); }
    let ncch = zakuro_fs::NcchHeader::parse(partition).map_err(|e| e.to_string())?;
    if !ncch.is_decrypted() { return Err("Encrypted dump: supply the same decrypted format supported on desktop".into()); }
    if ncch.program_id != 0x0004000000175E00 { return Err(format!("Unsupported title {:016X}", ncch.program_id)); }
    for (offset, size) in [(ncch.exefs_offset,ncch.exefs_size),(ncch.romfs_offset,ncch.romfs_size)] {
        if offset.checked_add(size).is_none_or(|end| end > partition.len() as u64) {
            return Err("Game partition is truncated".into());
        }
    }
    let game = std::panic::catch_unwind(|| zakuro_fs::Title::load(path))
        .map_err(|_| "Malformed game container")?.map_err(|e| e.to_string())?;
    let code = game.code().map_err(|e| e.to_string())?;
    let hash = format!("{:x}", Sha256::digest(&code));
    if hash != "fbe0ce6da21542542f49645fff78ba1b7e5e7cc172ce4daceeb5c26ab54adba1" {
        return Err("Unsupported executable revision; this build needs Moon EUR base v1.0".into());
    }
    Ok(GameEntry {
        title_id: "0004000000175E00".into(), display_name: "Pokémon Moon".into(),
        region: "EUR".into(), revision: "1.0".into(), game_path: path.to_owned(),
        runtime_target: "pokemon_moon_arm64".into(), icon: None, profile: "default".into(), last_played: None,
    })
}

pub fn save_directory(root: &Path, entry: &GameEntry) -> Result<PathBuf, String> {
    if entry.title_id.len()!=16 || !entry.title_id.bytes().all(|b| b.is_ascii_hexdigit()) ||
       entry.profile.is_empty() || !entry.profile.bytes().all(|b| b.is_ascii_alphanumeric() || b==b'_' || b==b'-') {
        return Err("Invalid game/profile identity".into());
    }
    Ok(root.join("saves").join(&entry.title_id).join(&entry.profile))
}

pub fn resolve_shortcut<'a>(uri: &str, games: &'a [GameEntry]) -> Option<&'a GameEntry> {
    let id=uri.strip_prefix("nebby://launch/")?;
    games.iter().find(|entry| entry.title_id == id)
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test] fn missing_dump_is_rejected() { assert!(identify(Path::new("/no/such/dump")).is_err()); }
    #[test] fn empty_shortcut_is_rejected() { assert!(resolve_shortcut("nebby://launch/", &[]).is_none()); }
}
