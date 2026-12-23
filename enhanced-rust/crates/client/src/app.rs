//! The window, on a desktop or in a web page.
use crate::controls::{Action, Controls, MenuKey};
use crate::gpu::Gpu;
use crate::menu::{Ask, Menu, Overlay, no_cartridge};
use crate::settings::Settings;
use crate::sound::Speaker;
use care_game::{Cartridge, CartridgeError, FRAME_RATE, Game, Options, Stop};
use std::sync::Arc;
use std::time::Duration;
use web_time::Instant;
use winit::application::ApplicationHandler;
use winit::event::{ElementState, MouseButton, Touch, TouchPhase, WindowEvent};
use winit::event_loop::{ActiveEventLoop, ControlFlow, EventLoop, EventLoopProxy};
use winit::keyboard::{KeyCode, PhysicalKey};
use winit::window::{Fullscreen, Window, WindowId};

/// What comes from outside the window's own events.
pub enum Outside {
    Opened(Result<Screen, String>),
    Files(Vec<Vec<u8>>),
    /// The buttons a web page shows on a touch screen.
    Touch(Action, bool),
    Menu,
}

pub struct Screen {
    surface: wgpu::Surface<'static>,
    config: wgpu::SurfaceConfiguration,
    gpu: Gpu,
    overlay: Overlay,
}

async fn open(instance: wgpu::Instance, window: Arc<Window>) -> Result<Screen, String> {
    let surface = instance.create_surface(window.clone()).map_err(|e| format!("no drawing surface: {e}"))?;
    let options = wgpu::RequestAdapterOptions { compatible_surface: Some(&surface), ..Default::default() };
    let adapter = instance.request_adapter(&options).await.map_err(|e| format!("no graphics card can be used: {e}"))?;
    log::info!("drawing with {:?}", adapter.get_info());
    let size = window.inner_size();
    let mut config =
        surface.get_default_config(&adapter, size.width.max(1), size.height.max(1)).ok_or("the graphics card cannot draw in this window")?;
    // The console's colours go to the screen as they are.
    config.format = config.format.remove_srgb_suffix();
    // A frame is shown as soon as it is made; the game's own clock paces it.
    config.present_mode = wgpu::PresentMode::AutoNoVsync;
    config.desired_maximum_frame_latency = 1;
    let gpu = Gpu::new(&adapter, config.format).await?;
    surface.configure(&gpu.device, &config);
    let overlay = Overlay::new(&gpu.device, config.format);
    Ok(Screen { surface, config, gpu, overlay })
}

struct Playing {
    game: Game,
    due: Instant,
    sound: Vec<i16>,
}

pub struct App {
    proxy: EventLoopProxy<Outside>,
    window: Option<Arc<Window>>,
    screen: Option<Screen>,
    settings: Settings,
    saved: Settings,
    controls: Controls,
    menu: Menu,
    cartridge: Option<Cartridge>,
    playing: Option<Playing>,
    speaker: Option<Speaker>,
    /// Why there is no game.
    problem: String,
    pub failure: Option<String>,
}

impl App {
    pub fn new(events: &EventLoop<Outside>, settings: Settings) -> App {
        App {
            proxy: events.create_proxy(),
            window: None,
            screen: None,
            saved: settings.clone(),
            settings,
            controls: Controls::new(),
            menu: Menu::default(),
            cartridge: None,
            playing: None,
            speaker: None,
            problem: String::new(),
            failure: None,
        }
    }

    pub fn insert(&mut self, files: &[Vec<u8>]) {
        let files: Vec<&[u8]> = files.iter().map(Vec::as_slice).collect();
        match Cartridge::from_files(&files) {
            Ok(c) => {
                self.cartridge = Some(c);
                self.start();
                #[cfg(target_arch = "wasm32")]
                crate::web::accepted();
            }
            Err(CartridgeError::Size) => self.explain("That is not this cartridge: the size is wrong.".into()),
            Err(CartridgeError::Content) => self.explain("That is another cartridge, or a damaged copy.".into()),
        }
    }

    /// Why there is no game now.
    fn explain(&mut self, problem: String) {
        log::error!("{problem}");
        #[cfg(target_arch = "wasm32")]
        crate::web::say(&problem);
        self.problem = problem;
    }

