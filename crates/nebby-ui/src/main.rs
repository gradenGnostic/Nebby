use eframe::egui::{self, Color32, RichText};
use nebby_core::*;
use nebby_desktop::*;
use std::{path::{Path,PathBuf}, process::Child};
mod build_progress;
mod controllers;
mod enhancements;
const LILAC: Color32 = Color32::from_rgb(192, 165, 243);
const GOLD: Color32 = Color32::from_rgb(240, 209, 139);
/// File pickers are drawn by a helper process (zenity, or the desktop portal)
/// that inherits this process's environment. The launcher exports
/// LD_LIBRARY_PATH with the bundle's own lib/, whose OpenSSL predates the host's
/// libssl, so that helper dies with
///   libcrypto.so.3: version `OPENSSL_3.3.0' not found
/// and no picker ever appears. Hide just the bundled directory for the call;
/// the UI's own libraries are already mapped by the time a dialog opens.
fn picker<T>(dialog:impl FnOnce()->T)->T{
    let saved=std::env::var_os("LD_LIBRARY_PATH");
    let bundled=nebby_desktop::app_root().join("lib");
    let kept:Vec<PathBuf>=saved.as_ref().map(|value|std::env::split_paths(value).filter(|path|*path!=bundled).collect()).unwrap_or_default();
    unsafe{
        match std::env::join_paths(kept.iter()){
            Ok(value)if !kept.is_empty()=>std::env::set_var("LD_LIBRARY_PATH",value),
            _=>std::env::remove_var("LD_LIBRARY_PATH"),
        }
    }
    let result=dialog();
    unsafe{
        match saved{
            Some(value)=>std::env::set_var("LD_LIBRARY_PATH",value),
            None=>std::env::remove_var("LD_LIBRARY_PATH"),
        }
    }
    result
}

const BG:Color32=Color32::from_rgb(13,12,28);
const BG_2:Color32=Color32::from_rgb(21,19,43);
const SURFACE:Color32=Color32::from_rgb(27,24,52);
const SURFACE_2:Color32=Color32::from_rgb(36,31,66);
const BORDER:Color32=Color32::from_rgb(62,54,104);
const TEXT:Color32=Color32::from_rgb(237,232,250);
const MUTED:Color32=Color32::from_rgb(158,153,185);
const SUCCESS:Color32=Color32::from_rgb(114,220,176);
const ACCENT:Color32=LILAC;
fn accent_for(title_id:&str)->Color32{
    match title_id{
        "0004000000175E00"=>Color32::from_rgb(151,120,255),
        "0004000000164800"=>Color32::from_rgb(255,171,92),
        "000400000011C500"=>Color32::from_rgb(104,158,255),
        "000400000011C400"=>Color32::from_rgb(255,120,170),
        "01008F6008C5E000"=>Color32::from_rgb(171,116,255),
        "0100A3D008C5C000"=>Color32::from_rgb(238,102,105),
        "0400A3A01EE4C000"=>Color32::from_rgb(124,207,185),
        "00040000001B5000"=>Color32::from_rgb(255,154,80),
        "00040000001B5100"=>Color32::from_rgb(120,190,255),
        _=>LILAC,
    }
}
#[derive(Clone,Copy,PartialEq)]
enum Glyph{Play,Build,Home,Save,Mod,Wifi,Settings,Bell,ChevronDown,ChevronRight,Controller,Monitor,Sparkles,Folder,Import,User,Refresh,Box,Search,Close,Check}
fn arc_points(center:egui::Pos2,r:f32,start:f32,end:f32,n:usize)->Vec<egui::Pos2>{
    (0..=n).map(|i|{let a=(start+(end-start)*i as f32/n as f32).to_radians();center+egui::vec2(a.cos()*r,a.sin()*r)}).collect()
}
fn draw_glyph(p:&egui::Painter,center:egui::Pos2,size:f32,g:Glyph,color:Color32){
    let s=size;let w=(size*0.085).max(1.3);let stroke=egui::Stroke::new(w,color);let v=egui::vec2(0.,0.);
    match g{
        Glyph::Play=>{p.add(egui::Shape::convex_polygon(vec![center+egui::vec2(-s*0.28,-s*0.34),center+egui::vec2(s*0.36,0.),center+egui::vec2(-s*0.28,s*0.34)],color,egui::Stroke::NONE));}
        Glyph::Build|Glyph::Box=>{let a=center+egui::vec2(0.,-s*0.4);let b=center+egui::vec2(s*0.42,-s*0.16);let c=center+egui::vec2(0.,s*0.1);let d=center+egui::vec2(-s*0.42,-s*0.16);p.add(egui::Shape::closed_line(vec![a,b,c,d],stroke));p.line_segment([d,center+egui::vec2(-s*0.42,s*0.22)],stroke);p.line_segment([b,center+egui::vec2(s*0.42,s*0.22)],stroke);p.line_segment([center+egui::vec2(0.,s*0.1),center+egui::vec2(0.,s*0.46)],stroke);}
        Glyph::Home=>{p.add(egui::Shape::closed_line(vec![center+egui::vec2(-s*0.42,s*0.02),center+egui::vec2(0.,-s*0.38),center+egui::vec2(s*0.42,s*0.02)],stroke));p.add(egui::Shape::closed_line(vec![center+egui::vec2(-s*0.3,s*0.02),center+egui::vec2(-s*0.3,s*0.4),center+egui::vec2(s*0.3,s*0.4),center+egui::vec2(s*0.3,s*0.02)],stroke));}
        Glyph::Save=>{p.rect_stroke(egui::Rect::from_center_size(center,egui::vec2(s*0.68,s*0.68)),3.,stroke,egui::StrokeKind::Inside);p.rect_filled(egui::Rect::from_center_size(center+egui::vec2(0.,-s*0.12),egui::vec2(s*0.3,s*0.18)),1.,color);p.rect_stroke(egui::Rect::from_center_size(center+egui::vec2(0.,s*0.2),egui::vec2(s*0.36,s*0.14)),1.,stroke,egui::StrokeKind::Inside);}
        Glyph::Mod=>{for(x,y)in[(0.,-s*0.23),(s*0.2,s*0.14),(-s*0.2,s*0.14)]{p.circle_filled(center+egui::vec2(x,y),s*0.13,color);}p.line_segment([center+egui::vec2(0.,-s*0.1),center+egui::vec2(s*0.1,s*0.02)],stroke);p.line_segment([center+egui::vec2(0.,-s*0.1),center+egui::vec2(-s*0.1,s*0.02)],stroke);let _=v;}
        Glyph::Wifi=>{for r in [0.22,0.36,0.5]{p.add(egui::Shape::line(arc_points(center+egui::vec2(0.,s*0.28),s*r,225.,315.,10),stroke));}p.circle_filled(center+egui::vec2(0.,s*0.28),s*0.045,color);}
        Glyph::Settings=>{p.circle_stroke(center,s*0.25,stroke);p.circle_filled(center,s*0.08,color);for i in 0..8{let a=(i as f32*45.).to_radians();let d=egui::vec2(a.cos(),a.sin());p.line_segment([center+d*s*0.31,center+d*s*0.43],stroke);}}
        Glyph::Bell=>{p.add(egui::Shape::line(arc_points(center+egui::vec2(0.,s*0.04),s*0.3,200.,340.,12),stroke));p.line_segment([center+egui::vec2(-s*0.3,s*0.04),center+egui::vec2(-s*0.34,s*0.28)],stroke);p.line_segment([center+egui::vec2(s*0.3,s*0.04),center+egui::vec2(s*0.34,s*0.28)],stroke);p.line_segment([center+egui::vec2(-s*0.34,s*0.28),center+egui::vec2(s*0.34,s*0.28)],stroke);p.circle_filled(center+egui::vec2(0.,s*0.38),s*0.055,color);}
        Glyph::ChevronDown=>{p.line_segment([center+egui::vec2(-s*0.22,-s*0.1),center+egui::vec2(0.,s*0.13)],stroke);p.line_segment([center+egui::vec2(s*0.22,-s*0.1),center+egui::vec2(0.,s*0.13)],stroke);}
        Glyph::ChevronRight=>{p.line_segment([center+egui::vec2(-s*0.1,-s*0.22),center+egui::vec2(s*0.13,0.)],stroke);p.line_segment([center+egui::vec2(-s*0.1,s*0.22),center+egui::vec2(s*0.13,0.)],stroke);}
        Glyph::Controller=>{p.rect_stroke(egui::Rect::from_center_size(center,egui::vec2(s*0.76,s*0.42)),s*0.18,stroke,egui::StrokeKind::Inside);p.line_segment([center+egui::vec2(-s*0.22,-s*0.09),center+egui::vec2(-s*0.22,s*0.09)],stroke);p.line_segment([center+egui::vec2(-s*0.31,0.),center+egui::vec2(-s*0.13,0.)],stroke);p.circle_filled(center+egui::vec2(s*0.2,-s*0.05),s*0.05,color);p.circle_filled(center+egui::vec2(s*0.3,s*0.06),s*0.05,color);}
        Glyph::Monitor=>{p.rect_stroke(egui::Rect::from_center_size(center+egui::vec2(0.,-s*0.08),egui::vec2(s*0.76,s*0.48)),3.,stroke,egui::StrokeKind::Inside);p.line_segment([center+egui::vec2(0.,s*0.16),center+egui::vec2(0.,s*0.34)],stroke);p.line_segment([center+egui::vec2(-s*0.2,s*0.36),center+egui::vec2(s*0.2,s*0.36)],stroke);}
        Glyph::Sparkles=>{for d in [egui::vec2(0.,0.),egui::vec2(s*0.28,-s*0.24),egui::vec2(-s*0.28,s*0.15)]{p.line_segment([center+d-egui::vec2(s*0.1,0.),center+d+egui::vec2(s*0.1,0.)],stroke);p.line_segment([center+d-egui::vec2(0.,s*0.1),center+d+egui::vec2(0.,s*0.1)],stroke);}}
        Glyph::Folder=>{p.add(egui::Shape::closed_line(vec![center+egui::vec2(-s*0.38,-s*0.22),center+egui::vec2(-s*0.1,-s*0.22),center+egui::vec2(0.,-s*0.1),center+egui::vec2(s*0.38,-s*0.1),center+egui::vec2(s*0.38,s*0.28),center+egui::vec2(-s*0.38,s*0.28)],stroke));}
        Glyph::Import=>{p.line_segment([center+egui::vec2(0.,-s*0.3),center+egui::vec2(0.,s*0.14)],stroke);p.line_segment([center+egui::vec2(-s*0.2,-s*0.06),center+egui::vec2(0.,s*0.14)],stroke);p.line_segment([center+egui::vec2(s*0.2,-s*0.06),center+egui::vec2(0.,s*0.14)],stroke);p.add(egui::Shape::line(vec![center+egui::vec2(-s*0.38,s*0.42),center+egui::vec2(-s*0.38,s*0.25),center+egui::vec2(s*0.38,s*0.25),center+egui::vec2(s*0.38,s*0.42)],stroke));}
        Glyph::User=>{p.circle_stroke(center+egui::vec2(0.,-s*0.16),s*0.17,stroke);p.add(egui::Shape::line(arc_points(center+egui::vec2(0.,s*0.34),s*0.34,200.,340.,10),stroke));}
        Glyph::Refresh=>{p.add(egui::Shape::line(arc_points(center,s*0.3,40.,310.,14),stroke));p.add(egui::Shape::convex_polygon(vec![center+egui::vec2(s*0.3,-s*0.12),center+egui::vec2(s*0.46,-s*0.2),center+egui::vec2(s*0.23,-s*0.3)],color,egui::Stroke::NONE));}
        Glyph::Search=>{p.circle_stroke(center+egui::vec2(-s*0.06,-s*0.06),s*0.24,stroke);p.line_segment([center+egui::vec2(s*0.12,s*0.12),center+egui::vec2(s*0.34,s*0.34)],stroke);}
        Glyph::Close=>{p.line_segment([center+egui::vec2(-s*0.25,-s*0.25),center+egui::vec2(s*0.25,s*0.25)],stroke);p.line_segment([center+egui::vec2(s*0.25,-s*0.25),center+egui::vec2(-s*0.25,s*0.25)],stroke);}
        Glyph::Check=>{p.add(egui::Shape::line(vec![center+egui::vec2(-s*0.3,s*0.02),center+egui::vec2(-s*0.08,s*0.24),center+egui::vec2(s*0.34,-s*0.24)],stroke));}
    }
}
fn ui_glyph(ui:&mut egui::Ui,g:Glyph,size:f32,color:Color32)->egui::Response{
    let (rect,response)=ui.allocate_exact_size(egui::vec2(size,size),egui::Sense::hover());
    draw_glyph(ui.painter(),rect.center(),size*0.8,g,color);
    response
}
fn styled_button(ui:&mut egui::Ui,text:&str,accent:Color32,primary:bool)->egui::Response{
    let fill=if primary{accent}else{SURFACE};
    let fg=if primary{Color32::WHITE}else{TEXT};
    ui.add(egui::Button::new(RichText::new(text).size(14.).color(fg)).fill(fill).stroke(egui::Stroke::new(1.,if primary{accent}else{BORDER})).corner_radius(10.).min_size(egui::vec2(0.,38.)))
}
fn hero_button(ui:&mut egui::Ui,text:&str,g:Glyph,accent:Color32,primary:bool)->egui::Response{
    let fill=if primary{accent}else{Color32::from_rgba_unmultiplied(28,26,48,235)};
    let fg=if primary{Color32::WHITE}else{TEXT};
    let b=egui::Button::new(RichText::new(text).size(16.).strong().color(fg)).fill(fill).stroke(egui::Stroke::new(1.,if primary{accent.gamma_multiply(1.25)}else{BORDER})).corner_radius(12.).min_size(egui::vec2(if primary{170.}else{150.},44.));
    let response=ui.add(b);
    draw_glyph(ui.painter(),egui::pos2(response.rect.left()+20.,response.rect.center().y),17.,g,fg);
    if primary{let r=response.rect.expand(3.);ui.painter().rect_stroke(r,15.,egui::Stroke::new(4.,accent.gamma_multiply(0.12)),egui::StrokeKind::Outside);}
    response
}
fn card(ui:&mut egui::Ui,title:&str,g:Glyph,accent:Color32,body:impl FnOnce(&mut egui::Ui)){
    egui::Frame::new().fill(SURFACE).stroke(egui::Stroke::new(1.,BORDER)).corner_radius(14.).inner_margin(16.).show(ui,|ui|{
        ui.set_width(ui.available_width());
        ui.horizontal(|ui|{ui_glyph(ui,g,18.,accent);ui.label(RichText::new(title).size(16.).strong().color(TEXT));});
        ui.add_space(8.);
        body(ui);
    });
}
fn tab_button(ui:&mut egui::Ui,text:&str,g:Glyph,selected:bool,accent:Color32)->egui::Response{
    let (rect,response)=ui.allocate_exact_size(egui::vec2(24.+text.len() as f32*8.1,42.),egui::Sense::click());
    let t=ui.ctx().animate_bool_with_time(response.id,selected||response.hovered()||response.has_focus(),0.16);
    if t>0.01{ui.painter().rect_filled(rect,9.,Color32::from_rgba_unmultiplied(accent.r(),accent.g(),accent.b(),(28.*t) as u8));}
    if response.has_focus(){ui.painter().rect_stroke(rect,9.,egui::Stroke::new(1.,accent),egui::StrokeKind::Inside);}
    let color=if selected{accent}else if response.hovered(){TEXT}else{MUTED};
    draw_glyph(ui.painter(),egui::pos2(rect.left()+16.,rect.center().y),18.,g,color);
    ui.painter().text(egui::pos2(rect.left()+32.,rect.center().y),egui::Align2::LEFT_CENTER,text,egui::FontId::proportional(14.),color);
    if selected{ui.painter().rect_filled(egui::Rect::from_center_size(egui::pos2(rect.center().x,rect.bottom()-1.),egui::vec2(rect.width()*0.55,2.)),1.,accent);}
    response
}
fn switch_control(ui:&mut egui::Ui,value:&mut bool,accent:Color32)->egui::Response{
    let (rect,response)=ui.allocate_exact_size(egui::vec2(40.,22.),egui::Sense::click());
    let t=ui.ctx().animate_bool_with_time(response.id,*value,0.15);
    let track=Color32::from_rgb(51,46,74).lerp_to_gamma(accent,t);
    ui.painter().rect_filled(rect,11.,track);
    if response.has_focus(){ui.painter().rect_stroke(rect.expand(2.),13.,egui::Stroke::new(1.,accent),egui::StrokeKind::Outside);}
    let x=egui::lerp(rect.left()+11. ..=rect.right()-11.,t);
    ui.painter().circle_filled(egui::pos2(x,rect.center().y),8.,Color32::WHITE);
    if response.clicked(){*value=!*value;}
    response
}


