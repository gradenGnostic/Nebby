//! PokeV-Recomp host bridge.
//!
//! Nebby owns the library, profile, mod, save and online UI. PokeV-Recomp is
//! the native SV runtime: it imports the user's own 4.0.0 files, compiles the
//! game code locally, and runs the resulting native program. This module talks
//! to that runtime through its documented command line and data-root files
//! rather than replacing its launcher internals or copying its UI.
use nebby_core::{library::ImportedGame, CommandPlan};
use serde::{Deserialize, Serialize};
use sha2::{Digest, Sha256};
use std::{
    collections::{BTreeMap, BTreeSet},
    fs::{self, File},
    io::{Read, Seek},
    path::{Path, PathBuf},
    process::{Command, Stdio},
};

pub const TITLE_VIOLET: &str = "01008F6008C5E000";
pub const TITLE_SCARLET: &str = "0100A3D008C5C000";
pub const VIOLET: &str = "violet";
pub const SCARLET: &str = "scarlet";

const INI: &str = "larecomp.ini";
const SESSION: &str = "nextendo-session.json";

#[derive(Clone, Debug, Serialize, Deserialize)]
#[serde(default)]
pub struct Settings {
    /// Legacy compatibility field for older Nebby configs. The PokeV runtime
    /// is now linked into Nebby and launched as `nebby --pokev-runtime`.
    pub executable: String,
    /// PokeV's writable data root (contains extracted/, save/, mods/ and larecomp.ini).
    pub data_root: String,
    /// Inputs passed to PokeV's documented `--prepare` step.
    pub game: String,
    pub update: String,
    pub dlc1: String,
    pub dlc2: String,
    pub keys: String,
    pub title_keys: String,
    /// "violet" or "scarlet"; PokeV supports both from one data root.
    pub active_game: String,
    /// Opt-in Nextendo Online. Off by default, matching PokeV.
    pub online_enabled: bool,
    /// Opt-in NebbyLDN local wireless. Independent of Nextendo; needs an ESP32-S3 and CAP_NET_ADMIN.
    pub local_wireless: bool,
    /// The user-facing nextendo account name, if a successful secure sign-in
    /// produced PokeV's process-local session for this data root.
    pub nextendo_account: String,
    pub nextendo_pid: u64,
    /// Optional override for tests and portable profiles. Empty uses Nebby's
    /// own private `nextendo/session.json`.
    pub nextendo_session: String,
}
impl Default for Settings {
    fn default() -> Self {
        let root = crate::app_root();
        Self {
            executable: String::new(),
            data_root: root
                .join("profiles/pokev")
                .to_string_lossy()
                .into_owned(),
            game: String::new(),
            update: String::new(),
            dlc1: String::new(),
            dlc2: String::new(),
            keys: String::new(),
            title_keys: String::new(),
            active_game: VIOLET.into(),
            online_enabled: false,
            local_wireless: false,
            nextendo_account: String::new(),
            nextendo_pid: 0,
            nextendo_session: String::new(),
        }
    }
}
impl Settings {
    pub fn data_root(&self) -> PathBuf {
        if self.data_root.trim().is_empty() {
            crate::app_root().join("profiles/pokev")
        } else {
            PathBuf::from(&self.data_root)
        }
    }
    pub fn slot(&self) -> &'static str {
        if self.active_game == SCARLET {
            SCARLET
        } else {
            VIOLET
        }
    }
    pub fn title_id(&self) -> &'static str {
        if self.slot() == SCARLET {
            TITLE_SCARLET
        } else {
            TITLE_VIOLET
        }
    }
    pub fn prepared(&self) -> bool {
        prepared(&self.data_root(), self.slot())
    }
    fn window_environment(&self) -> BTreeMap<String, String> {
        let mut environment = BTreeMap::from([(
            "NEBBY_GAME_TITLE".into(),
            if self.slot() == SCARLET { "Pokémon Scarlet" } else { "Pokémon Violet" }.into(),
        )]);
        let icon = crate::app_root()
            .join("assets/steamgriddb")
            .join(format!("{}-icons.png", self.title_id()));
        if icon.is_file() {
            environment.insert(
                "NEBBY_GAME_ICON".into(),
                icon.to_string_lossy().into_owned(),
            );
        }
        environment
    }
    pub fn nextendo_session(&self) -> PathBuf {
        if self.nextendo_session.trim().is_empty() {
            crate::default_root().join("nextendo/session.json")
        } else {
            PathBuf::from(&self.nextendo_session)
        }
    }
    /// Nebby is both the launcher and the embedded PokeV host. A child process
    /// of the same executable runs the linked runtime, so no external PokeV
    /// launcher or AppImage is required.
    fn runtime_executable(&self) -> Result<PathBuf, String> {
        let executable = std::env::current_exe()
            .map_err(|error| format!("Cannot locate the Nebby runtime: {error}"))?;
        executable
            .canonicalize()
            .map_err(|error| format!("Cannot locate the Nebby runtime: {error}"))
    }
    pub fn write_files(&self) -> Result<(), String> {
        let root = self.data_root();
        fs::create_dir_all(root.join("mods")).map_err(|e| e.to_string())?;
        fs::create_dir_all(root.join("save")).map_err(|e| e.to_string())?;
        let mut values = BTreeMap::new();
        values.insert("active_game".into(), self.slot().to_string());
        values.insert(
            "net_enabled".into(),
            if self.online_enabled { "1" } else { "0" }.into(),
        );
        self.graphics().apply(&mut values);
        write_ini(&root, &values)
    }
    pub fn graphics(&self) -> Graphics {
        Graphics::read(&self.data_root())
    }
}

