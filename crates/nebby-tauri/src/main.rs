#![cfg_attr(not(debug_assertions), windows_subsystem = "windows")]
use base64::Engine;
use nebby_core::{controller, library::{Library, LibraryTitle, RuntimeBackend}, Builder, CommandPlan, Config, Launcher, ModDescriptor, Title};
use nebby_desktop::{local_wireless::LocalWireless, switch, Desktop};
use serde::{Deserialize, Serialize};
use std::{
    collections::{BTreeMap, HashMap},
    io::{BufRead, BufReader, Read, Seek, SeekFrom},
    path::{Path, PathBuf},
    process::{Child, Command, Stdio},
    sync::{
        atomic::{AtomicBool, Ordering},
        Arc, Mutex,
    },
    time::{SystemTime, UNIX_EPOCH},
};
use tauri::{Emitter, Manager, State};
use tauri_plugin_dialog::DialogExt;

fn now() -> u64 { SystemTime::now().duration_since(UNIX_EPOCH).unwrap_or_default().as_secs() }
fn backend_name(b: RuntimeBackend) -> &'static str {
    match b { RuntimeBackend::NativeRecomp => "native", RuntimeBackend::PokeVRecomp => "switch", RuntimeBackend::PokopiaStatic => "pokopia", RuntimeBackend::Zakuro => "zakuro" }
}
fn file_name(p: &Path) -> String { p.file_name().and_then(|n| n.to_str()).unwrap_or("").to_owned() }
fn newest_file(dir: &Path) -> Option<(PathBuf, u64)> {
    fn walk(dir: &Path, depth: usize, best: &mut Option<(PathBuf, u64)>) {
        if depth > 3 { return; }
        let Ok(entries) = std::fs::read_dir(dir) else { return };
        for e in entries.flatten() {
            let p = e.path(); let Ok(m) = e.metadata() else { continue };
            if m.is_dir() { walk(&p, depth + 1, best); }
            else if m.is_file() { if let Ok(t) = m.modified().and_then(|t| t.duration_since(UNIX_EPOCH).map_err(|_| std::io::Error::other("time"))) {
                let t = t.as_secs(); if best.as_ref().is_none_or(|(_, b)| t > *b) { *best = Some((p, t)); }
            }}
        }
    }
    let mut best = None; walk(dir, 0, &mut best); best
}

#[derive(Clone, Serialize)]
struct TitleInfo { id: String, name: String, backend: String, imported: bool, region: String, revision: String, last_played: Option<u64> }
#[derive(Clone, Serialize, Default)]
struct Artwork { grid: Option<String>, hero: Option<String>, logo: Option<String> }
#[derive(Clone, Serialize)]
struct ModInfo { id: String, name: String, description: String, enabled: bool, available: bool, files: usize, source: String, category: String, conflicts: Vec<String> }
#[derive(Clone, Serialize)]
struct SaveInfo { path: String, newest: Option<String>, modified: Option<u64>, last_played: Option<u64>, backups: Vec<BackupInfo> }
#[derive(Clone, Serialize)]
struct BackupInfo { name: String, path: String }
#[derive(Clone, Serialize)]
struct FriendInfo { name: String, friend_code: String, online: bool, status: String }
#[derive(Clone, Serialize)]
struct NextendoInfo { logged_in: bool, username: String, pid: u64, friend_code: String, online: bool, avatar: Option<String>, friends: Vec<FriendInfo>, status: String, activity: Option<String>, activity_app_id: Option<String>, needs_reauth: bool }
#[derive(Clone, Serialize)]
struct GraphicsDto { render_scale: u32, window_width: u32, window_height: u32 }
#[derive(Clone, Serialize, Deserialize)]
struct CameraDto { mouse_sensitivity: f32, controller_sensitivity: f32, distance: f32, height: f32, fov_degrees: f32, smoothing: f32, invert_x: bool, invert_y: bool, camera_relative: bool, collision: bool, recenter_key: String }
#[derive(Clone, Serialize, Deserialize)]
struct TrainerDto { free_camera: bool, infinite_hp: bool, exp_multiplier: u8, walk_through_walls: bool, model_override: Option<u16> }
#[derive(Clone, Serialize, Deserialize)]
struct PresenceDto { host: bool, port: u16, peer: String, room: String }
#[derive(Clone, Serialize)]
struct Details {
    id: String, name: String, backend: String, imported: bool, region: String, revision: String,
    last_played: Option<u64>, build_state: String, can_play: bool, game_code_ready: bool, prepared: bool, switch_online: bool, local_wireless: bool, library_root: String,
    game_path: String, data_root: String, update: String, dlc1: String, dlc2: String, keys: String, title_keys: String, issue: Option<String>,
    artwork: Artwork, save: SaveInfo, mods: Vec<ModInfo>, native_graphics: GraphicsDto,
    switch_graphics: nebby_desktop::pokev::Graphics, nextendo: NextendoInfo,
    camera: Option<CameraDto>, trainer: Option<TrainerDto>, presence: Option<PresenceDto>,
    keybinds: BTreeMap<String, String>, controller: controller::Settings,
    zakuro_runtime: String, zakuro_ready: bool, pokopia_imported: bool, pokopia_ready: bool,
    pokopia_project: String, pokopia_runtime: String, pokopia_low_end: bool, pokopia_no_shadows: bool,
    mods_path: String,
}
#[derive(Clone, Serialize)]
struct Bootstrap { titles: Vec<TitleInfo>, selected: String, details: Details }
#[derive(Clone, Serialize)]
struct JobEvent { name: String, message: String, progress: Option<f32>, done: bool, success: bool }
#[derive(Clone, Serialize)]
struct ActionResult { message: String }
#[derive(Clone, Serialize, Deserialize)]
struct SwitchFiles { game: String, data_root: String, update: String, dlc1: String, dlc2: String, keys: String, title_keys: String }

