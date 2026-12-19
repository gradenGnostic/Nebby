//! Built-in Nextendo Network sign-in and profile source.
//!
//! Nextendo credentials never go through the game UI. Nebby performs the
//! OAuth 2.0 PKCE flow in the user's browser, keeps the tokens in a private
//! `0600` file under Nebby's own data root, and exposes only the public
//! profile fields to the launcher. PokeV-Recomp's network layer consumes the
//! same account when online play is enabled.
use serde::{Deserialize, Serialize};
use sha2::{Digest, Sha256};
use std::{
    fs,
    io::{Read, Write},
    net::{TcpListener, TcpStream},
    path::{Path, PathBuf},
    process::Command,
    sync::mpsc::{self, Receiver, TryRecvError},
    time::{Duration, SystemTime, UNIX_EPOCH},
};

pub const API: &str = "https://nextendo.network";
/// PokeV-Recomp's registered public PKCE application. No client secret exists.
pub const CLIENT_ID: &str = "nxc_OOLKqZIBIzRS";
/// Friends and presence are separate Nextendo scopes. The launcher needs both,
/// plus matchmaking so the embedded Switch runtime can fetch a game token.
pub const SCOPES: &str = "identity friends presence game.matchmaking";

#[derive(Clone, Debug, Serialize, Deserialize)]
pub struct Session {
    pub access_token: String,
    pub refresh_token: String,
    pub access_expires_at: u64,
    pub nex_token: String,
    pub nex_expires_at: u64,
    pub pid: u64,
    pub username: String,
    #[serde(default)]
    pub friend_code: String,
    #[serde(default)]
    pub scope: String,
    #[serde(default)]
    pub avatar: Option<String>,
    #[serde(default)]
    pub server_host: String,
    #[serde(default)]
    pub nat_host: String,
    #[serde(default)]
    pub ca_pem: String,
    #[serde(default)]
    pub npln_json: String,
    #[serde(default)]
    pub config_valid: bool,
}