fn mod_group(id:&str,name:&str)->&'static str{
    let text=format!("{id} {name}").to_lowercase();
    if text.contains("camera"){"Camera"}else if text.contains("online")||text.contains("presence")||text.contains("multiplayer"){"Online"}else if text.contains("trainer")||text.contains("cheat")||text.contains("gameplay"){"Gameplay"}else if text.contains("screen")||text.contains("texture")||text.contains("graphic")||text.contains("hd"){"Visuals"}else{"Other"}
}
fn file_name(path:&Path)->String{path.file_name().and_then(|n|n.to_str()).unwrap_or("save").to_owned()}
fn newest_file(dir:&Path)->Option<(PathBuf,std::time::SystemTime)>{
    fn walk(dir:&Path,depth:usize,best:&mut Option<(PathBuf,std::time::SystemTime)>){
        if depth>3{return;}
        let Ok(entries)=std::fs::read_dir(dir) else{return};
        for entry in entries.flatten(){let path=entry.path();let Ok(meta)=entry.metadata() else{continue};if meta.is_dir(){walk(&path,depth+1,best);}else if meta.is_file(){if let Ok(time)=meta.modified(){if best.as_ref().is_none_or(|(_,t)|time>*t){*best=Some((path,time));}}}}
    }
    let mut best=None;walk(dir,0,&mut best);best
}
fn relative_unix(seconds:u64)->String{
    let now=std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).unwrap_or_default().as_secs();
    relative_time(std::time::UNIX_EPOCH+std::time::Duration::from_secs(seconds.min(now)))
}
fn relative_time(time:std::time::SystemTime)->String{
    let secs=std::time::SystemTime::now().duration_since(time).unwrap_or_default().as_secs();
    if secs<60{"just now".into()}else if secs<3600{format!("{}m ago",secs/60)}else if secs<86400{format!("{}h ago",secs/3600)}else{format!("{}d ago",secs/86400)}
}

fn sidebar_action(ui:&mut egui::Ui,g:Glyph,label:&str,accent:Color32)->bool{
    let (rect,response)=ui.allocate_exact_size(egui::vec2(ui.available_width(),38.),egui::Sense::click());
    let t=ui.ctx().animate_bool_with_time(response.id,response.hovered(),0.15);
    if t>0.01||response.has_focus(){ui.painter().rect_filled(rect,9.,Color32::from_rgba_unmultiplied(accent.r(),accent.g(),accent.b(),(if response.has_focus(){52.}else{30.*t}) as u8));}
    if response.has_focus(){ui.painter().rect_stroke(rect,9.,egui::Stroke::new(1.,accent),egui::StrokeKind::Inside);}
    draw_glyph(ui.painter(),egui::pos2(rect.left()+17.,rect.center().y),16.,g,if response.hovered(){TEXT}else{MUTED});
    ui.painter().text(egui::pos2(rect.left()+32.,rect.center().y),egui::Align2::LEFT_CENTER,label,egui::FontId::proportional(12.),if response.hovered(){TEXT}else{MUTED});
    response.clicked()
}
fn library_card(ui: &mut egui::Ui, title: &nebby_core::library::LibraryTitle, imported: bool, selected: bool, art: Option<&egui::TextureHandle>) -> bool {
    let (rect, response) = ui.allocate_exact_size(egui::vec2(ui.available_width(), 52.), egui::Sense::click());
    let focus = ui.ctx().animate_bool_with_time(response.id, selected || response.hovered() || response.has_focus(), 0.16);
    let p = ui.painter();
    let bg = Color32::from_rgb(22+(21.*focus) as u8,22+(13.*focus) as u8,40+(36.*focus) as u8);
    p.rect_filled(rect, 8., bg);
    if selected || response.has_focus() { p.rect_stroke(rect,8.,egui::Stroke::new(1.,LILAC),egui::StrokeKind::Inside); }
    let center=egui::pos2(rect.left()+25.+2.*focus,rect.center().y);
    let thumb=egui::Rect::from_center_size(center,egui::vec2(38.,46.));
    p.rect_filled(thumb,5.,Color32::from_rgb(17,16,31));
    if let Some(art)=art {
        let wide=art.size_vec2().x>art.size_vec2().y*1.2;
        paint_art(p,art,thumb.shrink(1.),!wide);
    } else {p.circle_filled(center,11.,LILAC);p.circle_filled(center-egui::vec2(4.,3.),9.,bg);}
    p.rect_stroke(thumb,5.,egui::Stroke::new(1.,Color32::from_rgb(63,55,94)),egui::StrokeKind::Inside);
    let left=rect.left()+48.+2.*focus;
    p.with_clip_rect(rect).text(egui::pos2(left,rect.top()+8.),egui::Align2::LEFT_TOP,&title.name,egui::FontId::proportional(12.),Color32::WHITE);
    p.text(egui::pos2(left,rect.top()+29.),egui::Align2::LEFT_TOP,if imported {"Imported"} else {"Not imported"},egui::FontId::proportional(10.),if imported {Color32::from_rgb(124,207,185)} else {Color32::from_gray(165)});
    response.widget_info(|| egui::WidgetInfo::labeled(egui::WidgetType::Button, true, &title.name));
    response.clicked()
}
fn mod_card(ui: &mut egui::Ui, body: impl FnOnce(&mut egui::Ui)) {
    egui::Frame::group(ui.style()).fill(Color32::from_rgb(30,26,49)).corner_radius(10.).inner_margin(14.).show(ui, |ui| {
        ui.set_width(ui.available_width());
        body(ui);
    });
}
fn mod_heading(ui: &mut egui::Ui, name: &str, enabled: bool, available: bool) -> bool {
    ui.horizontal(|ui| {
        ui.label(RichText::new(name).size(17.).strong());
        ui.with_layout(egui::Layout::right_to_left(egui::Align::Center), |ui| {
            let id=ui.make_persistent_id("enabled");
            let t=ui.ctx().animate_bool_with_time(id,enabled,0.16);
            let fill=Color32::from_rgb(51+(43.*t) as u8,46+(21.*t) as u8,68+(88.*t) as u8);
            ui.add_enabled(available,egui::Button::new(if !available {"Unavailable"} else if enabled {"On"} else {"Off"}).fill(fill).corner_radius(16.).min_size(egui::vec2(88.,28.))).on_hover_text(format!("{} {name}",if enabled {"Disable"} else {"Enable"})).clicked()
        }).inner
    }).inner
}
fn avatar_texture(ctx:&egui::Context,bytes:&[u8])->Option<egui::TextureHandle>{
    let image=image::load_from_memory(bytes).ok()?.resize(256,256,image::imageops::FilterType::Lanczos3).to_rgba8();
    let size=[image.width() as usize,image.height() as usize];
    Some(ctx.load_texture(
        format!("nextendo-avatar-{}-{}",std::process::id(),std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).unwrap_or_default().as_nanos()),
        egui::ColorImage::from_rgba_unmultiplied(size,image.as_raw()),
        egui::TextureOptions::LINEAR,
    ))
}
fn brand_pixels()->Vec<u8>{
    if let Ok(image)=image::open(nebby_desktop::app_root().join("assets/nebby.png")){
        return image.resize_exact(128,128,image::imageops::FilterType::Lanczos3).to_rgba8().into_raw();
    }
    let mut rgba=vec![0;128*128*4];
    for y in 0..128{for x in 0..128{
        let dx=x as f32-64.;let dy=y as f32-64.;
        let moon=dx*dx+dy*dy<43.*43. && (dx+18.)*(dx+18.)+(dy+12.)*(dy+12.)>37.*37.;
        let star=[(20,24),(101,16),(110,105),(24,99)].iter().any(|(sx,sy)|((x as i32-sx).abs()<=1&&(y as i32-sy).abs()<=4)||((x as i32-sx).abs()<=4&&(y as i32-sy).abs()<=1));
        let color=if moon{[173,171,249,255]}else if star{[125,225,243,255]}else{[0,0,0,0]};
        rgba[(y*128+x)*4..(y*128+x)*4+4].copy_from_slice(&color);
    }}rgba
}
fn paint_art(p:&egui::Painter,art:&egui::TextureHandle,rect:egui::Rect,cover:bool){
    let size=art.size_vec2();
    let scale=if cover{(rect.width()/size.x).max(rect.height()/size.y)}else{(rect.width()/size.x).min(rect.height()/size.y)};
    let draw=egui::Rect::from_center_size(rect.center(),size*scale);
    p.with_clip_rect(rect).image(art.id(),draw,egui::Rect::from_min_max(egui::Pos2::ZERO,egui::pos2(1.,1.)),Color32::from_rgb(210,210,226));
}
fn cosmic_hero(ui:&mut egui::Ui,name:&str,subtitle:&str,art:Option<&egui::TextureHandle>){
    let (rect,_)=ui.allocate_exact_size(egui::vec2(ui.available_width(),200.),egui::Sense::hover());
    let p=ui.painter();
    p.rect_filled(rect,14.,Color32::from_rgb(17,23,51));
    if let Some(art)=art{
        paint_art(p,art,rect,true);
        let mut mesh=egui::Mesh::default();
        let left=rect.left();let right=rect.left()+rect.width()*0.72;
        mesh.colored_vertex(egui::pos2(left,rect.top()),Color32::from_rgba_unmultiplied(8,10,24,185));
        mesh.colored_vertex(egui::pos2(right,rect.top()),Color32::TRANSPARENT);
        mesh.colored_vertex(egui::pos2(left,rect.bottom()),Color32::from_rgba_unmultiplied(8,10,24,120));
        mesh.colored_vertex(egui::pos2(right,rect.bottom()),Color32::TRANSPARENT);
        mesh.add_triangle(0,1,2);mesh.add_triangle(2,1,3);
        p.add(egui::Shape::mesh(mesh));
    }
    let time = ui.input(|i| i.time) as f32;
    let running=ui.data(|d|d.get_temp::<bool>(egui::Id::new("nebby-game-running")).unwrap_or(false));
    if !running && ui.is_rect_visible(rect) && ui.rect_contains_pointer(rect) {
        ui.ctx().request_repaint_after(std::time::Duration::from_millis(100));
    }
    for i in 0..72{
        let x=rect.left()+(((i*137+23)%997)as f32/997.+time*(0.002+(i%3)as f32*0.001)).fract()*rect.width();
        let y=rect.top()+((i*67+11)%193)as f32/193.*rect.height();
        let bright = i%9==0;
        let alpha = if bright { (135.+45.*(time*1.8+i as f32).sin()) as u8 } else { 60 };
        p.with_clip_rect(rect).circle_filled(egui::pos2(x,y),if bright{1.5}else{0.7},Color32::from_rgba_unmultiplied(130,168,235,alpha));
    }
    if art.is_none() && rect.width()>540.{
        let center=egui::pos2(rect.right()-98.,rect.top()+92.);
        p.circle_filled(center,61.,Color32::from_rgb(159,180,242));
        p.circle_filled(center+egui::vec2(-19.,-12.),52.,Color32::from_rgb(17,23,51));
    }
    let left=rect.left()+24.;
    p.text(egui::pos2(left,rect.top()+57.),egui::Align2::LEFT_TOP,name,egui::FontId::proportional(if rect.width()>700.{42.}else{30.}),Color32::from_rgb(232,237,255));
    p.text(egui::pos2(left,rect.top()+121.),egui::Align2::LEFT_TOP,subtitle,egui::FontId::proportional(14.),Color32::from_rgb(135,213,230));
}
fn graphics_number(ui:&mut egui::Ui,label:&str,value:&mut u32,choices:&[(u32,&str)])->bool{
    let mut changed=false;
    ui.horizontal(|ui|{ui.label(label);egui::ComboBox::from_id_salt(label)
        .selected_text(choices.iter().find(|(n,_)|*n==*value).map(|(_,s)|*s).unwrap_or("Custom"))
        .show_ui(ui,|ui|{for(n,text)in choices{changed|=ui.selectable_value(value,*n,*text).changed();}});});changed
}
fn graphics_text(ui:&mut egui::Ui,label:&str,value:&mut String,choices:&[(&str,&str)])->bool{
    let mut changed=false;
    ui.horizontal(|ui|{ui.label(label);egui::ComboBox::from_id_salt(label)
        .selected_text(choices.iter().find(|(n,_)|*n==value.as_str()).map(|(_,s)|*s).unwrap_or("Custom"))
        .show_ui(ui,|ui|{for(n,text)in choices{changed|=ui.selectable_value(value,(*n).into(),*text).changed();}});});changed
}
fn switch_graphics_ui(ui:&mut egui::Ui,g:&mut nebby_desktop::pokev::Graphics)->bool{
    let mut changed=false;
    changed|=ui.checkbox(&mut g.fullscreen,"Start fullscreen").changed();
    changed|=graphics_text(ui,"Aspect ratio",&mut g.aspect,&[("original","16:9 (original)"),("unlocked","Fill window / ultrawide")]);
    changed|=ui.checkbox(&mut g.fps60,"60 FPS (Switch runtime dynamic timing)").changed();
    ui.small("60 FPS is the Switch runtime's dynamic mode, not a guarantee. The runtime owns the timeline patches.");
    changed|=graphics_text(ui,"Internal resolution",&mut g.resolution,&[("auto","Auto"),("25%","25%"),("50%","50%"),("75%","75%"),("match","Match display"),("dynamic","Dynamic"),("1x","1x · 1080p"),("1.5x","1.5x"),("2x","2x · 2160p"),("3x","3x"),("4x","4x")]);
    changed|=graphics_text(ui,"Upscaler",&mut g.upscaler,&[("auto","Auto"),("bilinear","Bilinear"),("fsr1","AMD FSR 1"),("xess","Intel XeSS")]);
    changed|=graphics_text(ui,"Anti-aliasing",&mut g.antialias,&[("off","Off"),("smaa","SMAA")]);
    changed|=ui.checkbox(&mut g.aniso16,"16x anisotropic filtering").changed();
    changed|=graphics_number(ui,"Shadow resolution",&mut g.shadow_resolution,&[(1,"1x (original)"),(2,"2x"),(3,"3x"),(4,"4x")]);
    changed|=graphics_number(ui,"Ambient occlusion",&mut g.ambient_occlusion,&[(0,"Off"),(1,"Low"),(2,"Medium"),(3,"High")]);
    changed|=graphics_number(ui,"Indirect light",&mut g.indirect_light,&[(0,"Off"),(1,"Low"),(2,"Medium"),(3,"High")]);
    ui.horizontal(|ui|{ui.label("Master volume");changed|=ui.add(egui::DragValue::new(&mut g.volume).speed(0.05).range(0.0..=2.0)).changed();});
    changed|=ui.checkbox(&mut g.reverb,"Reverb").changed();
    changed|=ui.checkbox(&mut g.show_fps,"Show FPS counter").changed();
    if ui.button("Reset graphics").clicked(){*g=Default::default();changed=true;}
    changed
}

