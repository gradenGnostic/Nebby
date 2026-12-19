//! Process-local graphics policy. No injected libraries are loaded into the launcher.
use nebby_core::{
    CommandPlan,
    enhancements::{Settings, Upscaler},
};
use std::{
    fs,
    path::{Path, PathBuf},
};

#[derive(Clone, Debug)]
pub struct Status {
    pub dll_path: Option<PathBuf>,
    pub layer_path: Option<PathBuf>,
    pub backend_version: String,
    pub diagnostic: String,
}

pub fn compatibility(backend: &nebby_core::library::RuntimeBackend) -> &'static str {
    use nebby_core::library::RuntimeBackend::*;
    match backend {
        PokopiaStatic => {
            "Global graphics: Vulkan presentation · bilinear / capability-dependent FSR 1 · frame-generation layer eligible; GPU/game validation required."
        }
        PokeVRecomp => {
            "Global graphics: Nintendo Switch native Vulkan · per-game options live in larecomp.ini; frame-generation layer not injected into the native runtime."
        }
        NativeRecomp => {
            "Global graphics: native PICA Vulkan scanout · existing bilinear / per-game native scale retained · FSR/fractional scaling unavailable; frame-generation layer eligible."
        }
        Zakuro => {
            "Global graphics unavailable: this compatibility backend's presentation API is not verified. Existing settings retained; no FG layer injected."
        }
    }
}

/// Retain the original game plan for capability checks and diagnostics. Only an
/// activated FG launch gets this lightweight startup-failure supervisor.
pub fn supervised_plan(plan: &CommandPlan, data_root: &Path) -> Result<CommandPlan, String> {
    let active = plan
        .environment
        .get("LSFG_LEGACY")
        .is_some_and(|v| v == "1")
        || plan.environment.get("LSFGVK_ENV").is_some_and(|v| v == "1");
    if !active {
        return Ok(plan.clone());
    }
    let result = (|| {
        let script = super::app_root().join("scripts/run-graphics-game.py");
        if !script.is_file()
            || !std::process::Command::new("python3")
                .arg("--version")
                .output()
                .is_ok_and(|o| o.status.success())
        {
            return Err::<CommandPlan, String>(
                "Graphics startup supervisor/Python is unavailable".into(),
            );
        }
        let directory = data_root.join("graphics/configs");
        fs::create_dir_all(&directory).map_err(|e| e.to_string())?;
        let stamp = std::time::SystemTime::now()
            .duration_since(std::time::UNIX_EPOCH)
            .unwrap_or_default()
            .as_nanos();
        let file = directory.join(format!("supervised-{}-{stamp}.json", std::process::id()));
        fs::write(
            &file,
            serde_json::to_vec_pretty(plan).map_err(|e| e.to_string())?,
        )
        .map_err(|e| e.to_string())?;
        let mut supervised = CommandPlan {
            executable: "python3".into(),
            arguments: vec![
                script.to_string_lossy().into_owned(),
                "--plan".into(),
                file.to_string_lossy().into_owned(),
            ],
            environment: [
                ("DISABLE_LSFG".into(), "1".into()),
                ("DISABLE_LSFGVK".into(), "1".into()),
            ]
            .into(),
            unset_environment: vec![],
            working_directory: plan.working_directory.clone(),
        };
        // The supervisor itself must also use the prepared runtime library policy.
        if let Some(value) = plan.environment.get("LD_LIBRARY_PATH") {
            supervised
                .environment
                .insert("LD_LIBRARY_PATH".into(), value.clone());
        }
        if plan
            .unset_environment
            .iter()
            .any(|k| k == "LD_LIBRARY_PATH")
        {
            supervised.unset_environment.push("LD_LIBRARY_PATH".into());
        }
        Ok(supervised)
    })();
    Ok(result.unwrap_or_else(|reason| {
        let mut ordinary = plan.clone();
        for key in ["LSFG_LEGACY", "LSFGVK_ENV"] {
            ordinary.environment.remove(key);
            ordinary.unset_environment.push(key.into());
        }
        set(&mut ordinary, "DISABLE_LSFG", "1");
        set(&mut ordinary, "DISABLE_LSFGVK", "1");
        set(&mut ordinary, "NEBBY_LSFG_TELEMETRY", "0");
        set(&mut ordinary, "NEBBY_GRAPHICS_FALLBACK_REASON", reason);
        ordinary
    }))
}

