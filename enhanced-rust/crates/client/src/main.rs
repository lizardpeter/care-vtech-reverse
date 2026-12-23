#![cfg_attr(not(debug_assertions), windows_subsystem = "windows")]
//! care-bears [care.bin | LOW.bin HIGH.bin]
//!
//! Without files it takes care.bin beside the program, or asks.

#[cfg(target_arch = "wasm32")]
fn main() {}

#[cfg(not(target_arch = "wasm32"))]
fn main() {
    use care_client::{app::App, beside_program, settings::Settings};
    env_logger::Builder::from_env(env_logger::Env::default().default_filter_or("warn,care_client=info")).init();
    let mut paths: Vec<std::path::PathBuf> = std::env::args_os().skip(1).map(Into::into).collect();
    if paths.is_empty() {
        paths = vec![beside_program("care.bin")];
    }
    let files: Vec<Vec<u8>> = paths.iter().filter_map(|p| std::fs::read(p).ok()).collect();
    let events = winit::event_loop::EventLoop::with_user_event().build().expect("the system has windows");
    let mut app = App::new(&events, Settings::load());
    if !files.is_empty() {
        app.insert(&files);
    }
    let ended = events.run_app(&mut app);
    if let Some(why) = app.failure.or(ended.err().map(|e| e.to_string())) {
        rfd::MessageDialog::new().set_level(rfd::MessageLevel::Error).set_title("Care Bears").set_description(&why).show();
        std::process::exit(1);
    }
}