struct Nebby {
    enhancements:enhancements::Enhancements,
    controllers:controllers::Controllers,
    desktop: Desktop,
    titles: Vec<Title>,
    mods: Vec<ModDescriptor>,
    config: Config,
    icon: egui::TextureHandle,
    artwork: std::collections::BTreeMap<String,egui::TextureHandle>,
    status: String,
    job: Option<(Child, String)>,
    job_title: Option<String>,
    build_progress: Option<build_progress::BuildProgress>,
    build_state_cache:Option<(String,std::time::Instant,nebby_core::library::BuildState)>,
    dirty: bool,
    library: nebby_core::library::Library,
    import_issues: std::collections::BTreeMap<String,String>,
    selected: String,
    log_open: bool,
    log_category: String,
    settings_open: bool,
    import_open: bool,
    import_path: String,
    switch_settings: nebby_desktop::switch::Settings,
    switch_import: Option<std::sync::mpsc::Receiver<Result<nebby_core::library::ImportedGame,String>>>,
    nextendo: nebby_desktop::nextendo::Manager,
    nextendo_avatar: Option<egui::TextureHandle>,
    nextendo_avatar_pid: u64,
    profile_open: bool,
    mods_open: bool,
    mod_search: String,
    enabled_only: bool,
    mod_category: String,
    profile_page: ProfilePage,
    nextendo_show_online: bool,
    nextendo_show_activity: bool,
    game_tab: GameTab,
    last_status: String,
    toasts: Vec<(String, f64)>,
    notifications_open: bool,
}
#[derive(Clone, Copy, PartialEq, Eq)]
enum GameTab { Overview, Saves, Mods, Online, Graphics, Controls }
#[derive(Clone, Copy, PartialEq, Eq)]
enum ProfilePage {
    Profile,
    Friends,
    AddFriend,
    Settings,
    FriendFunctions,
    Blocked,
    Social,
}
impl Nebby {
    fn new(cc: &eframe::CreationContext<'_>) -> Result<Self, String> {
        // The launcher uses dark custom panels; Windows' default light theme
        // must not replace their foreground/widget contrast after startup.
        cc.egui_ctx.set_theme(egui::ThemePreference::Dark);
        let mut v = egui::Visuals::dark();
        v.panel_fill = BG;
        v.window_fill = SURFACE;
        v.extreme_bg_color = BG;
        v.override_text_color = Some(TEXT);
        v.widgets.inactive.bg_fill = SURFACE;
        v.widgets.hovered.bg_fill = SURFACE_2;
        v.widgets.active.bg_fill = LILAC;
        v.selection.bg_fill = LILAC;
        v.window_stroke = egui::Stroke::new(1., BORDER);
        v.widgets.noninteractive.bg_stroke = egui::Stroke::new(1., BORDER);
        cc.egui_ctx.set_visuals(v);
        let mut style = (*cc.egui_ctx.style_of(egui::Theme::Dark)).clone();
        style.spacing.item_spacing = egui::vec2(10., 9.);
        style.spacing.button_padding = egui::vec2(14., 8.);
        style.visuals.widgets.inactive.corner_radius = 9.into();
        style.visuals.widgets.hovered.corner_radius = 9.into();
        style.visuals.widgets.active.corner_radius = 9.into();
        cc.egui_ctx.set_style_of(egui::Theme::Dark, style);
        let desktop = Desktop::new(default_root())?;
        let (mut titles, mods) = manifests()?;
        let config = if desktop.root.join("configs/settings.json").exists() {
            desktop.load()?
        } else {
            let c = Config::new(
                &titles[0],
                default_workspace(),
                desktop
                    .root
                    .join("profiles/alola/saves")
                    .to_string_lossy()
                    .into_owned(),
            );
            desktop.save(&c)?;
            c
        };
        let (library,import_issues)=desktop.resolve_titles_with_issues(&config,&mut titles)?;
        let import_status=import_issues.values().cloned().collect::<Vec<_>>().join("\n");
        let selected=config.title.clone();
        let image=brand_pixels();
        let size=[128,128];
        let icon = cc.egui_ctx.load_texture(
            "Nebby",
            egui::ColorImage::from_rgba_unmultiplied(size, &image),
            egui::TextureOptions::LINEAR,
        );
        let mut artwork=std::collections::BTreeMap::new();
        for title in nebby_core::library::catalog(){for kind in ["heroes","grids"]{for ext in ["png","jpg"]{
            let key=format!("{}-{kind}",title.title_id);
            if let Ok(image)=image::open(nebby_desktop::app_root().join("assets/steamgriddb").join(format!("{key}.{ext}"))){
                let image=if kind=="heroes"{image.resize(1920,620,image::imageops::FilterType::Lanczos3)}else{image.resize(600,900,image::imageops::FilterType::Lanczos3)};
                for dim in [false,true]{
                    let rgba=if dim{image.grayscale().to_rgba8()}else{image.to_rgba8()};
                    let name=if dim{format!("{key}-dim")}else{key.clone()};
                    let size=[rgba.width() as usize,rgba.height() as usize];
                    let texture=cc.egui_ctx.load_texture(&name,egui::ColorImage::from_rgba_unmultiplied(size,rgba.as_raw()),egui::TextureOptions::LINEAR);
                    artwork.insert(name,texture);
                }
                break;
            }
        }}}
        let switch_settings=std::fs::read(desktop.root.join("configs/switch.json")).ok().and_then(|bytes|serde_json::from_slice(&bytes).ok()).unwrap_or_default();
        let nextendo=nebby_desktop::nextendo::Manager::new(&desktop.root);
        let (nextendo_avatar,nextendo_avatar_pid)=nextendo.profile().map(|profile|(profile.avatar.as_ref().and_then(|bytes|avatar_texture(&cc.egui_ctx,bytes)),profile.pid)).unwrap_or((None,0));
        Ok(Self {
            enhancements:enhancements::Enhancements::default(),
            controllers:controllers::Controllers::new(),
            desktop,
            titles,
            mods,
            config,
            icon,
            artwork,
            status: import_status,
            job: None,
            job_title: None,
            build_progress: None,
            build_state_cache:None,
            dirty: false,
            library,
            import_issues,
            selected,
            log_open:false,
            log_category:"launch".into(),
            settings_open:false,
            import_open:false,
            import_path:String::new(),
            switch_settings,
            switch_import:None,
            nextendo,
            nextendo_avatar,
            nextendo_avatar_pid,
            profile_open:false,
            mods_open:false,
            mod_search:String::new(),
            enabled_only:false,
            mod_category:"All".into(),
            profile_page:ProfilePage::Profile,
            nextendo_show_online:true,
            nextendo_show_activity:true,
            game_tab:GameTab::Overview,
            last_status:String::new(),
            toasts:Vec::new(),
            notifications_open:false,
        })
    }
    fn title(&self) -> &Title {
        self.titles
            .iter()
            .find(|t| t.id == self.config.title)
            .unwrap_or(&self.titles[0])
    }
    fn poll_nextendo(&mut self,ctx:&egui::Context){
        self.nextendo.poll();
        let profile=self.nextendo.profile().cloned();
        if let Some(profile)=profile{
            if profile.pid!=self.nextendo_avatar_pid{
                self.nextendo_avatar_pid=profile.pid;
                self.nextendo_avatar=profile.avatar.as_ref().and_then(|bytes|avatar_texture(ctx,bytes));
                self.switch_settings.pokev.nextendo_account=profile.username.clone();
                self.switch_settings.pokev.nextendo_pid=profile.pid;
                if let Ok(bytes)=serde_json::to_vec_pretty(&self.switch_settings){
                    let _=std::fs::write(self.desktop.root.join("configs/switch.json"),bytes);
                }
            }
        }else if self.nextendo_avatar_pid!=0{
            self.nextendo_avatar_pid=0;
            self.nextendo_avatar=None;
        }
    }
    fn nextendo_button(&mut self,ui:&mut egui::Ui){
        if !self.nextendo.logged_in()||self.profile_open{return;}
        let profile=self.nextendo.profile().cloned();
        let avatar=self.nextendo_avatar.clone();
                let response=if let Some(avatar)=&avatar{
                    ui.add(egui::Image::new((avatar.id(),egui::vec2(44.,44.))).corner_radius(22.).sense(egui::Sense::click()))
                }else{
                    let (rect,response)=ui.allocate_exact_size(egui::vec2(44.,44.),egui::Sense::click());
                    let p=ui.painter();
                    p.circle_filled(rect.center(),22.,Color32::from_rgb(57,52,82));
                    p.circle_stroke(rect.center(),22.,egui::Stroke::new(1.5,LILAC));
                    let initial=profile.as_ref().and_then(|p|p.username.chars().next()).unwrap_or('N').to_uppercase().to_string();
                    p.text(rect.center(),egui::Align2::CENTER_CENTER,initial,egui::FontId::proportional(19.),Color32::WHITE);
                    response
                };
                if response.clicked(){self.profile_open=true;}
                response.on_hover_text(profile.as_ref().map(|p|format!("{} · Nextendo",p.username)).unwrap_or_else(||"Nextendo profile".into()));
    }
    fn open_mods(&mut self){
        self.mods_open=true;
        self.mod_search.clear();
        self.enabled_only=false;
    }
    fn mods_toolbar(&mut self,ui:&mut egui::Ui,is_switch:bool){
        let root=self.switch_settings.pokev.data_root();
        ui.horizontal_wrapped(|ui|{
            ui.add(egui::TextEdit::singleline(&mut self.mod_search).hint_text("Search mods…").desired_width(220.));
            ui.checkbox(&mut self.enabled_only,"Enabled only");
        });
        ui.horizontal_wrapped(|ui|{
            for category in ["All","Visuals","Camera","Gameplay","Online","Other"]{
                let selected=self.mod_category==category;
                if ui.add(egui::Button::new(category).fill(if selected{SURFACE_2}else{Color32::TRANSPARENT}).stroke(egui::Stroke::new(1.,if selected{LILAC}else{BORDER})).corner_radius(12.)).clicked(){self.mod_category=category.into();}
            }
        });
        ui.horizontal_wrapped(|ui|{
            if is_switch{
                if ui.button("Install mod").clicked(){if let Some(path)=picker(||rfd::FileDialog::new().add_filter("Mod archive",&["zip","7z","rar"]).pick_file()){match nebby_desktop::pokev::install_mod(&root,&path){Ok(name)=>self.status=format!("Installed mod {name}"),Err(e)=>self.status=e}}}
                if ui.button("Install folder").clicked(){if let Some(path)=picker(||rfd::FileDialog::new().pick_folder()){match nebby_desktop::pokev::install_mod(&root,&path){Ok(name)=>self.status=format!("Installed mod {name}"),Err(e)=>self.status=e}}}
                if ui.button("Open mods folder").clicked(){if let Err(e)=self.desktop.open_folder(&root.join("mods")){self.status=e;}}
                ui.small("RomFS visual mods only. Higher priority wins when two mods replace the same file.");
            }else{
                if ui.button("Import mod").clicked(){if let Some(path)=picker(||rfd::FileDialog::new().add_filter("Nebby mod",&["json"]).pick_file()){match self.desktop.install_mod(&path){Ok(m)=>{self.mods.retain(|old|old.id!=m.id);self.mods.push(m);self.status="Mod installed.".into();},Err(e)=>self.status=e}}}
                if ui.button("Open mods folder").clicked(){if let Err(e)=self.desktop.open_folder(&self.desktop.root.join("mods")){self.status=e;}}
                ui.small("Compatible mods are enabled per game. Conflicting mods turn off automatically.");
            }
        });
        ui.separator();
    }
    fn switch_mods(&mut self, ui: &mut egui::Ui) {
        self.mods_toolbar(ui,true);
        let root=self.switch_settings.pokev.data_root();
        let slot=if self.selected==nebby_desktop::pokev::TITLE_SCARLET { "scarlet" } else { "violet" };
        let mut action:Option<String>=None;
        let mods=nebby_desktop::pokev::list_mods(&root).unwrap_or_default();
        ui.small("Mods are shared between games. Higher entries take priority when two mods replace the same file.");
        let mut count=0;
        for(index,m)in mods.iter().enumerate(){
            let active=if slot=="scarlet" {m.scarlet} else {m.violet};
            if (self.enabled_only && !(m.enabled && active)) || (self.mod_category!="All"&&mod_group(&m.name,&m.name)!=self.mod_category) || !m.name.to_lowercase().contains(&self.mod_search.trim().to_lowercase()) {continue;}
            count+=1;
            ui.push_id(&m.name, |ui| mod_card(ui,|ui| {
                if mod_heading(ui,&m.name,m.enabled && active,m.enabled) {
                    if let Err(e)=pokev::set_mod_enabled(&root,&m.name,slot,!active){self.status=e;}
                }
                ui.small(format!("Priority {}   ·   {} files   ·   {}", index+1,m.files,if m.enabled {"Switch applies to this game"} else {"Disabled for both games"}));
                ui.collapsing("Library options",|ui|{
                    let mut on=m.enabled;
                    if ui.checkbox(&mut on,"Available to both games").changed(){if let Err(e)=pokev::set_mod_global(&root,&m.name,on){self.status=e;}}
                    ui.horizontal_wrapped(|ui|{
                        for (up,label,available) in [(true,"Move earlier",index>0),(false,"Move later",index+1<mods.len())] {
                            if ui.add_enabled(available,egui::Button::new(label)).clicked(){if let Err(e)=pokev::move_mod(&root,&m.name,up){self.status=e;}}
                        }
                        ui.menu_button("Remove…",|ui|{ui.label("Remove this mod from both games?");if ui.button("Confirm removal").clicked(){action=Some(m.name.clone());ui.close();}});
                    });
                });
            }));
        }
        if count==0 {ui.label(if mods.is_empty(){"No mods installed. Add a mod archive or folder to get started."}else{"No matching mods. Try All mods or clear your search."});}
        if let Some(name)=action{if let Err(e)=nebby_desktop::pokev::delete_mod(&root,&name){self.status=e;}else{self.status=format!("Removed mod {name}");}}
    }
    fn native_mods(&mut self, ui: &mut egui::Ui) {
        self.mods_toolbar(ui,false);
        let query=self.mod_search.trim().to_lowercase();
        let mut count=0;
        for m in &self.mods {
            if !m.titles.contains(&self.config.title) {
                continue;
            }
            let mut enabled =
                self.config.mods.get(&m.id).copied().unwrap_or(false);
            if (self.enabled_only && !enabled) || (self.mod_category!="All"&&mod_group(&m.id,&m.name)!=self.mod_category) || !format!("{} {}",m.name,m.description).to_lowercase().contains(&query) {continue;}
            count+=1;
            ui.push_id(&m.id,|ui| mod_card(ui,|ui| {
            let toggled=mod_heading(ui,&m.name,enabled,m.available);
            if toggled {
                enabled=!enabled;
                self.config.mods.insert(m.id.clone(), enabled);
                if enabled{
                    for other in &self.mods{
                        if other.id!=m.id&&(m.conflicts.contains(&other.id)||other.conflicts.contains(&m.id)){
                            self.config.mods.insert(other.id.clone(),false);
                        }
                    }
                }
                self.dirty = true;
            }
            ui.label(
                RichText::new(&m.description)
                    .size(11.)
                    .color(Color32::from_rgb(159, 153, 180)),
            );
            if enabled && [nebby_core::presence::MOD_ID,nebby_core::trainer::MOD_ID,"modern-camera"].contains(&m.id.as_str()) {ui.collapsing("Adjust settings",|ui| {
            if m.id==nebby_core::presence::MOD_ID && enabled {
                let key=nebby_core::modern_camera::profile_key(&self.config.title,&self.config.profile);
                let settings=self.config.presence.entry(key).or_default();
                let mut changed=false;
                ui.horizontal(|ui|{changed|=ui.radio_value(&mut settings.host,true,"Host").changed();changed|=ui.radio_value(&mut settings.host,false,"Join").changed();});
                if settings.host {changed|=ui.add(egui::DragValue::new(&mut settings.port).range(1..=65535).prefix("UDP port ")).changed();}
                else {ui.label("Host IP:port");changed|=ui.text_edit_singleline(&mut settings.peer).changed();}
                ui.label("Room (same on both PCs)");changed|=ui.text_edit_singleline(&mut settings.room).changed();
                ui.label("Both players must be in the same area. Movement, outfits and body animation sync; independent battles, NPCs and saves.");
                self.dirty|=changed;
            }
            if m.id==nebby_core::trainer::MOD_ID && enabled {
                let key=nebby_core::modern_camera::profile_key(&self.config.title,&self.config.profile);
                let settings=self.config.trainer.entry(key).or_default();
                let mut changed=false;
                changed|=ui.checkbox(&mut settings.free_camera,"Free camera").changed();
                changed|=ui.checkbox(&mut settings.infinite_hp,"Infinite player HP").changed();
                changed|=ui.add(egui::Slider::new(&mut settings.exp_multiplier,1..=100).text("EXP multiplier")).changed();
                if ui.small_button("10× EXP").clicked(){settings.exp_multiplier=10;changed=true;}
                changed|=ui.checkbox(&mut settings.walk_through_walls,"Walk through walls").changed();
                let mut replace=settings.model_override.is_some();
                if ui.checkbox(&mut replace,"Override player model").changed(){settings.model_override=replace.then_some(0);changed=true;}
                if let Some(model)=&mut settings.model_override {
                    changed|=ui.add(egui::DragValue::new(model).range(0..=9999).prefix("Model ID ")).changed();
                }
                if ui.small_button("Reset trainer").clicked(){*settings=Default::default();changed=true;}
                ui.label("Trainer settings are saved per game and profile. Apply next launch.");
                self.dirty|=changed;
            }
            if m.id=="modern-camera" && enabled {
                let key=nebby_core::modern_camera::profile_key(&self.config.title,&self.config.profile);
                let alpha=self.config.title=="000400000011C500";
                let defaults=nebby_core::modern_camera::Settings::for_title(&self.config.title);
                let settings=self.config.modern_camera.entry(key).or_insert(defaults);
                let mut changed=false;
                ui.add_enabled_ui(self.job.is_none(),|ui|{
                    for (label,value,min,max) in [
                        ("Mouse sensitivity",&mut settings.mouse_sensitivity,0.05,5.),
                        ("Controller sensitivity",&mut settings.controller_sensitivity,0.05,5.),
                        ("Distance",&mut settings.distance,80.,1200.),
                        ("Height",&mut settings.height,-100.,300.),
                        ("FOV",&mut settings.fov_degrees,25.,85.),
                        ("Smoothing",&mut settings.smoothing,0.,0.5)] {
                        changed|=ui.add_enabled(!alpha||label!="FOV",egui::Slider::new(value,min..=max).text(label)).changed();
                    }
                    changed|=ui.checkbox(&mut settings.invert_x,"Invert X").changed();
                    changed|=ui.checkbox(&mut settings.invert_y,"Invert Y").changed();
                    changed|=ui.checkbox(&mut settings.camera_relative,"Camera-relative movement").changed();
                    changed|=ui.checkbox(&mut settings.collision,if alpha{"Ground clipping guard"}else{"Camera collision"}).changed();
                    if alpha{ui.label("Alpha: retail FOV. Ground guard uses the player's local height; walls and uneven terrain are not covered. Recenter restores the retail viewing direction.");}
                    egui::ComboBox::from_id_salt("modern-camera-recenter").selected_text(format!("Recenter: {} / R3",settings.recenter_key)).show_ui(ui,|ui|{
                        for key in ["R","T","F","Space","F7","F8"] {changed|=ui.selectable_value(&mut settings.recenter_key,key.into(),key).changed();}
                    });
                    ui.label("Changes apply next launch.");
                });
                self.dirty|=changed;
            }
            });}
            }));
        }
        if count==0 {ui.label("No matching mods. Try All mods or clear your search.");}
    }
    fn save_dirty(&mut self) {
        if self.dirty {
            self.build_state_cache = None;
            match self.desktop.save(&self.config) {
                Ok(()) => self.dirty = false,
                Err(e) => self.status = format!("Settings not saved: {e}"),
            }
        }
    }

