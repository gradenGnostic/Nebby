use eframe::egui;
use nebby_core::enhancements::{Settings, Upscaler};

/// Detection is cached for the lifetime of the settings panel, never per frame.
#[derive(Default)]
pub struct Enhancements {
    status: Option<nebby_desktop::enhancements::Status>,
}

impl Enhancements {
    pub fn ui(&mut self, ui: &mut egui::Ui, settings: &mut Settings) -> bool {
        if self.status.is_none() {
            self.status = Some(nebby_desktop::enhancements::detect());
        }
        let before = settings.clone();
        ui.heading("Graphics");
        ui.label("Shared across games. Apply on next launch; support depends on the runtime and installed backend.");
        ui.horizontal(|ui| {
            ui.label("Rendering preset");
            if ui.button("Ultra Low-End · 33%").clicked() {
                settings.performance_preset();
            }
            if ui.button("Balanced · 50%").clicked() {
                settings.balanced_preset();
            }
            if ui.button("Quality · 67%").clicked() {
                settings.quality_preset();
            }
        });
        if ui.button("Performance · 40%").clicked() {
            settings.performance_preset();
            settings.internal_scale = 0.4;
        }
        ui.small("Presets do not enable frame generation. Lower internal resolution reduces GPU work only where supported.");
        ui.checkbox(&mut settings.upscaling, "Enable upscaling");
        ui.add_enabled_ui(settings.upscaling, |ui| {
            egui::ComboBox::from_id_salt("global-upscaler")
                .selected_text(match settings.upscaler {
                    Upscaler::Off => "Off",
                    Upscaler::Bilinear => "Bilinear",
                    Upscaler::Fsr1 => "FSR 1",
                })
                .show_ui(ui, |ui| {
                    for (value, label) in [
                        (Upscaler::Off, "Off"),
                        (Upscaler::Bilinear, "Bilinear"),
                        (Upscaler::Fsr1, "FSR 1"),
                    ] {
                        ui.selectable_value(&mut settings.upscaler, value, label);
                    }
                });
            ui.add(
                egui::Slider::new(&mut settings.internal_scale, 0.25..=1.0)
                    .text("Internal resolution scale"),
            );
            ui.add_enabled(
                settings.upscaler == Upscaler::Fsr1,
                egui::Slider::new(&mut settings.sharpness, 0.0..=1.0).text("FSR sharpness"),
            );
        });
        ui.small("Upscaling, internal resolution and VSync require runtime integration; unsupported runtimes cannot apply them.");
        ui.small("Pokopia: FSR 1 requires an enabled push-descriptor presentation path. The current Intel classic-pass runtime uses its bilinear fallback; driver extension support alone is insufficient.");
        ui.horizontal(|ui| {
            ui.label("VSync override");
            egui::ComboBox::from_id_salt("global-vsync")
                .selected_text(match settings.vsync {
                    None => "Runtime default",
                    Some(true) => "On",
                    Some(false) => "Off",
                })
                .show_ui(ui, |ui| {
                    ui.selectable_value(&mut settings.vsync, None, "Runtime default");
                    ui.selectable_value(&mut settings.vsync, Some(true), "On");
                    ui.selectable_value(&mut settings.vsync, Some(false), "Off");
                });
        });
        ui.separator();
        ui.heading("Lossless Scaling / Frame Generation");
        ui.label("Backend: lsfg-vk (local installation; no proprietary DLL bundled)");
        ui.checkbox(&mut settings.frame_generation, "Enable frame generation");
        ui.small("Requires a compatible Vulkan presentation path, layer and your own Lossless Scaling DLL. Generated frames do not increase game simulation FPS.");
        ui.add_enabled_ui(settings.frame_generation, |ui| {
            ui.add(egui::Slider::new(&mut settings.multiplier, 2..=4).text("Frame multiplier"));
            ui.checkbox(&mut settings.performance_mode, "Backend performance mode");
            ui.add(egui::Slider::new(&mut settings.flow_scale, 0.25..=1.0).text("Optical flow scale"));
            ui.horizontal(|ui| {
                ui.label("Pacing mode");
                ui.text_edit_singleline(&mut settings.pacing_mode);
            });
            ui.small("Default: auto. Other pacing modes and multiplier limits are backend-version-specific and validated at launch.");
        });
        ui.label("Lossless Scaling DLL override · blank uses discovery");
        ui.horizontal(|ui| {
            ui.add(egui::TextEdit::singleline(&mut settings.dll_path).desired_width(360.));
            if ui.button("Choose DLL…").clicked() {
                if let Some(path) = crate::picker(|| {
                    rfd::FileDialog::new()
                        .add_filter("DLL", &["dll"])
                        .pick_file()
                }) {
                    settings.dll_path = path.to_string_lossy().into_owned();
                }
            }
        });
        ui.horizontal(|ui| {
            ui.label("Backend discovery status");
            if ui.button("Refresh").clicked() {
                self.status = Some(nebby_desktop::enhancements::detect());
            }
        });
        if let Some(status) = &self.status {
            ui.label(format!(
                "Discovered DLL: {}",
                status
                    .dll_path
                    .as_ref()
                    .map(|path| path.display().to_string())
                    .unwrap_or_else(|| "Not found".into())
            ));
            ui.label(format!(
                "Vulkan layer: {}",
                status
                    .layer_path
                    .as_ref()
                    .map(|path| path.display().to_string())
                    .unwrap_or_else(|| "Not found".into())
            ));
            ui.label(format!(
                "Backend version: {}",
                if status.backend_version.is_empty() {
                    "Unknown"
                } else {
                    &status.backend_version
                }
            ));
            ui.label(&status.diagnostic);
        }
        ui.small("Discovery reports installed components, not a successful runtime compatibility test. The manual override is validated when launching.");
        ui.separator();
        ui.heading("Performance · FPS & telemetry");
        ui.checkbox(
            &mut settings.show_real_fps,
            "Show real (rendered) FPS · requires runtime telemetry",
        );
        ui.checkbox(
            &mut settings.show_displayed_fps,
            "Show displayed FPS · requires backend telemetry",
        );
        let mut limited = settings.fps_limit.is_some();
        if ui
            .checkbox(&mut limited, "Limit real FPS · runtime-specific")
            .changed()
        {
            settings.fps_limit = limited.then_some(60);
        }
        if let Some(limit) = &mut settings.fps_limit {
            ui.add(egui::Slider::new(limit, 30..=240).text("Real FPS limit"));
        }
        ui.small("Live counters are unavailable in this launcher. The optional telemetry backend logs measured queued presents; physical displayed FPS and GPU frame-generation overhead remain unmeasured. A multiplier is not a measurement.");
        if ui.button("Reset global enhancements").clicked() {
            *settings = Settings::default();
        }
        *settings != before
    }
}
