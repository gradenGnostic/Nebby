//! Native gamepads. Per-title physical bindings share Nebby's v1 environment contract.
use gilrs::{Axis,Button,EventType,Gilrs};
use super::window::HostInput;
const ACTIONS:[&str;16]=["a","b","x","y","l","r","zl","zr","start","select","lstick","rstick","dpad_up","dpad_down","dpad_left","dpad_right"];
const NAMES:[&str;16]=["south","east","west","north","lb","rb","lt","rt","back","start","ls","rs","up","down","left","right"];
const BUTTONS:[Button;16]=[Button::South,Button::East,Button::West,Button::North,Button::LeftTrigger,Button::RightTrigger,Button::LeftTrigger2,Button::RightTrigger2,Button::Select,Button::Start,Button::LeftThumb,Button::RightThumb,Button::DPadUp,Button::DPadDown,Button::DPadLeft,Button::DPadRight];
const BITS:[u32;16]=[1,2,1024,2048,512,256,0,0,8,4,0,0,64,128,32,16];
#[derive(Clone,Debug)]
struct Bindings{sources:[Option<Button>;16],deadzone:f32}
impl Default for Bindings{
 fn default()->Self{Self{sources:[1,0,3,2,4,5,6,7,9,8,10,11,12,13,14,15].map(|i|Some(BUTTONS[i])),deadzone:0.18}}
}
impl Bindings{
 fn parse(text:&str,zone:&str)->Result<Self,String>{
  let mut out=Self::default();let mut seen=[false;16];
  if !zone.is_empty(){out.deadzone=zone.parse().map_err(|_|"Invalid controller deadzone")?;}
  if !out.deadzone.is_finite()||!(0.0..=0.8).contains(&out.deadzone){return Err("Invalid controller deadzone".into());}
  for part in text.split(';').filter(|s|!s.is_empty()){
   let(a,b)=part.split_once('=').ok_or("Invalid controller binding")?;
   let i=ACTIONS.iter().position(|s|*s==a).ok_or("Unknown controller action")?;
   if seen[i]{return Err("Duplicate controller action".into());}seen[i]=true;
   out.sources[i]=if b=="unbound"{None}else{Some(BUTTONS[NAMES.iter().position(|s|*s==b).ok_or("Unknown physical button")?])};
  }Ok(out)
 }
 fn bits(&self,held:impl Fn(Button)->bool)->u32{self.sources.iter().zip(BITS).fold(0,|mask,(source,bit)|if source.is_some_and(&held){mask|bit}else{mask})}
 fn stick(&self,x:f32,y:f32)->(f32,f32){
  if !x.is_finite()||!y.is_finite(){return (0.,0.);}
  let length=x.hypot(y);if length<=self.deadzone{return(0.,0.);}
  let scale=(length.min(1.)-self.deadzone)/((1.-self.deadzone)*length);(x*scale,y*scale)
 }
}
pub struct Gamepads{host:Option<Gilrs>,bindings:Bindings,camera_recenter:std::cell::Cell<bool>,focused:bool}
impl Gamepads{
 pub fn new()->Self{
  let config=Bindings::parse(&std::env::var("NEBBY_CONTROLLER_BINDINGS").unwrap_or_default(),&std::env::var("NEBBY_CONTROLLER_DEADZONE").unwrap_or_default());
  let (bindings,valid)=match config{Ok(v)=>(v,true),Err(e)=>{log::error!("NEBBY_CONTROLLER_REJECTED {e}");(Bindings::default(),false)}};
  Self{host:if valid{Gilrs::new().inspect_err(|e|log::warn!("native gamepads unavailable: {e}")).ok()}else{None},bindings,camera_recenter:std::cell::Cell::new(false),focused:true}
 }
 /// Positive Y points upward. Preserve the existing modern-camera host path.
 pub fn camera_input(&self)->(f32,f32,bool){
  if !self.focused{return (0.,0.,false);}
  let Some(host)=self.host.as_ref()else{return(0.,0.,false);};
  let mut result=(0_f32,0_f32,self.camera_recenter.replace(false));
  for(_,pad)in host.gamepads(){
   let(x,y)=self.bindings.stick(pad.value(Axis::RightStickX),pad.value(Axis::RightStickY));
   if x.hypot(y)>result.0.hypot(result.1){result.0=x;result.1=y;}
   result.2|=self.bindings.sources[11].is_some_and(|b|pad.is_pressed(b));
  }result
 }
 pub fn sample(&mut self,input:&mut HostInput,focused:bool){
  let was_focused=self.focused;self.focused=focused;if !focused{self.camera_recenter.set(false);}
  let Some(host)=self.host.as_mut()else{return;};
  while let Some(event)=host.next_event(){
   if let EventType::ButtonPressed(button,_)=event.event{if focused&&was_focused{
    if self.bindings.sources[11]==Some(button){self.camera_recenter.set(true);}
    input.pressed_buttons|=self.bindings.bits(|b|b==button);
   }}
  }
  if !focused{return;}
  for(_,pad)in host.gamepads(){
   input.buttons|=self.bindings.bits(|button|{
    pad.is_pressed(button)||(matches!(button,Button::LeftTrigger2|Button::RightTrigger2)&&pad.button_data(button).is_some_and(|v|v.value()>0.5))||match button{
     Button::DPadRight=>pad.value(Axis::DPadX)>0.5,Button::DPadLeft=>pad.value(Axis::DPadX)< -0.5,
     Button::DPadUp=>pad.value(Axis::DPadY)>0.5,Button::DPadDown=>pad.value(Axis::DPadY)< -0.5,_=>false
    }
   });
   let(x,y)=self.bindings.stick(pad.value(Axis::LeftStickX),pad.value(Axis::LeftStickY));
   // Keyboard remains usable with a connected controller; one source's release
   // must not cancel another source's held state.
   if input.circle_x==0.&&input.circle_y==0.{input.circle_x=x;input.circle_y=y;}
  }input.buttons|=input.pressed_buttons;
 }
}
#[cfg(test)]mod tests{
 use super::*;
 #[test]fn physical_remap_and_short_press(){let b=Bindings::parse("a=south;b=east","0.2").unwrap();assert_eq!(b.bits(|v|v==Button::South),1);assert_eq!(b.bits(|v|v==Button::East),2);assert_eq!(b.bits(|_|false),0);}
 #[test]fn default_nintendo_layout(){let b=Bindings::default();assert_eq!(b.bits(|v|v==Button::East),1);assert_eq!(b.bits(|v|v==Button::South),2);}
 #[test]fn explicit_unbound_and_validation(){assert_eq!(Bindings::parse("a=unbound","").unwrap().bits(|v|v==Button::East),0);for(s,d)in[("a=oops",""),("a=south;a=east",""),("oops=south",""),("","nan"),("","0.9")]{assert!(Bindings::parse(s,d).is_err());}}
 #[test]fn radial_deadzone(){let b=Bindings::default();assert_eq!(b.stick(0.1,0.),(0.,0.));let(x,y)=b.stick(0.8,-0.8);assert!((x.hypot(y)-1.).abs()<0.0001&&x>0.&&y<0.);}
}