/// Graphics knobs are written to `larecomp.ini`, which is PokeV's own settings
/// file. Unknown keys and comments are preserved.
#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
#[serde(default)]
pub struct Graphics {
    pub fullscreen: bool,
    pub aspect: String,
    pub fps60: bool,
    pub resolution: String,
    pub upscaler: String,
    pub antialias: String,
    pub aniso16: bool,
    pub shadow_resolution: u32,
    pub ambient_occlusion: u32,
    pub indirect_light: u32,
    pub volume: f32,
    pub reverb: bool,
    pub show_fps: bool,
}
impl Default for Graphics {
    fn default() -> Self {
        Self {
            fullscreen: false,
            aspect: "original".into(),
            fps60: true,
            resolution: "1x".into(),
            upscaler: "auto".into(),
            antialias: "off".into(),
            aniso16: true,
            shadow_resolution: 1,
            ambient_occlusion: 0,
            indirect_light: 0,
            volume: 1.0,
            reverb: true,
            show_fps: false,
        }
    }
}
impl Graphics {
    pub fn read(root: &Path) -> Self {
        let ini = read_ini(root);
        let mut out = Self::default();
        if let Some(v) = ini.get("fullscreen") {
            out.fullscreen = v != "0";
        }
        if let Some(v) = ini.get("aspect") {
            out.aspect = v.clone();
        }
        if let Some(v) = ini.get("fps60") {
            out.fps60 = v != "0";
        }
        if let Some(v) = ini.get("resolution") {
            out.resolution = v.clone();
        }
        if let Some(v) = ini.get("upscaler") {
            out.upscaler = v.clone();
        }
        if let Some(v) = ini.get("antialias") {
            out.antialias = v.clone();
        }
        if let Some(v) = ini.get("aniso16") {
            out.aniso16 = v != "0";
        }
        if let Some(v) = ini.get("shadow_resolution").and_then(|v| v.parse().ok()) {
            out.shadow_resolution = v;
        }
        if let Some(v) = ini.get("ambient_occlusion").and_then(|v| v.parse().ok()) {
            out.ambient_occlusion = v;
        }
        if let Some(v) = ini.get("indirect_light").and_then(|v| v.parse().ok()) {
            out.indirect_light = v;
        }
        if let Some(v) = ini.get("volume").and_then(|v| v.parse().ok()) {
            out.volume = v;
        }
        if let Some(v) = ini.get("reverb") {
            out.reverb = v != "0";
        }
        if let Some(v) = ini.get("show_fps") {
            out.show_fps = v != "0";
        }
        out
    }
    pub fn validate(&self) -> Result<(), String> {
        if !["original", "unlocked"].contains(&self.aspect.as_str())
            || !["auto", "match", "dynamic", "25%", "50%", "75%", "1x", "1.5x", "2x", "3x", "4x"]
                .contains(&self.resolution.as_str())
            || !["auto", "bilinear", "fsr1", "xess"].contains(&self.upscaler.as_str())
            || !["off", "smaa"].contains(&self.antialias.as_str())
            || !(1..=4).contains(&self.shadow_resolution)
            || self.ambient_occlusion > 3
            || self.indirect_light > 3
            || !self.volume.is_finite() || !(0.0..=2.0).contains(&self.volume)
        {
            return Err("Invalid Switch graphics settings".into());
        }
        Ok(())
    }
    pub fn apply(&self, values: &mut BTreeMap<String, String>) {
        values.insert("fullscreen".into(), bool_ini(self.fullscreen));
        values.insert("aspect".into(), self.aspect.clone());
        values.insert("fps60".into(), bool_ini(self.fps60));
        values.insert("resolution".into(), self.resolution.clone());
        values.insert("upscaler".into(), self.upscaler.clone());
        values.insert("antialias".into(), self.antialias.clone());
        values.insert("aniso16".into(), bool_ini(self.aniso16));
        values.insert(
            "shadow_resolution".into(),
            self.shadow_resolution.to_string(),
        );
        values.insert(
            "ambient_occlusion".into(),
            self.ambient_occlusion.to_string(),
        );
        values.insert("indirect_light".into(), self.indirect_light.to_string());
        values.insert("volume".into(), format!("{:.2}", self.volume));
        values.insert("reverb".into(), bool_ini(self.reverb));
        values.insert("show_fps".into(), bool_ini(self.show_fps));
    }
    pub fn save(&self, root: &Path) -> Result<(), String> {
        self.validate()?;
        let mut values = BTreeMap::new();
        self.apply(&mut values);
        write_ini(root, &values)
    }
}
fn bool_ini(value: bool) -> String {
    if value { "1".into() } else { "0".into() }
}

/// PokeV's data root holds one game under `extracted/` (the first title) and
/// the other under `games/<slot>/`. Violet is the first title; Scarlet is the
/// optional second title.
pub fn content_root(root: &Path, slot: &str) -> PathBuf {
    let second = root.join("games").join(slot);
    if second.join("exefs/main").is_file() {
        return second;
    }
    let first = root.join("extracted");
    if first.join("exefs/main").is_file() {
        let expected = u64::from_str_radix(if slot == SCARLET { TITLE_SCARLET } else { TITLE_VIOLET }, 16).ok();
        if program_id(&first).is_some_and(|id| Some(id) == expected) {
            return first;
        }
    }
    second
}
fn program_id(content: &Path) -> Option<u64> {
    let mut file = File::open(content.join("exefs/main.npdm")).ok()?;
    let mut header = [0u8; 0x80];
    file.read_exact(&mut header).ok()?;
    if &header[..4] != b"META" { return None; }
    let offset = u32::from_le_bytes(header[0x70..0x74].try_into().ok()?) as u64;
    let size = u32::from_le_bytes(header[0x74..0x78].try_into().ok()?) as u64;
    if size < 0x40 { return None; }
    let mut aci = [0u8; 0x40];
    file.seek(std::io::SeekFrom::Start(offset)).ok()?;
    file.read_exact(&mut aci).ok()?;
    if &aci[..4] != b"ACI0" { return None; }
    Some(u64::from_le_bytes(aci[0x10..0x18].try_into().ok()?))
}
pub fn prepared(root: &Path, slot: &str) -> bool {
    let content = content_root(root, slot);
    content.join("exefs/main").is_file()
        && content.join("exefs/rtld").is_file()
        && content.join("exefs/sdk").is_file()
        && (content.join("romfs.bin").is_file() || content.join("romfs").is_dir())
}
fn sha256_hex(path: &Path) -> Result<String, String> {
    let mut file = File::open(path).map_err(|e| e.to_string())?;
    let mut digest = Sha256::new();
    let mut buf = [0u8; 65536];
    loop {
        let n = file.read(&mut buf).map_err(|e| e.to_string())?;
        if n == 0 {
            break;
        }
        digest.update(&buf[..n]);
    }
    Ok(format!("{:x}", digest.finalize()))
}
pub fn inspect(root: &Path, slot: &str) -> Result<ImportedGame, String> {
    let content = content_root(root, slot);
    let actual = program_id(&content).ok_or("Switch game files are not prepared yet")?;
    let expected = u64::from_str_radix(if slot == SCARLET { TITLE_SCARLET } else { TITLE_VIOLET }, 16)
        .map_err(|_| "Invalid Switch title identity")?;
    if actual != expected {
        return Err("The Switch data folder does not contain the selected game version".into());
    }
    let main = content.join("exefs/main");
    let mut file = File::open(&main).map_err(|_| "Switch game files are not prepared yet")?;
    let mut header = [0u8; 0x60];
    file.read_exact(&mut header)
        .map_err(|_| "Switch ExeFS main is truncated")?;
    if &header[..4] != b"NSO0" {
        return Err("Switch ExeFS main is not a plaintext NSO0".into());
    }
    let build = header[0x40..0x60]
        .iter()
        .map(|b| format!("{b:02x}"))
        .collect::<String>();
    let mut digest = Sha256::new();
    for module in ["main.npdm", "rtld", "main", "subsdk0", "subsdk1", "subsdk2", "subsdk3", "sdk"] {
        let path = content.join("exefs").join(module);
        if path.is_file() {
            digest.update(module.as_bytes());
            digest.update(sha256_hex(&path)?.as_bytes());
        }
    }
    Ok(ImportedGame {
        title_id: format!("{actual:016X}"),
        content_path: root.to_string_lossy().into_owned(),
        region: "Switch".into(),
        revision: format!("4.0.0 · NSO {}", &build[..16]),
        code_sha256: format!("{:x}", digest.finalize()),
        last_played: None,
    })
}

