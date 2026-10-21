//! Live physical inputs, before per-game remapping. Nintendo Pro-style layout.
use eframe::egui::{self, Color32, Pos2, Stroke, Vec2};
use gilrs::{Axis, Button, Gamepad};

fn axis(v:f32)->f32 { if v.is_finite(){v.clamp(-1.,1.)}else{0.} }
fn stick(x:f32,y:f32)->Vec2 { Vec2::new(axis(x),-axis(y)) }
fn pressure(p:Option<&Gamepad>,b:Button)->f32 {
 p.map(|p|if p.is_pressed(b){1.}else{p.button_data(b).map(|d|d.value()).unwrap_or(0.).clamp(0.,1.)}).unwrap_or(0.)
}

pub(super) fn show(ui:&mut egui::Ui,pad:Option<&Gamepad>,deadzone:f32){
 let width=ui.available_width().min(540.).max(1.);
 let scale=width/540.;
 let (rect,_)=ui.allocate_exact_size(Vec2::new(width,300.*scale),egui::Sense::hover());
 let paint=ui.painter_at(rect);
 let point=|x:f32,y:f32|rect.min+Vec2::new(x,y)*scale;
 let dark=Color32::from_rgb(29,32,42);
 let edge=Color32::from_rgb(106,114,137);
 let accent=Color32::from_rgb(108,235,201);
 let text=Color32::from_rgb(232,236,245);
 let outline=Stroke::new(scale.max(0.6),edge);
 // Convex body and grips keep the diagram crisp at any UI scale.
 for points in [vec![(80.,63.),(460.,63.),(475.,226.),(65.,226.)],
                vec![(80.,68.),(168.,88.),(146.,269.),(99.,290.),(47.,263.),(42.,205.)],
                vec![(460.,68.),(498.,205.),(493.,263.),(441.,290.),(394.,269.),(372.,88.)]] {
  paint.add(egui::Shape::convex_polygon(points.into_iter().map(|(x,y)|point(x,y)).collect(),dark,outline));
 }
 let label=|pos:Pos2,s:&str,size:f32|{paint.text(pos,egui::Align2::CENTER_CENTER,s,egui::FontId::proportional(size*scale),text);};
 let down=|b|pressure(pad,b)>0.15;
 let circle=|x,y,r,b:Button,name:&str|{
  let c=point(x,y);
  paint.circle(c,r*scale,if down(b){accent}else{Color32::from_rgb(53,58,73)},outline);
  paint.text(c,egui::Align2::CENTER_CENTER,name,egui::FontId::proportional(15.*scale),if down(b){dark}else{text});
 };
 for (x,b,name) in [(112.,Button::LeftTrigger2,"ZL"),(428.,Button::RightTrigger2,"ZR"),
                       (112.,Button::LeftTrigger,"L"),(428.,Button::RightTrigger,"R")] {
  let y=if matches!(b,Button::LeftTrigger2|Button::RightTrigger2){20.}else{47.};
  let r=egui::Rect::from_center_size(point(x,y),Vec2::new(90.,23.)*scale);
  paint.rect_filled(r,6.*scale,Color32::from_rgb(53,58,73));
  let v=pressure(pad,b);
  if v>0.{paint.rect_filled(egui::Rect::from_min_size(r.min,Vec2::new(r.width()*v,r.height())),6.*scale,accent);}
  label(r.center(),name,13.);
 }
 let value=|a|pad.map(|p|axis(p.value(a))).unwrap_or(0.);
 for (x,y,ax,ay,b) in [(132.,115.,Axis::LeftStickX,Axis::LeftStickY,Button::LeftThumb),
                       (340.,194.,Axis::RightStickX,Axis::RightStickY,Button::RightThumb)] {
  let center=point(x,y);let v=stick(value(ax),value(ay));
  paint.circle(center,39.*scale,Color32::from_rgb(16,19,27),outline);
  paint.circle_stroke(center,deadzone.clamp(0.,0.8)*27.*scale,Stroke::new(scale,Color32::from_gray(66)));
  let cap=center+v*25.*scale;
  paint.line_segment([center,cap],Stroke::new(2.*scale,accent));
  paint.circle(cap,22.*scale,if down(b){accent}else{Color32::from_rgb(63,70,88)},outline);
  label(point(x,y+49.),&format!("{:+.2}  {:+.2}",value(ax),value(ay)),11.);
 }
 for (x,y,b,name) in [(430.,102.,Button::North,"X"),(460.,132.,Button::East,"A"),
 (430.,162.,Button::South,"B"),(400.,132.,Button::West,"Y"),
 (218.,96.,Button::Select,"−"),(322.,96.,Button::Start,"+"),(297.,145.,Button::Mode,"H")] {
  circle(x,y,if matches!(b,Button::Select|Button::Start|Button::Mode){12.}else{18.},b,name);
 }
 for (x,y,b,a,sign,name) in [(187.,174.,Button::DPadUp,Axis::DPadY,1.,"U"),
 (187.,224.,Button::DPadDown,Axis::DPadY,-1.,"D"),(162.,199.,Button::DPadLeft,Axis::DPadX,-1.,"L"),
 (212.,199.,Button::DPadRight,Axis::DPadX,1.,"R")] {
  let r=egui::Rect::from_center_size(point(x,y),Vec2::splat(25.*scale));
  paint.rect_filled(r,3.*scale,if down(b)||value(a)*sign>0.5{accent}else{Color32::from_rgb(53,58,73)});
  label(r.center(),name,16.);
 }
 ui.small(if pad.is_some(){"Live physical input · Switch layout · sticks and buttons light up before remapping"}else{"Switch layout preview · connect a controller to test inputs"});
}

#[cfg(test)] mod tests {
 use super::*;
 #[test] fn screen_stick_directions(){assert_eq!(stick(1.,1.),Vec2::new(1.,-1.));assert_eq!(stick(-1.,-1.),Vec2::new(-1.,1.));}
 #[test] fn sanitize_axes(){assert_eq!(stick(f32::NAN,2.),Vec2::new(0.,-1.));assert_eq!(pressure(None,Button::South),0.);}
 #[test] fn disconnected_diagram_renders(){let ctx=egui::Context::default();let mut output=ctx.run_ui(egui::RawInput::default(),|ui|show(ui,None,0.18));assert!(!output.shapes.is_empty());output.textures_delta.clear();}
}