fn filter_matches(pattern: &str, name: &str) -> bool {
    let pattern = pattern.to_ascii_lowercase();
    let name = name.to_ascii_lowercase();
    if ["~all~", "~implicit~"].contains(&pattern.as_str()) {
        return true;
    }
    let (p, n) = (pattern.as_bytes(), name.as_bytes());
    let (mut i, mut j, mut star, mut retry) = (0, 0, None, 0);
    while j < n.len() {
        if i < p.len() && p[i] == n[j] {
            i += 1;
            j += 1;
        } else if i < p.len() && p[i] == b'*' {
            star = Some(i);
            i += 1;
            retry = j;
        } else if let Some(s) = star {
            retry += 1;
            j = retry;
            i = s + 1;
        } else {
            return false;
        }
    }
    while i < p.len() && p[i] == b'*' {
        i += 1;
    }
    i == p.len()
}

fn find_dll(root: &Path, depth: usize, found: &mut Vec<PathBuf>) {
    if depth == 0 {
        return;
    }
    let Ok(entries) = fs::read_dir(root) else {
        return;
    };
    for entry in entries.flatten() {
        let Ok(kind) = entry.file_type() else {
            continue;
        };
        if kind.is_symlink() {
            continue;
        }
        if kind.is_dir() {
            find_dll(&entry.path(), depth - 1, found);
        } else if entry.file_name().to_str().is_some_and(|s| {
            s.eq_ignore_ascii_case("lsfg-vk.dll") || s.eq_ignore_ascii_case("Lossless.dll")
        }) {
            found.push(entry.path());
        }
    }
}

fn find_layer(root: &Path, name: &str, depth: usize) -> Option<PathBuf> {
    if depth == 0 {
        return None;
    }
    let mut entries: Vec<_> = fs::read_dir(root).ok()?.flatten().collect();
    entries.sort_by_key(|e| e.path());
    for entry in entries {
        let kind = entry.file_type().ok()?;
        if kind.is_symlink() {
            continue;
        }
        if kind.is_dir() {
            if let Some(path) = find_layer(&entry.path(), name, depth - 1) {
                return Some(path);
            }
        } else if entry.path().extension().is_some_and(|e| e == "json") {
            if let Ok(text) = fs::read_to_string(entry.path()) {
                if let Ok(value) = serde_json::from_str::<serde_json::Value>(&text) {
                    if value["layer"]["name"].as_str() == Some(name) {
                        let lib = PathBuf::from(value["layer"]["library_path"].as_str()?);
                        let lib = if lib.is_absolute() {
                            lib
                        } else {
                            entry.path().parent()?.join(lib)
                        };
                        if lib.is_file() {
                            return Some(entry.path());
                        }
                    }
                }
            }
        }
    }
    None
}

fn layer_name(major: u32) -> &'static str {
    if major == 1 {
        "VK_LAYER_LS_frame_generation"
    } else {
        "VK_LAYER_LSFGVK_frame_generation"
    }
}

fn installed_layer(major: u32) -> Option<PathBuf> {
    let home = PathBuf::from(std::env::var_os("HOME").unwrap_or_default());
    for root in [
        super::default_root().join(format!("graphics/lsfg-vk/v{major}")),
        home.join(".local/share/vulkan/implicit_layer.d"),
        home.join(".local/share/vulkan/explicit_layer.d"),
        PathBuf::from("/usr/share/vulkan/implicit_layer.d"),
        PathBuf::from("/usr/share/vulkan/explicit_layer.d"),
        PathBuf::from("/etc/vulkan/implicit_layer.d"),
    ] {
        if let Some(path) = find_layer(&root, layer_name(major), 7) {
            return Some(path);
        }
    }
    None
}