pub fn prepare_plan(settings: &Settings) -> Result<CommandPlan, String> {
    let executable = settings.runtime_executable()?;
    let root = settings.data_root();
    if settings.game.trim().is_empty() {
        return Err("Choose your own Pokémon Scarlet/Violet 4.0.0 game file or extracted folder.".into());
    }
    fs::create_dir_all(&root).map_err(|e| e.to_string())?;
    settings.write_files()?;
    ensure_runtime_tools(&root)?;
    let mut environment = BTreeMap::from([
        ("LARECOMP_DATA_ROOT".into(), root.to_string_lossy().into_owned()),
        ("NEBBY_RUNTIME".into(), "pokev".into()),
    ]);
    environment.extend(runtime_tool_environment(&root));
    environment.extend(settings.window_environment());
    let mut arguments = vec![
        "--pokev-runtime".into(),
        "--prepare".into(),
        "--game-slot".into(),
        settings.slot().into(),
    ];
    for (flag, value) in [
        ("--game", &settings.game),
        ("--update", &settings.update),
        ("--dlc", &settings.dlc1),
    ] {
        if !value.trim().is_empty() {
            arguments.push(flag.into());
            arguments.push(value.clone());
        }
    }
    if !settings.dlc2.trim().is_empty() {
        arguments.push("--dlc".into());
        arguments.push(settings.dlc2.clone());
    }
    for (flag, value) in [
        ("--keys", &settings.keys),
        ("--title-keys", &settings.title_keys),
    ] {
        if !value.trim().is_empty() {
            arguments.push(flag.into());
            arguments.push(value.clone());
        }
    }
    arguments.push("--data".into());
    arguments.push(root.to_string_lossy().into_owned());
    Ok(CommandPlan {
        executable: executable.to_string_lossy().into_owned(),
        arguments,
        environment,
        unset_environment: vec![
            "LARECOMP_NEXTENDO_EXPERIMENT".into(),
            "LARECOMP_FORCE_LAUNCHER".into(),
            "NEBBY_NEXTENDO_SESSION".into(),
        ],
        working_directory: root.to_string_lossy().into_owned(),
    })
}

/// Offline play through Nebby's embedded PokeV runtime. No PokeV launcher
/// window, AppImage or external process entry point is involved.
pub fn launch_plan(settings: &Settings) -> Result<CommandPlan, String> {
    let executable = settings.runtime_executable()?;
    let root = settings.data_root();
    if !prepared(&root, settings.slot()) {
        return Err("The Switch runtime is not prepared for this game. Use Prepare / Build first.".into());
    }
    if settings.online_enabled {
        return Err("Nextendo Online is enabled. Use the Nextendo sign-in/play action, or turn Online OFF for offline play.".into());
    }
    let _ = ensure_runtime_tools(&root);
    settings.write_files()?;
    Ok(CommandPlan {
        executable: executable.to_string_lossy().into_owned(),
        arguments: vec![
            "--pokev-runtime".into(),
            "--play".into(),
            "--game-slot".into(),
            settings.slot().into(),
            "--data".into(),
            root.to_string_lossy().into_owned(),
        ],
        environment: {
            let mut environment = BTreeMap::from([
                ("LARECOMP_DATA_ROOT".into(), root.to_string_lossy().into_owned()),
                ("NEBBY_RUNTIME".into(), "pokev".into()),
            ]);
            environment.extend(settings.window_environment());
            environment
        },
        unset_environment: vec![
            "LARECOMP_NEXTENDO_EXPERIMENT".into(),
            "LARECOMP_FORCE_LAUNCHER".into(),
            "NEBBY_NEXTENDO_SESSION".into(),
        ],
        working_directory: root.to_string_lossy().into_owned(),
    })
}

/// Online play with Nebby's own Nextendo sign-in. Nebby performs OAuth in the
/// browser, writes a private session for its embedded runtime, and passes it
/// to PokeV's same-process runtime handoff in the Nebby child process.
pub fn online_plan(settings: &Settings) -> Result<CommandPlan, String> {
    let executable = settings.runtime_executable()?;
    let root = settings.data_root();
    if !prepared(&root, settings.slot()) {
        return Err("The Switch runtime is not prepared for this game. Use Prepare / Build first.".into());
    }
    let session = settings.nextendo_session();
    if !session.is_file() {
        return Err("Sign in to Nextendo in Nebby first. The account is shared with the embedded runtime.".into());
    }
    let complete = fs::read(&session)
        .ok()
        .and_then(|bytes| serde_json::from_slice::<serde_json::Value>(&bytes).ok())
        .is_some_and(|value| {
            value.get("config_valid").and_then(|v| v.as_bool()) == Some(true)
                && value
                    .get("nex_token")
                    .and_then(|v| v.as_str())
                    .is_some_and(|token| !token.is_empty())
        });
    if !complete {
        return Err("Nextendo sign-in is incomplete: the game token or network configuration is missing. Sign in again in Nebby.".into());
    }
    let mut settings = settings.clone();
    settings.online_enabled = true;
    let _ = ensure_runtime_tools(&root);
    settings.write_files()?;
    Ok(CommandPlan {
        executable: executable.to_string_lossy().into_owned(),
        arguments: vec![
            "--pokev-runtime".into(),
            "--play".into(),
            "--game-slot".into(),
            settings.slot().into(),
            "--data".into(),
            root.to_string_lossy().into_owned(),
        ],
        environment: {
            let mut environment = BTreeMap::from([
                ("LARECOMP_DATA_ROOT".into(), root.to_string_lossy().into_owned()),
                ("LARECOMP_NEXTENDO_EXPERIMENT".into(), "npln-reference".into()),
                ("NEBBY_POKEV_ONLINE".into(), "1".into()),
                ("NEBBY_NEXTENDO_SESSION".into(), session.to_string_lossy().into_owned()),
                ("NEBBY_RUNTIME".into(), "pokev".into()),
            ]);
            environment.extend(settings.window_environment());
            environment
        },
        unset_environment: vec!["LARECOMP_FORCE_LAUNCHER".into()],
        working_directory: root.to_string_lossy().into_owned(),
    })
}