struct PresencePublisher {
    stop: Arc<AtomicBool>,
    session: nebby_desktop::nextendo::Session,
    app_id: String,
    app_detail: String,
    platform: String,
}
impl PresencePublisher {
    fn start(session: nebby_desktop::nextendo::Session, app_id: String, app_detail: String, platform: String) -> Option<Self> {
        if !session.has_scope("presence") { return None; }
        let stop = Arc::new(AtomicBool::new(false));
        let stop_thread = stop.clone();
        let session_thread = session.clone();
        let app_thread = app_id.clone();
        let detail_thread = app_detail.clone();
        let platform_thread = platform.clone();
        std::thread::spawn(move || loop {
            if stop_thread.load(Ordering::Relaxed) { return; }
            let _ = nebby_desktop::nextendo::publish_presence(&session_thread, 2, &app_thread, &detail_thread, &platform_thread);
            for _ in 0..55 {
                if stop_thread.load(Ordering::Relaxed) { return; }
                std::thread::sleep(std::time::Duration::from_secs(1));
            }
        });
        Some(Self { stop, session, app_id, app_detail, platform })
    }
    fn stop(&self) {
        self.stop.store(true, Ordering::Relaxed);
        let session = self.session.clone();
        let app_id = self.app_id.clone();
        let app_detail = self.app_detail.clone();
        let platform = self.platform.clone();
        std::thread::spawn(move || {
            let _ = nebby_desktop::nextendo::publish_presence(&session, 0, &app_id, &app_detail, &platform);
        });
    }
}
struct AppState {
    desktop: Desktop,
    titles: Vec<Title>,
    mods: Vec<ModDescriptor>,
    config: Config,
    library: Library,
    switch_settings: switch::Settings,
    nextendo: nebby_desktop::nextendo::Manager,
    selected: String,
    issues: BTreeMap<String, String>,
    art_cache: HashMap<String, String>,
    active_game: Option<(String, String)>,
    active_pid: Option<u32>,
    presence: Option<PresencePublisher>,
    local_wireless: Option<LocalWireless>,
}
impl AppState {
    fn load() -> Result<Self, String> {
        let desktop = Desktop::new(nebby_desktop::default_root())?;
        let (mut titles, mods) = nebby_desktop::manifests()?;
        let config = if desktop.root.join("configs/settings.json").exists() {
            desktop.load()?
        } else {
            let c = Config::new(&titles[0], nebby_desktop::default_workspace(), desktop.root.join("profiles/alola/saves").to_string_lossy().into_owned());
            desktop.save(&c)?; c
        };
        let (library, issues) = desktop.resolve_titles_with_issues(&config, &mut titles)?;
        let mut switch_settings: switch::Settings = std::fs::read(desktop.root.join("configs/switch.json")).ok().and_then(|b| serde_json::from_slice(&b).ok()).unwrap_or_default();
        // User-specific convenience: this installation already has PokeV's
        // extracted data root. Use it only while the Nebby default is untouched;
        // explicit user choices are never overwritten.
        let user_root = Path::new("/home/granddijay/.local/share/pokev-recomp");
        let default_root = nebby_desktop::app_root().join("profiles/pokev");
        if user_root.is_dir() && (switch_settings.pokev.data_root.trim().is_empty() || Path::new(switch_settings.pokev.data_root.trim()) == default_root) {
            switch_settings.pokev.data_root = user_root.to_string_lossy().into_owned();
            let extracted = user_root.join("extracted");
            if switch_settings.pokev.game.trim().is_empty() && extracted.is_dir() {
                switch_settings.pokev.game = extracted.to_string_lossy().into_owned();
            }
            let _ = switch_settings.pokev.write_files();
            let _ = std::fs::write(desktop.root.join("configs/switch.json"), serde_json::to_vec_pretty(&switch_settings).unwrap_or_default());
        }
        let nextendo = nebby_desktop::nextendo::Manager::new(&desktop.root);
        let mut selected = config.title.clone();
        if !library.catalog().iter().any(|t| t.title_id == selected) { if let Some(t) = library.catalog().first() { selected = t.title_id.clone(); } }
        Ok(Self { desktop, titles, mods, config, library, switch_settings, nextendo, selected, issues, art_cache: HashMap::new(), active_game: None, active_pid: None, presence: None, local_wireless: None })
    }
    fn ensure_prepared_import(&mut self) {
        if self.switch_settings.pokev.prepared() {
            if let Ok(game) = switch::import_prepared(&self.switch_settings) {
                if !self.library.games.contains_key(&game.title_id) {
                    self.library.games.insert(game.title_id.clone(), game);
                    let _ = self.desktop.save_library(&self.library);
                }
            }
        }
    }
    fn start_presence(&mut self, app_id: &str, app_detail: &str) {
        self.stop_presence();
        let Some(session) = self.nextendo.session().cloned() else { return };
        self.presence = PresencePublisher::start(session, app_id.to_owned(), app_detail.to_owned(), "emulator".into());
    }
    fn stop_presence(&mut self) {
        if let Some(presence) = self.presence.take() { presence.stop(); }
    }
    fn title_manifest(&self, id: &str) -> Option<&Title> { self.titles.iter().find(|t| t.id == id) }
    fn title_info(&self, t: &LibraryTitle) -> TitleInfo {
        let game = self.library.games.get(&t.title_id);
        TitleInfo { id: t.title_id.clone(), name: t.name.clone(), backend: backend_name(t.backend).into(), imported: game.is_some(), region: game.as_ref().map(|g| g.region.clone()).unwrap_or_else(|| "—".into()), revision: game.as_ref().map(|g| g.revision.clone()).unwrap_or_default(), last_played: game.and_then(|g| g.last_played) }
    }
    fn nextendo_info(&self) -> NextendoInfo {
        let (activity, activity_app_id) = match &self.active_game {
            Some((id, name)) => (Some(format!("Playing {name}")), Some(id.clone())),
            None => (None, None),
        };
        let needs_reauth = self.nextendo.session().is_some_and(|s| !s.has_scope("friends") || !s.has_scope("presence"));
        if let Some(p) = self.nextendo.profile() {
            NextendoInfo { logged_in: true, username: p.username.clone(), pid: p.pid, friend_code: p.friend_code.clone(), online: p.online, avatar: p.avatar.as_ref().and_then(|b| image_data_url(b)), friends: p.friends.iter().map(|f| FriendInfo { name: f.name.clone(), friend_code: f.friend_code.clone(), online: f.online, status: f.status.clone() }).collect(), status: self.nextendo.status.clone(), activity, activity_app_id, needs_reauth }
        } else { NextendoInfo { logged_in: false, username: String::new(), pid: 0, friend_code: String::new(), online: false, avatar: None, friends: Vec::new(), status: self.nextendo.status.clone(), activity, activity_app_id, needs_reauth } }
    }
    fn preferred_save(&self, dir: &Path, id: &str) -> Option<(PathBuf, u64)> {
        let candidates = [dir.join("main"), dir.join("savedata").join(id).join("main")];
        for p in candidates { if p.is_file() { if let Ok(t)=p.metadata().and_then(|m|m.modified()) { return Some((p, t.duration_since(UNIX_EPOCH).unwrap_or_default().as_secs())); } } }
        newest_file(dir)
    }
    fn save_info(&self, t: &LibraryTitle) -> SaveInfo {
        let (dir, slot) = if t.backend == RuntimeBackend::PokopiaStatic {
            (nebby_desktop::pokopia::project_root().join("profiles/default"), None)
        } else if t.backend == RuntimeBackend::PokeVRecomp {
            let slot = if t.title_id == nebby_desktop::pokev::TITLE_SCARLET { "scarlet" } else { "violet" };
            (nebby_desktop::pokev::save_dir(&self.switch_settings.pokev.data_root(), slot), Some(slot))
        } else { (PathBuf::from(&self.config.save_root), None) };
        let newest = self.preferred_save(&dir, &t.title_id);
        let backups = slot.map(|s| nebby_desktop::pokev::list_backups(&self.switch_settings.pokev.data_root(), s).into_iter().map(|p| BackupInfo { name: file_name(&p), path: p.to_string_lossy().into_owned() }).collect()).unwrap_or_default();
        SaveInfo { path: dir.to_string_lossy().into_owned(), newest: newest.as_ref().map(|(p, _)| file_name(p)), modified: newest.map(|(_, t)| t), last_played: self.library.games.get(&t.title_id).and_then(|g| g.last_played), backups }
    }
    fn mods_for(&self, t: &LibraryTitle) -> Vec<ModInfo> {
        if t.backend == RuntimeBackend::PokeVRecomp {
            let slot = if t.title_id == nebby_desktop::pokev::TITLE_SCARLET { "scarlet" } else { "violet" };
            nebby_desktop::pokev::list_mods(&self.switch_settings.pokev.data_root()).unwrap_or_default().into_iter().map(|m| ModInfo { id: m.name.clone(), name: m.name.clone(), description: "RomFS visual mod shared by the Switch runtime.".into(), enabled: m.enabled && if slot == "scarlet" { m.scarlet } else { m.violet }, available: true, files: m.files, source: "switch".into(), category: mod_category(&m.name), conflicts: Vec::new() }).collect()
        } else {
            self.mods.iter().filter(|m| m.titles.contains(&t.title_id)).map(|m| ModInfo { id: m.id.clone(), name: m.name.clone(), description: m.description.clone(), enabled: self.config.mods.get(&m.id).copied().unwrap_or(false), available: m.available, files: 0, source: "native".into(), category: mod_category(&format!("{} {}", m.id, m.name)), conflicts: m.conflicts.clone() }).collect()
        }
    }
    fn switch_game_dir(&self) -> PathBuf {
        let root = self.switch_settings.pokev.data_root();
        let extracted = root.join("extracted");
        if extracted.join("exefs").is_dir() { extracted }
        else { root.join("games").join(self.switch_settings.pokev.slot()) }
    }
    fn switch_game_code_ready(&self) -> bool {
        let want = pokev_gamelib_id();
        if want.is_empty() { return true; }
        let id = self.switch_game_dir().join("lasgame.so.id");
        std::fs::read_to_string(id).ok().is_some_and(|text| text.trim().starts_with(&format!("{want}-")))
    }
    fn sync_switch_slot(&mut self, t: &LibraryTitle) {
        if t.backend == RuntimeBackend::PokeVRecomp {
            let slot = if t.title_id == nebby_desktop::pokev::TITLE_SCARLET { "scarlet" } else { "violet" };
            if self.switch_settings.pokev.active_game != slot {
                self.switch_settings.pokev.active_game = slot.into();
                let _ = self.switch_settings.pokev.write_files();
                let _ = std::fs::write(self.desktop.root.join("configs/switch.json"), serde_json::to_vec_pretty(&self.switch_settings).unwrap_or_default());
            }
        }
    }
    fn details(&mut self, id: &str) -> Result<Details, String> {
        self.ensure_prepared_import();
        let t = self.library.catalog().into_iter().find(|t| t.title_id == id).ok_or("Unknown title")?;
        self.sync_switch_slot(&t);
        let title = self.title_manifest(id).cloned();
        let game_code_ready = if t.backend == RuntimeBackend::PokeVRecomp { self.switch_game_code_ready() } else { true };
        let zakuro_runtime = nebby_desktop::managed_tool("zakuro", Path::new(&self.config.workspace)).to_string_lossy().into_owned();
        let zakuro_ready = Path::new(&zakuro_runtime).is_file();
        let pokopia_imported = nebby_desktop::pokopia::imported();
        let pokopia_ready = nebby_desktop::pokopia::ready();
        let pokopia_project = nebby_desktop::pokopia::project_root().to_string_lossy().into_owned();
        let pokopia_runtime = self.config.runtime_executables.get(nebby_desktop::pokopia::TITLE_ID).cloned().unwrap_or_else(|| nebby_desktop::pokopia::project_root().join("build/pokopia").to_string_lossy().into_owned());
        let (build_state, prepared) = if t.backend == RuntimeBackend::PokeVRecomp {
            let p = self.switch_settings.pokev.prepared(); (if !p { "Needs setup".into() } else if !game_code_ready { "Rebuild needed".into() } else { "Ready".into() }, p)
        } else if t.backend == RuntimeBackend::PokopiaStatic {
            (if pokopia_ready { "Ready".into() } else if pokopia_imported { "Build required".into() } else { "Not imported".into() }, false)
        } else if t.backend == RuntimeBackend::Zakuro {
            ("Experimental".into(), false)
        } else if let Some(manifest) = title.as_ref() {
            (self.desktop.native_build_state(&self.config, manifest).label().to_string(), false)
        } else { ("Unknown".into(), false) };
        let camera = if t.backend == RuntimeBackend::NativeRecomp && title.is_some() {
            let key = nebby_core::modern_camera::profile_key(&self.config.title, &self.config.profile);
            let s = self.config.modern_camera.get(&key).cloned().unwrap_or_else(|| nebby_core::modern_camera::Settings::for_title(&self.config.title));
            Some(CameraDto { mouse_sensitivity: s.mouse_sensitivity, controller_sensitivity: s.controller_sensitivity, distance: s.distance, height: s.height, fov_degrees: s.fov_degrees, smoothing: s.smoothing, invert_x: s.invert_x, invert_y: s.invert_y, camera_relative: s.camera_relative, collision: s.collision, recenter_key: s.recenter_key })
        } else { None };
        let trainer = if t.backend == RuntimeBackend::NativeRecomp {
            let key = nebby_core::modern_camera::profile_key(&self.config.title, &self.config.profile);
            self.config.trainer.get(&key).map(|s| TrainerDto { free_camera: s.free_camera, infinite_hp: s.infinite_hp, exp_multiplier: s.exp_multiplier, walk_through_walls: s.walk_through_walls, model_override: s.model_override })
        } else { None };
        let presence = if t.backend == RuntimeBackend::NativeRecomp {
            let key = nebby_core::modern_camera::profile_key(&self.config.title, &self.config.profile);
            self.config.presence.get(&key).map(|s| PresenceDto { host: s.host, port: s.port, peer: s.peer.clone(), room: s.room.clone() })
        } else { None };
        let keybinds = self.config.keybinds.get(&t.title_id).cloned().unwrap_or_else(nebby_core::default_keybinds);
        let controller = self.config.controllers.get(&t.title_id).cloned().unwrap_or_default();
        let mods_path = if t.backend == RuntimeBackend::PokeVRecomp { self.switch_settings.pokev.data_root().join("mods") } else { nebby_desktop::app_root().join("mods") };
        let can_play = match t.backend {
            RuntimeBackend::PokeVRecomp => prepared && game_code_ready,
            RuntimeBackend::PokopiaStatic => pokopia_ready,
            RuntimeBackend::Zakuro => self.library.games.contains_key(&t.title_id) && zakuro_ready,
            RuntimeBackend::NativeRecomp => self.library.games.contains_key(&t.title_id) && build_state.as_str() != "Needs build",
        };
        Ok(Details {
            id: t.title_id.clone(), name: t.name.clone(), backend: backend_name(t.backend).into(), imported: self.library.games.contains_key(&t.title_id),
            region: self.library.games.get(&t.title_id).map(|g| g.region.clone()).unwrap_or_else(|| "—".into()),
            revision: self.library.games.get(&t.title_id).map(|g| g.revision.clone()).unwrap_or_default(),
            last_played: self.library.games.get(&t.title_id).and_then(|g| g.last_played),
            build_state: build_state.clone(), can_play, game_code_ready, prepared, switch_online: self.switch_settings.pokev.online_enabled, local_wireless: self.switch_settings.pokev.local_wireless, library_root: self.desktop.root.to_string_lossy().into_owned(),
            game_path: self.switch_settings.pokev.game.clone(), data_root: self.switch_settings.pokev.data_root().to_string_lossy().into_owned(),
            update: self.switch_settings.pokev.update.clone(), dlc1: self.switch_settings.pokev.dlc1.clone(), dlc2: self.switch_settings.pokev.dlc2.clone(), keys: self.switch_settings.pokev.keys.clone(), title_keys: self.switch_settings.pokev.title_keys.clone(),
            issue: self.issues.get(&t.title_id).cloned(), artwork: Artwork { grid: self.artwork(&t.title_id, "grids", "thumb"), hero: self.artwork(&t.title_id, "heroes", "large"), logo: self.artwork(&t.title_id, "logos", "large") },
            save: self.save_info(&t), mods: self.mods_for(&t),
            native_graphics: GraphicsDto { render_scale: self.config.graphics.render_scale, window_width: self.config.graphics.window_width, window_height: self.config.graphics.window_height },
            switch_graphics: self.switch_settings.pokev.graphics(), nextendo: self.nextendo_info(), camera, trainer, presence, keybinds, controller,
            zakuro_runtime, zakuro_ready, pokopia_imported, pokopia_ready, pokopia_project, pokopia_runtime,
            pokopia_low_end: self.switch_settings.pokopia_low_end, pokopia_no_shadows: self.switch_settings.pokopia_no_shadows,
            mods_path: mods_path.to_string_lossy().into_owned(),
        })
    }
    fn artwork(&mut self, id: &str, kind: &str, size: &str) -> Option<String> {
        let key = format!("{id}-{kind}-{size}");
        if let Some(v) = self.art_cache.get(&key) { return Some(v.clone()); }
        let dir = nebby_desktop::app_root().join("assets/steamgriddb");
        let mut path = None;
        for ext in ["png", "jpg"] { let p = dir.join(format!("{id}-{kind}.{ext}")); if p.is_file() { path = Some(p); break; } }
        let path = path?;
        let image = image::open(&path).ok()?;
        let image = if kind == "heroes" { image.resize(1600, 900, image::imageops::FilterType::Lanczos3) } else if kind == "logos" { image.resize(760, 220, image::imageops::FilterType::Lanczos3) } else { image.resize(if size == "thumb" { 150 } else { 600 }, if size == "thumb" { 225 } else { 900 }, image::imageops::FilterType::Lanczos3) };
        let mut bytes = Vec::new();
        image.write_to(&mut std::io::Cursor::new(&mut bytes), image::ImageFormat::Png).ok()?;
        let url = format!("data:image/png;base64,{}", base64::engine::general_purpose::STANDARD.encode(bytes));
        self.art_cache.insert(key, url.clone());
        Some(url)
    }
}
fn mod_category(text: &str) -> String {
    let t = text.to_lowercase();
    if t.contains("camera") { "Camera".into() } else if t.contains("online") || t.contains("presence") || t.contains("multiplayer") { "Online".into() } else if t.contains("trainer") || t.contains("cheat") || t.contains("gameplay") { "Gameplay".into() } else if t.contains("screen") || t.contains("texture") || t.contains("graphic") || t.contains("hd") { "Visuals".into() } else { "Other".into() }
}
fn image_data_url(bytes: &[u8]) -> Option<String> {
    let image = image::load_from_memory(bytes).ok()?;
    let mut out = Vec::new(); image.write_to(&mut std::io::Cursor::new(&mut out), image::ImageFormat::Png).ok()?;
    Some(format!("data:image/png;base64,{}", base64::engine::general_purpose::STANDARD.encode(out)))
}
fn art_url(state: &mut AppState, id: &str, kind: &str, size: &str) -> Option<String> { state.artwork(id, kind, size) }

