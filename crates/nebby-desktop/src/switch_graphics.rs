//! Per-title graphics controls backed by Nemo, not guest gameplay patches.
use nebby_core::CommandPlan;
use serde::{Deserialize, Serialize};

pub const KEYS: &[&str] = &["NEMO_RENDER_PERCENT", "NEMO_TEXTURE_MIP_BIAS", "NEMO_SCALING_FILTER", "NEMO_ANTIALIASING", "NEMO_ANISOTROPY", "NEMO_VSYNC", "NEMO_SHADER_CACHE"];

#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
#[serde(default)]
pub struct Settings {
    pub render_percent:u32,
    pub texture_detail:u32,
    pub scaling_filter:String,
    pub antialiasing:String,
    pub anisotropy:u32,
    pub vsync:String,
    pub shader_cache:bool,
}
impl Default for Settings {
    fn default()->Self{Self{render_percent:100,texture_detail:0,scaling_filter:"bilinear".into(),antialiasing:"none".into(),anisotropy:0,vsync:"fifo".into(),shader_cache:true}}
}
impl Settings {
    pub fn apply(&self,plan:&mut CommandPlan)->Result<(),String>{
        for key in KEYS{plan.environment.remove(*key);plan.unset_environment.push((*key).into());}
        if ![25,50,75,100,125,150,200].contains(&self.render_percent) || self.texture_detail>2 ||
            ![0,1,2,4,8,16].contains(&self.anisotropy) ||
            !["nearest","bilinear","bicubic","fsr"].contains(&self.scaling_filter.as_str()) ||
            !["none","fxaa","smaa"].contains(&self.antialiasing.as_str()) ||
            !["fifo","mailbox","immediate"].contains(&self.vsync.as_str()) {return Err("Invalid Nemo graphics settings".into());}
        if self==&Self::default(){return Ok(());}
        for (key,value) in [
            (KEYS[0],self.render_percent.to_string()),(KEYS[1],self.texture_detail.to_string()),
            (KEYS[2],self.scaling_filter.clone()),(KEYS[3],self.antialiasing.clone()),
            (KEYS[4],self.anisotropy.to_string()),(KEYS[5],self.vsync.clone()),
            (KEYS[6],u8::from(self.shader_cache).to_string())]{
            plan.unset_environment.retain(|k|k!=key);plan.environment.insert(key.into(),value);
        }
        Ok(())
    }
}
#[cfg(test)]mod tests{
    use super::*;
    fn plan()->CommandPlan{CommandPlan{executable:String::new(),arguments:vec![],environment:Default::default(),unset_environment:vec![],working_directory:String::new()}}
    #[test]fn defaults_clear_inherited_overrides(){let mut p=plan();p.environment.insert(KEYS[0].into(),"200".into());Settings::default().apply(&mut p).unwrap();assert!(p.environment.is_empty());assert_eq!(p.unset_environment.len(),KEYS.len());}
    #[test]fn options_reach_runtime(){let s=Settings{render_percent:50,texture_detail:2,anisotropy:4,antialiasing:"fxaa".into(),..Default::default()};let mut p=plan();s.apply(&mut p).unwrap();assert_eq!(p.environment[KEYS[0]],"50");assert_eq!(p.environment[KEYS[1]],"2");assert_eq!(p.environment[KEYS[3]],"fxaa");assert!(p.unset_environment.is_empty());let restored:Settings=serde_json::from_str(&serde_json::to_string(&s).unwrap()).unwrap();assert_eq!(s,restored);}
    #[test]fn rejects_invalid_values(){let mut s=Settings::default();s.texture_detail=99;assert!(s.apply(&mut plan()).is_err());s=Settings::default();s.render_percent=999;assert!(s.apply(&mut plan()).is_err());}
    #[test]fn per_title_and_legacy_config(){
        let mut config:super::super::Settings=serde_json::from_str("{}").unwrap();
        assert!(config.graphics.is_empty());
        config.graphics.entry("01008F6008C5E000".into()).or_default().render_percent=50;
        let restored:super::super::Settings=serde_json::from_str(&serde_json::to_string(&config).unwrap()).unwrap();
        assert_eq!(restored.graphics["01008F6008C5E000"].render_percent,50);
        assert_eq!(restored.graphics.get("other-title").cloned().unwrap_or_default(),Settings::default());
    }
}
