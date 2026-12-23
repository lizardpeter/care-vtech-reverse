//! The settings over the game (Esc, or Start on a gamepad), and the page that
//! asks for the cartridge.
use crate::controls::{Action, Binding, MenuKey, default_bindings, key_name};
use crate::settings::{Look, Settings};
use egui::{Align2, Button, Color32, RichText, Slider, Ui, Window};
use winit::keyboard::KeyCode;

/// What the player asked for that the menu cannot do itself.
#[derive(Clone, Copy, PartialEq, Debug)]
pub enum Ask {
    Resume,
    Restart,
    Choose,
    #[cfg(not(target_arch = "wasm32"))]
    Quit,
}

#[derive(Default)]
pub struct Menu {
    pub open: bool,
    /// Waiting for the key that shall do this.
    capture: Option<(usize, Action)>,
    /// Which joystick's keys are shown.
    shown: usize,
}

impl Menu {
    pub fn toggle(&mut self) {
        self.open = !self.open;
        self.capture = None;
    }

    /// True when the key was for the menu.
    pub fn key(&mut self, key: KeyCode, settings: &mut Settings) -> bool {
        let Some((player, action)) = self.capture.take() else { return false };
        if key != KeyCode::Escape && key != KeyCode::F11 {
            settings.keys.retain(|b| b.key != key);
            settings.keys.push(Binding { key, player, action });
        }
        true
    }

    pub fn show(&mut self, ui: &Ui, settings: &mut Settings) -> Option<Ask> {
        let mut ask = None;
        Window::new("Care Bears").anchor(Align2::CENTER_CENTER, [0.0, 0.0]).collapsible(false).resizable(false).show(ui.ctx(), |ui| {
            ui.horizontal(|ui| {
                let resume = ui.add(Button::new(RichText::new("Resume").strong()));
                if ui.ctx().memory(|m| m.focused().is_none()) {
                    resume.request_focus();
                }
                if resume.clicked() {
                    ask = Some(Ask::Resume);
                }
                if ui.button("Restart the game").clicked() {
                    ask = Some(Ask::Restart);
                }
                #[cfg(not(target_arch = "wasm32"))]
                if ui.button("Quit").clicked() {
                    ask = Some(Ask::Quit);
                }
            });
            ui.separator();
            ui.horizontal(|ui| {
                ui.label("Picture");
                for (look, name) in [(Look::Sharp, "Sharp"), (Look::WholePixels, "Whole pixels"), (Look::Smooth, "Smooth")] {
                    ui.selectable_value(&mut settings.look, look, name);
                }
            });
            ui.horizontal(|ui| {
                ui.label("Volume");
                ui.add(Slider::new(&mut settings.volume, 0..=100));
            });
            ui.checkbox(&mut settings.fullscreen, "Full screen (F11)");
            ui.checkbox(&mut settings.two_players, "Second joystick plugged in");
            ui.checkbox(&mut settings.faithful, "Keep the original game's bugs (after a restart)");
            ui.separator();
            ui.horizontal(|ui| {
                ui.label("Keys of joystick");
                ui.selectable_value(&mut self.shown, 0, "1");
                ui.selectable_value(&mut self.shown, 1, "2");
                if ui.button("Default keys").clicked() {
                    settings.keys = default_bindings();
                }
            });
            egui::Grid::new("keys").num_columns(2).striped(true).show(ui, |ui| {
                for action in Action::ALL {
                    ui.label(action.name());
                    ui.horizontal(|ui| {
                        let mut remove = None;
                        for (i, b) in settings.keys.iter().enumerate().filter(|(_, b)| b.player == self.shown && b.action == action) {
                            if ui.button(key_name(b.key)).on_hover_text("Remove").clicked() {
                                remove = Some(i);
                            }
                        }
                        remove.map(|i| settings.keys.remove(i));
                        if self.capture == Some((self.shown, action)) {
                            ui.label("press a key");
                        } else if ui.button("+").on_hover_text("Add a key").clicked() {
                            self.capture = Some((self.shown, action));
                        }
                    });
                    ui.end_row();
                }
            });
            ui.label("Gamepads: stick or D-pad, A = OK, B = back, X = Learning Zone,\nY = help, shoulder buttons = colours, Start = this menu");
        });
        ask
    }
}