#[tauri::command]
fn bootstrap(state: State<'_, Mutex<AppState>>) -> Result<Bootstrap, String> {
    let mut s = state.lock().map_err(|e| e.to_string())?;
    let selected = s.selected.clone();
    let titles = s.library.catalog().into_iter().map(|t| s.title_info(&t)).collect();
    let details = s.details(&selected)?;
    Ok(Bootstrap { titles, selected, details })
}
#[tauri::command]
fn details(id: String, state: State<'_, Mutex<AppState>>) -> Result<Details, String> {
    let mut s = state.lock().map_err(|e| e.to_string())?;
    s.details(&id)
}
#[tauri::command]
fn select_game(id: String, state: State<'_, Mutex<AppState>>) -> Result<Details, String> {
    let mut s = state.lock().map_err(|e| e.to_string())?;
    s.selected = id.clone();
    s.config.title = id.clone();
    if let Some(t) = s.titles.iter().find(|t| t.id == id).cloned() { s.config.select_title(&t); }
    if id == nebby_desktop::pokev::TITLE_SCARLET { s.switch_settings.pokev.active_game = "scarlet".into(); }
    if id == nebby_desktop::pokev::TITLE_VIOLET { s.switch_settings.pokev.active_game = "violet".into(); }
    s.desktop.save(&s.config)?;
    let _ = std::fs::write(s.desktop.root.join("configs/switch.json"), serde_json::to_vec_pretty(&s.switch_settings).map_err(|e| e.to_string())?);
    s.details(&id)
}
#[tauri::command]
fn artwork(id: String, kind: String, size: String, state: State<'_, Mutex<AppState>>) -> Option<String> {
    let mut s = state.lock().ok()?; art_url(&mut s, &id, &kind, &size)
}
#[tauri::command]
fn pick_file(app: tauri::AppHandle) -> Option<String> {
    app.dialog().file().blocking_pick_file().map(|p| p.to_string())
}
#[tauri::command]
fn pick_folder(app: tauri::AppHandle) -> Option<String> {
    app.dialog().file().blocking_pick_folder().map(|p| p.to_string())
}
#[tauri::command]
fn import_path(path: String, state: State<'_, Mutex<AppState>>) -> Result<ActionResult, String> {
    let mut s = state.lock().map_err(|e| e.to_string())?;
    let id = s.selected.clone();
    let switch_title = s.library.catalog().into_iter().find(|t| t.title_id == id).is_some_and(|t| t.backend == RuntimeBackend::PokeVRecomp);
    if switch_title {
        s.switch_settings.pokev.game = path;
        s.switch_settings.pokev.write_files()?;
        std::fs::write(s.desktop.root.join("configs/switch.json"), serde_json::to_vec_pretty(&s.switch_settings).map_err(|e| e.to_string())?).map_err(|e| e.to_string())?;
        Ok(ActionResult { message: "Game files selected. Prepare the game when ready.".into() })
    } else {
        let game = nebby_desktop::import::inspect(Path::new(&path))?;
        s.selected = game.title_id.clone();
        s.config.title = s.selected.clone();
        s.library.games.insert(game.title_id.clone(), game);
        if let Some(t) = s.titles.iter().find(|t| t.id == s.selected).cloned() { s.config.select_title(&t); }
        s.desktop.save_library(&s.library)?; s.desktop.save(&s.config)?;
        Ok(ActionResult { message: "Game imported.".into() })
    }
}
#[tauri::command]
fn set_switch_files(files: SwitchFiles, state: State<'_, Mutex<AppState>>) -> Result<Details, String> {
    let mut s = state.lock().map_err(|e| e.to_string())?;
    s.switch_settings.pokev.game = files.game; s.switch_settings.pokev.data_root = files.data_root;
    s.switch_settings.pokev.update = files.update; s.switch_settings.pokev.dlc1 = files.dlc1; s.switch_settings.pokev.dlc2 = files.dlc2;
    s.switch_settings.pokev.keys = files.keys; s.switch_settings.pokev.title_keys = files.title_keys;
    s.switch_settings.pokev.write_files()?;
    std::fs::write(s.desktop.root.join("configs/switch.json"), serde_json::to_vec_pretty(&s.switch_settings).map_err(|e| e.to_string())?).map_err(|e| e.to_string())?;
    {let id=s.selected.clone();s.details(&id)}
}
#[tauri::command]
fn rebuild_switch_code(app: tauri::AppHandle, state: State<'_, Mutex<AppState>>) -> Result<ActionResult, String> {
    let s = state.lock().map_err(|e| e.to_string())?;
    let root = s.switch_settings.pokev.data_root();
    nebby_desktop::pokev::ensure_runtime_tools(&root)?;
    s.switch_settings.pokev.write_files()?;
    let game_dir = s.switch_game_dir();
    let exe = std::env::current_exe().map_err(|e| e.to_string())?;
    let mut cmd = if Path::new("/usr/bin/stdbuf").is_file() { let mut c=Command::new("/usr/bin/stdbuf"); c.args(["-oL","-eL"]); c.arg(exe); c } else { Command::new(exe) };
    cmd.args(["--pokev-build-game", "--data", &root.to_string_lossy()])
        .env("NEBBY_GAME_DIR", game_dir.to_string_lossy().into_owned())
        .env("LARECOMP_DATA_ROOT", root.to_string_lossy().into_owned())
        .env("LARECOMP_GEN", root.join("tools/nebby-gen").to_string_lossy().into_owned());
    let clang_wrapper = root.join("tools/clang-nebby");
    if clang_wrapper.is_file() { cmd.env("LARECOMP_CC", clang_wrapper.to_string_lossy().into_owned()); }
    else if Path::new("/usr/bin/clang").is_file() { cmd.env("LARECOMP_CC", "/usr/bin/clang"); }
    let mut child = cmd.stdout(Stdio::piped()).stderr(Stdio::piped()).spawn().map_err(|e| e.to_string())?;
    let handle = app.clone();
    std::thread::spawn(move || {
        let _ = handle.emit("job-started", JobEvent { name: "Game code".into(), message: "Rebuilding Switch game code".into(), progress: Some(0.01), done: false, success: true });
        if let Some(out) = child.stdout.take() {
            for line in BufReader::new(out).lines().flatten() {
                let message = line.strip_prefix("PROGRESS ").unwrap_or(&line);
                let _ = handle.emit("job-progress", JobEvent { name: "Game code".into(), message: message.to_owned(), progress: None, done: false, success: true });
            }
        }
        let status = child.wait();
        let _ = handle.emit("job-finished", JobEvent { name: "Game code".into(), message: if status.as_ref().is_ok_and(|s| s.success()) { "Game code rebuilt".into() } else { "Game code rebuild failed; open the log".into() }, progress: Some(1.0), done: true, success: status.as_ref().is_ok_and(|s| s.success()) });
    });
    Ok(ActionResult { message: "Rebuilding game code; this can take several minutes.".into() })
}
#[tauri::command]
fn start_native(build: bool, app: tauri::AppHandle, state: State<'_, Mutex<AppState>>) -> Result<ActionResult, String> {
    let mut s = state.lock().map_err(|e| e.to_string())?;
    let title = s.title_manifest(&s.config.title).cloned().ok_or("Game manifest missing")?;
    if build {
        let workspace = PathBuf::from(&s.config.workspace);
        let args = vec!["--build-worker".into(), s.config.workspace.clone(), nebby_core::join(&s.config.workspace, &title.input), nebby_core::join(&s.config.workspace, &title.build_manifest), nebby_desktop::managed_tool("3dsrecomp", &workspace).to_string_lossy().into_owned(), s.desktop.root.join("builds").join(&title.id).to_string_lossy().into_owned()];
        let exe = std::env::current_exe().map_err(|e| e.to_string())?;
        let mut cmd = if Path::new("/usr/bin/stdbuf").is_file() { let mut c=Command::new("/usr/bin/stdbuf"); c.args(["-oL","-eL"]); c.arg(exe); c } else { Command::new(exe) };
        let mut child = cmd.args(&args).stdout(Stdio::piped()).stderr(Stdio::piped()).spawn().map_err(|e| e.to_string())?;
        let handle = app.clone();
        std::thread::spawn(move || {
            let _ = handle.emit("job-started", JobEvent { name: "Build".into(), message: "Building native runtime".into(), progress: Some(0.02), done: false, success: true });
            if let Some(out) = child.stdout.take() {
                for line in BufReader::new(out).lines().flatten() {
                    let _ = handle.emit("job-progress", JobEvent { name: "Build".into(), message: line.clone(), progress: None, done: false, success: true });
                }
            }
            let status = child.wait();
            let _ = handle.emit("job-finished", JobEvent { name: "Build".into(), message: if status.as_ref().is_ok_and(|s| s.success()) { "Build finished".into() } else { "Build failed; open the log for details".into() }, progress: Some(1.0), done: true, success: status.as_ref().is_ok_and(|s| s.success()) });
        });
        Ok(ActionResult { message: "Build started.".into() })
    } else {
        let plan = nebby_core::launch_plan(&s.config, &title, &s.mods)?;
        let child = s.desktop.launch(&plan)?;
        s.active_game = Some((title.id.clone(), title.name.clone()));
        s.active_pid = Some(child.id());
        if let Some(g) = s.library.games.get_mut(&title.id) { g.last_played = Some(now()); let _ = s.desktop.save_library(&s.library); }
        wait_process(app, child, "Game".into());
        Ok(ActionResult { message: "Game started.".into() })
    }
}
fn wait_process(app: tauri::AppHandle, mut child: Child, name: String) {
    let pid = child.id();
    std::thread::spawn(move || {
        let status = child.wait();
        if let Ok(mut state) = app.state::<Mutex<AppState>>().lock() {
            if state.active_pid == Some(pid) {
                state.stop_presence();
                if let Some(mut lw) = state.local_wireless.take() { lw.stop(); }
                state.active_game = None; state.active_pid = None;
            }
        }
        let _ = app.emit("job-finished", JobEvent { name: name.clone(), message: if status.as_ref().is_ok_and(|s| s.success()) { format!("{name} closed") } else { format!("{name} exited with an error") }, progress: Some(1.0), done: true, success: status.as_ref().is_ok_and(|s| s.success()) });
    });
}
fn tail_log(app: tauri::AppHandle, mut child: Child, path: PathBuf, name: String) {
    std::thread::spawn(move || {
        let _ = app.emit("job-started", JobEvent { name: name.clone(), message: "Working".into(), progress: Some(0.03), done: false, success: true });
        let mut offset = 0u64;
        loop {
            if let Ok(mut file) = std::fs::File::open(&path) {
                let _ = file.seek(SeekFrom::Start(offset));
                let mut text = String::new();
                if file.read_to_string(&mut text).is_ok() {
                    offset += text.len() as u64;
                    for line in text.lines().filter(|l| !l.trim().is_empty()).rev().take(1) { let _ = app.emit("job-progress", JobEvent { name: name.clone(), message: line.to_owned(), progress: None, done: false, success: true }); }
                }
            }
            match child.try_wait() {
                Ok(Some(status)) => { let _ = app.emit("job-finished", JobEvent { name: name.clone(), message: if status.success() { format!("{name} finished") } else { format!("{name} failed; open the log") }, progress: Some(1.0), done: true, success: status.success() }); break; }
                _ => std::thread::sleep(std::time::Duration::from_millis(250)),
            }
        }
    });
}
#[tauri::command]
fn start_switch(prepare: bool, online: bool, app: tauri::AppHandle, state: State<'_, Mutex<AppState>>) -> Result<ActionResult, String> {
    let mut s = state.lock().map_err(|e| e.to_string())?;
    if let Some(t) = s.library.catalog().into_iter().find(|t| t.title_id == s.selected) { s.sync_switch_slot(&t); }
    if prepare {
        let plan = switch::prepare_plan(&s.switch_settings)?;
        let child = s.desktop.build(&plan)?;
        let log = s.desktop.root.join("logs/build.log");
        tail_log(app, child, log, "Prepare".into());
        Ok(ActionResult { message: "Preparing game files.".into() })
    } else {
        let id = s.selected.clone();
        let game = s.library.games.get(&id).cloned().ok_or("Prepare the game first")?;
        if !s.switch_game_code_ready() { return Err("The existing lasgame.so was built for another runtime version. Use Rebuild game code first.".into()); }
        let mut plan = if online { switch::online_plan(&s.switch_settings)? } else { switch::launch_plan(&game, &s.switch_settings, &s.desktop.root)? };
        if s.switch_settings.pokev.local_wireless {
            if let Some(lw) = LocalWireless::start(&s.switch_settings.pokev)? { lw.apply(&mut plan); s.local_wireless = Some(lw); }
        }
        let child = match s.desktop.launch(&plan) {
            Ok(child) => child,
            Err(error) => {
                if let Some(mut lw) = s.local_wireless.take() { lw.stop(); }
                return Err(error);
            }
        };
        let game_name = s.library.catalog().into_iter().find(|t| t.title_id == id).map(|t| t.name).unwrap_or_else(|| id.clone());
        s.active_game = Some((id.clone(), game_name.clone()));
        s.active_pid = Some(child.id());
        s.start_presence(&id, &game_name);
        if let Some(g) = s.library.games.get_mut(&id) { g.last_played = Some(now()); let _ = s.desktop.save_library(&s.library); }
        wait_process(app, child, "Game".into());
        Ok(ActionResult { message: "Game started.".into() })
    }
}
#[tauri::command]
fn start_zakuro(app: tauri::AppHandle, state: State<'_, Mutex<AppState>>) -> Result<ActionResult, String> {
    let mut s = state.lock().map_err(|e| e.to_string())?;
    let id = s.selected.clone();
    let game = s.library.games.get(&id).cloned().ok_or("Import a game first")?;
    let runtime = nebby_desktop::managed_tool("zakuro", Path::new(&s.config.workspace));
    if !runtime.is_file() { return Err("Managed Zakuro runtime is missing.".into()); }
    let mut plan = CommandPlan {
        executable: runtime.to_string_lossy().into_owned(),
        arguments: vec![game.content_path.clone()],
        environment: std::collections::BTreeMap::from([("NEBBY_RUNTIME".into(), "zakuro".into())]),
        unset_environment: vec![], working_directory: s.config.workspace.clone(),
    };
    s.config.controllers.get(&id).cloned().unwrap_or_default().apply(&mut plan)?;
    let child = s.desktop.launch(&plan)?;
    let game_name = s.library.catalog().into_iter().find(|t| t.title_id == id).map(|t| t.name).unwrap_or_else(|| id.clone());
    s.active_game = Some((id.clone(), game_name));
    s.active_pid = Some(child.id());
    if let Some(g) = s.library.games.get_mut(&id) { g.last_played = Some(now()); let _ = s.desktop.save_library(&s.library); }
    wait_process(app, child, "Zakuro".into());
    Ok(ActionResult { message: "Zakuro started.".into() })
}
#[tauri::command]
fn start_pokopia(action: String, extra: Vec<String>, app: tauri::AppHandle, state: State<'_, Mutex<AppState>>) -> Result<ActionResult, String> {
    let mut s = state.lock().map_err(|e| e.to_string())?;
    if !["prepare", "status", "verify", "generate", "build", "launch"].contains(&action.as_str()) { return Err("Unknown Pokopia action".into()); }
    let plan = nebby_desktop::pokopia::plan(&action, &s.desktop.root, &extra)?;
    if action == "launch" {
        let id = nebby_desktop::pokopia::TITLE_ID.to_string();
        let child = s.desktop.launch(&plan)?;
        s.active_game = Some((id.clone(), "Pokémon Pokopia".into()));
        s.active_pid = Some(child.id());
        if let Some(g) = s.library.games.get_mut(&id) { g.last_played = Some(now()); let _ = s.desktop.save_library(&s.library); }
        wait_process(app, child, "Pokopia".into());
        Ok(ActionResult { message: "Pokopia started.".into() })
    } else {
        let child = s.desktop.build(&plan)?;
        tail_log(app, child, s.desktop.root.join("logs/build.log"), format!("Pokopia {action}"));
        Ok(ActionResult { message: format!("Pokopia {action} started.") })
    }
}
#[tauri::command]
fn import_pokopia(path: String, app: tauri::AppHandle, state: State<'_, Mutex<AppState>>) -> Result<ActionResult, String> {
    let s = state.lock().map_err(|e| e.to_string())?;
    let plan = nebby_desktop::pokopia::plan("prepare", &s.desktop.root, &["--from".into(), path])?;
    let child = s.desktop.build(&plan)?;
    tail_log(app, child, s.desktop.root.join("logs/build.log"), "Pokopia import".into());
    Ok(ActionResult { message: "Pokopia import started.".into() })
}
#[tauri::command]
fn set_pokopia_runtime(path: String, state: State<'_, Mutex<AppState>>) -> Result<Details, String> {
    let mut s = state.lock().map_err(|e| e.to_string())?;
    if path.trim().is_empty() { s.config.runtime_executables.remove(nebby_desktop::pokopia::TITLE_ID); }
    else { s.config.runtime_executables.insert(nebby_desktop::pokopia::TITLE_ID.into(), path); }
    s.desktop.save(&s.config)?; {let id=s.selected.clone();s.details(&id)}
}
#[tauri::command]
fn set_pokopia_flags(low_end: bool, no_shadows: bool, state: State<'_, Mutex<AppState>>) -> Result<Details, String> {
    let mut s = state.lock().map_err(|e| e.to_string())?;
    s.switch_settings.pokopia_low_end = low_end; s.switch_settings.pokopia_no_shadows = no_shadows;
    std::fs::write(s.desktop.root.join("configs/switch.json"), serde_json::to_vec_pretty(&s.switch_settings).map_err(|e| e.to_string())?).map_err(|e| e.to_string())?;
    {let id=s.selected.clone();s.details(&id)}
}
#[tauri::command]
fn set_controller(settings: controller::Settings, state: State<'_, Mutex<AppState>>) -> Result<Details, String> {
    let mut s = state.lock().map_err(|e| e.to_string())?;
    settings.validate()?;
    let id=s.selected.clone();s.config.controllers.insert(id, settings);
    s.desktop.save(&s.config)?; {let id=s.selected.clone();s.details(&id)}
}
#[tauri::command]
fn bind_controller(action: String, source: String, state: State<'_, Mutex<AppState>>) -> Result<Details, String> {
    let mut s = state.lock().map_err(|e| e.to_string())?;
    let id=s.selected.clone();
    let mut settings=s.config.controllers.get(&id).cloned().unwrap_or_default();
    settings.bind(&action,&source);
    settings.validate()?;
    s.config.controllers.insert(id, settings);
    s.desktop.save(&s.config)?; {let id=s.selected.clone();s.details(&id)}
}
#[tauri::command]
fn reset_controller(state: State<'_, Mutex<AppState>>) -> Result<Details, String> {
    let mut s = state.lock().map_err(|e| e.to_string())?;
    let id=s.selected.clone();s.config.controllers.remove(&id);
    s.desktop.save(&s.config)?; {let id=s.selected.clone();s.details(&id)}
}
#[tauri::command]
fn set_switch_online(enabled: bool, state: State<'_, Mutex<AppState>>) -> Result<Details, String> {
    let mut s = state.lock().map_err(|e| e.to_string())?;
    s.switch_settings.pokev.online_enabled = enabled;
    nebby_desktop::pokev::set_online(&s.switch_settings.pokev.data_root(), enabled)?;
    std::fs::write(s.desktop.root.join("configs/switch.json"), serde_json::to_vec_pretty(&s.switch_settings).map_err(|e| e.to_string())?).map_err(|e| e.to_string())?;
    {let id=s.selected.clone();s.details(&id)}
}