pub fn nextendo_session_path() -> PathBuf {
    crate::default_root().join("nextendo/session.json")
}

/// PokeV's source checkout is the development resource root. The embedded
/// runtime must find its generator, headers, HLE list and fonts from the data
/// root, because Nebby's executable directory is not a PokeV release folder.
fn copy_file(source: &Path, destination: &Path) -> Result<(), String> {
    if !source.is_file() {
        return Err(format!("Missing built-in Switch runtime resource: {}", source.display()));
    }
    if let Some(parent) = destination.parent() {
        fs::create_dir_all(parent).map_err(|e| e.to_string())?;
    }
    fs::copy(source, destination).map_err(|e| e.to_string())?;
    Ok(())
}
fn copy_python_tools(source: &Path, destination: &Path) -> Result<(), String> {
    fs::create_dir_all(destination).map_err(|e| e.to_string())?;
    for entry in fs::read_dir(source).map_err(|e| e.to_string())? {
        let entry = entry.map_err(|e| e.to_string())?;
        let path = entry.path();
        if path.is_file() && path.extension().is_some_and(|extension| extension == "py") {
            fs::copy(&path, destination.join(entry.file_name())).map_err(|e| e.to_string())?;
        }
    }
    Ok(())
}
pub fn ensure_runtime_tools(root: &Path) -> Result<(), String> {
    let source = crate::app_root().join("vendor/pokev-recomp");
    if !source.join("tools/gen.py").is_file() {
        return Err("The built-in Switch runtime tools are missing. Run git submodule update --init --recursive.".into());
    }
    let tools = root.join("tools");
    copy_python_tools(&source.join("tools"), &tools)?;
    let rando = source.join("tools/rando");
    if rando.is_dir() {
        let to = tools.join("rando");
        fs::create_dir_all(&to).map_err(|e| e.to_string())?;
        for entry in fs::read_dir(&rando).map_err(|e| e.to_string())? {
            let entry = entry.map_err(|e| e.to_string())?;
            if entry.path().is_file() {
                fs::copy(entry.path(), to.join(entry.file_name())).map_err(|e| e.to_string())?;
            }
        }
    }
    let tables = root.join("runtime/game_addresses");
    fs::create_dir_all(&tables).map_err(|e| e.to_string())?;
    for entry in fs::read_dir(source.join("runtime/game_addresses")).map_err(|e| e.to_string())? {
        let entry = entry.map_err(|e| e.to_string())?;
        if entry.path().is_file() {
            fs::copy(entry.path(), tables.join(entry.file_name())).map_err(|e| e.to_string())?;
        }
    }
    let headers = root.join("gamelib-src");
    fs::create_dir_all(&headers).map_err(|e| e.to_string())?;
    for name in ["cpu.h", "simd.h", "simd_fp.h", "gamelib.h"] {
        copy_file(&source.join("runtime").join(name), &headers.join(name))?;
    }
    copy_file(
        &source.join("tools/gamelib_entry.c"),
        &headers.join("gamelib_entry.c"),
    )?;
    copy_file(
        &source.join("runtime/hle/hle_symbols.txt"),
        &headers.join("hle_symbols.txt"),
    )?;
    let fonts = root.join("third_party/fonts");
    for family in ["DejaVu", "Baloo2", "BIZUDPGothic"] {
        let from = source.join("third_party/fonts").join(family);
        if from.is_dir() {
            let to = fonts.join(family);
            fs::create_dir_all(&to).map_err(|e| e.to_string())?;
            for entry in fs::read_dir(&from).map_err(|e| e.to_string())? {
                let entry = entry.map_err(|e| e.to_string())?;
                if entry.path().is_file() {
                    fs::copy(entry.path(), to.join(entry.file_name())).map_err(|e| e.to_string())?;
                }
            }
        }
    }
    let wrapper = tools.join("nebby-gen");
    let script = r#"#!/bin/sh
# Nebby's embedded PokeV generator wrapper.
DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
PY="$DIR/venv/bin/python"
if [ ! -x "$PY" ]; then
  if command -v uv >/dev/null 2>&1; then
    uv venv "$DIR/venv" >/dev/null 2>&1 || true
  elif command -v python3 >/dev/null 2>&1; then
    python3 -m venv "$DIR/venv" >/dev/null 2>&1 || true
  fi
fi
if [ -x "$PY" ] && [ ! -f "$DIR/venv/.nebby-deps-ok" ]; then
  if command -v uv >/dev/null 2>&1; then
    uv pip install --python "$PY" capstone==5.0.9 unicorn==2.1.4 lz4==4.4.5 >/dev/null 2>&1 || true
  else
    "$PY" -m pip install capstone==5.0.9 unicorn==2.1.4 lz4==4.4.5 >/dev/null 2>&1 || true
  fi
  if "$PY" -c 'import capstone,unicorn,lz4' >/dev/null 2>&1; then touch "$DIR/venv/.nebby-deps-ok"; fi
fi
if [ -x "$PY" ]; then exec "$PY" "$DIR/gen.py" "$@"; fi
exec python3 "$DIR/gen.py" "$@"
"#;
    fs::write(&wrapper, script).map_err(|e| e.to_string())?;
    #[cfg(unix)]
    {
        use std::os::unix::fs::PermissionsExt;
        let mut permissions = fs::metadata(&wrapper).map_err(|e| e.to_string())?.permissions();
        permissions.set_mode(0o755);
        fs::set_permissions(&wrapper, permissions).map_err(|e| e.to_string())?;
    }
    let clang = tools.join("clang-nebby");
    let clang_script = r#"#!/bin/sh
# Clang 23 can take minutes on a few very large lifted C units at -O1.
# Try the requested optimisation, then retry that unit at -O0.
timeout 75 /usr/bin/clang "$@"
status=$?
if [ "$status" = 124 ] || [ "$status" = 137 ]; then
  exec /usr/bin/clang "$@" -O0
fi
exit "$status"
"#;
    fs::write(&clang, clang_script).map_err(|e| e.to_string())?;
    #[cfg(unix)]
    {
        use std::os::unix::fs::PermissionsExt;
        let mut permissions = fs::metadata(&clang).map_err(|e| e.to_string())?.permissions();
        permissions.set_mode(0o755);
        fs::set_permissions(&clang, permissions).map_err(|e| e.to_string())?;
    }
    Ok(())
}
fn runtime_tool_environment(root: &Path) -> BTreeMap<String, String> {
    let mut environment = BTreeMap::new();
    let clang_wrapper = root.join("tools/clang-nebby");
    if clang_wrapper.is_file() {
        environment.insert("LARECOMP_CC".into(), clang_wrapper.to_string_lossy().into_owned());
    } else if let Some(clang) = ["/usr/bin/clang", "/usr/local/bin/clang"]
        .iter()
        .find(|path| Path::new(path).is_file())
    {
        environment.insert("LARECOMP_CC".into(), (*clang).into());
    }
    environment.insert(
        "LARECOMP_GEN".into(),
        root.join("tools/nebby-gen").to_string_lossy().into_owned(),
    );
    environment
}

