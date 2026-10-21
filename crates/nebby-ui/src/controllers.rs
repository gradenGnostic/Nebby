use eframe::egui;
use gilrs::{Axis,Button,EventType,Gilrs};
use nebby_core::controller::{self,Settings};
mod diagram;
pub struct Controllers{gilrs:Option<Gilrs>,error:String,active:Option<gilrs::GamepadId>,keyboard:bool,capture:Option<(String,String)>}
fn source(b:Button)->Option<&'static str>{Some(match b{Button::South=>"south",Button::East=>"east",Button::West=>"west",Button::North=>"north",Button::LeftTrigger=>"lb",Button::RightTrigger=>"rb",Button::LeftTrigger2=>"lt",Button::RightTrigger2=>"rt",Button::Select=>"back",Button::Start=>"start",Button::LeftThumb=>"ls",Button::RightThumb=>"rs",Button::DPadUp=>"up",Button::DPadDown=>"down",Button::DPadLeft=>"left",Button::DPadRight=>"right",_=>return None})}
impl Controllers{
 pub fn cancel_capture(&mut self){self.capture=None;}
 pub fn new()->Self{let(gilrs,error)=match Gilrs::new(){Ok(g)=>(Some(g),String::new()),Err(e)=>(None,e.to_string())};Self{gilrs,error,active:None,keyboard:false,capture:None}}
 pub fn ui(&mut self,ui:&mut egui::Ui,title:&str,s:&mut Settings,keys:&std::collections::BTreeMap<String,String>,switch:bool,enabled:bool)->bool{
  let mut changed=false;
  if self.capture.as_ref().is_some_and(|(t,_)|t!=title)||!enabled{self.capture=None;}
  if ui.input(|i|i.events.iter().any(|e|matches!(e,egui::Event::Key{pressed:true,repeat:false,..}))){self.keyboard=true;}
  if let Some(g)=&mut self.gilrs{
   for _ in 0..256{let Some(e)=g.next_event()else{break;};
   let pressed=match e.event{EventType::ButtonPressed(b,_)=>Some(b),EventType::ButtonChanged(b,value,_)if value>0.55=>Some(b),_=>None};
   if let Some(b)=pressed{self.active=Some(e.id);self.keyboard=false;if let Some(src)=source(b){if let Some((t,a))=self.capture.take(){if t==title&&enabled{s.bind(&a,src);changed=true;}}}continue;}
   match e.event{
    EventType::AxisChanged(axis,v,_) if matches!(axis,Axis::LeftStickX|Axis::LeftStickY|Axis::RightStickX|Axis::RightStickY)&&v.abs()>0.3=>{self.active=Some(e.id);self.keyboard=false;}
    EventType::Disconnected=>{if self.active==Some(e.id){self.active=None;self.keyboard=true;self.capture=None;}}
    _=>{}
   }}
   if self.active.is_none(){self.active=g.gamepads().next().map(|(id,_)|id);}
  }
  let pad=self.gilrs.as_ref().and_then(|g|self.active.map(|id|g.gamepad(id))).filter(|p|p.is_connected());
  let auto=if self.keyboard||pad.is_none(){"keyboard"}else{let p=pad.as_ref().unwrap();controller::family(p.vendor_id(),p.name())};
  ui.label(pad.as_ref().map(|p|format!("Controller: {}",p.name())).unwrap_or_else(||"No controller connected".into()));
  if !self.error.is_empty(){ui.small(format!("Controller detection unavailable: {}",self.error));}
  diagram::show(ui,pad.as_ref(),s.deadzone);
  ui.small("Bindings are per game. Left stick: movement; right stick: camera where supported.");
  ui.small("Rebuild/update the game runtime if it predates controller rebinding.");
  ui.small("Prompt labels here follow your last input. The game's own Nintendo artwork is unchanged.");
  ui.add_enabled_ui(enabled,|ui|{
   ui.horizontal(|ui|{ui.label("Button prompts");egui::ComboBox::from_id_salt((title,"prompt-style")).selected_text(&s.prompts).show_ui(ui,|ui|{for style in controller::STYLES{changed|=ui.selectable_value(&mut s.prompts,(*style).into(),*style).changed();}});});
   changed|=ui.add(egui::Slider::new(&mut s.deadzone,0.0..=0.8).text("Stick deadzone")).changed();
   let style=if s.prompts=="auto"{auto}else{&s.prompts}.to_owned();
   ui.label(format!("Current prompts: {style}"));
   egui::ScrollArea::vertical().id_salt((title,"controller-scroll")).min_scrolled_height(240.).max_height(340.).show(ui,|ui|{
   egui::Grid::new((title,"controller-grid")).num_columns(4).show(ui,|ui|{
    for action in controller::ACTIONS{
     if !switch&&["zl","zr","lstick"].contains(action){continue;}
     ui.label(if !switch&&*action=="rstick"{"Camera reset".into()}else{action.replace('_'," ")});
     let src=s.bindings.get(*action).map(String::as_str).unwrap_or("unbound");
     ui.label(if style=="keyboard"{keys.get(*action).map(String::as_str).unwrap_or("—")}else{controller::label(src,&style)});
     let mut selected=src.to_owned();
     let family=pad.as_ref().map(|p|controller::family(p.vendor_id(),p.name())).unwrap_or("xbox");
     egui::ComboBox::from_id_salt((title,action,"source")).width(130.).selected_text(format!("{} · {selected}",controller::label(&selected,family))).show_ui(ui,|ui|{for candidate in controller::SOURCES{ui.selectable_value(&mut selected,(*candidate).into(),format!("{} · {candidate}",controller::label(candidate,family)));}});
     if selected!=src{s.bind(action,&selected);changed=true;}
     if self.capture.as_ref().is_some_and(|(t,a)|t==title&&a==action){if ui.button("Press button… Cancel").clicked(){self.capture=None;}}
     else if ui.button("Rebind").clicked(){self.capture=Some((title.into(),(*action).into()));}
     ui.end_row();
    }
   });
   });
   if ui.button("Reset controller defaults").clicked(){*s=Settings::default();self.capture=None;changed=true;}
  });
  ui.ctx().request_repaint_after(std::time::Duration::from_millis(if enabled&&ui.input(|i|i.focused){50}else{250}));changed
 }
}
