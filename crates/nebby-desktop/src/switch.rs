//! Switch title import and PokeV-Recomp host bridge. No keys/assets are downloaded.
use nebby_core::{library::ImportedGame, CommandPlan};
use serde::{Deserialize, Serialize};
use sha2::{Digest, Sha256};
use std::{
    fs::{self, File},
    io::{Read, Seek, SeekFrom},
    path::Path,
};

pub use crate::pokev;
#[path = "switch_graphics.rs"]
pub mod graphics;
pub use crate::pokev::Graphics as PokeVGraphics;

/// Nebby's Switch settings now represent one native PokeV-Recomp data root,
/// with Nebby as the front-end. PokeV owns the native runtime and its
/// `larecomp.ini` schema; Nebby owns library, profile and launcher presentation.
#[derive(Clone, Debug, Default, Serialize, Deserialize)]
#[serde(default)]
pub struct Settings {
    pub pokev: pokev::Settings,
    // Pokopia's separate launcher preferences live in the same settings file.
    pub pokopia_low_end: bool,
    pub pokopia_no_shadows: bool,
}

fn read(file: &mut File, offset: u64, size: usize) -> Result<Vec<u8>, String> {
    if offset
        .checked_add(size as u64)
        .is_none_or(|end| end > file.metadata().map(|m| m.len()).unwrap_or(0))
    {
        return Err("Truncated Switch metadata".into());
    }
    let mut bytes = vec![0; size];
    file.seek(SeekFrom::Start(offset))
        .and_then(|_| file.read_exact(&mut bytes))
        .map_err(|e| e.to_string())?;
    Ok(bytes)
}
fn u32_at(bytes: &[u8], offset: usize) -> u32 {
    u32::from_le_bytes(bytes[offset..offset + 4].try_into().unwrap())
}
fn hash(path: &Path) -> Result<String, String> {
    let mut file = File::open(path).map_err(|e| e.to_string())?;
    let mut digest = Sha256::new();
    let mut chunk = [0; 65536];
    loop {
        let n = file.read(&mut chunk).map_err(|e| e.to_string())?;
        if n == 0 {
            break;
        }
        digest.update(&chunk[..n]);
    }
    Ok(format!("{:x}", digest.finalize()))
}
pub fn inspect_directory(path: &Path) -> Result<ImportedGame, String> {
    let root = path.canonicalize().map_err(|e| e.to_string())?;
    let root = if root.file_name().is_some_and(|n| n == "exefs") {
        root.parent().ok_or("Missing title root")?.to_path_buf()
    } else {
        root
    };
    let exefs = root.join("exefs");
    if !root.join("romfs").is_dir() && !root.join("romfs.bin").is_file() {
        return Err("Switch title needs exefs/ and romfs/ or romfs.bin".into());
    }
    let mut meta = File::open(exefs.join("main.npdm"))
        .map_err(|_| "Switch ExeFS main.npdm missing")?;
    let header = read(&mut meta, 0, 0x80)?;
    if &header[..4] != b"META" {
        return Err("Invalid NPDM header".into());
    }
    let offset = u32_at(&header, 0x70) as u64;
    let size = u32_at(&header, 0x74) as u64;
    if size < 0x40
        || offset
            .checked_add(size)
            .is_none_or(|end| end > meta.metadata().map(|m| m.len()).unwrap_or(0))
    {
        return Err("Invalid NPDM ACI0 range".into());
    }
    let aci = read(&mut meta, offset, 0x40)?;
    if &aci[..4] != b"ACI0" {
        return Err("NPDM ACI0 missing".into());
    }
    let id = u64::from_le_bytes(aci[0x10..0x18].try_into().unwrap());
    if id >> 56 != 1 {
        return Err("Not a Switch application program ID".into());
    }
    if !matches!(format!("{id:016X}").as_str(), pokev::TITLE_VIOLET | pokev::TITLE_SCARLET) {
        return Err("This Switch path supports Pokémon Violet and Scarlet 4.0.0 only".into());
    }
    let mut main = File::open(exefs.join("main")).map_err(|_| "Switch ExeFS main missing")?;
    let nso = read(&mut main, 0, 0x100)?;
    if &nso[..4] != b"NSO0" {
        return Err("Plaintext NSO0 main required".into());
    }
    for module in ["rtld", "sdk"] {
        let mut file = File::open(exefs.join(module))
            .map_err(|_| format!("Switch ExeFS {module} missing"))?;
        if read(&mut file, 0, 4)? != b"NSO0" {
            return Err(format!("Invalid NSO module {module}"));
        }
    }
    let build = nso[0x40..0x60]
        .iter()
        .map(|b| format!("{b:02x}"))
        .collect::<String>();
    let mut identity = Sha256::new();
    for module in [
        "main.npdm",
        "rtld",
        "main",
        "subsdk0",
        "subsdk1",
        "subsdk2",
        "subsdk3",
        "sdk",
    ] {
        if exefs.join(module).is_file() {
            identity.update(module.as_bytes());
            identity.update(hash(&exefs.join(module))?.as_bytes());
        }
    }
    Ok(ImportedGame {
        title_id: format!("{id:016X}"),
        content_path: root.to_string_lossy().into_owned(),
        region: "Switch".into(),
        revision: format!("4.0.0 · NSO {}", &build[..16]),
        code_sha256: format!("{:x}", identity.finalize()),
        last_played: None,
    })
}

pub fn import(input: &Path, storage: &Path, settings: &Settings) -> Result<ImportedGame, String> {
    if input.is_dir() {
        inspect_directory(input)
    } else {
        let _ = (storage, settings);
        Err("Prepare imports packaged .nsp/.xci files. Set the game path in Switch settings and use Prepare / Build, or point Nebby at an extracted exefs/romfs folder.".into())
    }
}