    fn start(&mut self) {
        let Some(cartridge) = &self.cartridge else { return };
        let game = Game::new(cartridge, Options { two_players: self.settings.two_players, faithful: self.settings.faithful });
        if self.speaker.is_none() {
            self.speaker = Speaker::open().map_err(|e| log::warn!("no sound: {e}")).ok();
        }
        game.cpu().record_audio(self.speaker.is_some());
        if let Some(screen) = &self.screen {
            screen.gpu.insert(game.memory());
        }
        self.problem.clear();
        self.playing = Some(Playing { game, due: Instant::now(), sound: vec![] });
    }

    fn ask(&mut self, events: &ActiveEventLoop, ask: Ask) {
        match ask {
            Ask::Resume => self.set_menu(false),
            Ask::Restart => {
                self.set_menu(false);
                self.start();
            }
            Ask::Choose => crate::choose(&self.proxy),
            #[cfg(not(target_arch = "wasm32"))]
            Ask::Quit => events.exit(),
        }
        let _ = events;
    }

    fn set_menu(&mut self, open: bool) {
        if self.menu.open != open {
            self.menu.toggle();
        }
        self.controls.let_go();
        if !open && let Some(p) = &mut self.playing {
            p.due = Instant::now();
        }
    }

    /// Settings that act at once, and saves them when they changed.
    fn apply_settings(&mut self) {
        if self.settings == self.saved {
            return;
        }
        if self.settings.fullscreen != self.saved.fullscreen
            && let Some(window) = &self.window
        {
            window.set_fullscreen(self.settings.fullscreen.then_some(Fullscreen::Borderless(None)));
        }
        if let Some(p) = &self.playing {
            p.game.cpu().plug_pad(1, self.settings.two_players);
        }
        self.saved = self.settings.clone();
        self.saved.save();
    }

    /// Runs what is due and draws it. Gives the time of the next frame.
    fn turn(&mut self, events: &ActiveEventLoop) -> Instant {
        let now = Instant::now();
        for key in self.controls.poll() {
            match (key, &mut self.screen) {
                (MenuKey::Toggle, _) if self.playing.is_some() => self.set_menu(!self.menu.open),
                (key, Some(screen)) if self.menu.open => screen.overlay.menu_key(key),
                _ => {}
            }
        }
        self.apply_settings();
        let period = Duration::from_secs_f64(1.0 / FRAME_RATE);
        let mut next = now + period;
        let mut stopped = None;
        let mut changed = self.menu.open || self.playing.is_none();
        if let Some(p) = self.playing.as_mut().filter(|_| !self.menu.open) {
            // After a pause, such as a hidden tab, the game goes on instead of catching up.
            if now > p.due + 6 * period {
                p.due = now;
            }
            while p.due <= now {
                p.due += period;
                for (i, input) in self.controls.joysticks(&self.settings.keys).into_iter().enumerate() {
                    p.game.set_pad(i, input);
                }
                if let Err(stop) = p.game.run_frame() {
                    stopped = Some(match stop {
                        Stop::Missing(at) => format!("The game reached code nobody has translated yet, at 0x{at:06X}."),
                        _ => "The game switched the console off.".into(),
                    });
                    break;
                }
                p.sound.clear();
                p.game.cpu().take_audio(&mut p.sound);
                if let Some(speaker) = &mut self.speaker {
                    speaker.feed(&p.sound, self.settings.volume as f32 / 100.0);
                }
                changed = true;
                next = p.due;
            }
            if let Some(p) = &self.playing {
                next = p.due;
            }
        }
        if let Some(why) = stopped {
            self.playing = None;
            self.explain(why);
        }
        if changed {
            self.draw(events);
        }
        next
    }