    fn topbar_account(&mut self, ui:&mut egui::Ui, accent:Color32){
        if self.nextendo.logged_in() {
            let profile=self.nextendo.profile().cloned();
            let avatar=self.nextendo_avatar.clone();
            let (rect,response)=ui.allocate_exact_size(egui::vec2(198.,44.),egui::Sense::click());
            let p=ui.painter();p.rect_filled(rect,12.,SURFACE);p.rect_stroke(rect,12.,egui::Stroke::new(1.,BORDER),egui::StrokeKind::Inside);
            let av=egui::Rect::from_center_size(egui::pos2(rect.left()+24.,rect.center().y),egui::vec2(30.,30.));
            if let Some(avatar)=&avatar{p.image(avatar.id(),av,egui::Rect::from_min_max(egui::Pos2::ZERO,egui::pos2(1.,1.)),Color32::WHITE);p.circle_stroke(av.center(),15.,egui::Stroke::new(1.5,accent));}
            else{p.circle_filled(av.center(),15.,accent);let initial=profile.as_ref().and_then(|p|p.username.chars().next()).unwrap_or('N').to_uppercase().to_string();p.text(av.center(),egui::Align2::CENTER_CENTER,initial,egui::FontId::proportional(14.),Color32::WHITE);}
            let name=profile.as_ref().map(|p|p.username.clone()).unwrap_or_else(||"Nextendo".into());
            p.text(egui::pos2(rect.left()+46.,rect.top()+7.),egui::Align2::LEFT_TOP,&name,egui::FontId::proportional(13.),TEXT);
            p.circle_filled(egui::pos2(rect.left()+49.,rect.top()+29.),3.,if profile.as_ref().is_some_and(|p|p.online){SUCCESS}else{MUTED});
            p.text(egui::pos2(rect.left()+56.,rect.top()+22.),egui::Align2::LEFT_TOP,if profile.as_ref().is_some_and(|p|p.online){"Online"}else{"Offline"},egui::FontId::proportional(11.),MUTED);
            draw_glyph(p,egui::pos2(rect.right()-18.,rect.center().y),14.,Glyph::ChevronDown,MUTED);
            if response.clicked(){self.profile_open=true;}
        } else if styled_button(ui,"Sign in to Nextendo",accent,false).clicked(){
            if let Err(e)=self.nextendo.begin(){self.status=e;}
        }
    }
    fn game_topbar(&mut self,ui:&mut egui::Ui,selected:&nebby_core::library::LibraryTitle,accent:Color32,is_switch:bool){
        ui.horizontal(|ui|{
            ui.label(RichText::new("Library").size(13.).color(MUTED));
            ui_glyph(ui,Glyph::ChevronRight,14.,MUTED);
            ui.label(RichText::new(&selected.name).size(14.).strong().color(TEXT));
            ui.with_layout(egui::Layout::right_to_left(egui::Align::Center),|ui|{
                self.topbar_account(ui,accent);
                let (rect,response)=ui.allocate_exact_size(egui::vec2(38.,38.),egui::Sense::click());
                let hover=ui.ctx().animate_bool_with_time(response.id,response.hovered(),0.15);
                if hover>0.01{ui.painter().rect_filled(rect,10.,SURFACE);}
                draw_glyph(ui.painter(),rect.center(),18.,Glyph::Bell,if response.hovered(){TEXT}else{MUTED});
                let outdated=if is_switch{!self.switch_settings.pokev.prepared()}else{matches!(self.cached_build_state(),nebby_core::library::BuildState::Outdated|nebby_core::library::BuildState::NeedsBuild)};
                if outdated{ui.painter().circle_filled(egui::pos2(rect.right()-9.,rect.top()+9.),4.,accent);}
                if response.clicked(){self.notifications_open=!self.notifications_open;}
            });
        });
        ui.add_space(2.);
    }
    fn game_hero(&mut self,ui:&mut egui::Ui,selected:&nebby_core::library::LibraryTitle,accent:Color32,is_switch:bool,imported:bool,prepared:bool,idle:bool){
        let width=ui.available_width();
        let height=(width*0.30).clamp(250.,380.);
        let (rect,_)=ui.allocate_exact_size(egui::vec2(width,height),egui::Sense::hover());
        let p=ui.painter();p.rect_filled(rect,18.,BG_2);
        let art=self.artwork.get(&format!("{}-heroes{}",selected.title_id,if imported{""}else{"-dim"}));
        if let Some(art)=art{
            paint_art(p,art,rect,true);
            let mut mesh=egui::Mesh::default();
            let mid=rect.left()+rect.width()*0.64;
            mesh.colored_vertex(egui::pos2(rect.left(),rect.top()),Color32::from_rgba_unmultiplied(13,12,28,225));
            mesh.colored_vertex(egui::pos2(mid,rect.top()),Color32::TRANSPARENT);
            mesh.colored_vertex(egui::pos2(rect.left(),rect.bottom()),Color32::from_rgba_unmultiplied(13,12,28,235));
            mesh.colored_vertex(egui::pos2(mid,rect.bottom()),Color32::from_rgba_unmultiplied(13,12,28,80));
            mesh.add_triangle(0,1,2);mesh.add_triangle(2,1,3);p.add(egui::Shape::mesh(mesh));
        }
        p.rect_stroke(rect,18.,egui::Stroke::new(1.,BORDER),egui::StrokeKind::Inside);
        let left=rect.left()+30.;
        p.text(egui::pos2(left,rect.top()+height*0.30),egui::Align2::LEFT_CENTER,&selected.name,egui::FontId::proportional((height*0.15).clamp(30.,50.)),Color32::WHITE);
        let meta=if is_switch{"Nintendo Switch · 4.0.0".to_owned()}else{format!("{} · {}",selected.name,self.title().revision)};
        p.text(egui::pos2(left,rect.top()+height*0.44),egui::Align2::LEFT_CENTER,&meta,egui::FontId::proportional(13.),Color32::from_rgb(185,178,215));
        let badge=egui::Rect::from_min_size(egui::pos2(left,rect.top()+height*0.49),egui::vec2(126.,24.));
        p.rect_filled(badge,12.,Color32::from_rgba_unmultiplied(accent.r(),accent.g(),accent.b(),45));
        p.rect_stroke(badge,12.,egui::Stroke::new(1.,accent.gamma_multiply(0.55)),egui::StrokeKind::Inside);
        p.text(badge.center(),egui::Align2::CENTER_CENTER,if is_switch{"Switch runtime"}else{"Native runtime"},egui::FontId::proportional(11.),accent);
        let btn_rect=egui::Rect::from_min_size(egui::pos2(left,rect.bottom()-66.),egui::vec2(rect.width()-60.,46.));
        let mut child=ui.new_child(egui::UiBuilder::new().max_rect(btn_rect).layout(egui::Layout::left_to_right(egui::Align::Center)));
        child.spacing_mut().item_spacing.x=10.;
        if is_switch{
            if prepared{
                if self.switch_settings.pokev.online_enabled{
                    if self.nextendo.logged_in(){
                        if child.add_enabled_ui(idle,|ui|hero_button(ui,"Play online",Glyph::Wifi,accent,true)).inner.clicked(){self.start_switch(true);}
                    }else if hero_button(&mut child,"Sign in",Glyph::User,accent,true).clicked(){if let Err(e)=self.nextendo.begin(){self.status=e;}}
                }else if child.add_enabled_ui(idle,|ui|hero_button(ui,"Play",Glyph::Play,accent,true)).inner.clicked(){self.start_switch(false);}
            }else{
                let can=idle&&!self.switch_settings.pokev.game.trim().is_empty();
                if child.add_enabled_ui(can,|ui|hero_button(ui,"Prepare game",Glyph::Build,accent,true)).inner.clicked(){self.start_switch_prepare();}
            }
            if hero_button(&mut child,"Game files",Glyph::Folder,accent,false).clicked(){self.game_tab=GameTab::Overview;}
        }else if imported{
            let state=self.cached_build_state();let ready=state==nebby_core::library::BuildState::Ready;
            if child.add_enabled_ui(idle&&ready,|ui|hero_button(ui,"Play",Glyph::Play,accent,true)).inner.clicked(){self.start(false);}
            if child.add_enabled_ui(idle,|ui|hero_button(ui,"Build / Update",Glyph::Build,accent,false)).inner.clicked(){self.start(true);}
        }else if hero_button(&mut child,"Import game",Glyph::Import,accent,true).clicked(){self.import_game();}
        if hero_button(&mut child,"More",Glyph::ChevronDown,accent,false).clicked(){self.settings_open=true;}
    }
    fn game_tabs(&mut self,ui:&mut egui::Ui,accent:Color32,is_switch:bool){
        let tabs=[(GameTab::Overview,"Overview",Glyph::Home),(GameTab::Saves,"Saves",Glyph::Save),(GameTab::Mods,"Mods",Glyph::Mod),(GameTab::Online,"Online",Glyph::Wifi),(GameTab::Graphics,"Graphics",Glyph::Monitor),(GameTab::Controls,"Controls",Glyph::Controller)];
        if ui.ctx().memory(|m|m.focused().is_none()){
            let visible:Vec<GameTab>=tabs.iter().filter(|(t,_,_)|!is_switch||*t!=GameTab::Controls).map(|(t,_,_)|*t).collect();
            if let Some(index)=visible.iter().position(|t|*t==self.game_tab){
                let next=if ui.input(|i|i.key_pressed(egui::Key::ArrowRight)){Some((index+1)%visible.len())}else if ui.input(|i|i.key_pressed(egui::Key::ArrowLeft)){Some((index+visible.len()-1)%visible.len())}else{None};
                if let Some(next)=next{self.game_tab=visible[next];}
            }
        }
        ui.horizontal_wrapped(|ui|{
            ui.spacing_mut().item_spacing.x=4.;
            for(tab,label,glyph)in tabs{
                if is_switch&&tab==GameTab::Controls{continue;}
                if tab_button(ui,label,glyph,self.game_tab==tab,accent).clicked(){self.game_tab=tab;}
            }
        });
    }
    fn game_status(&mut self,ui:&mut egui::Ui,selected:&nebby_core::library::LibraryTitle,accent:Color32,is_switch:bool,prepared:bool){
        egui::Frame::new().fill(SURFACE).stroke(egui::Stroke::new(1.,BORDER)).corner_radius(12.).inner_margin(egui::Margin::symmetric(14,9)).show(ui,|ui|{
            ui.set_width(ui.available_width());
            ui.horizontal(|ui|{
                ui_glyph(ui,Glyph::Build,16.,accent);
                let runtime=if is_switch{"Runtime: Nintendo Switch"}else{"Runtime: Native"};
                ui.label(RichText::new(runtime).size(12.).color(MUTED));
                ui.separator();
                let(state,color)=if is_switch{if prepared{("Prepared",SUCCESS)}else{("Not prepared",GOLD)}}else{let s=self.cached_build_state();(s.label(),if s==nebby_core::library::BuildState::Ready{SUCCESS}else{GOLD})};
                ui_glyph(ui,Glyph::Check,15.,color);
                ui.label(RichText::new(format!("Build: {state}")).size(12.).color(color));
                ui.with_layout(egui::Layout::right_to_left(egui::Align::Center),|ui|{
                    if self.job.is_some(){
                        let t=ui.input(|i|i.time) as f32;let pulse=1.0+0.08*(t*4.).sin();let size=24.*pulse;
                        ui.add(egui::Image::new((self.icon.id(),egui::vec2(size,size))));
                        ui.label(RichText::new("Working…").size(12.).color(accent));
                        ui.ctx().request_repaint_after(std::time::Duration::from_millis(33));
                    }else if ui.add(egui::Button::new("Check updates").fill(SURFACE_2).stroke(egui::Stroke::new(1.,BORDER)).corner_radius(9.)).clicked(){
                        self.build_state_cache=None;self.status="Build state refreshed.".into();
                    }
                });
            });
            if let Some(progress)=self.build_progress.as_ref().filter(|_|self.job_title.as_deref()==Some(selected.title_id.as_str())){
                ui.add_space(6.);
                ui.add(egui::ProgressBar::new(progress.fraction()).animate(true).text(format!("{} · {:.0}%",progress.label,progress.fraction()*100.)));
                ui.horizontal(|ui|{ui.small(progress.timing());if ui.button("View log").clicked(){self.log_open=true;}});
            }
        });
    }
    fn overview_tab(&mut self,ui:&mut egui::Ui,selected:&nebby_core::library::LibraryTitle,accent:Color32,is_switch:bool,prepared:bool){
        if is_switch&&!prepared{
            self.pokev_setup_card(ui,selected,accent);
            ui.add_space(10.);
        }
        let cols=if ui.available_width()>1100.{4}else if ui.available_width()>700.{2}else{1};
        if cols==4{
            ui.columns(4,|c|{self.recent_save_card(&mut c[0],selected,accent,is_switch);self.enhancements_card(&mut c[1],selected,accent,is_switch);self.graphics_card(&mut c[2],accent,is_switch);self.nextendo_card(&mut c[3],accent,is_switch);});
        }else if cols==2{
            ui.columns(2,|c|{self.recent_save_card(&mut c[0],selected,accent,is_switch);self.enhancements_card(&mut c[1],selected,accent,is_switch);});
            ui.add_space(10.);
            ui.columns(2,|c|{self.graphics_card(&mut c[0],accent,is_switch);self.nextendo_card(&mut c[1],accent,is_switch);});
        }else{
            self.recent_save_card(ui,selected,accent,is_switch);ui.add_space(10.);self.enhancements_card(ui,selected,accent,is_switch);ui.add_space(10.);self.graphics_card(ui,accent,is_switch);ui.add_space(10.);self.nextendo_card(ui,accent,is_switch);
        }
    }
    fn recent_save_card(&mut self,ui:&mut egui::Ui,selected:&nebby_core::library::LibraryTitle,accent:Color32,is_switch:bool){
        card(ui,"Recent Save",Glyph::Save,accent,|ui|{
            let dir=if is_switch{nebby_desktop::pokev::save_dir(&self.switch_settings.pokev.data_root(),if selected.title_id==nebby_desktop::pokev::TITLE_SCARLET{"scarlet"}else{"violet"})}else{PathBuf::from(&self.config.save_root)};
            let newest=newest_file(&dir);
            let (rect,_)=ui.allocate_exact_size(egui::vec2(ui.available_width(),92.),egui::Sense::hover());
            let p=ui.painter();p.rect_filled(rect,9.,SURFACE_2);
            if let Some(art)=self.artwork.get(&format!("{}-grids",selected.title_id)){paint_art(p,art,rect,true);p.rect_filled(rect,9.,Color32::from_rgba_unmultiplied(10,10,22,150));}
            p.text(rect.center(),egui::Align2::CENTER_CENTER,if newest.is_some(){"Save data"}else{"No save yet"},egui::FontId::proportional(14.),Color32::WHITE);
            ui.add_space(8.);
            if let Some((path,time))=newest{ui.label(RichText::new(file_name(&path)).size(12.).color(TEXT));ui.small(format!("Modified {}",relative_time(time)));}
            if let Some(played)=self.library.games.get(&selected.title_id).and_then(|g|g.last_played){ui.small(format!("Last played {}",relative_unix(played)));}
            ui.small(dir.display().to_string());
            if ui.button("Open save folder").clicked(){if let Err(e)=self.desktop.open_folder(&dir){self.status=e;}}
        });
    }
    fn enhancements_card(&mut self,ui:&mut egui::Ui,selected:&nebby_core::library::LibraryTitle,accent:Color32,is_switch:bool){
        card(ui,"Enhancements",Glyph::Sparkles,accent,|ui|{
            if is_switch{
                let root=self.switch_settings.pokev.data_root();let slot=if selected.title_id==nebby_desktop::pokev::TITLE_SCARLET{"scarlet"}else{"violet"};
                let mods=nebby_desktop::pokev::list_mods(&root).unwrap_or_default();
                if mods.is_empty(){ui.label(RichText::new("No mods installed.").size(12.).color(MUTED));}
                for m in mods.iter().take(2){let mut on=m.enabled;ui.horizontal(|ui|{ui.vertical(|ui|{ui.label(RichText::new(&m.name).size(12.).color(TEXT));ui.small(format!("{} files",m.files));});ui.with_layout(egui::Layout::right_to_left(egui::Align::Center),|ui|{if switch_control(ui,&mut on,accent).clicked(){if let Err(e)=nebby_desktop::pokev::set_mod_global(&root,&m.name,on){self.status=e;}}});});}
                let mut _slot=slot;
            }else{
                let mods=self.mods.iter().filter(|m|m.titles.contains(&selected.title_id)).take(2).cloned().collect::<Vec<_>>();
                if mods.is_empty(){ui.label(RichText::new("No enhancements installed.").size(12.).color(MUTED));}
                for m in mods{let mut on=self.config.mods.get(&m.id).copied().unwrap_or(false);let before=on;ui.horizontal(|ui|{ui.vertical(|ui|{ui.label(RichText::new(&m.name).size(12.).color(TEXT));ui.small(&m.description);});ui.with_layout(egui::Layout::right_to_left(egui::Align::Center),|ui|{switch_control(ui,&mut on,accent);});});if on!=before{self.config.mods.insert(m.id.clone(),on);if on{for other in &self.mods{if other.id!=m.id&&(m.conflicts.contains(&other.id)||other.conflicts.contains(&m.id)){self.config.mods.insert(other.id.clone(),false);}}}self.dirty=true;}}
            }
            ui.add_space(4.);
            if ui.button("Manage mods").clicked(){self.game_tab=GameTab::Mods;}
        });
    }
    fn graphics_card(&mut self,ui:&mut egui::Ui,accent:Color32,is_switch:bool){
        card(ui,"Graphics & Display",Glyph::Monitor,accent,|ui|{
            if is_switch{
                let mut g=self.switch_settings.pokev.graphics();
                ui.label(RichText::new("Render resolution").size(11.).color(MUTED));
                egui::ComboBox::from_id_salt("overview-switch-resolution").selected_text(&g.resolution).show_ui(ui,|ui|{for v in ["auto","1x","1.5x","2x","3x","4x"]{ui.selectable_value(&mut g.resolution,v.into(),v);}});
                let mut on=g.fps60;if switch_control(ui,&mut on,accent).clicked(){g.fps60=on;}
                ui.label(RichText::new("60 FPS").size(11.).color(MUTED));
                if g!=self.switch_settings.pokev.graphics(){let _=g.save(&self.switch_settings.pokev.data_root());}
            }else{
                egui::ComboBox::from_id_salt("overview-render-scale").selected_text(format!("{}× native",self.config.graphics.render_scale)).show_ui(ui,|ui|{for n in 1..=6{if ui.selectable_value(&mut self.config.graphics.render_scale,n,format!("{n}× native")).changed(){self.dirty=true;}}});
                egui::ComboBox::from_id_salt("overview-window").selected_text(format!("{}×{}",self.config.graphics.window_width,self.config.graphics.window_height)).show_ui(ui,|ui|{for(w,h)in[(960,540),(1280,720),(1600,900),(1920,1080),(2560,1080),(3440,1440)]{let sel=self.config.graphics.window_width==w&&self.config.graphics.window_height==h;if ui.selectable_label(sel,format!("{w}×{h}")).clicked(){self.config.graphics.window_width=w;self.config.graphics.window_height=h;self.dirty=true;}}});
                ui.small("Saved per game. Applies on next launch.");
            }
            if ui.button("Open graphics").clicked(){self.game_tab=GameTab::Graphics;}
        });
    }
    fn nextendo_card(&mut self,ui:&mut egui::Ui,accent:Color32,is_switch:bool){
        card(ui,"Nextendo",Glyph::User,accent,|ui|{
            if self.nextendo.logged_in(){
                let profile=self.nextendo.profile().cloned();
                let avatar=self.nextendo_avatar.clone();
                ui.horizontal(|ui|{if let Some(avatar)=&avatar{ui.add(egui::Image::new((avatar.id(),egui::vec2(40.,40.))).corner_radius(20.));}else{ui_glyph(ui,Glyph::User,26.,accent);}ui.vertical(|ui|{ui.label(RichText::new(profile.as_ref().map(|p|p.username.clone()).unwrap_or_else(||"Nextendo".into())).size(14.).strong());ui.small(if profile.as_ref().is_some_and(|p|p.online){"Online"}else{"Offline"});});});
                if let Some(p)=&profile{if !p.friends.is_empty(){ui.small(format!("{} friends",p.friends.len()));}}
                if ui.button("View profile").clicked(){self.profile_open=true;}
            }else{
                ui.label(RichText::new("Sign in to see friends, presence and online play.").size(12.).color(MUTED));
                if ui.button("Sign in").clicked(){if let Err(e)=self.nextendo.begin(){self.status=e;}}
            }
            if is_switch&&ui.button("Open online settings").clicked(){self.game_tab=GameTab::Online;}
        });
    }
    fn pokev_setup_card(&mut self,ui:&mut egui::Ui,_selected:&nebby_core::library::LibraryTitle,accent:Color32){
        card(ui,"Set up this game",Glyph::Folder,accent,|ui|{
            ui.label(RichText::new("Choose your own 4.0.0 game file or extracted folder. Everything is prepared locally.").size(12.).color(MUTED));
            ui.horizontal_wrapped(|ui|{
                if ui.button("Choose game file…").clicked(){if let Some(path)=picker(||rfd::FileDialog::new().pick_file()){self.switch_settings.pokev.game=path.to_string_lossy().into_owned();let _=self.switch_settings.pokev.write_files();}}
                if ui.button("Choose extracted folder…").clicked(){if let Some(path)=picker(||rfd::FileDialog::new().pick_folder()){self.switch_settings.pokev.game=path.to_string_lossy().into_owned();let _=self.switch_settings.pokev.write_files();}}
            });
            if self.switch_settings.pokev.game.trim().is_empty(){ui.small("No game file selected yet.");}else{ui.small(file_name(std::path::Path::new(&self.switch_settings.pokev.game)));}
            ui.add_space(6.);
            let can=self.job.is_none()&&!self.switch_settings.pokev.game.trim().is_empty();
            if ui.add_enabled(can,egui::Button::new("Prepare game").fill(accent).corner_radius(9.)).clicked(){self.start_switch_prepare();}
            ui.collapsing("Advanced game files",|ui|{
                ui.small("Only needed for updates, DLC or encrypted files that require keys.");
                for(label,value)in[("Data folder",&mut self.switch_settings.pokev.data_root),("Update",&mut self.switch_settings.pokev.update),("DLC 1",&mut self.switch_settings.pokev.dlc1),("DLC 2",&mut self.switch_settings.pokev.dlc2),("prod.keys",&mut self.switch_settings.pokev.keys),("title.keys",&mut self.switch_settings.pokev.title_keys)]{ui.label(label);ui.add(egui::TextEdit::singleline(value).desired_width(f32::INFINITY));}
            });
        });
    }
    fn saves_tab(&mut self,ui:&mut egui::Ui,selected:&nebby_core::library::LibraryTitle,accent:Color32,is_switch:bool){
        card(ui,"Saves",Glyph::Save,accent,|ui|{
            if is_switch{
                let root=self.switch_settings.pokev.data_root();let slot=if selected.title_id==nebby_desktop::pokev::TITLE_SCARLET{"scarlet"}else{"violet"};let dir=nebby_desktop::pokev::save_dir(&root,slot);
                if let Some((path,time))=newest_file(&dir){ui.label(RichText::new(file_name(&path)).size(13.).color(TEXT));ui.small(format!("Modified {}",relative_time(time)));}
                ui.small(dir.display().to_string());
                ui.horizontal_wrapped(|ui|{
                    if ui.button("Back up save").clicked(){match nebby_desktop::pokev::backup_save(&root,slot){Ok(path)=>self.status=format!("Backup created at {}",path.display()),Err(e)=>self.status=e}}
                    if ui.button("Import save").clicked(){if let Some(path)=picker(||rfd::FileDialog::new().pick_folder()){match nebby_desktop::pokev::import_save(&root,slot,&path){Ok(())=>self.status="Save imported; previous save backed up.".into(),Err(e)=>self.status=e}}}
                    if ui.button("Open folder").clicked(){if let Err(e)=self.desktop.open_folder(&dir){self.status=e;}}
                });
                let backups=nebby_desktop::pokev::list_backups(&root,slot);ui.separator();ui.label("Backups");if backups.is_empty(){ui.small("No backups yet.");}for backup in backups.iter().take(8){ui.horizontal(|ui|{ui.label(file_name(backup));if ui.button("Restore").clicked(){match nebby_desktop::pokev::restore_save(&root,slot,backup){Ok(())=>self.status="Backup restored.".into(),Err(e)=>self.status=e}}});}
            }else{
                let dir=PathBuf::from(&self.config.save_root);
                if let Some((path,time))=newest_file(&dir){ui.label(RichText::new(file_name(&path)).size(13.).color(TEXT));ui.small(format!("Modified {}",relative_time(time)));}else{ui.small("No save files found yet.");}
                ui.small(dir.display().to_string());
                if ui.button("Open save folder").clicked(){if let Err(e)=self.desktop.open_folder(&dir){self.status=e;}}
            }
        });
    }
    fn online_tab(&mut self,ui:&mut egui::Ui,accent:Color32,is_switch:bool){
        card(ui,"Nextendo",Glyph::Wifi,accent,|ui|{
            if self.nextendo.logged_in(){
                let profile=self.nextendo.profile().cloned();
                if let Some(p)=&profile{ui.heading(&p.username);ui.small(format!("Nextendo ID · {}",p.pid));ui.small(if p.online{"Online"}else{"Offline"});if !p.friends.is_empty(){ui.separator();ui.label("Friends online");for f in p.friends.iter().filter(|f|f.online){ui.label(format!("{} · {}",f.name,f.status));}}}
                ui.horizontal_wrapped(|ui|{if ui.button("Open profile").clicked(){self.profile_open=true;}if ui.button("Sign out").clicked(){self.nextendo.sign_out();}});
            }else{ui.label("Sign in to see friends, presence and online play.");if ui.button("Sign in").clicked(){if let Err(e)=self.nextendo.begin(){self.status=e;}}if !self.nextendo.status.is_empty(){ui.small(&self.nextendo.status);}}
            if is_switch{let mut online=self.switch_settings.pokev.online_enabled;if ui.checkbox(&mut online,"Enable Nextendo Online").changed(){self.switch_settings.pokev.online_enabled=online;if let Err(e)=nebby_desktop::pokev::set_online(&self.switch_settings.pokev.data_root(),online){self.status=e;}}}
        });
    }
    fn graphics_tab(&mut self,ui:&mut egui::Ui,accent:Color32,is_switch:bool){
        if is_switch{
            card(ui,"Graphics & Display",Glyph::Monitor,accent,|ui|{let mut g=self.switch_settings.pokev.graphics();if switch_graphics_ui(ui,&mut g){if let Err(e)=g.save(&self.switch_settings.pokev.data_root()){self.status=e;}}ui.small("Restart the game to apply.");});
        }else{
            card(ui,"Graphics & Display",Glyph::Monitor,accent,|ui|{
                ui.label("Render resolution");egui::ComboBox::from_id_salt("graphics-tab-render").selected_text(format!("{}×",self.config.graphics.render_scale)).show_ui(ui,|ui|{for n in 1..=6{if ui.selectable_value(&mut self.config.graphics.render_scale,n,format!("{n}× native")).changed(){self.dirty=true;}}});
                ui.label("Window mode");egui::ComboBox::from_id_salt("graphics-tab-window").selected_text(format!("Windowed ({}×{})",self.config.graphics.window_width,self.config.graphics.window_height)).show_ui(ui,|ui|{for(w,h)in[(960,540),(1280,720),(1600,900),(1920,1080),(2560,1080),(3440,1440)]{let sel=self.config.graphics.window_width==w&&self.config.graphics.window_height==h;if ui.selectable_label(sel,format!("{w}×{h}")).clicked(){self.config.graphics.window_width=w;self.config.graphics.window_height=h;self.dirty=true;}}});
                ui.small("Saved per game. Applies on next launch.");
            });
        }
    }
    fn controls_tab(&mut self,ui:&mut egui::Ui,accent:Color32,is_switch:bool){
        if is_switch{card(ui,"Controls",Glyph::Controller,accent,|ui|{ui.label("Controller and keyboard input are handled by the Switch runtime.");ui.small("Use the game's own controller configuration or global controller settings.");if ui.button("Open global settings").clicked(){self.settings_open=true;}});}
        else{
            card(ui,"Keyboard controls",Glyph::Controller,accent,|ui|{let title_id=self.config.title.clone();let bindings=self.config.keybinds.entry(title_id.clone()).or_insert_with(default_keybinds);ui.add_enabled_ui(self.job.is_none(),|ui|{egui::Grid::new("game-keybind-grid").num_columns(2).show(ui,|ui|{for(action,key)in bindings.iter_mut(){ui.label(action.replace('_'," "));egui::ComboBox::from_id_salt((&title_id,action)).selected_text(key.as_str()).show_ui(ui,|ui|{for candidate in keyboard_keys(){if ui.selectable_value(key,(*candidate).into(),*candidate).changed(){self.dirty=true;}}});ui.end_row();}});if ui.button("Reset keyboard defaults").clicked(){*bindings=default_keybinds();self.dirty=true;}});});
            card(ui,"Controller & button prompts",Glyph::Controller,accent,|ui|{let id=self.config.title.clone();let settings=self.config.controllers.entry(id.clone()).or_default();let keys=self.config.keybinds.get(&id).cloned().unwrap_or_else(default_keybinds);self.dirty|=self.controllers.ui(ui,&id,settings,&keys,false,self.job.is_none());});
        }
    }
    fn start_switch(&mut self,online:bool){
        let Some(game)=self.library.games.get(&self.selected).cloned() else{self.status="Prepare the game first.".into();return};
        let plan=if online{nebby_desktop::switch::online_plan(&self.switch_settings)}else{nebby_desktop::switch::launch_plan(&game,&self.switch_settings,&self.desktop.root)};
        match plan.and_then(|p|self.desktop.launch(&p)){Ok(child)=>{self.job=Some((child,if online{"Switch online"}else{"Switch"}.into()));self.job_title=Some(self.selected.clone());self.status=if online{"Starting online play…".into()}else{"Starting game…".into()};},Err(e)=>self.status=e}
    }
    fn start_switch_prepare(&mut self){
        match nebby_desktop::switch::prepare_plan(&self.switch_settings).and_then(|p|self.desktop.build(&p)){Ok(child)=>{self.job=Some((child,"Switch prepare".into()));self.job_title=Some(self.selected.clone());self.status="Preparing game files…".into();},Err(e)=>self.status=e}
    }
    fn show_game_page(&mut self,ui:&mut egui::Ui,selected:&nebby_core::library::LibraryTitle){
        let accent=accent_for(&selected.title_id);
        let is_switch=selected.backend==nebby_core::library::RuntimeBackend::PokeVRecomp;
        if is_switch&&self.game_tab==GameTab::Controls{self.game_tab=GameTab::Overview;}
        let imported=self.library.games.contains_key(&selected.title_id);
        let prepared=is_switch&&self.switch_settings.pokev.prepared();
        let idle=self.job.is_none()&&self.switch_import.is_none();
        egui::ScrollArea::vertical().id_salt(("game-page",selected.title_id.clone())).show(ui,|ui|{
            self.game_topbar(ui,selected,accent,is_switch);
            ui.add_space(8.);
            self.game_hero(ui,selected,accent,is_switch,imported,prepared,idle);
            ui.add_space(6.);
            self.game_tabs(ui,accent,is_switch);
            ui.add_space(4.);
            self.game_status(ui,selected,accent,is_switch,prepared);
            ui.add_space(10.);
            match self.game_tab{
                GameTab::Overview=>self.overview_tab(ui,selected,accent,is_switch,prepared),
                GameTab::Saves=>self.saves_tab(ui,selected,accent,is_switch),
                GameTab::Mods=>{if is_switch{self.switch_mods(ui)}else{self.native_mods(ui)}},
                GameTab::Online=>self.online_tab(ui,accent,is_switch),
                GameTab::Graphics=>self.graphics_tab(ui,accent,is_switch),
                GameTab::Controls=>self.controls_tab(ui,accent,is_switch),
            }
        });
    }