// ------------------------------------------------------------------ INI

fn ini_path(root: &Path) -> PathBuf {
    root.join(INI)
}
fn parse_ini(text: &str) -> BTreeMap<String, String> {
    let mut out = BTreeMap::new();
    for line in text.lines() {
        let line = line.trim();
        if line.is_empty() || line.starts_with(';') || line.starts_with('#') || line.starts_with('[') {
            continue;
        }
        if let Some((key, value)) = line.split_once('=') {
            out.insert(key.trim().into(), value.trim().into());
        }
    }
    out
}
pub fn read_ini(root: &Path) -> BTreeMap<String, String> {
    fs::read_to_string(ini_path(root))
        .map(|text| parse_ini(&text))
        .unwrap_or_default()
}
pub fn write_ini(root: &Path, updates: &BTreeMap<String, String>) -> Result<(), String> {
    fs::create_dir_all(root).map_err(|e| e.to_string())?;
    let path = ini_path(root);
    let old = fs::read_to_string(&path).unwrap_or_default();
    let mut seen = BTreeSet::new();
    let mut lines = Vec::new();
    for line in old.lines() {
        let trimmed = line.trim();
        if let Some((key, _)) = trimmed.split_once('=') {
            let key = key.trim();
            if let Some(value) = updates.get(key) {
                lines.push(format!("{key} = {value}"));
                seen.insert(key.to_owned());
                continue;
            }
        }
        lines.push(line.to_owned());
    }
    for (key, value) in updates {
        if !seen.contains(key) {
            lines.push(format!("{key} = {value}"));
        }
    }
    let tmp = root.join(format!(".{INI}.nebby"));
    fs::write(&tmp, lines.join("\n") + "\n").map_err(|e| e.to_string())?;
    fs::rename(&tmp, &path).map_err(|e| e.to_string())
}