fn dll_major(path: &Path) -> u32 {
    if path
        .file_name()
        .unwrap_or_default()
        .to_string_lossy()
        .eq_ignore_ascii_case("Lossless.dll")
    {
        1
    } else {
        2
    }
}

pub fn detect() -> Status {
    let home = PathBuf::from(std::env::var_os("HOME").unwrap_or_default());
    let mut dlls = Vec::new();
    find_dll(&home.join("Documents"), 16, &mut dlls);
    dlls.sort_by_key(|p| {
        (
            p.file_name()
                .unwrap_or_default()
                .to_string_lossy()
                .to_lowercase()
                != "lsfg-vk.dll",
            p.clone(),
        )
    });
    let major = dlls.first().map(|p| dll_major(p)).unwrap_or(2);
    let layer = installed_layer(major);
    let version =
        fs::read(super::default_root().join(format!("graphics/lsfg-vk/v{major}/receipt.json")))
            .ok()
            .and_then(|bytes| serde_json::from_slice::<serde_json::Value>(&bytes).ok())
            .and_then(|v| v["release"].as_str().map(str::to_owned))
            .unwrap_or_else(|| format!("{major}.x (exact release unknown)"));
    let gpu = if cfg!(target_os = "linux") {
        std::process::Command::new("timeout")
            .args(["5", "vulkaninfo", "--summary"])
            .env("DISABLE_LSFGVK", "1")
            .env("DISABLE_LSFG", "1")
            .output()
            .ok()
            .filter(|o| o.status.success())
            .map(|o| {
                String::from_utf8_lossy(&o.stdout)
                    .lines()
                    .filter(|l| l.contains("deviceName") || l.contains("apiVersion"))
                    .map(str::trim)
                    .collect::<Vec<_>>()
                    .join("; ")
            })
            .filter(|s| !s.is_empty())
            .unwrap_or_else(|| {
                "Vulkan device probe unavailable; install vulkan-tools or check the selected ICD"
                    .into()
            })
    } else {
        "Linux Vulkan layer required".into()
    };
    Status {
        dll_path: dlls.first().cloned(),
        layer_path: layer.clone(),
        backend_version: if layer.is_some() {
            format!("lsfg-vk {version} installed (chosen by DLL format)")
        } else {
            format!("lsfg-vk {major}.x not installed")
        },
        diagnostic: format!(
            "{gpu}. Vulkan compatibility: full feature/pipeline/game validation required beyond device discovery. 2.x needs lsfg-vk.dll; legacy 1.0.0 uses Lossless.dll. Missing shader resources or swapchain failures are reported in the launch log."
        ),
    }
}

fn set(plan: &mut CommandPlan, key: &str, value: impl ToString) {
    plan.unset_environment.retain(|k| k != key);
    plan.environment.insert(key.into(), value.to_string());
}