    fn nextendo_profile_window(&mut self,ctx:&egui::Context){
        if !self.profile_open{return;}
        let Some(profile)=self.nextendo.profile().cloned() else{self.profile_open=false;return;};
        let avatar=self.nextendo_avatar.clone();
        let mut close=false;
        let mut style=(*ctx.style_of(egui::Theme::Dark)).clone();
        let mut visuals=egui::Visuals::dark();
        visuals.window_fill=Color32::from_rgb(24,23,42);
        visuals.panel_fill=Color32::from_rgb(24,23,42);
        visuals.override_text_color=Some(Color32::from_rgb(234,229,246));
        visuals.widgets.inactive.bg_fill=Color32::from_rgb(43,36,66);
        visuals.widgets.hovered.bg_fill=Color32::from_rgb(68,49,98);
        visuals.widgets.active.bg_fill=Color32::from_rgb(88,62,128);
        visuals.selection.bg_fill=Color32::from_rgb(88,62,128);
        style.visuals=visuals;
        let frame=egui::Frame::window(&style)
            .fill(Color32::from_rgb(24,23,42))
            .stroke(egui::Stroke::new(1.,Color32::from_rgb(70,60,105)))
            .corner_radius(18.)
            .inner_margin(0.);
        egui::Window::new("Nextendo profile")
            .id(egui::Id::new("nextendo-profile-viewer"))
            .title_bar(false)
            .collapsible(false)
            .resizable(false)
            .fixed_size(ctx.content_rect().size())
            .fixed_pos(egui::pos2(0.,0.))
            .constrain(false)
            .frame(frame)
            .show(ctx,|ui|{
                ui.style_mut().visuals=style.visuals.clone();
                ui.set_min_size(ctx.content_rect().size());
                egui::Frame::new().fill(Color32::from_rgb(31,27,51)).inner_margin(egui::Margin::symmetric(22,14)).show(ui,|ui|{
                    ui.set_width(ui.available_width());
                    ui.horizontal(|ui|{
                        ui.label(RichText::new("Nextendo").size(22.).strong().color(LILAC));
                        ui.label(RichText::new("NETWORK").size(10.).color(Color32::from_rgb(151,150,173)));
                        ui.with_layout(egui::Layout::right_to_left(egui::Align::Center),|ui|{
                            if ui.button("Close").clicked(){close=true;}
                        });
                    });
                });
                ui.separator();
                ui.horizontal_top(|ui|{
                    egui::Frame::new()
                        .fill(Color32::from_rgb(31,27,51))
                        .inner_margin(egui::Margin::same(14))
                        .show(ui,|ui|{
                            ui.vertical(|ui|{
                            ui.set_width(250.);
                            ui.set_min_height((ui.available_height()-48.).max(430.));
                            ui.vertical_centered(|ui|{
                                if let Some(avatar)=&avatar{
                                    ui.add(egui::Image::new((avatar.id(),egui::vec2(78.,78.))).corner_radius(39.));
                                }else{
                                    let (rect,_)=ui.allocate_exact_size(egui::vec2(78.,78.),egui::Sense::hover());
                                    let p=ui.painter();
                                    p.circle_filled(rect.center(),39.,Color32::from_rgb(60,54,84));
                                    let initial=profile.username.chars().next().unwrap_or('N').to_uppercase().to_string();
                                    p.text(rect.center(),egui::Align2::CENTER_CENTER,initial,egui::FontId::proportional(30.),Color32::WHITE);
                                }
                                ui.add_space(8.);
                                ui.label(RichText::new(&profile.username).size(18.).strong());
                                ui.label(RichText::new(if profile.online{"Online"}else{"Offline"}).size(11.).color(if profile.online{Color32::from_rgb(124,207,185)}else{Color32::from_rgb(151,150,173)}));
                            });
                            ui.add_space(12.);
                            ui.separator();
                            let nav=[
                                (ProfilePage::Profile,"Profile"),
                                (ProfilePage::Friends,"Friend List"),
                                (ProfilePage::AddFriend,"Add Friend"),
                                (ProfilePage::Settings,"User Settings"),
                                (ProfilePage::FriendFunctions,"Friend Functions"),
                                (ProfilePage::Blocked,"Manage Blocked Users"),
                                (ProfilePage::Social,"Posting to Social Media"),
                            ];
                            for(page,label)in nav{
                                let selected=self.profile_page==page;
                                let response=ui.add_sized([ui.available_width(),30.],egui::Button::selectable(selected,label));
                                if response.clicked(){self.profile_page=page;}
                            }
                            ui.add_space(8.);
                            ui.separator();
                            if ui.button("Sign out").clicked(){
                                self.nextendo.sign_out();
                                self.switch_settings.pokev.nextendo_account.clear();
                                self.switch_settings.pokev.nextendo_pid=0;
                                close=true;
                            }
                            });
                        });
                    egui::Frame::new().fill(Color32::from_rgb(24,22,40)).inner_margin(egui::Margin::symmetric(24,18)).show(ui,|ui|{
                        ui.vertical(|ui|{
                        let content_width=ui.available_width().max(420.);
                        ui.set_width(content_width);
                        ui.set_min_height((ui.available_height()-48.).max(430.));
                        match self.profile_page{
                            ProfilePage::Profile=>{
                                ui.label(RichText::new("Profile").size(24.).strong());
                                ui.add_space(2.);
                                ui.label(RichText::new("Nebby account").size(12.).color(Color32::from_rgb(151,150,173)));
                                ui.add_space(18.);
                                ui.horizontal(|ui|{
                                    if let Some(avatar)=&avatar{
                                        ui.add(egui::Image::new((avatar.id(),egui::vec2(112.,112.))).corner_radius(56.));
                                    }else{
                                        let (rect,_)=ui.allocate_exact_size(egui::vec2(112.,112.),egui::Sense::hover());
                                        let p=ui.painter();
                                        p.circle_filled(rect.center(),56.,Color32::from_rgb(60,54,84));
                                        let initial=profile.username.chars().next().unwrap_or('N').to_uppercase().to_string();
                                        p.text(rect.center(),egui::Align2::CENTER_CENTER,initial,egui::FontId::proportional(44.),Color32::WHITE);
                                    }
                                    ui.vertical(|ui|{
                                        ui.label(RichText::new(&profile.username).size(30.).strong());
                                        ui.label(RichText::new(format!("Nextendo ID · {}",profile.pid)).size(12.).color(Color32::from_rgb(151,150,173)));
                                        ui.add_space(8.);
                                        ui.horizontal(|ui|{
                                            ui.label(RichText::new(if profile.online{"● Online"}else{"● Offline"}).size(12.).color(if profile.online{Color32::from_rgb(124,207,185)}else{Color32::from_rgb(151,150,173)}));
                                            if !profile.friend_code.is_empty(){
                                                ui.label(RichText::new(format!("Friend code · {}",profile.friend_code)).size(12.));
                                            }
                                        });
                                    });
                                });
                                ui.add_space(22.);
                                egui::Frame::new().fill(Color32::from_rgb(36,31,56)).stroke(egui::Stroke::new(1.,Color32::from_rgb(56,49,84))).corner_radius(10.).inner_margin(14.).show(ui,|ui|{
                                    ui.label(RichText::new("Account").size(13.).strong());
                                    ui.label(RichText::new("This Nextendo account is linked to Nebby and is handed to the built-in Switch runtime when Online is enabled.").size(12.));
                                    ui.add_space(6.);
                                    if !profile.friend_code.is_empty()&&ui.button("Copy friend code").clicked(){
                                        ui.ctx().copy_text(profile.friend_code.clone());
                                    }
                                });
                            }
                            ProfilePage::Friends=>{
                                ui.label(RichText::new("Friend List").size(24.).strong());
                                ui.label(RichText::new(format!("{} friends",profile.friends.len())).size(12.).color(Color32::from_rgb(151,150,173)));
                                ui.add_space(14.);
                                if profile.friends.is_empty(){
                                    ui.label("No friends are available for this account yet.");
                                    ui.small("Nextendo social scopes are only granted when the application requests them. Your profile and online play still work.");
                                }else{
                                    for friend in &profile.friends{
                                        egui::Frame::new().fill(Color32::from_rgb(36,31,56)).stroke(egui::Stroke::new(1.,Color32::from_rgb(56,49,84))).corner_radius(9.).inner_margin(10.).show(ui,|ui|{
                                            ui.horizontal(|ui|{
                                                let (rect,_)=ui.allocate_exact_size(egui::vec2(34.,34.),egui::Sense::hover());
                                                let p=ui.painter();p.circle_filled(rect.center(),17.,Color32::from_rgb(70,60,100));
                                                let initial=friend.name.chars().next().unwrap_or('?').to_uppercase().to_string();
                                                p.text(rect.center(),egui::Align2::CENTER_CENTER,initial,egui::FontId::proportional(15.),Color32::WHITE);
                                                ui.vertical(|ui|{
                                                    ui.label(RichText::new(&friend.name).strong());
                                                    ui.small(if friend.friend_code.is_empty(){friend.status.clone()}else{format!("{} · {}",friend.status,friend.friend_code)});
                                                });
                                            });
                                        });
                                    }
                                }
                            }
                            ProfilePage::AddFriend=>{
                                ui.label(RichText::new("Add Friend").size(24.).strong());
                                ui.label(RichText::new("Share your friend code, or enter one to send a request.").size(12.).color(Color32::from_rgb(151,150,173)));
                                ui.add_space(18.);
                                ui.label(RichText::new("Your friend code").size(13.).strong());
                                ui.horizontal(|ui|{
                                    let code=if profile.friend_code.is_empty(){"Not provided by this application".to_owned()}else{profile.friend_code.clone()};
                                    ui.label(RichText::new(code).size(18.).monospace());
                                    if !profile.friend_code.is_empty()&&ui.button("Copy").clicked(){ui.ctx().copy_text(profile.friend_code.clone());}
                                });
                                ui.add_space(20.);
                                ui.label(RichText::new("Enter a friend code").size(13.).strong());
                                let mut code=String::new();
                                ui.add(egui::TextEdit::singleline(&mut code).hint_text("SW-0000-0000-0000").desired_width(260.));
                                ui.add_enabled(false,egui::Button::new("Send friend request"));
                                ui.small("Friend requests need the Nextendo social scope. Nebby never sends a request without a server-issued capability.");
                            }
                            ProfilePage::Settings=>{
                                ui.label(RichText::new("User Settings").size(24.).strong());
                                ui.add_space(12.);
                                ui.checkbox(&mut self.nextendo_show_online,"Show when I am online");
                                ui.checkbox(&mut self.nextendo_show_activity,"Share what I am playing");
                                ui.add_space(14.);
                                ui.label("These preferences are local to Nebby. They do not change the account's server-side visibility.");
                            }
                            ProfilePage::FriendFunctions=>{
                                ui.label(RichText::new("Friend Functions").size(24.).strong());
                                ui.add_space(12.);
                                ui.label("Invite a friend to a game, join a friend's lobby and send a message from one place.");
                                ui.small("Available when the embedded runtime publishes a Nextendo presence session.");
                            }
                            ProfilePage::Blocked=>{
                                ui.label(RichText::new("Manage Blocked Users").size(24.).strong());
                                ui.add_space(12.);
                                ui.label("You have not blocked any Nextendo users.");
                            }
                            ProfilePage::Social=>{
                                ui.label(RichText::new("Posting to Social Media").size(24.).strong());
                                ui.add_space(12.);
                                ui.checkbox(&mut self.nextendo_show_activity,"Allow posting play activity");
                                ui.label("Screenshots and play activity are posted only when you choose to share them.");
                            }
                        }
                        });
                    });
                });
                ui.separator();
                ui.horizontal(|ui|{
                    if ui.button("Back").clicked(){close=true;}
                    ui.with_layout(egui::Layout::right_to_left(egui::Align::Center),|ui|{
                        if ui.button("OK").clicked(){close=true;}
                    });
                });
            });
        if close{self.profile_open=false;}
    }
    fn import_game(&mut self){
        self.import_open=true;
    }
    fn import_dump(&mut self,path:&std::path::Path)->bool{
            let extension=path.extension().and_then(|e|e.to_str()).unwrap_or("").to_ascii_lowercase();
            let pokev_selected=self.library.catalog().into_iter().any(|t|t.title_id==self.selected&&t.backend==nebby_core::library::RuntimeBackend::PokeVRecomp);
            if pokev_selected&&(path.is_dir()||["nsp","xci","nca","nsz","xcz"].contains(&extension.as_str())){
                if ["nsz","xcz"].contains(&extension.as_str()){
                    self.status="The Switch runtime needs an uncompressed .nsp/.xci or an extracted exefs/romfs folder.".into();
                    return false;
                }
                self.switch_settings.pokev.game=path.to_string_lossy().into_owned();
                if let Err(error)=self.switch_settings.pokev.write_files(){self.status=error;return false;}
                if let Err(error)=serde_json::to_vec_pretty(&self.switch_settings).map_err(|e|e.to_string()).and_then(|bytes|std::fs::write(self.desktop.root.join("configs/switch.json"),bytes).map_err(|e|e.to_string())){self.status=error;return false;}
                self.status="Switch game path set. Use Prepare / Build in the game page.".into();
                return true;
            }
            if path.is_dir() || ["nsp","xci","nca","nsz","xcz"].contains(&extension.as_str()){
                if self.switch_import.is_some()||self.job.is_some(){self.status="Wait for the current operation to finish.".into();return false;}
                let input=path.to_path_buf();let root=self.desktop.root.clone();let settings=self.switch_settings.clone();
                let(tx,rx)=std::sync::mpsc::channel();self.switch_import=Some(rx);self.status="Importing Switch content…".into();
                std::thread::spawn(move||{let _=tx.send(nebby_desktop::switch::import(&input,&root,&settings));});
                return true;
            }
            match nebby_desktop::import::inspect(path){
                Ok(game)=>{
                    self.import_issues.remove(&game.title_id);
                    self.selected=game.title_id.clone();
                    if let Some(title)=self.titles.iter_mut().find(|t|t.id==game.title_id){title.input=game.content_path.clone();self.config.select_title(title);self.dirty=true;}
                    self.library.games.insert(game.title_id.clone(),game);
                    self.status=match self.desktop.save_library(&self.library){Ok(())=>"Game imported.".into(),Err(e)=>e};
                    self.status=="Game imported."
                },Err(error)=>{self.status=error;false},
            }
    }
    fn start(&mut self, build: bool) {
        if let Some(error)=self.import_issues.get(&self.config.title){
            self.status=error.clone();return;
        }
        if self.job.is_some() {
            return;
        }
        let progress=build.then(||build_progress::BuildProgress::new(&self.desktop.root.join("logs/build.log")));
        let result = if build {
            let plan=CommandPlan{
                executable:std::env::current_exe().unwrap().to_string_lossy().into_owned(),
                arguments:vec!["--build-worker".into(),self.config.workspace.clone(),join(&self.config.workspace,&self.title().input),join(&self.config.workspace,&self.title().build_manifest),managed_tool("3dsrecomp",std::path::Path::new(&self.config.workspace)).to_string_lossy().into_owned(),self.desktop.root.join("builds").join(&self.config.title).to_string_lossy().into_owned()],
                environment:Default::default(),unset_environment:vec![],working_directory:self.config.workspace.clone(),
            };
            self.desktop.build(&plan)
        } else {
            launch_plan(&self.config, self.title(), &self.mods)
                .and_then(|p| self.desktop.launch(&p))
        };
        match result {
            Ok(child) => {
                let name = if build { "Build" } else { "Game" }.to_string();
                self.status = format!(
                    "{name} running • logs in {}",
                    self.desktop.root.join("logs").display()
                );
                self.job = Some((child, name));
                self.job_title=Some(self.config.title.clone());
                self.build_progress=progress;
            }
            Err(e) => self.status = e,
        }
    }
    fn folder(&mut self, p: PathBuf) {
        if let Err(e) = self.desktop.open_folder(&p) {
            self.status = e;
        }
    }
    fn cached_build_state(&mut self)->nebby_core::library::BuildState{
        if let Some((title,time,state))=&self.build_state_cache{
            if title==&self.config.title&&time.elapsed()<std::time::Duration::from_secs(2){return state.clone();}
        }
        let state=self.desktop.native_build_state(&self.config,self.title());
        self.build_state_cache=Some((self.config.title.clone(),std::time::Instant::now(),state.clone()));state
    }
}
impl eframe::App for Nebby {
    fn ui(&mut self, ui: &mut egui::Ui, _frame: &mut eframe::Frame) {
        if !ui.input(|i|i.focused){self.controllers.cancel_capture();}
        ui.data_mut(|d|d.insert_temp(egui::Id::new("nebby-game-running"),self.job.is_some()));
        self.poll_nextendo(ui.ctx());
        if let Some(rx)=&self.switch_import {
            match rx.try_recv(){
                Ok(result)=>{self.switch_import=None;match result{
                    Ok(game)=>{self.selected=game.title_id.clone();self.library.games.insert(game.title_id.clone(),game);self.status=self.desktop.save_library(&self.library).map(|_|"Switch game imported.".into()).unwrap_or_else(|e|e);},
                    Err(error)=>self.status=error,
                }},
                Err(std::sync::mpsc::TryRecvError::Disconnected)=>{self.switch_import=None;self.status="Switch importer stopped unexpectedly.".into();},
                Err(std::sync::mpsc::TryRecvError::Empty)=>{ui.ctx().request_repaint_after(std::time::Duration::from_millis(100));},
            }
        }
        if let Some((child, name)) = &mut self.job {
            let finished_name=name.clone();
            match child.try_wait() {
                Ok(Some(s)) => {
                    self.status = if s.success(){format!("{name} finished")}else{format!("{name} failed ({s}) · View log")};
                    self.job = None;
                    if s.success()&&self.job_title.as_deref()==Some(nebby_desktop::pokopia::TITLE_ID){
                        match self.desktop.load_library(){Ok(library)=>self.library=library,Err(error)=>self.status=error}
                    }
                    if s.success()&&matches!(finished_name.as_str(),"Switch prepare"|"Switch online"){
                        if let Ok(game)=nebby_desktop::switch::import_prepared(&self.switch_settings){
                            self.library.games.insert(game.title_id.clone(),game);
                            if let Err(error)=self.desktop.save_library(&self.library){self.status=error;}
                        }
                    }
                    self.job_title=None;
                    self.build_state_cache=None;
                    self.build_progress=None;
                }
                Err(e) => {
                    self.status = e.to_string();
                    self.job = None;
                    self.job_title=None;
                    self.build_state_cache=None;
                    self.build_progress=None;
                }
                _ => {
                    if name=="Build"{
                        if let Some(progress)=&mut self.build_progress {
                            progress.update(&self.desktop.root.join("logs/build.log"));
                            self.status=format!("Build · {}",progress.label);
                        }
                    }
                }
            }
        }
        ui.ctx()
            .request_repaint_after(std::time::Duration::from_millis(250));
        if self.mods_open {
            let title = self.library.catalog().into_iter().find(|t| t.title_id == self.selected);
            let switch = title.as_ref().is_some_and(|t| t.backend == nebby_core::library::RuntimeBackend::PokeVRecomp);
            egui::CentralPanel::default().show(ui, |ui| {
                ui.add_space(8.);
                ui.horizontal(|ui| {
                    if ui.button("‹ Library").clicked() { self.mods_open = false; }
                    if let Some(title) = title {ui.label(RichText::new(title.name).color(LILAC));}
                });
                ui.add_space(8.);
                ui.heading("Game mods");
                ui.label("Choose what to use the next time you play.");
                ui.horizontal_wrapped(|ui| {
                    ui.add(egui::TextEdit::singleline(&mut self.mod_search).hint_text("Find a mod…").desired_width(240.));
                    ui.selectable_value(&mut self.enabled_only,false,"All mods");
                    ui.selectable_value(&mut self.enabled_only,true,"Enabled only");
                });
                if !self.status.is_empty() {ui.small(&self.status);}
                ui.separator();
                egui::ScrollArea::vertical().id_salt("mod-studio").show(ui, |ui| {
                    ui.add_enabled_ui(self.job.is_none(), |ui| {
                        if switch { self.switch_mods(ui); } else { self.native_mods(ui); }
                    });
                });
            });
            if ui.input(|i| i.key_pressed(egui::Key::Escape)) { self.mods_open = false; }
            self.save_dirty();
            return;
        }
        if self.log_open{
            egui::Window::new("Logs").open(&mut self.log_open).default_size([800.,450.]).show(ui.ctx(),|ui|{
                ui.horizontal(|ui|{for category in ["launch","build"]{ui.selectable_value(&mut self.log_category,category.into(),if category=="launch"{"Runtime / Zakuro"}else{"Recomp / Build"});}});
                let path=self.desktop.root.join("logs").join(format!("{}.log",self.log_category));
                let text=log_tail(&path);
                egui::ScrollArea::both().stick_to_bottom(true).show(ui,|ui|{ui.label(RichText::new(text).monospace());});
            });
        }
        egui::Panel::left("library").exact_size(254.).resizable(false).show(ui, |ui| {
            ui.painter().rect_filled(ui.max_rect(),0.,BG_2);
            ui.add_space(10.);
            ui.vertical_centered(|ui| {
                ui.image((self.icon.id(), egui::vec2(72.,72.)));
                ui.label(RichText::new("NEBBY").size(27.).strong().color(TEXT));
                let r=egui::Rect::from_center_size(egui::pos2(ui.cursor().center().x,ui.cursor().top()),egui::vec2(120.,2.));
                ui.painter().rect_filled(r,1.,LILAC.gamma_multiply(0.7));
            });
            ui.add_space(8.);
            ui.separator();
            use nebby_core::library::RuntimeBackend::*;
            egui::ScrollArea::vertical().max_height((ui.available_height()-102.).max(100.)).show(ui, |ui| {
                ui.spacing_mut().item_spacing.y=5.;
                for (backend, group, glyph) in [(NativeRecomp,"Nintendo 3DS",Glyph::Monitor),(PokeVRecomp,"Nintendo Switch",Glyph::Controller),(PokopiaStatic,"Switch 2",Glyph::Box),(Zakuro,"Experimental",Glyph::Sparkles)] {
                    ui.add_space(8.);
                    ui.horizontal(|ui|{ui_glyph(ui,glyph,14.,MUTED);ui.label(RichText::new(group).size(11.).color(MUTED));draw_glyph(ui.painter(),egui::pos2(ui.cursor().right()-4.,ui.cursor().top()+8.),12.,Glyph::ChevronDown,MUTED);});
                    for t in self.library.catalog().into_iter().filter(|t|t.backend==backend) {
                        let imported=self.library.games.contains_key(&t.title_id);
                        let key=format!("{}-grids{}",t.title_id,if imported{""}else{"-dim"});
                        if ui.push_id(&t.title_id,|ui|library_card(ui,&t,imported,self.selected==t.title_id,self.artwork.get(&key))).inner {
                            self.selected=t.title_id.clone();
                            self.game_tab=GameTab::Overview;
                            if let Some(native)=self.titles.iter().find(|n|n.id==t.title_id){self.config.select_title(native);self.dirty=true;}
                            if backend==PokeVRecomp {self.switch_settings.pokev.active_game=if t.title_id==pokev::TITLE_SCARLET{"scarlet"}else{"violet"}.into();}
                        }
                    }
                }
            });
            ui.separator();
            if sidebar_action(ui,Glyph::Settings,"Global Settings",LILAC){self.settings_open=true;}
            if sidebar_action(ui,Glyph::Monitor,"View Log",LILAC){self.log_open=true;}
        });
        egui::CentralPanel::default().show(ui, |ui| {
            let bg=ui.max_rect();let p=ui.painter();p.rect_filled(bg,0.,BG);p.circle_filled(egui::pos2(bg.right(),bg.bottom()+180.),520.,Color32::from_rgba_unmultiplied(100,70,190,18));
            let selected=self.library.catalog().into_iter().find(|t|t.title_id==self.selected).unwrap();
            if matches!(selected.backend,nebby_core::library::RuntimeBackend::NativeRecomp|nebby_core::library::RuntimeBackend::PokeVRecomp){
                self.show_game_page(ui,&selected);
                return;
            }
            ui.horizontal(|ui| {
                ui.label(RichText::new("Library").strong().color(LILAC));
                ui.label(format!("/   {}",selected.name));
                ui.with_layout(egui::Layout::right_to_left(egui::Align::Center),|ui|{
                    self.nextendo_button(ui);
                    if matches!(selected.backend,nebby_core::library::RuntimeBackend::NativeRecomp|nebby_core::library::RuntimeBackend::PokeVRecomp) && ui.button("Manage mods").clicked(){self.open_mods();}
                });
            });
            if selected.backend==nebby_core::library::RuntimeBackend::PokopiaStatic {
                ui.add_space(20.);
                cosmic_hero(ui,&selected.name,"Native Switch 2",self.artwork.get(&format!("{}-heroes",selected.title_id)));
                let imported=nebby_desktop::pokopia::imported();
                let ready=nebby_desktop::pokopia::ready();
                let idle=self.job.is_none()&&self.switch_import.is_none();
                ui.label(if ready {"Pokopia 2.0.1a · Ready to play"}
                    else if imported {"Pokopia imported · Build required"}
                    else {"Import your existing Pokopia recompilation project to begin."});
                ui.small("Linux x86_64. Pokopia uses its own save profile. Android is not available yet.");
                if ui.add_enabled(idle,egui::Button::new("Existing runtime / launcher…")).clicked(){
                    if let Some(path)=picker(||rfd::FileDialog::new().pick_file()){
                        self.config.runtime_executables.insert(nebby_desktop::pokopia::TITLE_ID.into(),path.to_string_lossy().into_owned());
                        self.dirty=true;
                        self.status="Existing Pokopia runtime selected. The existing binary is preserved.".into();
                    }
                }
                if let Some(path)=self.config.runtime_executables.get(nebby_desktop::pokopia::TITLE_ID){
                    ui.small(format!("Existing runtime / launcher: {path}"));
                    ui.small("Play uses this existing executable or wrapper; selecting it preserves the binary.");
                }
                let mut low_end = self.switch_settings.pokopia_low_end;
                if ui.checkbox(&mut low_end, "Low-end Performance Mode")
                    .on_hover_text("Reduces memory usage and rendering overhead for weaker hardware. Recommended for integrated GPUs, older PCs, and mobile devices.")
                    .changed()
                {
                    self.switch_settings.pokopia_low_end = low_end;
                    match serde_json::to_vec_pretty(&self.switch_settings)
                        .map_err(|e| e.to_string())
                        .and_then(|bytes| std::fs::write(self.desktop.root.join("configs/switch.json"), bytes).map_err(|e| e.to_string()))
                    { Ok(()) => {}, Err(error) => self.status = error }
                }
                ui.small(if low_end {"Low-end profile: earlier cache eviction, +1 mip bias, 1x anisotropy, 125 Hz pad polling, and resolution scaling when the build supports it."}
                    else {"Desktop profile: normal texture sampling, cache budget, and internal resolution."});
                if ui.checkbox(&mut self.switch_settings.pokopia_no_shadows, "Disable shadows")
                    .on_hover_text("Disable dynamic cast shadows for weaker devices. Applies when Pokopia starts.").changed() {
                    match serde_json::to_vec_pretty(&self.switch_settings).map_err(|e|e.to_string())
                        .and_then(|bytes|std::fs::write(self.desktop.root.join("configs/switch.json"),bytes).map_err(|e|e.to_string()))
                    {Ok(())=>{},Err(error)=>self.status=error}
                }
                let mut action:Option<(&str,Vec<String>)>=None;
                ui.horizontal(|ui| {
                    if ui.add_enabled(idle&&ready,egui::Button::new("Play Pokopia")).clicked(){let mut flags=vec![];if self.switch_settings.pokopia_low_end{flags.push("--low-end".into());}if self.switch_settings.pokopia_no_shadows{flags.push("--no-shadows".into());}action=Some(("launch",flags));}
                    if ui.add_enabled(idle&&imported,egui::Button::new("Build / Update Recomp")).clicked(){action=Some(("build",vec![]));}
                    if ui.add_enabled(idle&&imported,egui::Button::new("Regenerate & build")).on_hover_text("Regenerate native game code from your owned dump, then compile changed files. This can take several minutes.").clicked(){action=Some(("build",vec!["--regenerate".into()]));}
                });
                if ui.add_enabled(idle&&!imported,egui::Button::new("Import existing Pokopia project…")).clicked(){
                    if let Some(path)=rfd::FileDialog::new().pick_folder(){action=Some(("prepare",vec!["--from".into(),path.to_string_lossy().into_owned()]));}
                }
                if let Some((kind,extra))=action {
                    let plan=nebby_desktop::pokopia::plan(kind,&self.desktop.root,&extra);
                    let result=plan.and_then(|p|if kind=="launch"{self.desktop.launch(&p)}else{self.desktop.build(&p)});
                    match result {
                        Ok(child)=>{self.job=Some((child,if kind=="launch"{"Pokopia"}else{"Build"}.into()));self.job_title=Some(nebby_desktop::pokopia::TITLE_ID.into());self.status=if kind=="launch"{"Starting Pokopia…"}else{"Building Pokopia · View log for progress"}.into();},
                        Err(error)=>self.status=error,
                    }
                }
                ui.separator();
                if ui.add_enabled(imported,egui::Button::new("Open Pokopia saves")).clicked(){
                    if let Err(error)=self.desktop.open_folder(&nebby_desktop::pokopia::project_root().join("profiles/default")){self.status=error;}
                }
                return;
            }
            if selected.backend==nebby_core::library::RuntimeBackend::PokeVRecomp{
                let wanted_slot=if selected.title_id==nebby_desktop::pokev::TITLE_SCARLET{"scarlet"}else{"violet"};
                if self.switch_settings.pokev.active_game!=wanted_slot{
                    self.switch_settings.pokev.active_game=wanted_slot.into();
                    if let Err(e)=self.switch_settings.pokev.write_files(){self.status=e;}
                }
                egui::ScrollArea::vertical().id_salt("switch-pokev").show(ui,|ui|{
                let idle=self.job.is_none()&&self.switch_import.is_none();
                let root=self.switch_settings.pokev.data_root();
                let slot=wanted_slot;
                let prepared=self.switch_settings.pokev.prepared();
                if prepared && !self.library.games.contains_key(&selected.title_id){
                    if let Ok(game)=nebby_desktop::switch::import_prepared(&self.switch_settings){
                        self.library.games.insert(game.title_id.clone(),game);
                        if let Err(error)=self.desktop.save_library(&self.library){self.status=error;}
                    }
                }
                let mut changed=false;
                let mut action:Option<(CommandPlan,&str)>=None;
                ui.add_space(14.);
                cosmic_hero(ui,&selected.name,"Native Switch · 4.0.0",self.artwork.get(&format!("{}-heroes{}",selected.title_id,if self.library.games.contains_key(&selected.title_id){""}else{"-dim"})));
                ui.add_space(8.);
                egui::Frame::group(ui.style()).fill(Color32::from_rgb(27,25,46)).corner_radius(12).inner_margin(18.).show(ui,|ui|{
                    ui.set_width(ui.available_width());
                    ui.heading(if prepared {"Ready to play"} else {"Set up this game"});
                    ui.label(if prepared {"Your game files are ready. Nothing else is required before launching."}else{"Choose your own Pokémon 4.0.0 game file or extracted folder. Everything is prepared locally and nothing is downloaded."});
                    ui.add_space(8.);
                    ui.horizontal_wrapped(|ui|{
                        if ui.button("Choose game file…").clicked(){if let Some(path)=picker(||rfd::FileDialog::new().pick_file()){self.switch_settings.pokev.game=path.to_string_lossy().into_owned();changed=true;}}
                        if ui.button("Choose extracted folder…").clicked(){if let Some(path)=picker(||rfd::FileDialog::new().pick_folder()){self.switch_settings.pokev.game=path.to_string_lossy().into_owned();changed=true;}}
                    });
                    if !self.switch_settings.pokev.game.trim().is_empty(){
                        ui.small(format!("Game files: {}",std::path::Path::new(&self.switch_settings.pokev.game).file_name().and_then(|n|n.to_str()).unwrap_or(&self.switch_settings.pokev.game)));
                    }else{
                        ui.small("No game file selected yet.");
                    }
                    ui.add_space(8.);
                    ui.horizontal_wrapped(|ui|{
                        if prepared {
                            if self.switch_settings.pokev.online_enabled {
                                if self.nextendo.logged_in(){
                                    if ui.add_enabled(idle,egui::Button::new("Play online")).clicked(){action=nebby_desktop::switch::online_plan(&self.switch_settings).ok().map(|p|(p,"Switch online"));}
                                }else if ui.add_enabled(idle&&!self.nextendo.busy(),egui::Button::new("Sign in to Nextendo")).clicked(){
                                    if let Err(e)=self.nextendo.begin(){self.status=e;}
                                }
                            }else if ui.add_enabled(idle,egui::Button::new("Play")).clicked(){
                                if let Some(game)=self.library.games.get(&self.selected).cloned(){action=nebby_desktop::switch::launch_plan(&game,&self.switch_settings,&self.desktop.root).ok().map(|p|(p,"Switch"));}
                            }
                        }
                        let can_prepare=idle&&!self.switch_settings.pokev.game.trim().is_empty();
                        if ui.add_enabled(can_prepare,egui::Button::new(if prepared {"Prepare again"}else{"Prepare game"})).clicked(){
                            action=nebby_desktop::switch::prepare_plan(&self.switch_settings).ok().map(|p|(p,"Switch prepare"));
                        }
                    });
                    if !prepared {ui.small(if self.switch_settings.pokev.game.trim().is_empty(){"Step 1: choose your game files."}else{"Step 2: prepare the game."});}
                });
                if let Some((plan,name))=action{
                    let result=if name=="Switch prepare"{self.desktop.build(&plan)}else{self.desktop.launch(&plan)};
                    match result{Ok(child)=>{self.job=Some((child,name.into()));self.job_title=Some(selected.title_id.clone());self.status=format!("{name} started; logs are in {}",self.desktop.root.join("logs").display());},Err(e)=>self.status=e}
                }
                ui.add_space(10.);

                egui::CollapsingHeader::new("Saves").default_open(false).show(ui,|ui|{
                    ui.label(format!("{} save: {}",slot,nebby_desktop::pokev::save_dir(&root,slot).display()));
                    ui.horizontal_wrapped(|ui|{
                        if ui.button("Back up current save").clicked(){match nebby_desktop::pokev::backup_save(&root,slot){Ok(path)=>self.status=format!("Backup created at {}",path.display()),Err(e)=>self.status=e}}
                        if ui.button("Import save folder…").clicked(){if let Some(path)=picker(||rfd::FileDialog::new().pick_folder()){match nebby_desktop::pokev::import_save(&root,slot,&path){Ok(())=>self.status="Save imported; the previous save was backed up.".into(),Err(e)=>self.status=e}}}
                        if ui.button("Open save folder").clicked(){if let Err(e)=self.desktop.open_folder(&nebby_desktop::pokev::save_dir(&root,slot)){self.status=e;}}
                    });
                    let backups=nebby_desktop::pokev::list_backups(&root,slot);
                    ui.separator();
                    ui.label("Backups");
                    if backups.is_empty(){ui.small("No backups yet.");}
                    for backup in backups.iter().take(8){
                        ui.horizontal(|ui|{
                            ui.label(backup.file_name().and_then(|n|n.to_str()).unwrap_or("backup"));
                            if ui.button("Restore").clicked(){match nebby_desktop::pokev::restore_save(&root,slot,backup){Ok(())=>self.status="Backup restored; the previous save was backed up too.".into(),Err(e)=>self.status=e}}
                        });
                    }
                });

                egui::CollapsingHeader::new("Online play (Nextendo)").default_open(false).show(ui,|ui|{
                    let mut online=self.switch_settings.pokev.online_enabled;
                    if ui.checkbox(&mut online,"Enable Nextendo Online").changed(){
                        self.switch_settings.pokev.online_enabled=online;
                        if let Err(e)=nebby_desktop::pokev::set_online(&root,online){self.status=e;}
                    }
                    if self.nextendo.logged_in(){
                        let name=self.nextendo.profile().map(|p|p.username.clone()).unwrap_or_else(||"Nextendo account".into());
                        ui.horizontal_wrapped(|ui|{
                            ui.label(RichText::new(format!("Signed in as {name}")).color(GOLD));
                            if ui.button("Open profile").clicked(){self.profile_open=true;}
                            if ui.button("Sign out").clicked(){self.nextendo.sign_out();self.switch_settings.pokev.nextendo_account.clear();self.switch_settings.pokev.nextendo_pid=0;}
                        });
                        if self.nextendo.profile().is_some_and(|p|!p.online){ui.small("Sign in again to finish setting up online play.");}
                    }else if ui.add_enabled(!self.nextendo.busy(),egui::Button::new("Sign in to Nextendo")).clicked(){
                        if let Err(e)=self.nextendo.begin(){self.status=e;}
                    }
                    if !self.nextendo.status.is_empty(){ui.small(&self.nextendo.status);}
                });

                egui::CollapsingHeader::new("Advanced game files").default_open(false).show(ui,|ui|{
                    ui.small("Only needed if your game dump includes an update, DLC, or encrypted files that require keys.");
                    ui.label("Data folder");changed|=ui.add(egui::TextEdit::singleline(&mut self.switch_settings.pokev.data_root).desired_width(f32::INFINITY)).changed();
                    for(label,value)in[("Base game",&mut self.switch_settings.pokev.game),("4.0.0 update (optional)",&mut self.switch_settings.pokev.update),("DLC 1 (optional)",&mut self.switch_settings.pokev.dlc1),("DLC 2 (optional)",&mut self.switch_settings.pokev.dlc2),("prod.keys (optional)",&mut self.switch_settings.pokev.keys),("title.keys (optional)",&mut self.switch_settings.pokev.title_keys)]{
                        ui.label(label);changed|=ui.add(egui::TextEdit::singleline(value).desired_width(f32::INFINITY)).changed();
                    }
                    ui.horizontal_wrapped(|ui|{
                        if ui.button("Choose data folder…").clicked(){if let Some(path)=picker(||rfd::FileDialog::new().pick_folder()){self.switch_settings.pokev.data_root=path.to_string_lossy().into_owned();changed=true;}}
                        if ui.button("Open data folder").clicked(){if let Err(e)=self.desktop.open_folder(&root){self.status=e;}}
                    });
                });

                egui::CollapsingHeader::new("Graphics & display").default_open(false).show(ui,|ui|{
                    let mut graphics=self.switch_settings.pokev.graphics();
                    if switch_graphics_ui(ui,&mut graphics){if let Err(e)=graphics.save(&root){self.status=e;}}
                    ui.small("These options are written to the Switch runtime's larecomp.ini. Restart the game to apply. 60 FPS is a target, not a guarantee.");
                });
                if changed {if let Err(e)=self.switch_settings.pokev.write_files(){self.status=e;}}
                if let Err(e)=serde_json::to_vec_pretty(&self.switch_settings).map_err(|e|e.to_string()).and_then(|bytes|std::fs::write(self.desktop.root.join("configs/switch.json"),bytes).map_err(|e|e.to_string())){self.status=e;}
                });
                return;
            }
            if selected.backend==nebby_core::library::RuntimeBackend::Zakuro{
                ui.add_space(26.);
                cosmic_hero(ui,&selected.name,"EXPERIMENTAL · ZAKURO ONLY",self.artwork.get(&format!("{}-heroes{}",selected.title_id,if self.library.games.contains_key(&selected.title_id){""}else{"-dim"})));
                ui.add_space(16.);
                ui.label("Uses Zakuro.");
                if ui.add_enabled(self.job.is_none(),egui::Button::new("Import game")).clicked(){self.import_game();}
                if let Some(game)=self.library.games.get(&self.selected).cloned(){
                    ui.label(format!("{} / {}",game.region,game.revision));
                    let runtime=managed_tool("zakuro",std::path::Path::new(&self.config.workspace)).to_string_lossy().into_owned();
                    let ready=std::path::Path::new(&runtime).is_file();
                    if ui.add_enabled(ready&&self.job.is_none(),egui::Button::new("Play experimentally")).clicked(){
                        let plan=CommandPlan{executable:runtime,arguments:vec![game.content_path],environment:Default::default(),unset_environment:vec![],working_directory:self.desktop.root.to_string_lossy().into_owned()};
                        match self.desktop.launch(&plan){Ok(child)=>self.job=Some((child,"Zakuro".into())),Err(e)=>self.status=e}
                    }
                    if !ready{ui.label("MISSING · Managed Zakuro runtime");}
                }
                return;
            }
            egui::ScrollArea::vertical().show(ui, |ui| {
                ui.add_space(18.);
                let title=self.title();
                let status=if title.id=="000400000011C500"{"NATIVE PREVIEW"}else{"NATIVE"};
                let subtitle=format!("{} / {} · {status}",title.region,title.revision);
                cosmic_hero(ui,&title.name,&subtitle,self.artwork.get(&format!("{}-heroes",title.id)));
                ui.add_space(12.);
                if ui.add_enabled(self.job.is_none(),egui::Button::new("Import game")).clicked(){self.import_game();}
                ui.separator();
                ui.columns(2, |cols| {
                    egui::Frame::group(cols[1].style())
                        .corner_radius(12)
                        .fill(Color32::from_rgb(27, 25, 46))
                        .inner_margin(16.)
                        .show(&mut cols[1], |ui| {
                            ui.heading("Graphics & display");
                            egui::ComboBox::from_id_salt("render_resolution")
                                .selected_text(format!("Render resolution: {}×",self.config.graphics.render_scale))
                                .show_ui(ui,|ui|{
                                    for scale in 1..=6{
                                        if ui.selectable_value(&mut self.config.graphics.render_scale,scale,format!("{scale}× native")).changed(){self.dirty=true;}
                                    }
                                });
                            egui::ComboBox::from_id_salt("native_window_resolution")
                                .selected_text(format!("Window: {}×{}",self.config.graphics.window_width,self.config.graphics.window_height))
                                .show_ui(ui,|ui|{
                                    for (w,h) in [(960,540),(1280,720),(1600,900),(1920,1080)]{
                                        let selected=self.config.graphics.window_width==w&&self.config.graphics.window_height==h;
                                        if ui.selectable_label(selected,format!("{w}×{h}")).clicked(){self.config.graphics.window_width=w;self.config.graphics.window_height=h;self.dirty=true;}
                                    }
                                });
                            ui.small("Saved per game. Applies on next launch.");
                            ui.add_space(10.);
                            ui.label(RichText::new("Runtime · Native").color(LILAC));
                        });
                    egui::Frame::group(cols[0].style())
                        .corner_radius(12)
                        .fill(Color32::from_rgb(27, 25, 46))
                        .inner_margin(16.)
                        .show(&mut cols[0], |ui| {
                            ui.heading("Play & build");
                            let build_state=if self.job_title.as_deref()==Some(self.config.title.as_str())&&self.job.as_ref().is_some_and(|(_,name)|name=="Build"){nebby_core::library::BuildState::Building}else{self.cached_build_state()};
                            ui.label(RichText::new(format!("Build: {}",build_state.label())).color(LILAC));
                            let ready=self.library.games.contains_key(&self.config.title)&&self.desktop.verify(&self.config,self.title()).iter().all(|(_,ok)|*ok);
                            if ready&&build_state!=nebby_core::library::BuildState::Ready{
                                ui.label("Existing build available. Updating is optional.");
                            }
                            if ui.add_enabled(ready&&self.job.is_none(),egui::Button::new(RichText::new("▶  Play").size(18.)).fill(Color32::from_rgb(90,66,211))).clicked(){self.start(false);}
                            if ui.add_enabled(self.job.is_none()&&self.library.games.contains_key(&self.config.title)&&std::env::var("NEBBY_PORTABLE").as_deref()!=Ok("1"),egui::Button::new("Build / Update Recomp")).clicked(){self.start(true);}
                            if let Some(progress)=self.build_progress.as_ref().filter(|_|self.job_title.as_deref()==Some(self.config.title.as_str())) {
                                ui.add(egui::ProgressBar::new(progress.fraction()).animate(true).text(format!("{} · estimated {:.0}%",progress.label,progress.fraction()*100.)));
                                ui.small(progress.timing()).on_hover_text("Approximate ETA from elapsed time, build stages and compiler progress. Cache hits and linking can change it.");
                            }
                            if ui.add_enabled(self.job.is_none(),egui::Button::new("Choose existing build…")).clicked(){
                                if let Some(path)=picker(||rfd::FileDialog::new().pick_file()){
                                    self.config.runtime_executables.insert(self.config.title.clone(),path.to_string_lossy().into_owned());
                                    self.dirty=true;
                                    self.status="Existing build selected. No recompilation needed.".into();
                                }
                            }
                            if self.config.runtime_executables.contains_key(&self.config.title)&&ui.button("Use default build").clicked(){
                                self.config.runtime_executables.remove(&self.config.title);
                                self.dirty=true;
                            }
                            ui.add_space(12.);

                        });
                });
                ui.add_space(14.);
                ui.add_space(12.);
                egui::CollapsingHeader::new("Keyboard controls — selected game").show(ui,|ui|{
                    let title_id=self.config.title.clone();
                    let bindings=self.config.keybinds.entry(title_id.clone()).or_insert_with(default_keybinds);
                    ui.add_enabled_ui(self.job.is_none(),|ui|{
                        egui::Grid::new("game-keybind-grid").num_columns(2).show(ui,|ui|{
                            for(action,key)in bindings.iter_mut(){
                                ui.label(action.replace('_'," "));
                                egui::ComboBox::from_id_salt((&title_id,action)).selected_text(key.as_str()).show_ui(ui,|ui|{for candidate in keyboard_keys(){if ui.selectable_value(key,(*candidate).into(),*candidate).changed(){self.dirty=true;}}});
                                ui.end_row();
                            }
                        });
                        if ui.button("Reset keyboard defaults").clicked(){*bindings=default_keybinds();self.dirty=true;}
                    });
                });
                egui::CollapsingHeader::new("Controller & button prompts").show(ui,|ui|{
                    let id=self.config.title.clone();
                    let settings=self.config.controllers.entry(id.clone()).or_default();
                    let keys=self.config.keybinds.get(&id).cloned().unwrap_or_else(default_keybinds);
                    self.dirty|=self.controllers.ui(ui,&id,settings,&keys,false,self.job.is_none());
                });
                egui::Frame::group(ui.style())
                    .corner_radius(12)
                    .fill(Color32::from_rgb(27, 25, 46))
                    .inner_margin(14.)
                    .show(ui, |ui| {
                        ui.set_width(ui.available_width());
                        ui.heading("Status");
                        for (n, ok) in self.desktop.verify(&self.config, self.title()) {
                            ui.label(
                                RichText::new(format!(
                                    "{}  {n}",
                                    if ok { "READY" } else { "MISSING" }
                                ))
                                .color(if ok {
                                    Color32::from_rgb(132, 207, 193)
                                } else {
                                    GOLD
                                }),
                            );
                        }
                        ui.add_space(6.);
                        ui.horizontal(|ui| {
                            if ui.button("Builds").clicked() {
                                self.folder(PathBuf::from(join(
                                    &self.config.workspace,
                                    "static-recomp-work/native-renderer/moon-target/release",
                                )));
                            }
                            if ui.button("Saves").clicked() {
                                self.folder(PathBuf::from(&self.config.save_root));
                            }
                            if ui.button("Mods").clicked() {
                                self.folder(self.desktop.root.join("mods"));
                            }
                        });
                    });
            });
        });
        let mut import_open=self.import_open;
        let mut imported=false;
        egui::Window::new("Import game").open(&mut import_open).default_width(560.).show(ui.ctx(),|ui|{
            ui.label("Choose your own 3DS dump, Switch NSP / XCI / NCA, or extracted Switch folder.");
            ui.small("3DS remains unchanged. Switch containers extract into private Nebby storage; originals are untouched.");
            ui.label("Game file path");
            ui.add(egui::TextEdit::singleline(&mut self.import_path).desired_width(f32::INFINITY));
            ui.horizontal(|ui|{
                if ui.button("Browse…").clicked(){
                    if let Some(path)=picker(||rfd::FileDialog::new().add_filter("Game dumps",&["cxi","3ds","cci","nsp","xci","nca"]).pick_file()){self.import_path=path.to_string_lossy().into_owned();}
                }
                if ui.button("Switch folder…").clicked(){if let Some(path)=picker(||rfd::FileDialog::new().pick_folder()){self.import_path=path.to_string_lossy().into_owned();}}
                if ui.add_enabled(self.job.is_none()&&self.switch_import.is_none()&&!self.import_path.trim().is_empty(),egui::Button::new("Import")).clicked(){
                    imported=self.import_dump(&PathBuf::from(self.import_path.trim()));
                }
            });
            ui.small("You can paste a path if your desktop file picker is unavailable.");
        });
        self.import_open=import_open&&!imported;
        egui::Window::new("Global Settings").open(&mut self.settings_open).default_width(700.).vscroll(true).show(ui.ctx(),|ui|{
            egui::ScrollArea::vertical().id_salt("global-settings-scroll").max_height(560.).show(ui,|ui|{
            self.dirty |= self.enhancements.ui(ui,&mut self.config.global_enhancements);
            ui.separator();
            ui.heading("Sound");
            let mut unavailable=false;
            ui.add_enabled(false,egui::Checkbox::new(&mut unavailable,"Game music and UI sounds"));
            ui.small("No sound pack is installed. Nebby will not fake audio controls.");
            ui.separator();
            ui.heading("Launcher & selected game");
            ui.label("Profile · selected game");
            self.dirty |= ui.text_edit_singleline(&mut self.config.profile).changed();
            ui.add_space(8.);
            ui.label("Native SDK / build workspace · shared");
            ui.horizontal(|ui|{
                self.dirty |= ui.text_edit_singleline(&mut self.config.workspace).changed();
                if ui.button("Browse…").clicked(){
                    if let Some(path)=picker(||rfd::FileDialog::new().pick_folder()){
                        self.config.workspace=path.to_string_lossy().into_owned();self.dirty=true;
                    }
                }
            });
            ui.label("Save directory · selected game; existing saves are not moved");
            ui.horizontal(|ui|{
                self.dirty |= ui.text_edit_singleline(&mut self.config.save_root).changed();
                if ui.button("Choose…").clicked(){
                    if let Some(path)=picker(||rfd::FileDialog::new().pick_folder()){
                        self.config.save_root=path.to_string_lossy().into_owned();self.dirty=true;
                    }
                }
            });
            ui.add_space(8.);
            ui.label(format!("Library and launcher storage: {}",self.desktop.root.display()));
            ui.label("Native build cache is stored in the selected SDK workspace.");
            });
        });
        self.nextendo_profile_window(ui.ctx());
        if self.notifications_open {
            let mut open=self.notifications_open;
            egui::Window::new("Notifications").open(&mut open).default_width(360.).resizable(false).show(ui.ctx(),|ui|{
                let selected=self.library.catalog().into_iter().find(|t|t.title_id==self.selected);
                if let Some(selected)=selected{
                    if selected.backend==nebby_core::library::RuntimeBackend::PokeVRecomp&&!self.switch_settings.pokev.prepared(){ui.label("Game setup needed");ui.small("Choose your game files and prepare the game.");}
                    else{let state=self.cached_build_state();if matches!(state,nebby_core::library::BuildState::Outdated|nebby_core::library::BuildState::NeedsBuild){ui.label("Build update available");ui.small(state.label());}}
                }
                ui.separator();ui.small("No other notifications.");
            });
            self.notifications_open=open;
        }
        let now=ui.input(|i|i.time);
        if self.status!=self.last_status{
            if !self.status.is_empty(){self.toasts.push((self.status.clone(),now));if self.toasts.len()>3{self.toasts.remove(0);}}
            self.last_status=self.status.clone();
        }
        self.toasts.retain(|(_,t)|now-*t<4.5);
        if !self.toasts.is_empty(){ui.ctx().request_repaint_after(std::time::Duration::from_millis(100));}
        for(index,(message,start))in self.toasts.iter().enumerate().rev(){
            let age=(now-*start).max(0.) as f32;let alpha=(1.-age/4.5).clamp(0.,1.);
            egui::Area::new(egui::Id::new(("nebby-toast",index))).anchor(egui::Align2::RIGHT_BOTTOM,egui::vec2(-18.,-52.-index as f32*52.)).order(egui::Order::Foreground).show(ui.ctx(),|ui|{
                egui::Frame::new().fill(Color32::from_rgba_unmultiplied(27,24,52,(245.*alpha) as u8)).stroke(egui::Stroke::new(1.,BORDER.gamma_multiply(alpha))).corner_radius(10.).inner_margin(egui::Margin::symmetric(14,9)).show(ui,|ui|{
                    ui.set_max_width(340.);ui.label(RichText::new(message).size(12.).color(TEXT.gamma_multiply(alpha)));
                });
            });
        }
        self.save_dirty();
    }
}
#[cfg(nebby_embedded_pokev)]
unsafe extern "C" {
    fn pokev_nebby_main(argc: std::os::raw::c_int, argv: *mut *mut std::os::raw::c_char) -> std::os::raw::c_int;
    fn nextendo_auth_test_set_session(session: *const nebby_desktop::nextendo::PokeVSession);
}