// ------------------------------------------------------------------ Mods

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct ModInfo {
    pub name: String,
    pub files: usize,
    pub enabled: bool,
    pub violet: bool,
    pub scarlet: bool,
}
pub fn list_mods(root: &Path) -> Result<Vec<ModInfo>, String> {
    let ini = read_ini(root);
    let order = list(&ini, "mods_order");
    let off = list(&ini, "mods_off");
    let violet_off = list(&ini, "mods_violet_off");
    let scarlet_off = list(&ini, "mods_scarlet_off");
    let dir = root.join("mods");
    let mut mods = Vec::new();
    if let Ok(entries) = fs::read_dir(&dir) {
        for entry in entries.flatten() {
            let path = entry.path();
            let name = entry.file_name().to_string_lossy().into_owned();
            if name.starts_with('.') || !path.join("romfs").is_dir() {
                continue;
            }
            mods.push(ModInfo {
                files: count_files(&path.join("romfs")),
                enabled: !off.contains(&name),
                violet: !violet_off.contains(&name),
                scarlet: !scarlet_off.contains(&name),
                name,
            });
        }
    }
    mods.sort_by(|a, b| {
        let pa = order.iter().position(|name| name == &a.name).unwrap_or(usize::MAX);
        let pb = order.iter().position(|name| name == &b.name).unwrap_or(usize::MAX);
        pa.cmp(&pb).then_with(|| a.name.cmp(&b.name))
    });
    Ok(mods)
}
fn list(ini: &BTreeMap<String, String>, key: &str) -> Vec<String> {
    ini.get(key)
        .map(|value| {
            value
                .split('|')
                .filter(|name| !name.is_empty())
                .map(str::to_owned)
                .collect()
        })
        .unwrap_or_default()
}
fn list_value(names: &[String]) -> String {
    names.join("|")
}
pub fn set_mod_enabled(root: &Path, name: &str, slot: &str, enabled: bool) -> Result<(), String> {
    if !safe_mod_name(name) {
        return Err("Invalid mod name".into());
    }
    let ini = read_ini(root);
    let key = if slot == SCARLET {
        "mods_scarlet_off"
    } else {
        "mods_violet_off"
    };
    let mut names = list(&ini, key);
    names.retain(|item| item != name);
    if !enabled {
        names.push(name.into());
    }
    write_ini(root, &BTreeMap::from([(key.into(), list_value(&names))]))
}
pub fn set_mod_global(root: &Path, name: &str, enabled: bool) -> Result<(), String> {
    if !safe_mod_name(name) {
        return Err("Invalid mod name".into());
    }
    let ini = read_ini(root);
    let mut names = list(&ini, "mods_off");
    names.retain(|item| item != name);
    if !enabled {
        names.push(name.into());
    }
    write_ini(
        root,
        &BTreeMap::from([("mods_off".into(), list_value(&names))]),
    )
}
pub fn move_mod(root: &Path, name: &str, up: bool) -> Result<(), String> {
    let mods = list_mods(root)?;
    let mut names: Vec<String> = mods.into_iter().map(|m| m.name).collect();
    let Some(index) = names.iter().position(|item| item == name) else {
        return Err("Mod not found".into());
    };
    let target = if up {
        index.checked_sub(1)
    } else {
        (index + 1 < names.len()).then_some(index + 1)
    };
    if let Some(target) = target {
        names.swap(index, target);
    }
    write_ini(
        root,
        &BTreeMap::from([("mods_order".into(), list_value(&names))]),
    )
}
pub fn delete_mod(root: &Path, name: &str) -> Result<(), String> {
    if !safe_mod_name(name) {
        return Err("Invalid mod name".into());
    }
    let path = root.join("mods").join(name);
    if !path.join("romfs").is_dir() {
        return Err("Mod not found".into());
    }
    fs::remove_dir_all(&path).map_err(|e| e.to_string())?;
    let ini = read_ini(root);
    let mut values = BTreeMap::new();
    for key in [
        "mods_order",
        "mods_off",
        "mods_violet_off",
        "mods_scarlet_off",
    ] {
        let mut names = list(&ini, key);
        names.retain(|item| item != name);
        values.insert(key.into(), list_value(&names));
    }
    write_ini(root, &values)
}
fn safe_mod_name(name: &str) -> bool {
    !name.is_empty()
        && name != "."
        && name != ".."
        && !name.contains(['/', '\\', '|'])
        && !name.starts_with('.')
}
fn count_files(path: &Path) -> usize {
    let mut count = 0;
    if let Ok(entries) = fs::read_dir(path) {
        for entry in entries.flatten() {
            if entry.path().is_dir() {
                count += count_files(&entry.path());
            } else {
                count += 1;
            }
        }
    }
    count
}
fn copy_tree(src: &Path, dst: &Path) -> Result<(), String> {
    fs::create_dir_all(dst).map_err(|e| e.to_string())?;
    for entry in fs::read_dir(src).map_err(|e| e.to_string())? {
        let entry = entry.map_err(|e| e.to_string())?;
        let from = entry.path();
        let to = dst.join(entry.file_name());
        let meta = fs::symlink_metadata(&from).map_err(|e| e.to_string())?;
        if meta.file_type().is_symlink() {
            return Err("Mods with symlinks are refused".into());
        }
        if meta.is_dir() {
            copy_tree(&from, &to)?;
        } else if meta.is_file() {
            fs::copy(&from, &to).map_err(|e| e.to_string())?;
        }
    }
    Ok(())
}
fn find_romfs_roots(path: &Path, depth: usize, found: &mut Vec<PathBuf>) -> Result<(), String> {
    if depth > 3 {
        return Ok(());
    }
    let entries = fs::read_dir(path).map_err(|e| e.to_string())?;
    for entry in entries {
        let entry = entry.map_err(|e| e.to_string())?;
        let child = entry.path();
        if !child.is_dir() {
            continue;
        }
        let name = entry.file_name().to_string_lossy().to_ascii_lowercase();
        if name == "exefs" || name == "cheats" || name == "pchtxt" {
            return Err("This mod changes game code; the Switch runtime accepts RomFS visual mods only".into());
        }
        if name == "romfs" {
            found.push(child.parent().unwrap_or(path).to_path_buf());
            continue;
        }
        find_romfs_roots(&child, depth + 1, found)?;
    }
    Ok(())
}
fn has_code_files(path: &Path, depth: usize) -> Result<bool, String> {
    if depth > 4 {
        return Ok(false);
    }
    for entry in fs::read_dir(path).map_err(|e| e.to_string())? {
        let entry = entry.map_err(|e| e.to_string())?;
        let child = entry.path();
        let name = entry.file_name().to_string_lossy().to_ascii_lowercase();
        if name.ends_with(".pchtxt") || name.ends_with(".ips") {
            return Ok(true);
        }
        if child.is_dir() && has_code_files(&child, depth + 1)? {
            return Ok(true);
        }
    }
    Ok(false)
}
fn extract_archive(archive: &Path, out: &Path) -> Result<(), String> {
    fs::create_dir_all(out).map_err(|e| e.to_string())?;
    let attempts: Vec<(&str, Vec<String>)> = vec![
        (
            "unzip",
            vec![
                "-q".into(),
                "-o".into(),
                archive.to_string_lossy().into_owned(),
                "-d".into(),
                out.to_string_lossy().into_owned(),
            ],
        ),
        (
            "7z",
            vec![
                "x".into(),
                "-y".into(),
                format!("-o{}", out.display()),
                archive.to_string_lossy().into_owned(),
            ],
        ),
        (
            "bsdtar",
            vec![
                "-xf".into(),
                archive.to_string_lossy().into_owned(),
                "-C".into(),
                out.to_string_lossy().into_owned(),
            ],
        ),
    ];
    let mut last = String::new();
    for (program, args) in attempts {
        match Command::new(program)
            .args(&args)
            .stdin(Stdio::null())
            .output()
        {
            Ok(output) if output.status.success() => return Ok(()),
            Ok(output) => last = String::from_utf8_lossy(&output.stderr).into_owned(),
            Err(error) => last = error.to_string(),
        }
    }
    Err(format!("Could not unpack mod archive: {last}"))
}
pub fn install_mod(root: &Path, source: &Path) -> Result<String, String> {
    let root = root.to_path_buf();
    fs::create_dir_all(root.join("mods")).map_err(|e| e.to_string())?;
    let stamp = std::time::SystemTime::now()
        .duration_since(std::time::UNIX_EPOCH)
        .unwrap_or_default()
        .as_nanos();
    let temp = root
        .join("mods")
        .join(format!(".nebby-install-{}-{stamp}", std::process::id()));
    let result = (|| {
        let source = source
            .canonicalize()
            .map_err(|_| "Mod file or folder is missing")?;
        if source.is_file() {
            extract_archive(&source, &temp)?;
        } else if source.is_dir() {
            copy_tree(&source, &temp)?;
        } else {
            return Err("Mod must be a folder or a .zip/.7z/.rar archive".into());
        }
        if has_code_files(&temp, 0)? {
            return Err("This mod changes game code; the Switch runtime accepts RomFS visual mods only".into());
        }
        let mut roots = Vec::new();
        find_romfs_roots(&temp, 0, &mut roots)?;
        let unique: BTreeSet<PathBuf> = roots.into_iter().collect();
        let mod_root = match unique.len() {
            0 => return Err("The mod has no romfs/ folder".into()),
            1 => unique.into_iter().next().unwrap(),
            _ => return Err("The archive contains more than one mod; install them separately".into()),
        };
        let base = source
            .file_stem()
            .or_else(|| source.file_name())
            .and_then(|name| name.to_str())
            .unwrap_or("mod");
        let mut name = base
            .chars()
            .map(|c| if c.is_ascii_alphanumeric() || c == '-' || c == '_' { c } else { '-' })
            .collect::<String>();
        if name.is_empty() {
            name = "mod".into();
        }
        let mut destination = root.join("mods").join(&name);
        for index in 2.. {
            if !destination.exists() {
                break;
            }
            destination = root.join("mods").join(format!("{name}-{index}"));
        }
        let final_name = destination
            .file_name()
            .unwrap()
            .to_string_lossy()
            .into_owned();
        fs::create_dir_all(&destination).map_err(|e| e.to_string())?;
        fs::rename(mod_root.join("romfs"), destination.join("romfs"))
            .map_err(|e| e.to_string())?;
        let ini = read_ini(&root);
        let mut order = list(&ini, "mods_order");
        order.retain(|item| item != &final_name);
        order.insert(0, final_name.clone());
        write_ini(
            &root,
            &BTreeMap::from([("mods_order".into(), list_value(&order))]),
        )?;
        Ok(final_name)
    })();
    let _ = fs::remove_dir_all(&temp);
    result
}