/// C layout of PokeV-Recomp's `NextendoAuthSession`. The embedded runtime
/// receives this in the Nebby child process, so Nextendo sign-in is owned by
/// Nebby rather than PokeV's separate launcher.
#[repr(C)]
pub struct PokeVSession {
    pub pid: u64,
    pub username: [u8; 256],
    pub access_token: [u8; 8192],
    pub refresh_token: [u8; 8192],
    pub nex_token: [u8; 8192],
    pub access_expires_at: u64,
    pub nex_expires_at: u64,
    pub server_host: [u8; 256],
    pub nat_host: [u8; 256],
    pub ca_pem: [u8; 32768],
    pub npln_json: [u8; 8192],
    pub config_valid: i32,
}
fn fixed<const N: usize>(value: &str) -> [u8; N] {
    let mut out = [0u8; N];
    let bytes = value.as_bytes();
    let length = bytes.len().min(N.saturating_sub(1));
    out[..length].copy_from_slice(&bytes[..length]);
    out
}
impl Session {
    pub fn has_scope(&self, name: &str) -> bool {
        has_scope(&self.scope, name)
    }
    pub fn to_pokev(&self) -> PokeVSession {
        PokeVSession {
            pid: self.pid,
            username: fixed(&self.username),
            access_token: fixed(&self.access_token),
            refresh_token: fixed(&self.refresh_token),
            nex_token: fixed(&self.nex_token),
            access_expires_at: self.access_expires_at,
            nex_expires_at: self.nex_expires_at,
            server_host: fixed(&self.server_host),
            nat_host: fixed(&self.nat_host),
            ca_pem: fixed(&self.ca_pem),
            npln_json: fixed(&self.npln_json),
            config_valid: i32::from(self.config_valid),
        }
    }
}
#[derive(Clone, Debug, Default)]
pub struct Friend {
    pub name: String,
    pub friend_code: String,
    pub online: bool,
    pub status: String,
}
#[derive(Clone, Debug, Default)]
pub struct Profile {
    pub username: String,
    pub pid: u64,
    pub friend_code: String,
    pub online: bool,
    pub avatar: Option<Vec<u8>>,
    pub friends: Vec<Friend>,
}
pub struct Manager {
    root: PathBuf,
    session: Option<Session>,
    profile: Option<Profile>,
    rx: Option<Receiver<Result<(Session, Profile), String>>>,
    last_friends_refresh: u64,
    pub status: String,
}
impl Manager {
    pub fn new(root: &Path) -> Self {
        let dir = root.join("nextendo");
        let session = read_session(&dir).ok();
        let profile = session.as_ref().map(|session| Profile {
            username: session.username.clone(),
            pid: session.pid,
            friend_code: session.friend_code.clone(),
            online: session.nex_expires_at > now(),
            avatar: session
                .avatar
                .as_ref()
                .and_then(|path| fs::read(dir.join(path)).ok()),
            friends: Vec::new(),
        });
        Self {
            root: dir,
            session,
            profile,
            rx: None,
            last_friends_refresh: 0,
            status: String::new(),
        }
    }
    pub fn logged_in(&self) -> bool {
        self.session.is_some()
    }
    pub fn profile(&self) -> Option<&Profile> {
        self.profile.as_ref()
    }
    pub fn session(&self) -> Option<&Session> {
        self.session.as_ref()
    }
    pub fn sign_out(&mut self) {
        self.session = None;
        self.profile = None;
        self.rx = None;
        let _ = fs::remove_file(self.root.join("session.json"));
        let _ = fs::remove_file(self.root.join("avatar.bin"));
        self.status = "Signed out of Nextendo.".into();
    }
    pub fn begin(&mut self) -> Result<(), String> {
        if self.rx.is_some() {
            return Err("Nextendo sign-in is already in progress.".into());
        }
        let root = self.root.clone();
        let (tx, rx) = mpsc::channel();
        self.rx = Some(rx);
        self.status = "Waiting for Nextendo sign-in in the browser…".into();
        std::thread::spawn(move || {
            let _ = tx.send(oauth_flow(&root));
        });
        Ok(())
    }
    pub fn refresh_friends(&mut self) {
        self.last_friends_refresh = now();
        let Some(session) = self.session.as_ref() else { return };
        if !session.has_scope("friends") { return; }
        let friends = fetch_friends(&self.root, session);
        if let Some(profile) = self.profile.as_mut() { profile.friends = friends; }
    }
    fn refresh_friends_if_due(&mut self) {
        if self.session.is_some() && now().saturating_sub(self.last_friends_refresh) >= 60 {
            self.refresh_friends();
        }
    }
    pub fn poll(&mut self) {
        let Some(rx) = &self.rx else { self.refresh_friends_if_due(); return };
        match rx.try_recv() {
            Ok(Ok((session, profile))) => {
                self.session = Some(session);
                self.profile = Some(profile);
                self.status = "Nextendo account linked.".into();
                self.last_friends_refresh = 0;
                self.rx = None;
            }
            Ok(Err(error)) => {
                self.status = error;
                self.rx = None;
            }
            Err(TryRecvError::Disconnected) => {
                self.status = "Nextendo sign-in stopped unexpectedly.".into();
                self.rx = None;
            }
            Err(TryRecvError::Empty) => {}
        }
        self.refresh_friends_if_due();
    }
    pub fn busy(&self) -> bool {
        self.rx.is_some()
    }
}

fn session_path(root: &Path) -> PathBuf {
    root.join("session.json")
}
fn read_session(root: &Path) -> Result<Session, String> {
    read_session_file(&session_path(root))
}
pub fn read_session_file(path: &Path) -> Result<Session, String> {
    let bytes = fs::read(path).map_err(|e| e.to_string())?;
    serde_json::from_slice(&bytes).map_err(|e| e.to_string())
}
fn write_private(path: &Path, bytes: &[u8]) -> Result<(), String> {
    if let Some(parent) = path.parent() {
        fs::create_dir_all(parent).map_err(|e| e.to_string())?;
    }
    let tmp = path.with_extension("tmp");
    let mut options = fs::OpenOptions::new();
    options.write(true).create(true).truncate(true);
    #[cfg(unix)]
    {
        use std::os::unix::fs::OpenOptionsExt;
        options.mode(0o600);
    }
    let mut file = options.open(&tmp).map_err(|e| e.to_string())?;
    file.write_all(bytes).map_err(|e| e.to_string())?;
    file.sync_all().map_err(|e| e.to_string())?;
    fs::rename(&tmp, path).map_err(|e| e.to_string())
}

