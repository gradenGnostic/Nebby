use eframe::egui::{self, Color32, RichText};
use nebby_core::*;
use nebby_desktop::*;
use std::{path::PathBuf, process::Child};
const LILAC: Color32 = Color32::from_rgb(192, 165, 243);
const GOLD: Color32 = Color32::from_rgb(240, 209, 139);
struct Nebby {
    desktop: Desktop,
    titles: Vec<Title>,
    mods: Vec<ModDescriptor>,
    config: Config,
    icon: egui::TextureHandle,
    status: String,
    job: Option<(Child, String)>,
    dirty: bool,
}
impl Nebby {
    fn new(cc: &eframe::CreationContext<'_>) -> Result<Self, String> {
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
        let (titles, mods) = manifests()?;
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
        let image = image::load_from_memory(include_bytes!("../../../assets/nebby.png"))
            .map_err(|e| e.to_string())?
            .to_rgba8();
        let size = [image.width() as usize, image.height() as usize];
        let icon = cc.egui_ctx.load_texture(
            "Nebby",
            egui::ColorImage::from_rgba_unmultiplied(size, image.as_raw()),
            egui::TextureOptions::LINEAR,
        );
        Ok(Self {
            desktop,
            titles,
            mods,
            config,
            icon,
            status: "Ready for your next adventure.".into(),
            job: None,
            dirty: false,
        })
    }
    fn title(&self) -> &Title {
        self.titles
            .iter()
            .find(|t| t.id == self.config.title)
            .unwrap_or(&self.titles[0])
    }
    fn start(&mut self, build: bool) {
        if self.job.is_some() {
            return;
        }
        let result = if build {
            self.desktop.build(&build_plan(&self.config, self.title()))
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
            }
            Err(e) => self.status = e,
        }
    }
    fn folder(&mut self, p: PathBuf) {
        if let Err(e) = self.desktop.open_folder(&p) {
            self.status = e;
        }
    }
}
impl eframe::App for Nebby {
    fn ui(&mut self, ui: &mut egui::Ui, _frame: &mut eframe::Frame) {
        if let Some((child, name)) = &mut self.job {
            match child.try_wait() {
                Ok(Some(s)) => {
                    self.status = format!("{name} finished: {s}");
                    self.job = None;
                }
                Err(e) => {
                    self.status = e.to_string();
                    self.job = None;
                }
                _ => {}
            }
        }
        ui.ctx()
            .request_repaint_after(std::time::Duration::from_millis(250));
        egui::Panel::bottom("status")
            .resizable(false)
            .show(ui, |ui| {
                ui.label(RichText::new(&self.status).color(GOLD));
                ui.label(
                    RichText::new("Static recomp / native controls / original 3DS screens")
                        .size(11.)
                        .color(LILAC),
                );
            });
        egui::Panel::left("moon-sidebar")
            .resizable(false)
            .exact_size(215.)
            .show(ui, |ui| {
                ui.add_space(24.);
                ui.vertical_centered(|ui| {
                    ui.image((self.icon.id(), egui::vec2(128., 120.)));
                    ui.label(RichText::new("NEBBY").size(32.).color(LILAC).strong());
                    ui.label(
                        RichText::new("A little cosmos.\nA whole adventure.")
                            .color(GOLD)
                            .size(14.),
                    );
                });
                ui.add_space(28.);
                ui.separator();
                ui.label(RichText::new("YOUR COLLECTION").size(11.).color(LILAC));
                for t in &self.titles {
                    if ui
                        .selectable_label(self.config.title == t.id, &t.name)
                        .clicked()
                    {
                        self.config.title = t.id.clone();
                        self.config.features = t
                            .features
                            .iter()
                            .map(|f| (f.id.clone(), f.default))
                            .collect();
                        self.dirty = true;
                    }
                }
                ui.add_space(20.);
                ui.label("PROFILE");
                if ui.text_edit_singleline(&mut self.config.profile).changed() {
                    self.dirty = true;
                }
                ui.add_space(22.);
                ui.label(RichText::new("ALOLA / AFTER DARK").size(11.).color(GOLD));
                ui.label("Desktop • Linux\nAndroid core ready");
            });
        egui::CentralPanel::default().show(ui, |ui| {
            egui::ScrollArea::vertical().show(ui, |ui| {
                ui.add_space(18.);
                ui.horizontal(|ui| {
                    ui.heading(RichText::new(&self.title().name).size(30.));
                    ui.label(
                        RichText::new(format!(
                            "{}  /  v{}",
                            self.title().region,
                            self.title().revision
                        ))
                        .color(GOLD),
                    );
                });
                ui.label(
                    RichText::new("Your journey, recompiled.")
                        .size(17.)
                        .color(LILAC),
                );
                ui.add_space(12.);
                ui.separator();
                ui.columns(2, |cols| {
                    egui::Frame::group(cols[0].style())
                        .corner_radius(12)
                        .fill(Color32::from_rgb(27, 25, 46))
                        .inner_margin(16.)
                        .show(&mut cols[0], |ui| {
                            ui.heading("Runtime");
                            ui.label("Choose the path into Alola.");
                            let features = self.title().features.clone();
                            for f in features {
                                let mut enabled = self.config.enabled(&f.id);
                                let r = ui.add_enabled(
                                    f.available && f.configurable,
                                    egui::Checkbox::new(&mut enabled, &f.name),
                                );
                                if r.changed() {
                                    self.config.features.insert(f.id.clone(), enabled);
                                    self.dirty = true;
                                }
                                ui.label(
                                    RichText::new(&f.description)
                                        .size(11.)
                                        .color(Color32::from_rgb(159, 153, 180)),
                                );
                            }
                        });
                    egui::Frame::group(cols[1].style())
                        .corner_radius(12)
                        .fill(Color32::from_rgb(27, 25, 46))
                        .inner_margin(16.)
                        .show(&mut cols[1], |ui| {
                            ui.heading("Mod constellation");
                            if ui.button("Import mod descriptor…").clicked() {
                                if let Some(p) = rfd::FileDialog::new()
                                    .add_filter("Nebby mod", &["json"])
                                    .pick_file()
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
                                    self.dirty = true;
                                }
                                ui.label(
                                    RichText::new(&m.description)
                                        .size(11.)
                                        .color(Color32::from_rgb(159, 153, 180)),
                                );
                            }
                        });
                });
                ui.add_space(14.);
                ui.horizontal(|ui| {
                    let ready = self
                        .desktop
                        .verify(&self.config, self.title())
                        .iter()
                        .all(|(_, ok)| *ok);
                    if ui
                        .add_enabled(
                            self.job.is_none() && ready,
                            egui::Button::new(
                                RichText::new("▶  Begin adventure").size(18.).color(GOLD),
                            )
                            .fill(Color32::from_rgb(69, 43, 111)),
                        )
                        .clicked()
                    {
                        self.start(false);
                    }
                    if ui
                        .add_enabled(
                            self.job.is_none(),
                            egui::Button::new("Build / Update Recomp"),
                        )
                        .clicked()
                    {
                        self.start(true);
                    }
                });
                ui.add_space(12.);
                egui::Frame::group(ui.style())
                    .corner_radius(12)
                    .fill(Color32::from_rgb(27, 25, 46))
                    .inner_margin(14.)
                    .show(ui, |ui| {
                        ui.set_width(ui.available_width());
                        ui.heading("Observatory");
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
                        ui.label("Project workspace");
                        ui.horizontal(|ui| {
                            if ui
                                .text_edit_singleline(&mut self.config.workspace)
                                .changed()
                            {
                                self.dirty = true;
                            }
                            if ui.button("Browse…").clicked() {
                                if let Some(p) = rfd::FileDialog::new().pick_folder() {
                                    self.config.workspace = p.to_string_lossy().into_owned();
                                    self.dirty = true;
                                }
                            }
                        });
                        ui.label("Save profile (existing saves are never imported automatically)");
                        ui.horizontal(|ui| {
                            if ui
                                .text_edit_singleline(&mut self.config.save_root)
                                .changed()
                            {
                                self.dirty = true;
                            }
                            if ui.button("Choose…").clicked() {
                                if let Some(p) = rfd::FileDialog::new().pick_folder() {
                                    self.config.save_root = p.to_string_lossy().into_owned();
                                    self.dirty = true;
                                }
                            }
                        });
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
        if self.dirty {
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
    let icon = eframe::icon_data::from_png_bytes(include_bytes!("../../../assets/nebby.png"))
        .expect("bundled Nebby icon is valid PNG");
    let options = eframe::NativeOptions {
        viewport: egui::ViewportBuilder::default()
            .with_title("Nebby • Your journey, recompiled")
            .with_icon(icon)
            .with_inner_size([1080., 930.])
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