#[tauri::command]
fn set_local_wireless(enabled: bool, state: State<'_, Mutex<AppState>>) -> Result<Details, String> {
    let mut s = state.lock().map_err(|e| e.to_string())?;
    s.switch_settings.pokev.local_wireless = enabled;
    std::fs::write(s.desktop.root.join("configs/switch.json"), serde_json::to_vec_pretty(&s.switch_settings).map_err(|e| e.to_string())?).map_err(|e| e.to_string())?;
    let id = s.selected.clone(); s.details(&id)
}
#[tauri::command]
fn set_switch_graphics(graphics: nebby_desktop::pokev::Graphics, state: State<'_, Mutex<AppState>>) -> Result<Details, String> {
    let mut s = state.lock().map_err(|e| e.to_string())?;
    graphics.validate()?; graphics.save(&s.switch_settings.pokev.data_root())?;
    {let id=s.selected.clone();s.details(&id)}
}
#[tauri::command]
fn set_native_graphics(render_scale: u32, window_width: u32, window_height: u32, state: State<'_, Mutex<AppState>>) -> Result<Details, String> {
    let mut s = state.lock().map_err(|e| e.to_string())?;
    s.config.graphics.render_scale = render_scale.clamp(1, 6);
    s.config.graphics.window_width = window_width; s.config.graphics.window_height = window_height;
    s.desktop.save(&s.config)?;{let id=s.selected.clone();s.details(&id)}
}
#[tauri::command]
fn toggle_native_mod(id: String, enabled: bool, state: State<'_, Mutex<AppState>>) -> Result<Details, String> {
    let mut s = state.lock().map_err(|e| e.to_string())?;
    s.config.mods.insert(id.clone(), enabled);
    if enabled {
        let all:Vec<(String,Vec<String>)>=s.mods.iter().map(|m|(m.id.clone(),m.conflicts.clone())).collect();
        let conflicts:Vec<String>=all.iter().find(|(mid,_)|mid==&id).map(|(_,c)|c.clone()).unwrap_or_default();
        for(other,c) in all {if other!=id&&(conflicts.contains(&other)||c.contains(&id)){s.config.mods.insert(other,false);}}
    }
    s.desktop.save(&s.config)?;{let id=s.selected.clone();s.details(&id)}
}
#[tauri::command]
fn toggle_switch_mod(name: String, slot: String, enabled: bool, state: State<'_, Mutex<AppState>>) -> Result<Details, String> {
    let mut s = state.lock().map_err(|e| e.to_string())?;
    nebby_desktop::pokev::set_mod_enabled(&s.switch_settings.pokev.data_root(), &name, &slot, enabled)?;
    {let id=s.selected.clone();s.details(&id)}
}
#[tauri::command]
fn set_switch_mod_global(name: String, enabled: bool, state: State<'_, Mutex<AppState>>) -> Result<Details, String> {
    let mut s = state.lock().map_err(|e| e.to_string())?;
    nebby_desktop::pokev::set_mod_global(&s.switch_settings.pokev.data_root(), &name, enabled)?;
    {let id=s.selected.clone();s.details(&id)}
}
#[tauri::command]
fn move_switch_mod(name: String, up: bool, state: State<'_, Mutex<AppState>>) -> Result<Details, String> {
    let mut s = state.lock().map_err(|e| e.to_string())?;
    nebby_desktop::pokev::move_mod(&s.switch_settings.pokev.data_root(), &name, up)?;
    {let id=s.selected.clone();s.details(&id)}
}
#[tauri::command]
fn remove_switch_mod(name: String, state: State<'_, Mutex<AppState>>) -> Result<Details, String> {
    let mut s = state.lock().map_err(|e| e.to_string())?;
    nebby_desktop::pokev::delete_mod(&s.switch_settings.pokev.data_root(), &name)?;
    {let id=s.selected.clone();s.details(&id)}
}
#[tauri::command]
fn import_native_mod(path: String, state: State<'_, Mutex<AppState>>) -> Result<Details, String> {
    let mut s = state.lock().map_err(|e| e.to_string())?;
    let m = s.desktop.install_mod(Path::new(&path))?;
    s.mods.retain(|old| old.id != m.id); s.mods.push(m);
    {let id=s.selected.clone();s.details(&id)}
}
#[tauri::command]
fn install_switch_mod(path: String, state: State<'_, Mutex<AppState>>) -> Result<Details, String> {
    let mut s = state.lock().map_err(|e| e.to_string())?;
    nebby_desktop::pokev::install_mod(&s.switch_settings.pokev.data_root(), Path::new(&path))?;
    {let id=s.selected.clone();s.details(&id)}
}
#[tauri::command]
fn open_path(path: String, state: State<'_, Mutex<AppState>>) -> Result<ActionResult, String> {
    let s = state.lock().map_err(|e| e.to_string())?;
    s.desktop.open_folder(Path::new(&path))?;
    Ok(ActionResult { message: "Opened folder.".into() })
}
#[tauri::command]
fn backup_save(state: State<'_, Mutex<AppState>>) -> Result<Details, String> {
    let mut s = state.lock().map_err(|e| e.to_string())?;
    let id = s.selected.clone(); let t = s.library.catalog().into_iter().find(|t| t.title_id == id).ok_or("Unknown title")?;
    let slot = if t.title_id == nebby_desktop::pokev::TITLE_SCARLET { "scarlet" } else { "violet" };
    nebby_desktop::pokev::backup_save(&s.switch_settings.pokev.data_root(), slot)?;
    s.details(&id)
}
#[tauri::command]
fn import_save(path: String, state: State<'_, Mutex<AppState>>) -> Result<Details, String> {
    let mut s = state.lock().map_err(|e| e.to_string())?;
    let id = s.selected.clone(); let t = s.library.catalog().into_iter().find(|t| t.title_id == id).ok_or("Unknown title")?;
    let slot = if t.title_id == nebby_desktop::pokev::TITLE_SCARLET { "scarlet" } else { "violet" };
    nebby_desktop::pokev::import_save(&s.switch_settings.pokev.data_root(), slot, Path::new(&path))?;
    s.details(&id)
}
#[tauri::command]
fn restore_save(path: String, state: State<'_, Mutex<AppState>>) -> Result<Details, String> {
    let mut s = state.lock().map_err(|e| e.to_string())?;
    let id = s.selected.clone(); let t = s.library.catalog().into_iter().find(|t| t.title_id == id).ok_or("Unknown title")?;
    let slot = if t.title_id == nebby_desktop::pokev::TITLE_SCARLET { "scarlet" } else { "violet" };
    nebby_desktop::pokev::restore_save(&s.switch_settings.pokev.data_root(), slot, Path::new(&path))?;
    s.details(&id)
}
#[tauri::command]
fn nextendo_begin(state: State<'_, Mutex<AppState>>) -> Result<NextendoInfo, String> {
    let mut s = state.lock().map_err(|e| e.to_string())?;
    s.nextendo.begin()?; Ok(s.nextendo_info())
}
#[tauri::command]
fn nextendo_poll(state: State<'_, Mutex<AppState>>) -> Result<NextendoInfo, String> {
    let mut s = state.lock().map_err(|e| e.to_string())?;
    s.nextendo.poll(); Ok(s.nextendo_info())
}
#[tauri::command]
fn nextendo_signout(state: State<'_, Mutex<AppState>>) -> Result<NextendoInfo, String> {
    let mut s = state.lock().map_err(|e| e.to_string())?;
    s.nextendo.sign_out(); Ok(s.nextendo_info())
}
#[tauri::command]
fn set_camera(settings: CameraDto, state: State<'_, Mutex<AppState>>) -> Result<Details, String> {
    let mut s = state.lock().map_err(|e| e.to_string())?;
    let title=s.config.title.clone();let profile=s.config.profile.clone();
    let key = nebby_core::modern_camera::profile_key(&title, &profile);
    let camera = s.config.modern_camera.entry(key).or_insert_with(|| nebby_core::modern_camera::Settings::for_title(&title));
    camera.mouse_sensitivity = settings.mouse_sensitivity; camera.controller_sensitivity = settings.controller_sensitivity; camera.distance = settings.distance; camera.height = settings.height; camera.fov_degrees = settings.fov_degrees; camera.smoothing = settings.smoothing; camera.invert_x = settings.invert_x; camera.invert_y = settings.invert_y; camera.camera_relative = settings.camera_relative; camera.collision = settings.collision; camera.recenter_key = settings.recenter_key;
    s.desktop.save(&s.config)?;{let id=s.selected.clone();s.details(&id)}
}
#[tauri::command]
fn set_trainer(settings: TrainerDto, state: State<'_, Mutex<AppState>>) -> Result<Details, String> {
    let mut s = state.lock().map_err(|e| e.to_string())?;
    let title=s.config.title.clone();let profile=s.config.profile.clone();
    let key = nebby_core::modern_camera::profile_key(&title, &profile);
    let trainer = s.config.trainer.entry(key).or_default();
    trainer.free_camera = settings.free_camera; trainer.infinite_hp = settings.infinite_hp; trainer.exp_multiplier = settings.exp_multiplier; trainer.walk_through_walls = settings.walk_through_walls; trainer.model_override = settings.model_override;
    s.desktop.save(&s.config)?;{let id=s.selected.clone();s.details(&id)}
}
#[tauri::command]
fn set_presence(settings: PresenceDto, state: State<'_, Mutex<AppState>>) -> Result<Details, String> {
    let mut s = state.lock().map_err(|e| e.to_string())?;
    let title=s.config.title.clone();let profile=s.config.profile.clone();
    let key = nebby_core::modern_camera::profile_key(&title, &profile);
    let presence = s.config.presence.entry(key).or_default();
    presence.host = settings.host; presence.port = settings.port; presence.peer = settings.peer; presence.room = settings.room;
    s.desktop.save(&s.config)?;{let id=s.selected.clone();s.details(&id)}
}
#[tauri::command]
fn set_keybind(action: String, key: String, state: State<'_, Mutex<AppState>>) -> Result<Details, String> {
    let mut s = state.lock().map_err(|e| e.to_string())?;
    let title=s.config.title.clone();s.config.keybinds.entry(title).or_insert_with(nebby_core::default_keybinds).insert(action,key);
    s.desktop.save(&s.config)?;{let id=s.selected.clone();s.details(&id)}
}
#[tauri::command]
fn reset_keybinds(state: State<'_, Mutex<AppState>>) -> Result<Details, String> {
    let mut s = state.lock().map_err(|e| e.to_string())?;
    let title=s.config.title.clone();s.config.keybinds.remove(&title);
    s.desktop.save(&s.config)?;{let id=s.selected.clone();s.details(&id)}
}
#[tauri::command]
fn log_text(category: String, state: State<'_, Mutex<AppState>>) -> Result<String, String> {
    let s = state.lock().map_err(|e| e.to_string())?;
    let category = if category == "build" { "build" } else { "launch" };
    Ok(nebby_desktop::log_tail(&s.desktop.root.join("logs").join(format!("{category}.log"))))
}
#[tauri::command]
fn check_updates(state: State<'_, Mutex<AppState>>) -> Result<Details, String> {
    let mut s = state.lock().map_err(|e| e.to_string())?;
    {let id=s.selected.clone();s.details(&id)}
}