/// Adapter boundary: unknown future runtimes inherit policy, but not unverified API claims.
pub fn apply(plan: &mut CommandPlan, settings: &Settings, status: &Status) -> Vec<String> {
    let mut notes = Vec::new();
    // Opt out of implicit activation, including inherited global lsfg-vk configuration.
    set(plan, "DISABLE_LSFGVK", "1");
    set(plan, "DISABLE_LSFG", "1");
    set(plan, "NEBBY_LSFG_TELEMETRY", "0");
    for key in [
        "VK_INSTANCE_LAYERS",
        "VK_LOADER_LAYERS_ENABLE",
        "VK_LOADER_LAYERS_ALLOW",
    ] {
        let existing = plan
            .environment
            .get(key)
            .cloned()
            .or_else(|| std::env::var(key).ok())
            .unwrap_or_default();
        let separator = if key == "VK_INSTANCE_LAYERS" {
            ':'
        } else {
            ','
        };
        let kept = existing
            .split(separator)
            .filter(|name| {
                !name.is_empty()
                    && if key == "VK_LOADER_LAYERS_ENABLE" {
                        !filter_matches(name, layer_name(1)) && !filter_matches(name, layer_name(2))
                    } else {
                        ![layer_name(1), layer_name(2)].contains(name)
                    }
            })
            .collect::<Vec<_>>()
            .join(&separator.to_string());
        if !existing.is_empty() {
            set(plan, key, kept);
        }
    }
    for key in [
        "LSFGVK_ENV",
        "LSFGVK_PROFILE",
        "LSFGVK_CONFIG",
        "LSFGVK_DLL_PATH",
        "LSFGVK_MULTIPLIER",
        "LSFGVK_FLOW_SCALE",
        "LSFGVK_PERFORMANCE_MODE",
        "LSFGVK_PACING_MODE",
        "LSFG_CONFIG",
        "LSFG_LEGACY",
        "LSFG_DLL_PATH",
        "LSFG_MULTIPLIER",
        "LSFG_FLOW_SCALE",
        "LSFG_PERFORMANCE_MODE",
        "LSFG_PROCESS",
        "LSFG_BENCHMARK",
        "LSFG_EXPERIMENTAL_PRESENT_MODE",
        "LSFG_HDR_MODE",
    ] {
        plan.environment.remove(key);
        if !plan.unset_environment.iter().any(|k| k == key) {
            plan.unset_environment.push(key.into());
        }
    }
    let runtime = plan
        .environment
        .get("NEBBY_RUNTIME")
        .cloned()
        .unwrap_or_default();
    if runtime == "pokopia_static" {
        if settings.upscaling && settings.upscaler != Upscaler::Off {
            set(
                plan,
                "TOTK_UPSCALER",
                if settings.upscaler == Upscaler::Fsr1 {
                    "fsr"
                } else {
                    "bilinear"
                },
            );
            set(
                plan,
                "TOTK_SHARPNESS",
                (settings.sharpness.clamp(0., 1.) * 100.).round() as u32,
            );
            set(
                plan,
                "POKOPIA_RENDER_SCALE",
                settings.internal_scale.clamp(0.25, 1.).to_string(),
            );
        } else {
            // Off disables enhancement, not the renderer's mandatory image-to-window blit.
            set(plan, "TOTK_UPSCALER", "bilinear");
        }
        if let Some(vsync) = settings.vsync {
            set(
                plan,
                "TOTK_VK_PRESENT",
                if vsync { "fifo" } else { "immediate" },
            );
        }
        if let Some(limit) = settings.fps_limit {
            set(plan, "TOTK_FPS_LIMIT", limit.clamp(30, 360));
        }
        set(
            plan,
            "TOTK_PERF_OVERLAY",
            if settings.show_real_fps { "fps" } else { "off" },
        );
    } else if runtime == "pokev" {
        // PokeV-Recomp owns its own larecomp.ini schema and Vulkan post chain.
        // Nebby's Switch page writes those documented options directly; a
        // second global adapter would silently fight per-title choices.
        notes.push("Switch runtime: graphics options are applied through its own larecomp.ini; global spatial/FG overrides are not injected.".into());
    } else if runtime == "native_pica" {
        notes.push("Native PICA: existing bilinear Vulkan scanout retained, per-title native-resolution scale preserved. FSR/sharpening/fractional scale and global limiter are not implemented by this adapter.".into());
    } else {
        notes.push("This runtime has no verified global spatial-upscaler adapter; existing graphics settings preserved.".into());
    }
    if settings.frame_generation {
        match activate(plan, settings, status) {
            Ok(note) => notes.push(note),
            Err(reason) => notes.push(format!(
                "Frame generation unavailable; ordinary launch retained: {reason}"
            )),
        }
    }
    if settings.show_displayed_fps {
        notes.push("Presentation telemetry is requested when FG is active. The optional instrumented backend reports actual queued output presents in the launch log; physical displayed FPS/scanout and GPU FG overhead remain unmeasured. No multiplied estimate is reported.".into());
    }
    notes
}