pub fn prepare_plan(settings: &Settings) -> Result<CommandPlan, String> {
    pokev::prepare_plan(&settings.pokev)
}

pub fn launch_plan(
    game: &ImportedGame,
    settings: &Settings,
    _storage: &Path,
) -> Result<CommandPlan, String> {
    if !settings.pokev.prepared() {
        return Err("The Switch runtime is not prepared for this game. Use Prepare / Build first.".into());
    }
    let checked = pokev::inspect(&settings.pokev.data_root(), settings.pokev.slot())?;
    if checked.title_id != game.title_id || checked.code_sha256 != game.code_sha256 {
        return Err("Switch content changed; re-import before launch".into());
    }
    pokev::launch_plan(&settings.pokev)
}

pub fn online_plan(settings: &Settings) -> Result<CommandPlan, String> {
    pokev::online_plan(&settings.pokev)
}

pub fn import_prepared(settings: &Settings) -> Result<ImportedGame, String> {
    pokev::inspect(&settings.pokev.data_root(), settings.pokev.slot())
}

pub fn ensure_single_instance() -> Result<(), String> {
    #[cfg(target_os = "linux")]
    {
        if fs::read_dir("/proc").is_ok_and(|entries| {
            entries.filter_map(Result::ok).any(|p| {
                fs::read(p.path().join("cmdline")).is_ok_and(|s| {
                    let args: Vec<&[u8]> = s.split(|b| *b == 0).collect();
                    args.contains(&b"--pokev-runtime".as_slice())
                        && (args.contains(&b"--play".as_slice())
                            || args.contains(&b"--prepare".as_slice()))
                })
            })
        }) {
            return Err("The built-in Switch runtime is already running. Close the game before launching another.".into());
        }
    }
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::path::PathBuf;

    fn fixture() -> PathBuf {
        let path = std::env::temp_dir().join(format!(
            "nebby-switch-{}-{}",
            std::process::id(),
            std::time::SystemTime::now()
                .duration_since(std::time::UNIX_EPOCH)
                .unwrap()
                .as_nanos()
        ));
        fs::create_dir_all(path.join("exefs")).unwrap();
        fs::create_dir(path.join("romfs")).unwrap();
        let mut npdm = vec![0; 0xc0];
        npdm[..4].copy_from_slice(b"META");
        npdm[0x70..0x74].copy_from_slice(&0x80u32.to_le_bytes());
        npdm[0x74..0x78].copy_from_slice(&0x40u32.to_le_bytes());
        npdm[0x80..0x84].copy_from_slice(b"ACI0");
        npdm[0x90..0x98].copy_from_slice(&0x01008F6008C5E000u64.to_le_bytes());
        fs::write(path.join("exefs/main.npdm"), npdm).unwrap();
        let mut nso = vec![0; 256];
        nso[..4].copy_from_slice(b"NSO0");
        nso[0x40..0x60].fill(0x33);
        for name in ["main", "rtld", "sdk"] {
            fs::write(path.join("exefs").join(name), &nso).unwrap();
        }
        path
    }
    #[test]
    fn identity_from_metadata_and_all_modules() {
        let root = fixture();
        let game = inspect_directory(&root).unwrap();
        assert_eq!(game.title_id, pokev::TITLE_VIOLET);
        assert_eq!(
            inspect_directory(&root.join("exefs")).unwrap().content_path,
            game.content_path
        );
        fs::write(root.join("exefs/sdk"), b"NSO0altered").unwrap();
        assert_ne!(inspect_directory(&root).unwrap().code_sha256, game.code_sha256);
        fs::remove_dir_all(root).unwrap();
    }
    #[test]
    fn missing_romfs_and_unsupported_title_fail_closed() {
        let root = fixture();
        fs::remove_dir(root.join("romfs")).unwrap();
        assert!(inspect_directory(&root).is_err());
        fs::remove_dir_all(root).unwrap();
        let root = fixture();
        let mut meta = fs::read(root.join("exefs/main.npdm")).unwrap();
        meta[0x90..0x98].copy_from_slice(&0x0100000000001000u64.to_le_bytes());
        fs::write(root.join("exefs/main.npdm"), meta).unwrap();
        assert!(inspect_directory(&root).unwrap_err().contains("supports"));
        fs::remove_dir_all(root).unwrap();
    }
    #[test]
    fn launch_requires_prepared_data_and_uses_embedded_pokev() {
        let root = fixture();
        let game = inspect_directory(&root).unwrap();
        let mut settings = Settings::default();
        settings.pokev.data_root = root.to_string_lossy().into_owned();
        assert!(launch_plan(&game, &settings, &root).unwrap_err().contains("not prepared"));
        let prepared = root.join("extracted");
        fs::create_dir_all(prepared.join("exefs")).unwrap();
        fs::create_dir_all(prepared.join("romfs")).unwrap();
        for name in ["main.npdm", "main", "rtld", "sdk"] {
            fs::copy(root.join("exefs").join(name), prepared.join("exefs").join(name)).unwrap();
        }
        let plan = launch_plan(&game, &settings, &root).unwrap();
        assert_eq!(plan.environment["NEBBY_RUNTIME"], "pokev");
        assert!(plan.arguments.contains(&"--pokev-runtime".into()));
        assert!(plan.arguments.contains(&"--play".into()));
        fs::remove_dir_all(root).unwrap();
    }
    #[test]
    fn package_import_is_deferred_to_pokev_prepare() {
        let root = fixture();
        let path = root.join("owned.nsp");
        fs::write(&path, b"PFS0").unwrap();
        let settings = Settings::default();
        assert!(import(&path, &root, &settings).unwrap_err().contains("Prepare"));
        fs::remove_dir_all(root).unwrap();
    }
}
