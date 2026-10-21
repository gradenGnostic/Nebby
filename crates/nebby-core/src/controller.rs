//! Per-title, host-library-independent controller bindings.
use serde::{Deserialize,Serialize};
use std::collections::BTreeMap;
pub const SOURCES:&[&str]=&["south","east","west","north","lb","rb","lt","rt","back","start","ls","rs","up","down","left","right","unbound"];
pub const ACTIONS:&[&str]=&["a","b","x","y","l","r","zl","zr","start","select","lstick","rstick","dpad_up","dpad_down","dpad_left","dpad_right"];
pub const STYLES:&[&str]=&["auto","keyboard","xbox","playstation","nintendo"];
#[derive(Clone,Debug,PartialEq,Serialize,Deserialize)]
#[serde(default)]
pub struct Settings {pub bindings:BTreeMap<String,String>,pub deadzone:f32,pub prompts:String}
impl Default for Settings {fn default()->Self{Self{bindings:ACTIONS.iter().zip(["east","south","north","west","lb","rb","lt","rt","start","back","ls","rs","up","down","left","right"]).map(|(a,b)|((*a).into(),b.into())).collect(),deadzone:0.18,prompts:"auto".into()}}}
impl Settings {
 pub fn validate(&self)->Result<(),String>{
  if !self.deadzone.is_finite()||!(0.0..=0.8).contains(&self.deadzone){return Err("Controller deadzone must be between 0 and 0.8".into());}
  if !STYLES.contains(&self.prompts.as_str())||self.bindings.len()!=ACTIONS.len()||self.bindings.iter().any(|(a,b)|!ACTIONS.contains(&a.as_str())||!SOURCES.contains(&b.as_str())){return Err("Invalid controller bindings or prompt style".into());}Ok(())
 }
 pub fn bind(&mut self,action:&str,source:&str){
  if !ACTIONS.contains(&action)||!SOURCES.contains(&source){return;}
  let old=self.bindings[action].clone();
  if source!="unbound"{for(a,b)in &mut self.bindings{if a!=action&&b==source{*b=old.clone();}}}
  self.bindings.insert(action.into(),source.into());
 }
 pub fn apply(&self,plan:&mut crate::CommandPlan)->Result<(),String>{
  self.validate()?;
  for k in ["NEBBY_CONTROLLER_BINDINGS","NEBBY_CONTROLLER_DEADZONE","NEBBY_CONTROLLER_CUSTOM"]{plan.environment.remove(k);if !plan.unset_environment.iter().any(|v|v==k){plan.unset_environment.push(k.into());}}
  plan.environment.insert("NEBBY_CONTROLLER_BINDINGS".into(),self.bindings.iter().map(|(a,b)|format!("{a}={b}")).collect::<Vec<_>>().join(";"));
  plan.environment.insert("NEBBY_CONTROLLER_DEADZONE".into(),self.deadzone.to_string());
  let defaults=Self::default();plan.environment.insert("NEBBY_CONTROLLER_CUSTOM".into(),if self.bindings!=defaults.bindings||self.deadzone!=defaults.deadzone{"1"}else{"0"}.into());Ok(())
 }
}
pub fn family(vendor:Option<u16>,name:&str)->&'static str{
 let name=name.to_lowercase();
 if vendor==Some(0x054c)||name.contains("dualsense")||name.contains("dualshock")||name.contains("playstation"){"playstation"}
 else if vendor==Some(0x057e)||name.contains("nintendo")||name.contains("joy-con"){"nintendo"}else{"xbox"}
}
pub fn label<'a>(source:&'a str,style:&str)->&'a str{
 match(style,source){
  ("playstation","south")=>"Cross",("playstation","east")=>"Circle",("playstation","west")=>"Square",("playstation","north")=>"Triangle",
  ("nintendo","south")=>"B",("nintendo","east")=>"A",("nintendo","west")=>"Y",("nintendo","north")=>"X",
  (_,"south")=>"A",(_,"east")=>"B",(_,"west")=>"X",(_,"north")=>"Y",
  ("playstation","lb")=>"L1",("playstation","rb")=>"R1",("playstation","lt")=>"L2",("playstation","rt")=>"R2",
  ("nintendo","lb")=>"L",("nintendo","rb")=>"R",("nintendo","lt")=>"ZL",("nintendo","rt")=>"ZR",
  (_,"lb")=>"LB",(_,"rb")=>"RB",(_,"lt")=>"LT",(_,"rt")=>"RT",
  ("playstation","back")=>"Share",("playstation","start")=>"Options",("nintendo","back")=>"−",("nintendo","start")=>"+",
  (_,"back")=>"View",(_,"start")=>"Menu",(_,"ls")=>"L stick click",(_,"rs")=>"R stick click",
  (_,"up")=>"D-pad ↑",(_,"down")=>"D-pad ↓",(_,"left")=>"D-pad ←",(_,"right")=>"D-pad →",(_,"unbound")=>"Unbound",_=>source
 }
}
#[cfg(test)]mod tests{
 use super::*;
 #[test]fn swap_and_isolation(){let mut a=Settings::default();let b=a.clone();a.bind("a","south");assert_eq!(a.bindings["b"],"east");assert_eq!(b.bindings["a"],"east");a.bind("a","unbound");a.validate().unwrap();}
 #[test]fn validation(){let mut a=Settings::default();a.deadzone=f32::NAN;assert!(a.validate().is_err());a=Settings::default();a.bindings.insert("oops".into(),"south".into());assert!(a.validate().is_err());}
 #[test]fn prompts(){assert_eq!(family(Some(0x054c),"Pad"),"playstation");assert_eq!(label("east","playstation"),"Circle");assert_eq!(label("east","xbox"),"B");assert_eq!(label("east","nintendo"),"A");}
 #[test]fn old_configs(){let a:Settings=serde_json::from_str("{}").unwrap();assert_eq!(a,Settings::default());}
}