fn append_env(plan: &mut CommandPlan, key: &str, value: &str) {
    let old = plan.environment.get(key).cloned().or_else(|| {
        if plan.unset_environment.iter().any(|k| k == key) {
            None
        } else {
            std::env::var(key).ok()
        }
    });
    let separator = if key.starts_with("VK_LOADER_LAYERS_") {
        ','
    } else {
        ':'
    };
    let mut items: Vec<_> = old
        .as_deref()
        .unwrap_or("")
        .split(separator)
        .filter(|s| !s.is_empty())
        .collect();
    if !items.contains(&value) {
        items.push(value);
    }
    set(plan, key, items.join(&separator.to_string()));
}

fn activate(
    plan: &mut CommandPlan,
    settings: &Settings,
    status: &Status,
) -> Result<String, String> {
    let runtime = plan
        .environment
        .get("NEBBY_RUNTIME")
        .map(String::as_str)
        .unwrap_or("");
    if !["pokopia_static", "pokev"].contains(&runtime)
        && plan
            .environment
            .get("NEBBY_GRAPHICS_API")
            .map(String::as_str)
            != Some("vulkan")
    {
        return Err(
            "Rendering API is not verified Vulkan for this runtime; no layer injected.".into(),
        );
    }
    if !(2..=4).contains(&settings.multiplier)
        || !settings.flow_scale.is_finite()
        || !(0.25..=1.).contains(&settings.flow_scale)
    {
        return Err("Invalid multiplier or flow scale".into());
    }
    let dll = if settings.dll_path.trim().is_empty() {
        status.dll_path.clone()
    } else {
        Some(PathBuf::from(settings.dll_path.trim()))
    }
    .filter(|p| p.is_file())
    .ok_or("Local Lossless Scaling DLL is missing")?;
    // Never put proprietary bytes into a config, log or repository; only its local path.
    let major = dll_major(&dll);
    let layer = installed_layer(major).ok_or_else(|| {
        format!(
            "Compatible lsfg-vk {major}.x layer not installed for {}",
            dll.display()
        )
    })?;
    let mut candidate = plan.clone();
    let note = configure_backend(&mut candidate, settings, &dll, &layer)?;
    // Even legacy environment mode parses TOML first. Never parse or overwrite
    // an unrelated user's 1.x/2.x configuration (their schemas are incompatible).
    let root = super::default_root().join("graphics/configs");
    fs::create_dir_all(&root).map_err(|e| format!("Cannot create private backend config: {e}"))?;
    let stamp = std::time::SystemTime::now()
        .duration_since(std::time::UNIX_EPOCH)
        .unwrap_or_default()
        .as_nanos();
    let config = root.join(format!("launch-{}-{stamp}.toml", std::process::id()));
    let quoted = serde_json::to_string(&dll.to_string_lossy()).map_err(|e| e.to_string())?;
    fs::write(
        &config,
        format!("version = {major}\n[global]\ndll = {quoted}\n"),
    )
    .map_err(|e| e.to_string())?;
    set(
        &mut candidate,
        if major == 1 {
            "LSFG_CONFIG"
        } else {
            "LSFGVK_CONFIG"
        },
        config.to_string_lossy(),
    );
    if major == 1 {
        preflight_v1(&candidate, &layer)?;
    }
    *plan = candidate;
    Ok(note)
}