#[cfg(nebby_embedded_pokev)]
fn run_embedded_pokev(mut arguments: Vec<String>) -> i32 {
    use std::ffi::CString;
    let executable = std::env::current_exe()
        .map(|path| path.to_string_lossy().into_owned())
        .unwrap_or_else(|_| "nebby".into());
    arguments.insert(0, executable);
    if let Some(path) = std::env::var_os("NEBBY_NEXTENDO_SESSION") {
        match nebby_desktop::nextendo::read_session_file(std::path::Path::new(&path)) {
            Ok(session) => {
                let raw = session.to_pokev();
                unsafe { nextendo_auth_test_set_session(&raw) };
            }
            Err(error) => {
                eprintln!("[nextendo] cannot load Nebby session for the runtime: {error}");
            }
        }
    }
    let Ok(strings) = arguments
        .iter()
        .map(|argument| CString::new(argument.as_str()))
        .collect::<Result<Vec<_>, _>>()
    else {
        eprintln!("[pokev] runtime argument contains a NUL byte");
        return 2;
    };
    let mut pointers: Vec<*mut std::os::raw::c_char> = strings
        .iter()
        .map(|argument| argument.as_ptr().cast_mut())
        .collect();
    unsafe { pokev_nebby_main(pointers.len() as std::os::raw::c_int, pointers.as_mut_ptr()) }
}