// ------------------------------------------------------------------ Saves

pub fn save_dir(root: &Path, slot: &str) -> PathBuf {
    root.join("save")
        .join(if slot == SCARLET { "scarlet/save_0" } else { "save_0" })
}
pub fn backup_save(root: &Path, slot: &str) -> Result<PathBuf, String> {
    let save = save_dir(root, slot);
    if !save.join("main").is_file() {
        return Err("No save to back up yet.".into());
    }
    let base = save.parent().unwrap_or(root).to_path_buf();
    let stamp = std::time::SystemTime::now()
        .duration_since(std::time::UNIX_EPOCH)
        .unwrap_or_default()
        .as_secs();
    let mut target = base.join(format!("backup-{stamp}"));
    for index in 2.. {
        if !target.exists() {
            break;
        }
        target = base.join(format!("backup-{stamp}-{index}"));
    }
    copy_tree(&save, &target)?;
    Ok(target)
}
pub fn list_backups(root: &Path, slot: &str) -> Vec<PathBuf> {
    let save = save_dir(root, slot);
    let mut out = Vec::new();
    if let Ok(entries) = fs::read_dir(save.parent().unwrap_or(root)) {
        for entry in entries.flatten() {
            if entry.file_name().to_string_lossy().starts_with("backup-")
                && entry.path().join("main").is_file()
            {
                out.push(entry.path());
            }
        }
    }
    out.sort();
    out.reverse();
    out
}
pub fn restore_save(root: &Path, slot: &str, backup: &Path) -> Result<(), String> {
    let save = save_dir(root, slot);
    if !backup.join("main").is_file() {
        return Err("Selected backup is incomplete.".into());
    }
    if save.exists() {
        backup_save(root, slot)?;
        fs::remove_dir_all(&save).map_err(|e| e.to_string())?;
    }
    copy_tree(backup, &save)
}
pub fn import_save(root: &Path, slot: &str, source: &Path) -> Result<(), String> {
    let source = if source.join("main").is_file() {
        source.to_path_buf()
    } else if source.join("save_0/main").is_file() {
        source.join("save_0")
    } else {
        return Err("Select a folder containing the save's main file".into());
    };
    let save = save_dir(root, slot);
    if save.exists() {
        backup_save(root, slot)?;
        fs::remove_dir_all(&save).map_err(|e| e.to_string())?;
    }
    copy_tree(&source, &save)
}

// ------------------------------------------------------------------ Nextendo

pub fn online_enabled(root: &Path) -> bool {
    read_ini(root)
        .get("net_enabled")
        .is_some_and(|value| value != "0")
}
pub fn set_online(root: &Path, enabled: bool) -> Result<(), String> {
    write_ini(
        root,
        &BTreeMap::from([("net_enabled".into(), bool_ini(enabled))]),
    )
}
/// PokeV keeps the OAuth refresh token and game token in process memory. This
/// marker only records the account summary for Nebby's UI; it never carries a
/// password or token.
pub fn read_session_marker(root: &Path) -> Option<(String, u64)> {
    let bytes = fs::read(root.join(SESSION)).ok()?;
    let value: serde_json::Value = serde_json::from_slice(&bytes).ok()?;
    Some((
        value.get("username")?.as_str()?.to_owned(),
        value.get("pid")?.as_u64().unwrap_or(0),
    ))
}