#[cfg(unix)]
fn preflight_v1(plan: &CommandPlan, layer: &Path) -> Result<(), String> {
    let manifest: serde_json::Value =
        serde_json::from_slice(&fs::read(layer).map_err(|e| e.to_string())?)
            .map_err(|e| e.to_string())?;
    let lib = PathBuf::from(
        manifest["layer"]["library_path"]
            .as_str()
            .ok_or("Missing backend library path")?,
    );
    let lib = if lib.is_absolute() {
        lib
    } else {
        layer.parent().unwrap().join(lib)
    };
    // LD_PRELOAD cannot quote paths containing spaces; use a private, short-lived
    // symlink. This subprocess extracts/validates shaders before risking the game.
    let root = std::env::temp_dir().join("nebby");
    fs::create_dir_all(&root).map_err(|e| e.to_string())?;
    let stamp = std::time::SystemTime::now()
        .duration_since(std::time::UNIX_EPOCH)
        .unwrap_or_default()
        .as_nanos();
    let dir = root.join(format!("nebby-lsfg-probe-{}-{stamp}", std::process::id()));
    fs::create_dir(&dir).map_err(|e| e.to_string())?;
    let link = dir.join("backend.so");
    let result = (|| {
        std::os::unix::fs::symlink(&lib, &link).map_err(|e| e.to_string())?;
        let mut command = std::process::Command::new("timeout");
        command
            .args(["20", "env"])
            .arg(format!("LD_PRELOAD={}", link.display()))
            .arg("/usr/bin/true");
        for key in &plan.unset_environment {
            command.env_remove(key);
        }
        command.envs(&plan.environment).env_remove("LD_PRELOAD");
        let output = command
            .output()
            .map_err(|e| format!("Backend preflight failed: {e}"))?;
        let message = String::from_utf8_lossy(&output.stderr);
        if !output.status.success() || !message.contains("Shaders extracted successfully") {
            return Err(format!(
                "Legacy backend preflight rejected the DLL/configuration: {}",
                message.chars().take(2000).collect::<String>()
            ));
        }
        Ok(())
    })();
    let _ = fs::remove_file(link);
    let _ = fs::remove_dir(dir);
    result
}

#[cfg(not(unix))]
fn preflight_v1(_: &CommandPlan, _: &Path) -> Result<(), String> {
    Err("Legacy lsfg-vk requires Linux".into())
}