fn main() -> eframe::Result {
    let all: Vec<String> = std::env::args().collect();
    if all.get(1).is_some_and(|argument| argument == "--pokev-runtime") {
        #[cfg(nebby_embedded_pokev)]
        {
            std::process::exit(run_embedded_pokev(all[2..].to_vec()));
        }
        #[cfg(not(nebby_embedded_pokev))]
        {
            eprintln!("Nebby was built without the built-in Switch runtime.");
            std::process::exit(2);
        }
    }
    let mut args=all.iter().skip(1);
    let mode=args.next();
    if mode.map(|argument| argument.as_str())==Some("--build-worker"){
        if let Err(error)=nebby_desktop::recomp::worker(args.cloned()){eprintln!("BUILD_ERROR: {error}");std::process::exit(1);}
        return Ok(());
    }
    let icon=egui::IconData{rgba:brand_pixels(),width:128,height:128};
    let options = eframe::NativeOptions {
        viewport: egui::ViewportBuilder::default()
            .with_title("Nebby")
            .with_icon(icon)
            .with_inner_size([1280., 720.])
            .with_min_inner_size([850., 650.]),
        renderer: eframe::Renderer::Glow,
        ..Default::default()
    };
    eframe::run_native(
        "Nebby",
        options,
        Box::new(|cc| Ok(Box::new(Nebby::new(cc).map_err(std::io::Error::other)?))),
    )
}