pub fn has_scope(scope: &str, name: &str) -> bool {
    scope.split_whitespace().any(|value| value == name)
}
fn now() -> u64 {
    SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .unwrap_or_default()
        .as_secs()
}
fn random_bytes(count: usize) -> Result<Vec<u8>, String> {
    let mut bytes = vec![0u8; count];
    getrandom::fill(&mut bytes).map_err(|e| format!("Cannot obtain secure randomness: {e}"))?;
    Ok(bytes)
}
fn b64url(bytes: &[u8]) -> String {
    const ALPHABET: &[u8; 64] =
        b"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    let mut out = String::with_capacity((bytes.len() * 4 + 2) / 3);
    let mut index = 0;
    while index + 3 <= bytes.len() {
        let n = ((bytes[index] as u32) << 16)
            | ((bytes[index + 1] as u32) << 8)
            | bytes[index + 2] as u32;
        out.push(ALPHABET[((n >> 18) & 63) as usize] as char);
        out.push(ALPHABET[((n >> 12) & 63) as usize] as char);
        out.push(ALPHABET[((n >> 6) & 63) as usize] as char);
        out.push(ALPHABET[(n & 63) as usize] as char);
        index += 3;
    }
    let rest = bytes.len() - index;
    if rest == 1 {
        let n = (bytes[index] as u32) << 16;
        out.push(ALPHABET[((n >> 18) & 63) as usize] as char);
        out.push(ALPHABET[((n >> 12) & 63) as usize] as char);
    } else if rest == 2 {
        let n = ((bytes[index] as u32) << 16) | ((bytes[index + 1] as u32) << 8);
        out.push(ALPHABET[((n >> 18) & 63) as usize] as char);
        out.push(ALPHABET[((n >> 12) & 63) as usize] as char);
        out.push(ALPHABET[((n >> 6) & 63) as usize] as char);
    }
    out
}
fn pct(value: &str) -> String {
    let mut out = String::new();
    for byte in value.bytes() {
        match byte {
            b'A'..=b'Z' | b'a'..=b'z' | b'0'..=b'9' | b'-' | b'_' | b'.' | b'~' => {
                out.push(byte as char)
            }
            _ => out.push_str(&format!("%{byte:02X}")),
        }
    }
    out
}
fn pct_decode(value: &str) -> String {
    let bytes = value.as_bytes();
    let mut out = Vec::new();
    let mut index = 0;
    while index < bytes.len() {
        if bytes[index] == b'%' && index + 2 < bytes.len() {
            if let Ok(byte) = u8::from_str_radix(
                std::str::from_utf8(&bytes[index + 1..index + 3]).unwrap_or(""),
                16,
            ) {
                out.push(byte);
                index += 3;
                continue;
            }
        }
        out.push(bytes[index]);
        index += 1;
    }
    String::from_utf8_lossy(&out).into_owned()
}
fn callback_query(request: &str) -> Result<(String, String), String> {
    let first = request.lines().next().ok_or("Empty callback request")?;
    let path = first.split_whitespace().nth(1).ok_or("Missing callback path")?;
    let query = path.split_once('?').map(|(_, q)| q).unwrap_or("");
    let mut code = String::new();
    let mut state = String::new();
    for part in query.split('&') {
        let Some((key, value)) = part.split_once('=') else {
            continue;
        };
        match key {
            "code" => code = pct_decode(value),
            "state" => state = pct_decode(value),
            _ => {}
        }
    }
    if code.is_empty() {
        return Err("Nextendo sign-in was cancelled or returned no code.".into());
    }
    Ok((code, state))
}
fn respond(stream: &mut TcpStream, ok: bool) {
    let body = if ok {
        "<!doctype html><meta charset=utf-8><title>Nextendo</title><p>Nextendo account linked. You can close this tab.</p>"
    } else {
        "<!doctype html><meta charset=utf-8><title>Nextendo</title><p>Sign-in failed. You can close this tab.</p>"
    };
    let status = if ok { "200 OK" } else { "400 Bad Request" };
    let _ = write!(
        stream,
        "HTTP/1.1 {status}\r\nContent-Type: text/html; charset=utf-8\r\nContent-Length: {}\r\nConnection: close\r\nCache-Control: no-store\r\n\r\n{body}",
        body.len()
    );
}
fn open_browser(url: &str) {
    #[cfg(target_os = "windows")]
    let _ = Command::new("cmd").args(["/C", "start", "", url]).spawn();
    #[cfg(target_os = "macos")]
    let _ = Command::new("open").arg(url).spawn();
    #[cfg(all(unix, not(target_os = "macos")))]
    let _ = Command::new("xdg-open").arg(url).spawn();
}
fn curl(
    method: &str,
    url: &str,
    headers: &[(&str, &str)],
    form: Option<&[(&str, &str)]>,
    output: &Path,
) -> Result<u16, String> {
    let config = output.with_extension("curl");
    let mut text = String::new();
    for (key, value) in headers {
        let value = value.replace(['\r', '\n'], "");
        text.push_str(&format!("header = \"{}: {}\"\n", key, value.replace('"', "\\\"")));
    }
    write_private(&config, text.as_bytes())?;
    let mut command = Command::new(if cfg!(windows) { "curl.exe" } else { "curl" });
    command
        .args(["-sS", "--max-time", "45", "--config"])
        .arg(&config)
        .args(["--output"])
        .arg(output)
        .args(["--write-out", "%{http_code}"])
        .arg("--url")
        .arg(url);
    if method != "GET" {
        command.arg("-X").arg(method);
    }
    if let Some(form) = form {
        for (key, value) in form {
            command.arg("--data-urlencode").arg(format!("{key}={value}"));
        }
    }
    let result = command.output().map_err(|e| format!("curl is required for Nextendo: {e}"))?;
    let _ = fs::remove_file(config);
    if !result.status.success() {
        return Err(format!(
            "Nextendo HTTPS request failed: {}",
            String::from_utf8_lossy(&result.stderr).trim()
        ));
    }
    let code = String::from_utf8_lossy(&result.stdout)
        .trim()
        .parse()
        .map_err(|_| "Nextendo returned no HTTP status")?;
    Ok(code)
}
fn json(path: &Path) -> Result<serde_json::Value, String> {
    let bytes = fs::read(path).map_err(|e| e.to_string())?;
    serde_json::from_slice(&bytes).map_err(|e| format!("Invalid Nextendo response: {e}"))
}
fn curl_json(
    method: &str,
    url: &str,
    headers: &[(&str, &str)],
    body: &str,
    output: &Path,
) -> Result<u16, String> {
    let config = output.with_extension("curl");
    let mut text = String::new();
    for (key, value) in headers {
        let value = value.replace(['\r', '\n'], "");
        text.push_str(&format!("header = \"{}: {}\"\n", key, value.replace('"', "\\\"")));
    }
    write_private(&config, text.as_bytes())?;
    let mut command = Command::new(if cfg!(windows) { "curl.exe" } else { "curl" });
    command
        .args(["-sS", "--max-time", "20", "--config"])
        .arg(&config)
        .args(["--output"])
        .arg(output)
        .args(["--write-out", "%{http_code}"])
        .arg("--url")
        .arg(url);
    if method != "GET" {
        command.arg("-X").arg(method);
    }
    command
        .args(["-H", "Content-Type: application/json"])
        .args(["--data-binary", body]);
    let result = command.output().map_err(|e| format!("curl is required for Nextendo: {e}"))?;
    let _ = fs::remove_file(config);
    if !result.status.success() {
        return Err(format!(
            "Nextendo HTTPS request failed: {}",
            String::from_utf8_lossy(&result.stderr).trim()
        ));
    }
    String::from_utf8_lossy(&result.stdout)
        .trim()
        .parse()
        .map_err(|_| "Nextendo returned no HTTP status".to_string())
}
fn fetch_friends(root: &Path, session: &Session) -> Vec<Friend> {
    let output = root.join("friends-refresh.json");
    let header = format!("Bearer {}", session.access_token);
    if curl(
        "GET",
        &format!("{API}/api/friends?images=0"),
        &[("Authorization", &header)],
        None,
        &output,
    )
    .ok()
        == Some(200)
    {
        if let Ok(bytes) = fs::read(&output) {
            let _ = fs::remove_file(&output);
            return parse_friends(&bytes);
        }
    }
    let _ = fs::remove_file(&output);
    if curl(
        "GET",
        &format!("{API}/api/oauth/userinfo"),
        &[("Authorization", &header)],
        None,
        &output,
    )
    .ok()
        == Some(200)
    {
        if let Ok(value) = json(&output) {
            let _ = fs::remove_file(&output);
            if let Some(friends) = value.get("friends") {
                return parse_friends_value(friends);
            }
        }
    }
    let _ = fs::remove_file(&output);
    Vec::new()
}
pub fn publish_presence(
    session: &Session,
    status: u8,
    app_id: &str,
    app_detail: &str,
    platform: &str,
) -> Result<(), String> {
    if !session.has_scope("presence") {
        return Err("Nextendo presence permission is missing; reconnect the account.".into());
    }
    if session.access_token.is_empty() {
        return Err("Nextendo is not signed in.".into());
    }
    let detail: String = app_detail
        .chars()
        .filter(|c| !c.is_control())
        .take(64)
        .collect();
    let body = serde_json::json!({
        "status": status,
        "app_id": app_id,
        "app_detail": detail,
        "platform": platform,
    })
    .to_string();
    let output = std::env::temp_dir().join(format!(
        "nebby-presence-{}-{}.json",
        std::process::id(),
        now()
    ));
    let result = curl_json(
        "POST",
        &format!("{API}/api/presence"),
        &[("Authorization", &format!("Bearer {}", session.access_token))],
        &body,
        &output,
    );
    let _ = fs::remove_file(&output);
    match result {
        Ok(200) => Ok(()),
        Ok(status) => Err(format!("Nextendo presence update failed (HTTP {status}).")),
        Err(error) => Err(error),
    }
}
fn parse_profile(value: &serde_json::Value, session: &mut Session) -> Profile {
    let object = value
        .get("account")
        .filter(|v| v.is_object())
        .unwrap_or(value);
    let username = object
        .get("username")
        .and_then(|v| v.as_str())
        .unwrap_or(&session.username)
        .to_owned();
    let friend_code = object
        .get("friend_code")
        .and_then(|v| v.as_str())
        .unwrap_or(&session.friend_code)
        .to_owned();
    let pid = object
        .get("pid")
        .and_then(|v| v.as_u64())
        .unwrap_or(session.pid);
    session.username = username.clone();
    session.friend_code = friend_code.clone();
    session.pid = pid;
    Profile {
        username,
        pid,
        friend_code,
        online: true,
        avatar: None,
        friends: Vec::new(),
    }
}
fn parse_friends(bytes: &[u8]) -> Vec<Friend> {
    serde_json::from_slice::<serde_json::Value>(bytes)
        .map(|value| parse_friends_value(&value))
        .unwrap_or_default()
}
fn parse_friends_value(value: &serde_json::Value) -> Vec<Friend> {
    let list = value
        .get("friends")
        .or_else(|| value.get("data"))
        .unwrap_or(value);
    let Some(list) = list.as_array() else {
        return Vec::new();
    };
    list.iter()
        .filter_map(|entry| {
            let name = entry
                .get("name")
                .or_else(|| entry.get("username"))
                .and_then(|v| v.as_str())?
                .to_owned();
            let presence = entry.get("presence");
            let online = presence
                .and_then(|v| v.get("status"))
                .and_then(|v| v.as_i64())
                .is_some_and(|v| v > 0)
                || entry.get("online").and_then(|v| v.as_bool()).unwrap_or(false);
            let detail = presence
                .and_then(|v| v.get("app_detail"))
                .and_then(|v| v.as_str())
                .filter(|v| !v.is_empty());
            Some(Friend {
                name,
                friend_code: entry
                    .get("friend_code")
                    .and_then(|v| v.as_str())
                    .unwrap_or("")
                    .to_owned(),
                online,
                status: detail.unwrap_or(if online { "Online" } else { "Offline" }).to_owned(),
            })
        })
        .collect()
}
fn oauth_flow(root: &Path) -> Result<(Session, Profile), String> {
    let client_id = std::env::var("NEBBY_NEXTENDO_CLIENT_ID").unwrap_or_else(|_| CLIENT_ID.into());
    if client_id.is_empty() || !client_id.bytes().all(|b| b.is_ascii_alphanumeric() || b == b'_' || b == b'-') {
        return Err("Invalid Nextendo public client ID.".into());
    }
    fs::create_dir_all(root).map_err(|e| e.to_string())?;
    let state = b64url(&random_bytes(32)?);
    let verifier = b64url(&random_bytes(64)?);
    let challenge = b64url(&Sha256::digest(verifier.as_bytes()));
    let listener = TcpListener::bind(("127.0.0.1", 0)).map_err(|e| e.to_string())?;
    listener
        .set_nonblocking(true)
        .map_err(|e| e.to_string())?;
    let port = listener.local_addr().map_err(|e| e.to_string())?.port();
    let redirect = format!("http://127.0.0.1:{port}/callback");
    let url = format!(
        "{API}/api/oauth/authorize?response_type=code&client_id={client_id}&redirect_uri={}&code_challenge={challenge}&code_challenge_method=S256&scope={}&state={state}",
        pct(&redirect),
        pct(SCOPES)
    );
    open_browser(&url);
    let deadline = SystemTime::now() + Duration::from_secs(180);
    loop {
        if SystemTime::now() > deadline {
            return Err("Nextendo sign-in timed out.".into());
        }
        match listener.accept() {
            Ok((mut stream, _)) => {
                let mut bytes = [0u8; 8192];
                let _ = stream.set_read_timeout(Some(Duration::from_secs(2)));
                let _ = stream.read(&mut bytes);
                let request = String::from_utf8_lossy(&bytes).into_owned();
                let (code, returned_state) = callback_query(&request)?;
                if returned_state != state {
                    respond(&mut stream, false);
                    return Err("Nextendo callback state did not match.".into());
                }
                respond(&mut stream, true);
                let temp = root.join("oauth-response.json");
                let code_result = exchange_code(&client_id, &code, &verifier, &redirect, &temp);
                let _ = fs::remove_file(&temp);
                let session = code_result?;
                let userinfo = root.join("oauth-userinfo.json");
                if curl(
                    "GET",
                    &format!("{API}/api/oauth/userinfo"),
                    &[("Authorization", &format!("Bearer {}", session.access_token))],
                    None,
                    &userinfo,
                )
                .ok()
                    == Some(200)
                {
                    if let Ok(value) = json(&userinfo) {
                        return finish_profile(root, session, value);
                    }
                }
                if curl(
                    "GET",
                    &format!("{API}/api/me"),
                    &[("Authorization", &format!("Bearer {}", session.access_token))],
                    None,
                    &userinfo,
                )
                .ok()
                    == Some(200)
                {
                    if let Ok(value) = json(&userinfo) {
                        return finish_profile(root, session, value);
                    }
                }
                let _ = fs::remove_file(&userinfo);
                return Err("Nextendo sign-in succeeded, but the profile could not be read.".into());
            }
            Err(error) if error.kind() == std::io::ErrorKind::WouldBlock => {
                std::thread::sleep(Duration::from_millis(60));
            }
            Err(error) => return Err(format!("Nextendo callback listener failed: {error}")),
        }
    }
}
fn exchange_code(
    client_id: &str,
    code: &str,
    verifier: &str,
    redirect: &str,
    output: &Path,
) -> Result<Session, String> {
    let form = [
        ("grant_type", "authorization_code"),
        ("code", code),
        ("redirect_uri", redirect),
        ("client_id", client_id),
        ("code_verifier", verifier),
    ];
    let mut status = curl(
        "POST",
        &format!("{API}/api/oauth/token"),
        &[("Content-Type", "application/x-www-form-urlencoded")],
        Some(&form),
        output,
    )?;
    if status == 404 {
        status = curl(
            "POST",
            &format!("{API}/oauth/token"),
            &[("Content-Type", "application/x-www-form-urlencoded")],
            Some(&form),
            output,
        )?;
    }
    if status != 200 {
        return Err(format!("Nextendo token exchange failed (HTTP {status})."));
    }
    let value = json(output)?;
    let access_token = value
        .get("access_token")
        .and_then(|v| v.as_str())
        .ok_or("Nextendo returned no access token")?
        .to_owned();
    let refresh_token = value
        .get("refresh_token")
        .and_then(|v| v.as_str())
        .ok_or("Nextendo returned no refresh token")?
        .to_owned();
    let expires_in = value
        .get("expires_in")
        .and_then(|v| v.as_u64())
        .unwrap_or(3600)
        .min(86400 * 30);
    Ok(Session {
        access_token,
        refresh_token,
        access_expires_at: now() + expires_in,
        nex_token: value
            .get("nex_token")
            .and_then(|v| v.as_str())
            .unwrap_or("")
            .to_owned(),
        nex_expires_at: now() + 86400,
        pid: 0,
        username: String::new(),
        friend_code: String::new(),
        scope: value
            .get("scope")
            .and_then(|v| v.as_str())
            .unwrap_or("")
            .to_owned(),
        avatar: None,
        server_host: String::new(),
        nat_host: String::new(),
        ca_pem: String::new(),
        npln_json: String::new(),
        config_valid: false,
    })
}
fn finish_profile(
    root: &Path,
    mut session: Session,
    value: serde_json::Value,
) -> Result<(Session, Profile), String> {
    let mut profile = parse_profile(&value, &mut session);
    if let Some(friends) = value.get("friends") {
        profile.friends = parse_friends_value(friends);
    }
    let avatar = root.join("avatar.bin");
    if session.pid != 0 {
        let url = format!("{API}/api/avatar?pid={}", session.pid);
        if curl("GET", &url, &[], None, &avatar).is_ok()
            && fs::metadata(&avatar).is_ok_and(|meta| meta.len() > 0 && meta.len() < 4 * 1024 * 1024)
        {
            profile.avatar = fs::read(&avatar).ok();
            session.avatar = Some("avatar.bin".into());
        } else {
            let _ = fs::remove_file(&avatar);
        }
        let friends = root.join("friends.json");
        if curl(
            "GET",
            &format!("{API}/api/friends?images=0"),
            &[("Authorization", &format!("Bearer {}", session.access_token))],
            None,
            &friends,
        )
        .ok()
            == Some(200)
        {
            if let Ok(bytes) = fs::read(&friends) {
                profile.friends = parse_friends(&bytes);
            }
        }
        let _ = fs::remove_file(friends);
    }
    fetch_nex_token(root, &mut session);
    fetch_network_config(root, &mut session);
    profile.online = session.config_valid && session.nex_expires_at > now();
    write_private(
        &session_path(root),
        &serde_json::to_vec_pretty(&session).map_err(|e| e.to_string())?,
    )?;
    Ok((session, profile))
}