    fn draw(&mut self, events: &ActiveEventLoop) {
        let Some(screen) = &mut self.screen else { return };
        use wgpu::CurrentSurfaceTexture as Got;
        let texture = match screen.surface.get_current_texture() {
            Got::Success(t) | Got::Suboptimal(t) => t,
            Got::Timeout | Got::Occluded => return,
            _ => {
                screen.surface.configure(&screen.gpu.device, &screen.config);
                return;
            }
        };
        if let Some(p) = &self.playing {
            screen.gpu.draw(p.game.memory());
        }
        let mut encoder = screen.gpu.device.create_command_encoder(&Default::default());
        screen.gpu.show(&mut encoder, &texture.texture, self.settings.look);
        let mut asked = None;
        // Without a cartridge a web page shows its own words over the canvas.
        if self.menu.open || (self.playing.is_none() && cfg!(not(target_arch = "wasm32"))) {
            // Readable on any display, and never larger than the window.
            let scale = (self.window.as_ref().map_or(1.0, |w| w.scale_factor() as f32) * 1.2).min(texture.texture.height() as f32 / 560.0);
            let (menu, settings, problem, playing) = (&mut self.menu, &mut self.settings, &self.problem, self.playing.is_some());
            asked = screen.overlay.draw(&screen.gpu.device, &screen.gpu.queue, &mut encoder, &texture.texture, scale.max(0.5), |ui| {
                if playing { menu.show(ui, settings) } else { no_cartridge(ui, problem) }
            });
        } else {
            screen.overlay.events.clear();
        }
        screen.gpu.queue.submit([encoder.finish()]);
        screen.gpu.queue.present(texture);
        if let Some(ask) = asked {
            self.ask(events, ask);
        }
    }

    fn resize(&mut self, width: u32, height: u32) {
        if let Some(screen) = self.screen.as_mut().filter(|_| width > 0 && height > 0) {
            let most = screen.gpu.device.limits().max_texture_dimension_2d;
            (screen.config.width, screen.config.height) = (width.min(most), height.min(most));
            screen.surface.configure(&screen.gpu.device, &screen.config);
        }
    }

    fn pointer(&mut self, at: Option<winit::dpi::PhysicalPosition<f64>>, press: Option<bool>) {
        let Some(screen) = &mut self.screen else { return };
        let overlay = &mut screen.overlay;
        if let Some(at) = at {
            let scale = overlay.egui.pixels_per_point();
            overlay.pointer = egui::pos2(at.x as f32, at.y as f32) / scale;
            overlay.events.push(egui::Event::PointerMoved(overlay.pointer));
        }
        if let Some(pressed) = press {
            let button = egui::PointerButton::Primary;
            overlay.events.push(egui::Event::PointerButton { pos: overlay.pointer, button, pressed, modifiers: Default::default() });
        }
    }

    fn pressed(&mut self, key: KeyCode, repeat: bool) {
        if self.menu.key(key, &mut self.settings) {
            return;
        }
        match key {
            KeyCode::Escape if self.playing.is_some() && !repeat => return self.set_menu(!self.menu.open),
            KeyCode::F11 if !repeat => return self.settings.fullscreen = !self.settings.fullscreen,
            _ => {}
        }
        if !self.menu.open && self.playing.is_some() {
            return self.controls.key(key, true);
        }
        let menu = match key {
            KeyCode::ArrowUp => MenuKey::Up,
            KeyCode::ArrowDown => MenuKey::Down,
            KeyCode::ArrowLeft => MenuKey::Left,
            KeyCode::ArrowRight => MenuKey::Right,
            KeyCode::Enter | KeyCode::Space => MenuKey::Choose,
            _ => return,
        };
        if let Some(screen) = &mut self.screen {
            screen.overlay.menu_key(menu);
        }
    }
}