/// Shown until there is a cartridge.
pub fn no_cartridge(ui: &Ui, problem: &str) -> Option<Ask> {
    let mut ask = None;
    Window::new("Care Bears: A Lesson in Caring").anchor(Align2::CENTER_CENTER, [0.0, 0.0]).collapsible(false).resizable(false).show(
        ui.ctx(),
        |ui| {
            ui.label("The game needs its cartridge: care.bin, or the LOW and HIGH chip dumps.");
            ui.label("Drop the file here, or choose it.");
            if !problem.is_empty() {
                ui.colored_label(Color32::from_rgb(255, 120, 120), problem);
            }
            if ui.button("Choose...").clicked() {
                ask = Some(Ask::Choose);
            }
        },
    );
    ask
}

/// egui on the same graphics card as the game.
pub struct Overlay {
    pub egui: egui::Context,
    renderer: egui_wgpu::Renderer,
    pub events: Vec<egui::Event>,
    pub pointer: egui::Pos2,
    began: web_time::Instant,
}

impl Overlay {
    pub fn new(device: &wgpu::Device, format: wgpu::TextureFormat) -> Overlay {
        Overlay {
            egui: egui::Context::default(),
            renderer: egui_wgpu::Renderer::new(device, format, Default::default()),
            events: vec![],
            pointer: Default::default(),
            began: web_time::Instant::now(),
        }
    }

    pub fn menu_key(&mut self, key: MenuKey) {
        let key = match key {
            MenuKey::Up => egui::Key::ArrowUp,
            MenuKey::Down => egui::Key::ArrowDown,
            MenuKey::Left => egui::Key::ArrowLeft,
            MenuKey::Right => egui::Key::ArrowRight,
            MenuKey::Choose => egui::Key::Enter,
            MenuKey::Toggle => return,
        };
        for pressed in [true, false] {
            self.events.push(egui::Event::Key { key, physical_key: None, pressed, repeat: false, modifiers: Default::default() });
        }
    }

    pub fn draw<T>(
        &mut self,
        device: &wgpu::Device,
        queue: &wgpu::Queue,
        encoder: &mut wgpu::CommandEncoder,
        target: &wgpu::Texture,
        scale: f32,
        mut contents: impl FnMut(&Ui) -> Option<T>,
    ) -> Option<T> {
        let size = [target.width(), target.height()];
        self.egui.set_pixels_per_point(scale);
        let input = egui::RawInput {
            screen_rect: Some(egui::Rect::from_min_size(Default::default(), egui::vec2(size[0] as f32, size[1] as f32) / scale)),
            time: Some(self.began.elapsed().as_secs_f64()),
            events: std::mem::take(&mut self.events),
            focused: true,
            ..Default::default()
        };
        let mut answer = None;
        let output = self.egui.run_ui(input, |ui| answer = contents(ui).or(answer.take()));
        let shapes = self.egui.tessellate(output.shapes, output.pixels_per_point);
        let screen = egui_wgpu::ScreenDescriptor { size_in_pixels: size, pixels_per_point: output.pixels_per_point };
        for (id, images) in &output.textures_delta.set {
            for image in images {
                self.renderer.update_texture(device, queue, *id, image);
            }
        }
        self.renderer.update_buffers(device, queue, encoder, &shapes, &screen);
        let view = target.create_view(&Default::default());
        {
            let pass = encoder.begin_render_pass(&wgpu::RenderPassDescriptor {
                color_attachments: &[Some(wgpu::RenderPassColorAttachment {
                    view: &view,
                    depth_slice: None,
                    resolve_target: None,
                    ops: wgpu::Operations { load: wgpu::LoadOp::Load, store: wgpu::StoreOp::Store },
                })],
                ..Default::default()
            });
            self.renderer.render(&mut pass.forget_lifetime(), &shapes, &screen);
        }
        for id in &output.textures_delta.free {
            self.renderer.free_texture(id);
        }
        answer
    }
}
