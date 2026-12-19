//! Launcher-wide enhancement preferences. Runtime/backend capability checks are
//! performed when launching; a saved preference is not a capability claim.
use serde::{Deserialize, Serialize};

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum Upscaler {
    #[default]
    Off,
    Bilinear,
    Fsr1,
}

#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
#[serde(default)]
pub struct Settings {
    pub upscaling: bool,
    pub upscaler: Upscaler,
    pub internal_scale: f32,
    pub sharpness: f32,
    pub vsync: Option<bool>,
    pub frame_generation: bool,
    pub multiplier: u32,
    pub performance_mode: bool,
    pub flow_scale: f32,
    pub dll_path: String,
    /// Passed to the backend for validation; supported modes are backend-specific.
    pub pacing_mode: String,
    pub show_real_fps: bool,
    pub show_displayed_fps: bool,
    pub fps_limit: Option<u32>,
}

impl Default for Settings {
    fn default() -> Self {
        Self {
            upscaling: false,
            upscaler: Upscaler::Off,
            internal_scale: 0.33,
            sharpness: 0.2,
            vsync: None,
            frame_generation: false,
            multiplier: 2,
            performance_mode: true,
            flow_scale: 0.5,
            dll_path: String::new(),
            pacing_mode: "auto".into(),
            show_real_fps: true,
            show_displayed_fps: true,
            fps_limit: None,
        }
    }
}

impl Settings {
    /// Presets adjust rendering preferences without replacing backend paths,
    /// overlays, frame-generation opt-in, pacing, or presentation preferences.
    pub fn performance_preset(&mut self) {
        self.upscaling = true;
        self.upscaler = Upscaler::Fsr1;
        self.internal_scale = 0.33;
        self.sharpness = 0.2;
        self.performance_mode = true;
        self.flow_scale = 0.5;
    }

    pub fn balanced_preset(&mut self) {
        self.performance_preset();
        self.internal_scale = 0.5;
        self.sharpness = 0.3;
    }

    pub fn quality_preset(&mut self) {
        self.balanced_preset();
        self.internal_scale = 0.67;
        self.performance_mode = false;
        self.flow_scale = 1.0;
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::{Config, Title};

    #[test]
    fn legacy_and_partial_configs_receive_safe_defaults() {
        let title: Title = serde_json::from_str(include_str!("../../../titles/moon.json")).unwrap();
        let config = Config::new(&title, "/workspace".into(), "/saves".into());
        assert_eq!(config.global_enhancements, Settings::default());
        let mut legacy = serde_json::to_value(config).unwrap();
        legacy
            .as_object_mut()
            .unwrap()
            .remove("global_enhancements");
        let loaded: Config = serde_json::from_value(legacy).unwrap();
        assert_eq!(loaded.global_enhancements, Settings::default());
        let partial: Settings =
            serde_json::from_str(r#"{"upscaling":true,"upscaler":"fsr1"}"#).unwrap();
        assert!(partial.upscaling);
        assert_eq!(partial.upscaler, Upscaler::Fsr1);
        assert!(!partial.frame_generation);
        assert_eq!(partial.internal_scale, 0.33);
        assert_eq!(partial.pacing_mode, "auto");
        assert_eq!(partial.multiplier, 2);
        assert!(partial.show_real_fps && partial.show_displayed_fps);
    }

    #[test]
    fn global_preferences_roundtrip_and_survive_title_switches() {
        let moon: Title = serde_json::from_str(include_str!("../../../titles/moon.json")).unwrap();
        let alpha: Title =
            serde_json::from_str(include_str!("../../../titles/alpha-sapphire.json")).unwrap();
        let mut config = Config::new(&moon, "/workspace".into(), "/saves".into());
        let settings = Settings {
            upscaling: true,
            upscaler: Upscaler::Bilinear,
            internal_scale: 0.5,
            sharpness: 0.4,
            vsync: Some(false),
            frame_generation: true,
            multiplier: 3,
            performance_mode: false,
            flow_scale: 1.0,
            dll_path: "/custom path/LSFG.dll".into(),
            pacing_mode: "custom".into(),
            show_real_fps: false,
            show_displayed_fps: false,
            fps_limit: Some(60),
        };
        config.global_enhancements = settings.clone();
        config.select_title(&alpha);
        config.select_title(&moon);
        let loaded: Config = serde_json::from_slice(&serde_json::to_vec(&config).unwrap()).unwrap();
        assert_eq!(loaded.global_enhancements, settings);
    }

    #[test]
    fn presets_preserve_explicit_backend_and_presentation_preferences() {
        let mut settings = Settings {
            dll_path: "custom.dll".into(),
            vsync: Some(true),
            fps_limit: Some(30),
            ..Default::default()
        };
        settings.performance_preset();
        assert_eq!(settings.internal_scale, 0.33);
        settings.balanced_preset();
        assert_eq!(settings.internal_scale, 0.5);
        settings.quality_preset();
        assert_eq!(settings.internal_scale, 0.67);
        assert_eq!(settings.dll_path, "custom.dll");
        assert_eq!(settings.vsync, Some(true));
        assert_eq!(settings.fps_limit, Some(30));
        assert!(!settings.frame_generation);
    }
}
