use eframe::egui::{self, Color32, RichText};
use nebby_core::*;
use nebby_desktop::*;
use std::{path::PathBuf, process::Child};
mod build_progress;
mod controllers;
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
fn library_card(ui:&mut egui::Ui,title:&nebby_core::library::LibraryTitle,imported:bool,selected:bool,art:Option<&egui::TextureHandle>)->bool{
    let (rect,response)=ui.allocate_exact_size(egui::vec2(ui.available_width(),54.),egui::Sense::click());
    let background=if selected{Color32::from_rgb(43,35,77)}else if response.hovered(){Color32::from_rgb(30,30,51)}else{Color32::from_rgb(20,21,39)};
    let foreground=if imported{Color32::from_rgb(234,229,246)}else{Color32::from_rgb(151,150,173)};
    let p=ui.painter();p.rect_filled(rect,8.,background);
    if selected{p.rect_stroke(rect,8.,egui::Stroke::new(1.,Color32::from_rgb(132,109,220)),egui::StrokeKind::Inside);}
    let badge=egui::Rect::from_center_size(egui::pos2(rect.left()+23.,rect.center().y),egui::vec2(32.,36.));
    let badge_background=if imported{Color32::from_rgb(31,40,70)}else{Color32::from_rgb(34,34,47)};
    p.rect_filled(badge,5.,badge_background);
    let sun=title.name.contains("Sun");
    let accent=if !imported{Color32::from_rgb(124,124,141)}else if sun{GOLD}else{Color32::from_rgb(169,181,247)};
    p.circle_filled(badge.center(),10.,accent);
    if !sun{p.circle_filled(badge.center()+egui::vec2(-4.,-3.),8.5,badge_background);}
    if let Some(art)=art{
        let image_rect=if title.backend==nebby_core::library::RuntimeBackend::PokopiaStatic {
            let size=art.size_vec2();
            egui::Rect::from_center_size(badge.center(),size*(badge.width()/size.x).min(badge.height()/size.y))
        }else{badge};
        p.image(art.id(),image_rect,egui::Rect::from_min_max(egui::pos2(0.,0.),egui::pos2(1.,1.)),Color32::WHITE);
    }
    let left=rect.left()+47.;
    p.text(egui::pos2(left,rect.top()+11.),egui::Align2::LEFT_TOP,&title.name,egui::FontId::proportional(12.),foreground);
    p.circle_filled(egui::pos2(left+3.,rect.top()+37.),2.5,if imported{Color32::from_rgb(124,207,185)}else{Color32::from_rgb(103,102,120)});
    p.text(egui::pos2(left+10.,rect.top()+30.),egui::Align2::LEFT_TOP,if imported{"Imported"}else{"Not imported"},egui::FontId::proportional(10.),foreground);
    response.on_hover_text(if imported{"Open game details"}else{"Select to import your own compatible game dump"}).clicked()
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
fn cosmic_hero(ui:&mut egui::Ui,name:&str,subtitle:&str,art:Option<&egui::TextureHandle>){
    let (rect,_)=ui.allocate_exact_size(egui::vec2(ui.available_width(),200.),egui::Sense::hover());
    let p=ui.painter();
    p.rect_filled(rect,14.,Color32::from_rgb(17,23,51));
    if let Some(art)=art{p.image(art.id(),rect,egui::Rect::from_min_max(egui::pos2(0.,0.),egui::pos2(1.,1.)),Color32::from_rgb(100,100,120));}
    for i in 0..72{
        let x=rect.left()+((i*137+23)%997)as f32/997.*rect.width();
        let y=rect.top()+((i*67+11)%193)as f32/193.*rect.height();
        p.circle_filled(egui::pos2(x,y),if i%9==0{1.5}else{0.7},Color32::from_rgba_unmultiplied(130,168,235,if i%9==0{180}else{60}));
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
fn switch_graphics_ui(ui:&mut egui::Ui,g:&mut nebby_desktop::switch::graphics::Settings)->bool{
    let mut changed=false;
    changed|=graphics_number(ui,"Internal resolution",&mut g.render_percent,&[(25,"25%"),(50,"50%"),(75,"75%"),(100,"100% · native"),(125,"125%"),(150,"150%"),(200,"200%")]);
    changed|=graphics_number(ui,"Texture detail",&mut g.texture_detail,&[(0,"Native"),(1,"Medium · +1 mip"),(2,"Low · +2 mips")]);
    ui.small("Texture detail uses the game's mipmaps. It does not replace assets or reduce texture allocations; textures without mipmaps stay unchanged.");
    changed|=graphics_number(ui,"Anisotropic filtering",&mut g.anisotropy,&[(0,"Automatic"),(1,"Off"),(2,"2×"),(4,"4×"),(8,"8×"),(16,"16×")]);
    changed|=graphics_text(ui,"Anti-aliasing",&mut g.antialiasing,&[("none","Off"),("fxaa","FXAA"),("smaa","SMAA")]);
    changed|=graphics_text(ui,"Upscaling filter",&mut g.scaling_filter,&[("nearest","Nearest"),("bilinear","Bilinear"),("bicubic","Bicubic"),("fsr","FSR")]);
    changed|=graphics_text(ui,"VSync",&mut g.vsync,&[("fifo","On"),("mailbox","Mailbox"),("immediate","Off · may tear")]);
    changed|=ui.checkbox(&mut g.shader_cache,"Disk shader cache").changed();
    ui.add_enabled(false,egui::Label::new("Render distance: game-controlled · not supported yet"));
    ui.small("Saved separately for this game. Restart the game to apply. Requires an updated Nemo build. Lower graphics settings won't fix CPU bottlenecks.");
    if ui.button("Reset graphics").clicked(){*g=Default::default();changed=true;}
    changed
}
struct Nebby {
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
}
impl Nebby {
    fn new(cc: &eframe::CreationContext<'_>) -> Result<Self, String> {
        // The launcher uses dark custom panels; Windows' default light theme
        // must not replace their foreground/widget contrast after startup.
        cc.egui_ctx.set_theme(egui::ThemePreference::Dark);
        let mut v = egui::Visuals::dark();
        v.panel_fill = Color32::from_rgb(18, 18, 36);
        v.window_fill = Color32::from_rgb(31, 27, 51);
        v.override_text_color = Some(Color32::from_rgb(234, 229, 246));
        v.widgets.inactive.bg_fill = Color32::from_rgb(43, 36, 66);
        v.widgets.hovered.bg_fill = Color32::from_rgb(68, 49, 98);
        v.selection.bg_fill = Color32::from_rgb(88, 62, 128);
        cc.egui_ctx.set_visuals(v);
        let mut style = (*cc.egui_ctx.style_of(egui::Theme::Dark)).clone();
        style.spacing.item_spacing = egui::vec2(12., 10.);
        style.spacing.button_padding = egui::vec2(18., 10.);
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
                let image=image.resize(1920,900,image::imageops::FilterType::Lanczos3);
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
        Ok(Self {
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
        })
    }
    fn title(&self) -> &Title {
        self.titles
            .iter()
            .find(|t| t.id == self.config.title)
            .unwrap_or(&self.titles[0])
    }
    fn import_game(&mut self){
        self.import_open=true;
    }
    fn import_dump(&mut self,path:&std::path::Path)->bool{
            let extension=path.extension().and_then(|e|e.to_str()).unwrap_or("").to_ascii_lowercase();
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
            match child.try_wait() {
                Ok(Some(s)) => {
                    self.status = if s.success(){format!("{name} finished")}else{format!("{name} failed ({s}) · View log")};
                    self.job = None;
                    if s.success()&&self.job_title.as_deref()==Some(nebby_desktop::pokopia::TITLE_ID){
                        match self.desktop.load_library(){Ok(library)=>self.library=library,Err(error)=>self.status=error}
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
        if self.log_open{
            egui::Window::new("Logs").open(&mut self.log_open).default_size([800.,450.]).show(ui.ctx(),|ui|{
                ui.horizontal(|ui|{for category in ["launch","build"]{ui.selectable_value(&mut self.log_category,category.into(),if category=="launch"{"Runtime / Zakuro"}else{"Recomp / Build"});}});
                let path=self.desktop.root.join("logs").join(format!("{}.log",self.log_category));
                let text=log_tail(&path);
                egui::ScrollArea::both().stick_to_bottom(true).show(ui,|ui|{ui.label(RichText::new(text).monospace());});
            });
        }
        egui::Panel::bottom("status")
            .resizable(false)
            .show(ui, |ui| {
                if ui.button("View log").clicked(){self.log_open=true;}
                if !self.status.is_empty(){ui.label(RichText::new(&self.status).color(GOLD));}
            });
        egui::Panel::left("moon-sidebar")
            .resizable(false)
            .exact_size(215.)
            .show(ui, |ui| {
                ui.spacing_mut().item_spacing=egui::vec2(8.,5.);
                ui.spacing_mut().button_padding=egui::vec2(10.,6.);
                egui::ScrollArea::vertical().id_salt("library-sidebar-scroll").max_height((ui.available_height()-42.).max(100.)).show(ui,|ui|{
                ui.add_space(12.);
                ui.vertical_centered(|ui| {
                    ui.image((self.icon.id(), egui::vec2(76., 72.)));
                    ui.label(RichText::new("NEBBY").size(32.).color(LILAC).strong());
                });
                ui.add_space(14.);
                ui.separator();
                ui.label(RichText::new("LIBRARY").size(11.).color(LILAC));
                for backend in [nebby_core::library::RuntimeBackend::NativeRecomp,nebby_core::library::RuntimeBackend::Nemo,nebby_core::library::RuntimeBackend::PokopiaStatic,nebby_core::library::RuntimeBackend::Zakuro]{
                    ui.add_space(12.);
                    ui.label(RichText::new(match backend{nebby_core::library::RuntimeBackend::NativeRecomp=>"NATIVE · 3DS",nebby_core::library::RuntimeBackend::Nemo=>"SWITCH · NEMO PREVIEW",nebby_core::library::RuntimeBackend::PokopiaStatic=>"NATIVE · SWITCH 2",_=>"EXPERIMENTAL · ZAKURO ONLY"}).size(11.).color(LILAC));
                    for t in self.library.catalog().into_iter().filter(|t|t.backend==backend){
                        let imported=self.library.games.contains_key(&t.title_id);
                        let key=format!("{}-grids{}",t.title_id,if imported{""}else{"-dim"});
                        if library_card(ui,&t,imported,self.selected==t.title_id,self.artwork.get(&key)){
                            self.selected=t.title_id.clone();
                            if let Some(native)=self.titles.iter().find(|n|n.id==t.title_id){self.config.select_title(native);self.dirty=true;}
                        }
                    }
                }
                });
                ui.separator();
                if ui.button("⚙ Settings").clicked(){self.settings_open=true;}
            });
        egui::CentralPanel::default().show(ui, |ui| {
            let selected=self.library.catalog().into_iter().find(|t|t.title_id==self.selected).unwrap();
            if selected.backend==nebby_core::library::RuntimeBackend::PokopiaStatic {
                ui.add_space(20.);
                cosmic_hero(ui,&selected.name,"Native Switch 2",self.artwork.get(&format!("{}-heroes",selected.title_id)));
                let imported=nebby_desktop::pokopia::imported();
                let ready=nebby_desktop::pokopia::ready();
                let idle=self.job.is_none()&&self.switch_import.is_none();
                ui.label(if ready {"Pokopia 2.0.1a · Ready to play · 60 FPS target"}
                    else if imported {"Pokopia imported · Build required"}
                    else {"Import your existing Pokopia recompilation project to begin."});
                ui.small("Linux x86_64. Pokopia uses its own save profile. Android is not available yet.");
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
            if selected.backend==nebby_core::library::RuntimeBackend::Nemo{
                egui::ScrollArea::vertical().id_salt("switch-content").show(ui,|ui|{
                let cpu=self.switch_settings.cpu_backends.get(&selected.title_id).copied().unwrap_or_default();
                ui.add_space(20.);cosmic_hero(ui,&selected.name,cpu.label(),self.artwork.get(&format!("{}-heroes{}",selected.title_id,if self.library.games.contains_key(&selected.title_id){""}else{"-dim"})));
                ui.label("Violet is verified in Nemo; other Switch titles are unverified. Updates/DLC alone cannot boot.");
                let idle=self.job.is_none()&&self.switch_import.is_none();
                if ui.add_enabled(idle,egui::Button::new("Import Switch game")).clicked(){self.import_game();}
                if let Some(game)=self.library.games.get(&self.selected).cloned(){
                    let prepared=selected.title_id==nebby_desktop::switch::violet::TITLE_ID && self.switch_settings.violet.prepared();
                    if prepared{ui.label(if cpu==nebby_desktop::switch::CpuBackend::WonderStatic{"Violet 4.0.0 · precompiled static CPU"}else if self.switch_settings.violet.fps_60{"Violet 4.0.0 · dynamic 60 FPS"}else{"Violet 4.0.0 · standard frame rate"});}else{ui.label(&game.revision);}
                    if ui.add_enabled(idle,egui::Button::new("Play with Nemo")).clicked(){
                        let plan=nebby_desktop::switch::launch_plan(&game,&self.switch_settings,&self.desktop.root);
                        match plan.and_then(|p|self.desktop.launch(&p)){Ok(child)=>{self.job=Some((child,"Nemo".into()));self.status="Nemo running; view runtime log for details.".into();},Err(e)=>self.status=e}
                    }
                    if ui.add_enabled(idle&&!self.switch_settings.source.is_empty(),egui::Button::new("Build / Update Switch Recomp")).clicked(){
                        let plan=if cpu==nebby_desktop::switch::CpuBackend::WonderStatic {
                            if selected.title_id==nebby_desktop::switch::violet::TITLE_ID && self.switch_settings.violet.prepared() {
                                nebby_desktop::switch::violet::static_build_plan(&self.switch_settings,&self.desktop.root)
                            }else{Err("Use the offline static-title builder for this game version; hybrid compilation was not selected".into())}
                        }else{Ok(CommandPlan{executable:std::env::current_exe().unwrap().to_string_lossy().into_owned(),arguments:vec!["--nemo-build-worker".into(),self.switch_settings.source.clone(),game.content_path.clone(),self.desktop.root.to_string_lossy().into_owned()],environment:Default::default(),unset_environment:vec![],working_directory:self.desktop.root.to_string_lossy().into_owned()})};
                        match plan.and_then(|p|self.desktop.build(&p)){Ok(child)=>self.job=Some((child,"Nemo build".into())),Err(e)=>self.status=e}
                    }
                    if ui.button("Extracted files").clicked(){self.folder(game.content_path.into());}
                }
                ui.separator();ui.heading("Switch settings");
                let mut changed=false;
                if selected.title_id==nebby_desktop::switch::violet::TITLE_ID {
                    egui::CollapsingHeader::new("Violet version & performance").default_open(true).show(ui,|ui|{
                        ui.add_enabled_ui(idle,|ui|{
                            let violet=&mut self.switch_settings.violet;
                            if ui.checkbox(&mut violet.update_400,"Use Pokémon Violet 4.0.0").changed(){
                                if !violet.update_400{violet.fps_60=false;}changed=true;
                            }
                            if ui.add_enabled(cpu==nebby_desktop::switch::CpuBackend::Hybrid,egui::Checkbox::new(&mut violet.fps_60,"60 FPS (dynamic game timing)")).changed(){
                                if violet.fps_60{violet.update_400=true;}changed=true;
                            }
                            if violet.prepared(){
                                ui.small("Uses the separate update save. Turn 4.0.0 off to return to the base game.");
                            }
                            ui.small(if cpu==nebby_desktop::switch::CpuBackend::WonderStatic{"The 60 FPS patch needs its own precompiled build."}else{"60 FPS is a target; beach testing averages about 55 FPS. GPU freezes can occur."});
                            let graphics=self.switch_settings.graphics.entry(selected.title_id.clone()).or_default();
                            let mut enhanced=graphics.render_percent==125;
                            if ui.checkbox(&mut enhanced,"Enhanced graphics (125% render scale)").changed(){
                                graphics.render_percent=if enhanced{125}else{100};changed=true;
                            }
                            ui.small("Custom supersampling; not the native Switch 2 profile. More options under Graphics & display.");
                        });
                    });
                }
                let mut selected_static=false;
                ui.add_enabled_ui(idle,|ui|{
                    let backend=self.switch_settings.cpu_backends.entry(selected.title_id.clone()).or_default();
                    ui.horizontal(|ui|{ui.label("CPU backend");egui::ComboBox::from_id_salt((selected.title_id.clone(),"cpu-backend")).selected_text(backend.label()).show_ui(ui,|ui|{
                        for choice in [nebby_desktop::switch::CpuBackend::Hybrid,nebby_desktop::switch::CpuBackend::WonderStatic]{if ui.selectable_value(backend,choice,choice.label()).changed(){changed=true;selected_static=choice==nebby_desktop::switch::CpuBackend::WonderStatic;}}
                    });});
                    if *backend==nebby_desktop::switch::CpuBackend::WonderStatic{
                        ui.small("Strict static execution; no JIT fallback. Requires a matching compiled game bundle.");
                        ui.label("WonderRecomp bundle (blank: discover in Nemo source build)");
                        changed|=ui.text_edit_singleline(&mut self.switch_settings.wonder_bundle).changed();
                        if ui.button("Choose WonderRecomp bundle…").clicked(){if let Some(path)=rfd::FileDialog::new().pick_file(){self.switch_settings.wonder_bundle=path.to_string_lossy().into_owned();changed=true;}}
                    }
                });
                if selected_static && selected.title_id==nebby_desktop::switch::violet::TITLE_ID {self.switch_settings.violet.fps_60=false;}
                ui.collapsing("Controller & button prompts",|ui|{
                    let settings=self.switch_settings.controllers.entry(selected.title_id.clone()).or_default();
                    let mut keys=default_keybinds();keys.extend(std::collections::BTreeMap::from([("x".into(),"C".into()),("y".into(),"V".into()),("zl".into(),"1".into()),("zr".into(),"3".into())]));
                    changed|=self.controllers.ui(ui,&selected.title_id,settings,&keys,true,idle);
                });
                ui.collapsing("Graphics & display",|ui|{
                    let graphics=self.switch_settings.graphics.entry(selected.title_id.clone()).or_default();
                    changed|=switch_graphics_ui(ui,graphics);
                });
                if selected.title_id=="01008F6008C5E000" {
                    egui::CollapsingHeader::new("Mods").show(ui,|ui|{
                        ui.add_enabled_ui(idle,|ui|{
                        let camera=&mut self.switch_settings.mouse_look;
                        changed|=ui.checkbox(&mut camera.enabled,"Native Mouse Look (experimental)").changed();
                        ui.small("F8: capture/toggle mouse · Esc: release. Requires updated Nemo.");
                        ui.small("House camera remains fixed. Outdoor visuals are not yet verified.");
                        ui.add_enabled_ui(camera.enabled,|ui|{
                            ui.horizontal(|ui|{
                                ui.label("Sensitivity (radians/count)");
                                changed|=ui.add(egui::DragValue::new(&mut camera.sensitivity).speed(0.0001).range(0.00001..=0.1)).changed();
                            });
                            changed|=ui.checkbox(&mut camera.invert_y,"Invert Y").changed();
                        });
                        });
                    });
                }
                for(label,value)in[("Nemo executable",&mut self.switch_settings.runtime),("Prepared Nemo source checkout",&mut self.switch_settings.source),("hactool executable",&mut self.switch_settings.extractor),("Your prod.keys (optional for plaintext input)",&mut self.switch_settings.keys)]{
                    ui.label(label);changed|=ui.add(egui::TextEdit::singleline(value).desired_width(f32::INFINITY)).changed();
                }
                ui.small("Rights-encrypted content also needs your own title.keys in ~/.switch (hactool default). Keys and games are never downloaded; keys are never logged.");
                ui.small("Nemo currently keeps saves in its executable's portable user/ folder. Existing saves are not imported or overwritten by Nebby.");
                if changed{match serde_json::to_vec_pretty(&self.switch_settings).map_err(|e|e.to_string()).and_then(|bytes|std::fs::write(self.desktop.root.join("configs/switch.json"),bytes).map_err(|e|e.to_string())){Ok(())=>{},Err(e)=>self.status=e}}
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
                                    for scale in 1..=4{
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
                            egui::CollapsingHeader::new("Mods").show(ui,|ui|{
                            if ui.button("Import mod descriptor…").clicked() {
                                if let Some(p) = picker(||rfd::FileDialog::new()
                                    .add_filter("Nebby mod", &["json"])
                                    .pick_file())
                                {
                                    match self.desktop.install_mod(&p) {
                                        Ok(m) => {
                                            self.mods.retain(|old| old.id != m.id);
                                            self.status =
                                                format!("Installed {} • enable it above", m.name);
                                            self.mods.push(m);
                                        }
                                        Err(e) => self.status = e,
                                    }
                                }
                            }
                            ui.label("Only installed patches can be enabled.");
                            for m in &self.mods {
                                if !m.titles.contains(&self.config.title) {
                                    continue;
                                }
                                let mut enabled =
                                    self.config.mods.get(&m.id).copied().unwrap_or(false);
                                if ui
                                    .add_enabled(
                                        m.available,
                                        egui::Checkbox::new(&mut enabled, &m.name),
                                    )
                                    .changed()
                                {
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
                            }
                            });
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
        egui::Window::new("Settings").open(&mut self.settings_open).default_width(560.).show(ui.ctx(),|ui|{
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
        if self.dirty {
            self.build_state_cache=None;
            match self.desktop.save(&self.config) {
                Ok(()) => {
                    self.dirty = false;
                }
                Err(e) => self.status = format!("Settings not saved: {e}"),
            }
        }
    }
}
fn main() -> eframe::Result {
    let mut args=std::env::args().skip(1);
    let mode=args.next();
    if mode.as_deref()==Some("--nemo-build-worker"){
        let values=args.collect::<Vec<_>>();
        let result=if values.len()==3{nebby_desktop::switch::build(std::path::Path::new(&values[0]),std::path::Path::new(&values[1]),std::path::Path::new(&values[2]))}else{Err("Nemo build worker needs source, title root and cache root".into())};
        if let Err(e)=result{eprintln!("NEMO_BUILD_ERROR: {e}");std::process::exit(1);}return Ok(());
    }
    if mode.as_deref()==Some("--build-worker"){
        if let Err(error)=nebby_desktop::recomp::worker(args){eprintln!("BUILD_ERROR: {error}");std::process::exit(1);}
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
