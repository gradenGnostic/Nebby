//! NebbyLDN host helper: an ESP32-S3 radio plus a TAP data plane, kept in a separate process.
//!
//! The helper is AGPL-3.0 (PokéLDN) and is never linked into Nebby.  It owns the radio and the
//! 169.254.N.0/24 TAP; the embedded runtime owns ldn:u and Pia.  Linux is the supported host for
//! this first milestone.  No game files or keys are copied.
use crate::pokev;
use serde::Deserialize;
use std::{
    fs,
    path::{Path, PathBuf},
    process::{Child, Command, Stdio},
    sync::{
        atomic::{AtomicBool, Ordering},
        Arc,
    },
    time::{Duration, Instant},
};

#[derive(Debug, Deserialize)]
struct Ready {
    ip: String,
    ifname: String,
    port: u16,
    #[serde(default)]
    ssid: String,
}

pub struct LocalWireless {
    child: Child,
    ready: Ready,
    ready_path: PathBuf,
    heartbeat_path: PathBuf,
    log_path: PathBuf,
    heartbeat_stop: Arc<AtomicBool>,
    heartbeat: Option<std::thread::JoinHandle<()>>,
}

impl LocalWireless {
    pub fn start(settings: &pokev::Settings) -> Result<Option<Self>, String> {
        if !settings.local_wireless {
            return Ok(None);
        }
        #[cfg(not(target_os = "linux"))]
        {
            let _ = settings;
            return Err("NebbyLDN local wireless is Linux-only in this build.".into());
        }
        #[cfg(target_os = "linux")]
        {
            let port = find_serial()?;
            let keys = resolve_keys(settings)?;
            let helper = helper_path()?;
            let python = python_path()?;
            let root = settings.data_root().join("nebbyldn");
            fs::create_dir_all(&root).map_err(|e| e.to_string())?;
            let ready_path = root.join("ready.json");
            let heartbeat_path = root.join("heartbeat");
            let log_path = root.join("bridge.log");
            let _ = fs::remove_file(&ready_path);
            let _ = fs::write(&heartbeat_path, b"1");
            let log = fs::File::create(&log_path).map_err(|e| e.to_string())?;
            let err = log.try_clone().map_err(|e| e.to_string())?;
            let game = if settings.slot() == "scarlet" { "scarlet" } else { "violet" };
            let mut command = if std::env::var_os("NEBBY_LDN_NO_SUDO").is_some() {
                Command::new(&python)
            } else {
                let mut c = Command::new("sudo");
                c.arg("-n");
                c.arg(&python);
                c
            };
            command
                .arg(&helper)
                .args(["--port", &port])
                .args(["--keys", &keys])
                .args(["--game", game])
                .args(["--ready-file", &ready_path.to_string_lossy()])
                .args(["--heartbeat", &heartbeat_path.to_string_lossy()])
                .env("POKELDN_RADIO", format!("esp32:{port}"))
                .env("POKELDN_L2", "tap")
                .stdin(Stdio::null())
                .stdout(Stdio::from(log))
                .stderr(Stdio::from(err));
            let mut child = command.spawn().map_err(|e| {
                format!("Could not start the NebbyLDN bridge ({e}). Run scripts/nebbyldn/setup.sh first.")
            })?;
            let deadline = Instant::now() + Duration::from_secs(35);
            let ready = loop {
                if let Ok(text) = fs::read_to_string(&ready_path) {
                    if let Ok(ready) = serde_json::from_str::<Ready>(&text) {
                        break ready;
                    }
                }
                if let Ok(Some(status)) = child.try_wait() {
                    let tail = tail(&log_path);
                    return Err(format!(
                        "NebbyLDN bridge exited before it was ready ({}). {}",
                        status,
                        if tail.is_empty() { "See the bridge log." } else { &tail }
                    ));
                }
                if Instant::now() > deadline {
                    let _ = child.kill();
                    let _ = child.wait();
                    return Err("NebbyLDN bridge did not become ready within 35 seconds. Check the ESP32 is connected and the bridge log.".into());
                }
                std::thread::sleep(Duration::from_millis(150));
            };
            let heartbeat_stop = Arc::new(AtomicBool::new(false));
            let beat_stop = heartbeat_stop.clone();
            let beat_path = heartbeat_path.clone();
            let heartbeat = std::thread::spawn(move || {
                while !beat_stop.load(Ordering::Relaxed) {
                    let _ = fs::write(&beat_path, b"1");
                    std::thread::sleep(Duration::from_millis(500));
                }
            });
            Ok(Some(Self { child, ready, ready_path, heartbeat_path, log_path, heartbeat_stop, heartbeat: Some(heartbeat) }))
        }
    }

