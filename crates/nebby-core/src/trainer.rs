//! Shared trainer preferences. Game adapters own semantics and compatibility.
use serde::{Deserialize, Serialize};
use std::collections::BTreeMap;
pub const MOD_ID: &str = "pokemon-trainer";
pub const MOON: &str = "0004000000175E00";
#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
#[serde(default)]
pub struct Settings {
    pub free_camera: bool,
    pub infinite_hp: bool,
    pub exp_multiplier: u8,
    pub walk_through_walls: bool,
    pub model_override: Option<u16>,
}
impl Default for Settings {
    fn default() -> Self { Self { free_camera:false, infinite_hp:false, exp_multiplier:1, walk_through_walls:false, model_override:None } }
}
impl Settings {
    pub fn environment(&self) -> Result<BTreeMap<String,String>,String> {
        if !(1..=100).contains(&self.exp_multiplier) { return Err("Trainer EXP multiplier must be 1–100".into()); }
        if self.model_override.is_some_and(|id|id>9999) { return Err("Trainer model ID must be 0–9999".into()); }
        Ok([
            ("NEBBY_TRAINER_ENABLED", "1".into()),
            ("NEBBY_TRAINER_FREE_CAMERA", u8::from(self.free_camera).to_string()),
            ("NEBBY_TRAINER_INFINITE_HP", u8::from(self.infinite_hp).to_string()),
            ("NEBBY_TRAINER_EXP_MULTIPLIER", self.exp_multiplier.to_string()),
            ("NEBBY_TRAINER_WALK_THROUGH_WALLS", u8::from(self.walk_through_walls).to_string()),
            ("NEBBY_TRAINER_MODEL", self.model_override.map_or_else(||"-1".into(),|id|id.to_string())),
        ].into_iter().map(|(k,v)|(k.into(),v)).collect())
    }
}
#[cfg(test)] mod tests {
    use super::*;
    #[test] fn defaults_and_roundtrip() {
        let s:Settings=serde_json::from_str("{}").unwrap(); assert_eq!(s,Settings::default());
        assert_eq!(s.environment().unwrap()["NEBBY_TRAINER_MODEL"],"-1");
        let s=Settings{exp_multiplier:10,infinite_hp:true,..s};
        assert_eq!(serde_json::from_str::<Settings>(&serde_json::to_string(&s).unwrap()).unwrap(),s);
    }
    #[test] fn invalid_values_rejected() {
        assert!(Settings{exp_multiplier:0,..Settings::default()}.environment().is_err());
        assert!(Settings{model_override:Some(10000),..Settings::default()}.environment().is_err());
    }
}