fn configure_backend(
    plan: &mut CommandPlan,
    settings: &Settings,
    dll: &Path,
    layer: &Path,
) -> Result<String, String> {
    let major = dll_major(dll);
    let name = layer_name(major);
    let pacing = settings.pacing_mode.as_str();
    if (major == 1 && !["auto", "vsync", "fifo", "mailbox", "immediate"].contains(&pacing))
        || (major == 2 && !["auto", "vsync"].contains(&pacing))
    {
        return Err(format!(
            "Pacing mode {pacing:?} is not supported by lsfg-vk {major}.x"
        ));
    }
    let directory = layer.parent().ok_or("Layer has no parent directory")?;
    if directory.file_name().and_then(|s| s.to_str()) != Some("implicit_layer.d") {
        return Err("Import the backend into Nebby's private implicit-layer directory; force-enabling an explicit layer would intercept the backend's own compute device.".into());
    }
    let share = directory
        .parent()
        .and_then(Path::parent)
        .ok_or("Invalid implicit layer directory layout")?;
    let existing = plan
        .environment
        .get("XDG_DATA_DIRS")
        .cloned()
        .or_else(|| std::env::var("XDG_DATA_DIRS").ok())
        .filter(|s| !s.is_empty())
        .unwrap_or_else(|| "/usr/local/share:/usr/share".into());
    set(
        plan,
        "XDG_DATA_DIRS",
        format!("{}:{existing}", share.display()),
    );
    // 1.3.275 lacks VK_ADD_IMPLICIT_LAYER_PATH. XDG discovery is supported and
    // preserves DISABLE_LSFG inside the backend's internal compute instance.
    // ALLOW exempts only this layer from low-end disable filters without forcing
    // it on when its own disable_environment flag is set (ENABLE would recurse).
    append_env(plan, "VK_LOADER_LAYERS_ALLOW", name);
    if major == 1 {
        plan.environment.remove("DISABLE_LSFG");
        plan.unset_environment.push("DISABLE_LSFG".into());
        set(plan, "LSFG_LEGACY", "1");
        set(plan, "LSFG_DLL_PATH", dll.to_string_lossy());
        set(plan, "LSFG_MULTIPLIER", settings.multiplier);
        set(plan, "LSFG_FLOW_SCALE", settings.flow_scale);
        set(
            plan,
            "LSFG_PERFORMANCE_MODE",
            u8::from(settings.performance_mode),
        );
        set(plan, "LSFG_HDR_MODE", "0");
        set(
            plan,
            "NEBBY_LSFG_TELEMETRY",
            u8::from(settings.show_displayed_fps),
        );
        set(
            plan,
            "LSFG_EXPERIMENTAL_PRESENT_MODE",
            if pacing == "auto" { "fifo" } else { pacing },
        );
    } else {
        plan.environment.remove("DISABLE_LSFGVK");
        plan.unset_environment.push("DISABLE_LSFGVK".into());
        set(plan, "LSFGVK_ENV", "1");
        set(plan, "LSFGVK_DLL_PATH", dll.to_string_lossy());
        set(plan, "LSFGVK_MULTIPLIER", settings.multiplier);
        set(plan, "LSFGVK_FLOW_SCALE", settings.flow_scale);
        set(
            plan,
            "LSFGVK_PERFORMANCE_MODE",
            u8::from(settings.performance_mode),
        );
        set(
            plan,
            "LSFGVK_PACING_MODE",
            if pacing == "auto" { "vsync" } else { pacing },
        );
    }
    Ok(format!(
        "Requested process-local lsfg-vk {major}.x, {}x, flow {}, performance {}. Check backend swapchain initialization in log; this is not measured displayed FPS.",
        settings.multiplier, settings.flow_scale, settings.performance_mode
    ))
}