    pub fn apply(&self, plan: &mut nebby_core::CommandPlan) {
        let gateway = self.ready.ip.rsplit_once('.').map(|(p, _)| format!("{p}.1")).unwrap_or_else(|| self.ready.ip.clone());
        for (key, value) in [
            ("NEBBY_LDN_ENABLED", "1".to_string()),
            ("NEBBY_LDN_IP", self.ready.ip.clone()),
            ("NEBBY_LDN_NETMASK", "255.255.255.0".into()),
            ("NEBBY_LDN_GATEWAY", gateway.clone()),
            ("NEBBY_LDN_DNS", gateway),
            ("NEBBY_LDN_PORT", self.ready.port.to_string()),
            ("NEBBY_LDN_IFACE", self.ready.ifname.clone()),
            ("NEBBY_LDN_SESSION", self.ready.ssid.clone()),
            ("NEBBY_LDN_TRACE", "1".into()),
            ("LARECOMP_NET_TRACE", "1".into()),
        ] {
            plan.environment.insert(key.into(), value);
        }
    }

    pub fn status(&self) -> String {
        format!("{} on {}", self.ready.ip, self.ready.ifname)
    }

    pub fn stop(&mut self) {
        self.heartbeat_stop.store(true, Ordering::Relaxed);
        if let Some(handle) = self.heartbeat.take() { let _ = handle.join(); }
        let _ = self.child.kill();
        let _ = self.child.wait();
        let _ = fs::remove_file(&self.ready_path);
        let _ = fs::remove_file(&self.heartbeat_path);
    }

    pub fn log_tail(&self) -> String { tail(&self.log_path) }
}

impl Drop for LocalWireless {
    fn drop(&mut self) { self.stop(); }
}

fn tail(path: &Path) -> String {
    fs::read_to_string(path)
        .ok()
        .map(|text| text.lines().rev().take(8).collect::<Vec<_>>().into_iter().rev().collect::<Vec<_>>().join("\n"))
        .unwrap_or_default()
}

fn find_serial() -> Result<String, String> {
    let mut candidates = Vec::new();
    for prefix in ["ttyACM", "ttyUSB"] {
        if let Ok(entries) = fs::read_dir("/dev") {
            for entry in entries.flatten() {
                let name = entry.file_name().to_string_lossy().into_owned();
                if name.starts_with(prefix) {
                    candidates.push(format!("/dev/{name}"));
                }
            }
        }
    }
    candidates.sort();
    candidates
        .into_iter()
        .next()
        .ok_or_else(|| "No ESP32 serial board found. Connect an ESP32-S3 over USB (it appears as /dev/ttyACM0 or /dev/ttyUSB0).".into())
}

fn resolve_keys(settings: &pokev::Settings) -> Result<String, String> {
    let explicit = settings.keys.trim();
    if !explicit.is_empty() {
        if Path::new(explicit).is_file() {
            return Ok(explicit.into());
        }
        return Err(format!("prod.keys was not found at {explicit}."));
    }
    let home = std::env::var_os("HOME").map(PathBuf::from).unwrap_or_default();
    for candidate in [
        home.join(".local/share/eden/keys/prod.keys"),
        home.join(".switch/prod.keys"),
        home.join(".local/share/ryujinx/system/prod.keys"),
        home.join(".config/ryujinx/system/prod.keys"),
    ] {
        if candidate.is_file() {
            return Ok(candidate.to_string_lossy().into_owned());
        }
    }
    Err("NebbyLDN needs your own prod.keys. Set it in Switch > Game files, or place it at ~/.switch/prod.keys.".into())
}

fn helper_path() -> Result<PathBuf, String> {
    if let Some(path) = std::env::var_os("NEBBY_LDN_BRIDGE") {
        let path = PathBuf::from(path);
        if path.is_file() { return Ok(path); }
    }
    let mut candidates = Vec::new();
    candidates.push(PathBuf::from(env!("CARGO_MANIFEST_DIR")).join("../../tools/nebbyldn/bridge.py"));
    if let Ok(exe) = std::env::current_exe() {
        if let Some(dir) = exe.parent() {
            candidates.push(dir.join("nebbyldn/bridge.py"));
            candidates.push(dir.join("tools/nebbyldn/bridge.py"));
        }
    }
    if let Ok(cwd) = std::env::current_dir() {
        candidates.push(cwd.join("tools/nebbyldn/bridge.py"));
    }
    for candidate in candidates {
        if candidate.is_file() {
            return Ok(candidate.canonicalize().unwrap_or(candidate));
        }
    }
    Err("NebbyLDN bridge script is missing (tools/nebbyldn/bridge.py).".into())
}

fn python_path() -> Result<PathBuf, String> {
    if let Some(path) = std::env::var_os("NEBBY_LDN_PYTHON") {
        return Ok(PathBuf::from(path));
    }
    let repo = PathBuf::from(env!("CARGO_MANIFEST_DIR")).join("../../research/nebbyldn/pokeldn/.venv/bin/python");
    if repo.is_file() {
        // Do not canonicalize: this is a venv launcher symlink; resolving it lands on /usr/bin and
        // loses site-packages (trio, PyCryptodome, the vendored LDN library).
        return Ok(repo);
    }
    Ok(PathBuf::from("python3"))
}