fn fetch_nex_token(root: &Path, session: &mut Session) {
    let output = root.join("nex-token.json");
    let header = format!("Bearer {}", session.access_token);
    let mut status = curl(
        "POST",
        &format!("{API}/api/nex-token"),
        &[("Authorization", &header)],
        None,
        &output,
    )
    .ok();
    if matches!(status, Some(404 | 405)) {
        status = curl(
            "GET",
            &format!("{API}/api/nex-token"),
            &[("Authorization", &header)],
            None,
            &output,
        )
        .ok();
    }
    if status == Some(200) {
        if let Ok(value) = json(&output) {
            let token = value
                .get("nex_token")
                .and_then(|v| v.as_str())
                .unwrap_or("")
                .to_owned();
            let pid = value
                .get("pid")
                .and_then(|v| v.as_u64())
                .unwrap_or(session.pid);
            let expires = value
                .get("expires_in")
                .and_then(|v| v.as_u64())
                .unwrap_or(0)
                .min(86400 * 30);
            if token.starts_with("nx2.") && pid == session.pid && expires > 0 {
                session.nex_token = token;
                session.nex_expires_at = now() + expires;
            }
        }
    }
    let _ = fs::remove_file(output);
}
fn fetch_network_config(root: &Path, session: &mut Session) {
    let output = root.join("network-config.json");
    let header = format!("Bearer {}", session.access_token);
    if curl(
        "GET",
        &format!("{API}/api/developers/network-config"),
        &[("Authorization", &header)],
        None,
        &output,
    )
    .ok()
        == Some(200)
    {
        if let Ok(value) = json(&output) {
            let text = |key: &str| {
                value
                    .get(key)
                    .and_then(|v| v.as_str())
                    .unwrap_or("")
                    .to_owned()
            };
            let server_host = text("server_host");
            let nat_host = text("nat_host");
            let ca_pem = text("ca_pem");
            let npln_json = value
                .get("npln")
                .filter(|v| v.is_object())
                .map(|v| v.to_string())
                .unwrap_or_default();
            if !server_host.is_empty()
                && !nat_host.is_empty()
                && !ca_pem.is_empty()
                && !npln_json.is_empty()
            {
                session.server_host = server_host;
                session.nat_host = nat_host;
                session.ca_pem = ca_pem;
                session.npln_json = npln_json;
                session.config_valid = true;
            }
        }
    }
    let _ = fs::remove_file(output);
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn pkce_challenge_matches_rfc_vector() {
        assert_eq!(
            b64url(&Sha256::digest(b"dBjftJeZ4CVP-mB92K27uhbUJU1p1r_wW1gFWFOEjXk")),
            "E9Melhoa2OwvFrEMTJguCHaoeK1t8URWbuGJSstw-cM"
        );
    }
    #[test]
    fn callback_parser_decodes_code_and_state() {
        let request = "GET /callback?code=abc%2Fdef&state=xyz HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n";
        assert_eq!(
            callback_query(request).unwrap(),
            ("abc/def".into(), "xyz".into())
        );
    }
    #[test]
    fn friend_parser_accepts_common_shapes() {
        let friends = parse_friends(
            br#"{"friends":[{"username":"Mario","friend_code":"SW-1","presence":{"status":1}},{"name":"Luigi","online":false}]}"#,
        );
        assert_eq!(friends.len(), 2);
        assert!(friends[0].online);
        assert!(!friends[1].online);
    }
    #[test]
    fn session_file_is_private_and_roundtrips() {
        let root = std::env::temp_dir().join(format!(
            "nebby-nextendo-{}-{}",
            std::process::id(),
            now()
        ));
        let session = Session {
            access_token: "a".into(),
            refresh_token: "r".into(),
            access_expires_at: 1,
            nex_token: "n".into(),
            nex_expires_at: 2,
            pid: 3,
            username: "P".into(),
            friend_code: "SW-1".into(),
            scope: "identity".into(),
            avatar: None,
            server_host: String::new(),
            nat_host: String::new(),
            ca_pem: String::new(),
            npln_json: String::new(),
            config_valid: false,
        };
        write_private(
            &session_path(&root),
            &serde_json::to_vec(&session).unwrap(),
        )
        .unwrap();
        let loaded = read_session(&root).unwrap();
        assert_eq!(loaded.username, "P");
        #[cfg(unix)]
        {
            use std::os::unix::fs::PermissionsExt;
            assert_eq!(fs::metadata(session_path(&root)).unwrap().permissions().mode() & 0o777, 0o600);
        }
        let _ = fs::remove_dir_all(root);
    }
}