#[cfg(test)]
mod tests {
    #[test]
    fn wildcard_force_enable_filters_cannot_reactivate_the_internal_compute_layer() {
        assert!(super::filter_matches("*", super::layer_name(1)));
        assert!(super::filter_matches("*ls*", super::layer_name(2)));
        assert!(!super::filter_matches("*validation*", super::layer_name(1)));
        let mut p = plan("unknown");
        set(
            &mut p,
            "VK_LOADER_LAYERS_ENABLE",
            "*,*LS*,VK_LAYER_KHRONOS_validation",
        );
        apply(&mut p, &Settings::default(), &missing());
        assert_eq!(
            p.environment["VK_LOADER_LAYERS_ENABLE"],
            "VK_LAYER_KHRONOS_validation"
        );
    }
    use super::*;
    fn plan(runtime: &str) -> CommandPlan {
        CommandPlan {
            executable: "game".into(),
            arguments: vec![],
            environment: [("NEBBY_RUNTIME".into(), runtime.into())].into(),
            unset_environment: vec![],
            working_directory: ".".into(),
        }
    }
    fn missing() -> Status {
        Status {
            dll_path: None,
            layer_path: None,
            backend_version: "missing".into(),
            diagnostic: "missing backend".into(),
        }
    }
    #[test]
    fn missing_backend_falls_back_and_keeps_low_end() {
        let mut p = plan("pokopia_static");
        set(&mut p, "TOTK_LOW_END", 1);
        let s = Settings {
            frame_generation: true,
            ..Default::default()
        };
        assert!(!apply(&mut p, &s, &missing()).is_empty());
        assert_eq!(p.environment["DISABLE_LSFGVK"], "1");
        assert_eq!(p.environment["TOTK_LOW_END"], "1");
        assert!(!p.environment.contains_key("LSFGVK_DLL_PATH"));
    }
    #[test]
    fn unknown_runtime_is_not_reconfigured() {
        let mut p = plan("future-opengl");
        apply(&mut p, &Settings::default(), &missing());
        assert!(!p.environment.contains_key("TOTK_UPSCALER"));
    }
    #[test]
    fn pokev_keeps_runtime_settings_authoritative() {
        let mut p = plan("pokev");
        set(&mut p, "LEGACY_RENDER_PERCENT", 75);
        let s = Settings {
            upscaling: true,
            ..Default::default()
        };
        apply(&mut p, &s, &missing());
        assert_eq!(p.environment["LEGACY_RENDER_PERCENT"], "75");
    }
    #[test]
    fn v1_uses_only_legacy_variables_and_keeps_validation_policy() {
        let mut p = plan("pokopia_static");
        set(&mut p, "VK_LOADER_LAYERS_DISABLE", "*validation*");
        set(&mut p, "VK_INSTANCE_LAYERS", "USER_LAYER");
        set(&mut p, "DISABLE_LSFG", 1);
        configure_backend(
            &mut p,
            &Settings::default(),
            Path::new("/private space/Lossless.dll"),
            Path::new("/local/share/vulkan/implicit_layer.d/lsfg.json"),
        )
        .unwrap();
        assert_eq!(
            p.environment["LSFG_DLL_PATH"],
            "/private space/Lossless.dll"
        );
        assert_eq!(p.environment["LSFG_LEGACY"], "1");
        assert_eq!(p.environment["VK_LOADER_LAYERS_DISABLE"], "*validation*");
        assert_eq!(p.environment["VK_INSTANCE_LAYERS"], "USER_LAYER");
        assert_eq!(
            p.environment["VK_LOADER_LAYERS_ALLOW"],
            "VK_LAYER_LS_frame_generation"
        );
        assert!(p.environment["XDG_DATA_DIRS"].starts_with("/local/share:"));
        assert!(!p.environment.contains_key("VK_LOADER_LAYERS_ENABLE"));
        assert!(!p.environment.contains_key("LSFGVK_ENV"));
        assert!(p.unset_environment.contains(&"DISABLE_LSFG".into()));
    }
    #[test]
    fn v2_uses_current_environment_schema() {
        let mut p = plan("pokev");
        configure_backend(
            &mut p,
            &Settings::default(),
            Path::new("/private/lsfg-vk.dll"),
            Path::new("/local/share/vulkan/implicit_layer.d/v2.json"),
        )
        .unwrap();
        assert_eq!(p.environment["LSFGVK_ENV"], "1");
        assert_eq!(p.environment["LSFGVK_PACING_MODE"], "vsync");
        assert!(!p.environment.contains_key("LSFG_LEGACY"));
        assert_eq!(
            p.environment["VK_LOADER_LAYERS_ALLOW"],
            "VK_LAYER_LSFGVK_frame_generation"
        );
        assert!(!p.environment.contains_key("VK_INSTANCE_LAYERS"));
    }
    #[test]
    fn invalid_pacing_does_not_half_activate_layer() {
        let mut p = plan("pokev");
        let s = Settings {
            pacing_mode: "invented".into(),
            ..Default::default()
        };
        assert!(
            configure_backend(
                &mut p,
                &s,
                Path::new("/private/lsfg-vk.dll"),
                Path::new("/local/v2.json")
            )
            .is_err()
        );
        assert!(!p.environment.contains_key("VK_INSTANCE_LAYERS"));
    }
    #[test]
    fn discovery_prefers_current_payload_without_following_symlinks() {
        let root = std::env::temp_dir().join(format!("nebby-dll-test-{}", std::process::id()));
        fs::create_dir_all(root.join("nested")).unwrap();
        fs::write(
            root.join("nested/lsfg-vk.dll"),
            b"synthetic test fixture, not a DLL",
        )
        .unwrap();
        let mut found = vec![];
        find_dll(&root, 16, &mut found);
        assert_eq!(found.len(), 1);
        fs::remove_dir_all(root).unwrap();
    }
}