#[repr(C)]
struct GameBuildOpts {
    progress: Option<extern "C" fn(f64, *const std::os::raw::c_char)>,
    jobs: std::os::raw::c_int,
    cancelled: Option<extern "C" fn() -> bool>,
}
#[cfg(nebby_embedded_pokev)]
unsafe extern "C" {
    fn pokev_nebby_main(argc: std::os::raw::c_int, argv: *mut *mut std::os::raw::c_char) -> std::os::raw::c_int;
    fn nextendo_auth_test_set_session(session: *const nebby_desktop::nextendo::PokeVSession);
    fn rt_paths_init();
    fn gamebuild_run(game_dir: *const std::os::raw::c_char, opts: *const GameBuildOpts, why: *mut std::os::raw::c_char, why_size: usize) -> bool;
    fn gamebuild_set_shared_cache(dir: *const std::os::raw::c_char);
    fn gamelib_id() -> *const std::os::raw::c_char;
}
#[cfg(nebby_embedded_pokev)]
extern "C" fn gamebuild_progress(fraction: f64, step: *const std::os::raw::c_char) {
    let step = if step.is_null() { String::new() } else { unsafe { std::ffi::CStr::from_ptr(step) }.to_string_lossy().into_owned() };
    println!("PROGRESS {:.3} {}", fraction.clamp(0., 1.), step);
}
#[cfg(nebby_embedded_pokev)]
fn run_embedded_build(args: Vec<String>) -> i32 {
    use std::ffi::{CStr, CString};
    let mut data = String::new();
    let mut i = 0;
    while i < args.len() { if args[i] == "--data" && i + 1 < args.len() { data = args[i + 1].clone(); i += 2; } else { i += 1; } }
    if data.is_empty() { eprintln!("missing --data"); return 2; }
    unsafe { std::env::set_var("LARECOMP_DATA_ROOT", &data); }
    unsafe { rt_paths_init(); }
    let game = std::env::var("NEBBY_GAME_DIR").unwrap_or_else(|_| format!("{data}/extracted"));
    let Ok(game_c) = CString::new(game) else { return 2; };
    let cache = CString::new(format!("{data}/cache/objects")).unwrap();
    unsafe { gamebuild_set_shared_cache(cache.as_ptr()); }
    let mut why = [0i8; 512];
    let jobs = std::thread::available_parallelism().map(|n| n.get().min(6) as i32).unwrap_or(2);
    let opts = GameBuildOpts { progress: Some(gamebuild_progress), jobs, cancelled: None };
    let ok = unsafe { gamebuild_run(game_c.as_ptr(), &opts, why.as_mut_ptr(), why.len()) };
    if !ok {
        let why = unsafe { CStr::from_ptr(why.as_ptr()) }.to_string_lossy();
        eprintln!("GAME_CODE_BUILD_FAILED: {why}");
        return 1;
    }
    println!("PROGRESS 1.000 Ready");
    0
}
#[cfg(nebby_embedded_pokev)]
fn pokev_gamelib_id() -> String {
    unsafe { std::ffi::CStr::from_ptr(gamelib_id()) }.to_string_lossy().into_owned()
}
#[cfg(not(nebby_embedded_pokev))]
fn pokev_gamelib_id() -> String { String::new() }