impl ApplicationHandler<Outside> for App {
    fn resumed(&mut self, events: &ActiveEventLoop) {
        if self.window.is_some() {
            return;
        }
        let look = Window::default_attributes()
            .with_title("Care Bears: A Lesson in Caring")
            .with_fullscreen(self.settings.fullscreen.then_some(Fullscreen::Borderless(None)));
        #[cfg(not(target_arch = "wasm32"))]
        let look = look.with_inner_size(winit::dpi::LogicalSize::new(3 * crate::gpu::WIDTH, 3 * crate::gpu::HEIGHT));
        #[cfg(target_arch = "wasm32")]
        let look = crate::web::on_page(look.with_fullscreen(None));
        let window = match events.create_window(look) {
            Ok(w) => Arc::new(w),
            Err(e) => {
                self.failure = Some(format!("no window: {e}"));
                return events.exit();
            }
        };
        self.window = Some(window.clone());
        let proxy = self.proxy.clone();
        #[cfg(not(target_arch = "wasm32"))]
        {
            // What works best here (or WGPU_BACKEND), then each kind of driver by itself.
            let kinds = [wgpu::Backends::all(), wgpu::Backends::VULKAN, wgpu::Backends::DX12, wgpu::Backends::GL];
            let mut opened = Err(String::new());
            for (i, backends) in kinds.into_iter().enumerate() {
                let mut wanted = wgpu::InstanceDescriptor::new_with_display_handle(Box::new(events.owned_display_handle()));
                wanted.backends = backends;
                let wanted = if i == 0 { wanted.with_env() } else { wanted };
                opened = pollster::block_on(open(wgpu::Instance::new(wanted), window.clone()));
                match &opened {
                    Ok(_) => break,
                    Err(why) => log::warn!("{backends:?}: {why}"),
                }
            }
            let _ = proxy.send_event(Outside::Opened(opened));
        }
        #[cfg(target_arch = "wasm32")]
        wasm_bindgen_futures::spawn_local(async move {
            let instance = wgpu::util::new_instance_with_webgpu_detection(wgpu::InstanceDescriptor::new_without_display_handle()).await;
            let _ = proxy.send_event(Outside::Opened(open(instance, window).await));
        });
    }

    fn user_event(&mut self, events: &ActiveEventLoop, event: Outside) {
        match event {
            Outside::Opened(Ok(screen)) => {
                self.screen = Some(screen);
                if let Some(window) = self.window.clone() {
                    let size = window.inner_size();
                    self.resize(size.width, size.height);
                    window.request_redraw();
                }
                if let (Some(p), Some(screen)) = (&mut self.playing, &self.screen) {
                    screen.gpu.insert(p.game.memory());
                    p.due = Instant::now();
                }
            }
            Outside::Opened(Err(why)) => {
                log::error!("{why}");
                #[cfg(target_arch = "wasm32")]
                crate::web::say(&why);
                self.failure = Some(why);
                events.exit();
            }
            Outside::Files(files) => self.insert(&files),
            Outside::Touch(action, down) => {
                self.controls.touch(action, down);
                if let Some(speaker) = &self.speaker {
                    speaker.wake();
                }
            }
            Outside::Menu if self.playing.is_some() => self.set_menu(!self.menu.open),
            Outside::Menu => {}
        }
    }

    fn window_event(&mut self, events: &ActiveEventLoop, _: WindowId, event: WindowEvent) {
        match event {
            WindowEvent::CloseRequested => events.exit(),
            WindowEvent::Resized(size) => self.resize(size.width, size.height),
            WindowEvent::Focused(false) => self.controls.let_go(),
            WindowEvent::KeyboardInput { event, is_synthetic: false, .. } => {
                if let Some(speaker) = &self.speaker {
                    speaker.wake();
                }
                let PhysicalKey::Code(key) = event.physical_key else { return };
                match event.state {
                    ElementState::Pressed => self.pressed(key, event.repeat),
                    ElementState::Released => self.controls.key(key, false),
                }
            }
            WindowEvent::CursorMoved { position, .. } => self.pointer(Some(position), None),
            WindowEvent::MouseInput { state, button: MouseButton::Left, .. } => {
                if let Some(speaker) = &self.speaker {
                    speaker.wake();
                }
                self.pointer(None, Some(state == ElementState::Pressed));
            }
            WindowEvent::Touch(Touch { phase, location, .. }) => match phase {
                TouchPhase::Started => self.pointer(Some(location), Some(true)),
                TouchPhase::Moved => self.pointer(Some(location), None),
                TouchPhase::Ended | TouchPhase::Cancelled => self.pointer(Some(location), Some(false)),
            },
            WindowEvent::DroppedFile(path) => match std::fs::read(&path) {
                Ok(file) => self.insert(&[file]),
                Err(e) => self.problem = format!("{}: {e}", path.display()),
            },
            // A web page runs the game when the browser wants a picture.
            WindowEvent::RedrawRequested if cfg!(target_arch = "wasm32") => {
                self.turn(events);
                if let Some(window) = &self.window {
                    window.request_redraw();
                }
            }
            _ => {}
        }
    }

    fn about_to_wait(&mut self, events: &ActiveEventLoop) {
        if cfg!(not(target_arch = "wasm32")) {
            let next = self.turn(events);
            events.set_control_flow(ControlFlow::WaitUntil(next));
        }
    }
}