#[cfg(test)]
mod tests {
    use super::*;
    fn fixture() -> PathBuf {
        let root = std::env::temp_dir().join(format!(
            "nebby-pokev-{}-{}",
            std::process::id(),
            std::time::SystemTime::now()
                .duration_since(std::time::UNIX_EPOCH)
                .unwrap()
                .as_nanos()
        ));
        fs::create_dir_all(root.join("mods")).unwrap();
        fs::create_dir_all(root.join("save")).unwrap();
        root
    }
    fn prepared_fixture() -> PathBuf {
        let root = fixture();
        fs::create_dir_all(root.join("extracted/exefs")).unwrap();
        let mut npdm = vec![0u8; 0xc0];
        npdm[..4].copy_from_slice(b"META");
        npdm[0x70..0x74].copy_from_slice(&0x80u32.to_le_bytes());
        npdm[0x74..0x78].copy_from_slice(&0x40u32.to_le_bytes());
        npdm[0x80..0x84].copy_from_slice(b"ACI0");
        npdm[0x90..0x98].copy_from_slice(&0x01008F6008C5E000u64.to_le_bytes());
        fs::write(root.join("extracted/exefs/main.npdm"), npdm).unwrap();
        for module in ["main", "rtld", "sdk"] {
            let mut nso = vec![0u8; 256];
            nso[..4].copy_from_slice(b"NSO0");
            nso[0x40..0x60].fill(0x44);
            fs::write(root.join("extracted/exefs").join(module), nso).unwrap();
        }
        fs::create_dir_all(root.join("extracted/romfs")).unwrap();
        root
    }
    #[test]
    fn ini_preserves_unknown_keys_and_updates_known() {
        let root = fixture();
        fs::write(root.join(INI), "unknown = keep\nfps60 = 0\n; comment\n").unwrap();
        write_ini(
            &root,
            &BTreeMap::from([("fps60".into(), "1".into()), ("net_enabled".into(), "0".into())]),
        )
        .unwrap();
        let text = fs::read_to_string(root.join(INI)).unwrap();
        assert!(text.contains("unknown = keep"));
        assert!(text.contains("fps60 = 1"));
        assert!(text.contains("; comment"));
        assert!(text.contains("net_enabled = 0"));
        fs::remove_dir_all(root).unwrap();
    }
    #[test]
    fn mods_install_require_romfs_and_respect_order() {
        let root = fixture();
        let src = root.join("source/My Mod/romfs");
        fs::create_dir_all(&src).unwrap();
        fs::write(src.join("file.bin"), b"x").unwrap();
        let name = install_mod(&root, &root.join("source/My Mod")).unwrap();
        assert_eq!(name, "My-Mod");
        assert_eq!(list_mods(&root).unwrap()[0].files, 1);
        let order = read_ini(&root).get("mods_order").cloned().unwrap();
        assert_eq!(order, name);
        set_mod_enabled(&root, &name, VIOLET, false).unwrap();
        assert!(!list_mods(&root).unwrap()[0].violet);
        fs::remove_dir_all(root).unwrap();
    }
    #[test]
    fn code_mods_are_refused() {
        let root = fixture();
        fs::create_dir_all(root.join("bad/romfs")).unwrap();
        fs::write(root.join("bad/romfs/main.pchtxt"), b"x").unwrap();
        assert!(install_mod(&root, &root.join("bad")).unwrap_err().contains("game code"));
        fs::remove_dir_all(root).unwrap();
    }
    #[test]
    fn offline_launch_uses_embedded_runtime_and_disables_online_handoff() {
        let root = prepared_fixture();
        let mut settings = Settings::default();
        settings.data_root = root.to_string_lossy().into_owned();
        let plan = launch_plan(&settings).unwrap();
        assert!(plan.arguments.contains(&"--pokev-runtime".into()));
        assert!(plan.arguments.contains(&"--play".into()));
        assert_eq!(plan.environment["NEBBY_RUNTIME"], "pokev");
        assert_eq!(plan.environment["NEBBY_GAME_TITLE"], "Pokémon Violet");
        assert!(plan.environment["NEBBY_GAME_ICON"].ends_with("01008F6008C5E000-icons.png"));
        assert!(!plan.environment.contains_key("LARECOMP_FORCE_LAUNCHER"));
        assert_eq!(read_ini(&root).get("net_enabled").map(String::as_str), Some("0"));
        fs::remove_dir_all(root).unwrap();
    }
    #[test]
    fn online_uses_nebby_session_and_embedded_runtime() {
        let root = prepared_fixture();
        let session = root.join("nextendo-session.json");
        fs::write(&session, br#"{"config_valid":true,"nex_token":"nx2.test"}"#).unwrap();
        let mut settings = Settings::default();
        settings.data_root = root.to_string_lossy().into_owned();
        settings.nextendo_session = session.to_string_lossy().into_owned();
        settings.online_enabled = true;
        assert!(launch_plan(&settings).unwrap_err().contains("Nextendo"));
        let plan = online_plan(&settings).unwrap();
        assert!(plan.arguments.contains(&"--pokev-runtime".into()));
        assert!(plan.arguments.contains(&"--play".into()));
        assert!(!plan.environment.contains_key("LARECOMP_FORCE_LAUNCHER"));
        assert_eq!(plan.environment["LARECOMP_NEXTENDO_EXPERIMENT"], "npln-reference");
        assert_eq!(plan.environment["NEBBY_NEXTENDO_SESSION"], session.to_string_lossy());
        assert_eq!(plan.environment["NEBBY_GAME_TITLE"], "Pokémon Violet");
        assert_eq!(read_ini(&root).get("net_enabled").map(String::as_str), Some("1"));
        fs::remove_dir_all(root).unwrap();
    }
    #[test]
    fn online_requires_a_signed_in_session() {
        let root = prepared_fixture();
        let mut settings = Settings::default();
        settings.data_root = root.to_string_lossy().into_owned();
        settings.nextendo_session = root.join("missing-session.json").to_string_lossy().into_owned();
        settings.online_enabled = true;
        assert!(online_plan(&settings).unwrap_err().contains("Sign in"));
        fs::remove_dir_all(root).unwrap();
    }
    #[test]
    fn prepare_plan_writes_own_data_root_and_optional_inputs() {
        let root = fixture();
        let mut settings = Settings::default();
        settings.data_root = root.to_string_lossy().into_owned();
        settings.game = "/owned/game.nsp".into();
        settings.update = "/owned/update.nsp".into();
        settings.keys = "/owned/prod.keys".into();
        let plan = prepare_plan(&settings).unwrap();
        assert!(plan.arguments.contains(&"--pokev-runtime".into()));
        assert!(plan.arguments.contains(&"--prepare".into()));
        assert!(plan.arguments.windows(2).any(|w| w == ["--game", "/owned/game.nsp"]));
        assert!(plan.arguments.windows(2).any(|w| w == ["--update", "/owned/update.nsp"]));
        assert!(plan.arguments.windows(2).any(|w| w == ["--keys", "/owned/prod.keys"]));
        assert_eq!(plan.environment["LARECOMP_DATA_ROOT"], root.to_string_lossy());
        fs::remove_dir_all(root).unwrap();
    }
    #[test]
    fn graphics_roundtrip_and_validation() {
        let root = fixture();
        let mut g = Graphics::default();
        g.fps60 = false;
        g.resolution = "1.5x".into();
        g.shadow_resolution = 3;
        g.save(&root).unwrap();
        let loaded = Graphics::read(&root);
        assert_eq!(loaded, g);
        g.shadow_resolution = 9;
        assert!(g.save(&root).is_err());
        fs::remove_dir_all(root).unwrap();
    }
    #[test]
    fn save_backup_and_restore() {
        let root = fixture();
        let save = save_dir(&root, VIOLET);
        fs::create_dir_all(&save).unwrap();
        fs::write(save.join("main"), b"save").unwrap();
        let backup = backup_save(&root, VIOLET).unwrap();
        assert!(backup.join("main").is_file());
        fs::write(save.join("main"), b"new").unwrap();
        restore_save(&root, VIOLET, &backup).unwrap();
        assert_eq!(fs::read(save.join("main")).unwrap(), b"save");
        fs::remove_dir_all(root).unwrap();
    }
}