#[cfg(nebby_embedded_pokev)]
fn run_embedded_pokev(mut arguments: Vec<String>) -> i32 {
    use std::ffi::CString;
    let exe = std::env::current_exe().map(|p| p.to_string_lossy().into_owned()).unwrap_or_else(|_| "nebby-tauri".into());
    arguments.insert(0, exe);
    if let Some(path) = std::env::var_os("NEBBY_NEXTENDO_SESSION") {
        if let Ok(session) = nebby_desktop::nextendo::read_session_file(Path::new(&path)) {
            let raw = session.to_pokev();
            unsafe { nextendo_auth_test_set_session(&raw) };
        }
    }
    let Ok(strings) = arguments.iter().map(|a| CString::new(a.as_str())).collect::<Result<Vec<_>, _>>() else { return 2; };
    let mut ptrs: Vec<*mut std::os::raw::c_char> = strings.iter().map(|s| s.as_ptr().cast_mut()).collect();
    unsafe { pokev_nebby_main(ptrs.len() as std::os::raw::c_int, ptrs.as_mut_ptr()) }
}

fn main() {
    if cfg!(target_os = "linux") && std::env::var_os("WEBKIT_DISABLE_DMABUF_RENDERER").is_none() {
        // WebKitGTK's DMA-BUF path is not available on every Wayland/NVIDIA
        // combination; the launcher must still open on those systems.
        unsafe { std::env::set_var("WEBKIT_DISABLE_DMABUF_RENDERER", "1"); }
    }
    let args: Vec<String> = std::env::args().collect();
    if args.get(1).map(String::as_str) == Some("--build-worker") {
        let result = nebby_desktop::recomp::worker(args[2..].iter().cloned());
        if let Err(e) = result { eprintln!("BUILD_ERROR: {e}"); std::process::exit(1); }
        return;
    }
    if args.get(1).map(String::as_str) == Some("--pokev-build-game") {
        #[cfg(nebby_embedded_pokev)] { std::process::exit(run_embedded_build(args[2..].to_vec())); }
        #[cfg(not(nebby_embedded_pokev))] { eprintln!("Nebby was built without the embedded Switch runtime."); std::process::exit(2); }
    }
    if args.get(1).map(String::as_str) == Some("--pokev-runtime") {
        #[cfg(nebby_embedded_pokev)] { std::process::exit(run_embedded_pokev(args[2..].to_vec())); }
        #[cfg(not(nebby_embedded_pokev))] { eprintln!("Nebby was built without the embedded Switch runtime."); std::process::exit(2); }
    }
    tauri::Builder::default()
        .plugin(tauri_plugin_dialog::init())
        .setup(|app| {
            let state = AppState::load().map_err(|e| Box::<dyn std::error::Error>::from(std::io::Error::other(e)))?;
            app.manage(Mutex::new(state));
            if let Ok(size) = std::env::var("NEBBY_TAURI_SIZE") {
                if let Some((w, h)) = size.split_once('x').and_then(|(w, h)| Some((w.parse::<f64>().ok()?, h.parse::<f64>().ok()?))) {
                    if let Some(window) = app.get_webview_window("main") { let _ = window.set_size(tauri::Size::Logical(tauri::LogicalSize::new(w, h))); }
                }
            }
            Ok(())
        })
        .invoke_handler(tauri::generate_handler![
            bootstrap, details, select_game, artwork, pick_file, pick_folder, import_path,
            start_native, start_switch, start_zakuro, start_pokopia, import_pokopia, set_pokopia_runtime, set_pokopia_flags,
            rebuild_switch_code, set_switch_files, set_switch_online, set_local_wireless, set_switch_graphics, set_native_graphics, set_controller, bind_controller, reset_controller,
            toggle_native_mod, toggle_switch_mod, set_switch_mod_global, move_switch_mod, remove_switch_mod,
            import_native_mod, install_switch_mod, open_path, backup_save, import_save, restore_save,
            nextendo_begin, nextendo_poll, nextendo_signout, set_camera, set_trainer, set_presence,
            set_keybind, reset_keybinds, check_updates, log_text
        ])
        .run(tauri::generate_context!())
        .expect("error while running Nebby");
}
