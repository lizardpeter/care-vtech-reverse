//! Care Bears: A Lesson in Caring, for a desktop window and a web page.
pub mod app;
pub mod controls;
pub mod gpu;
pub mod menu;
pub mod settings;
pub mod sound;
#[cfg(target_arch = "wasm32")]
mod web;

use app::Outside;
use winit::event_loop::EventLoopProxy;

/// Everything the program keeps is in its own folder.
#[cfg(not(target_arch = "wasm32"))]
pub fn beside_program(name: &str) -> std::path::PathBuf {
    std::env::current_exe().ok().and_then(|p| Some(p.parent()?.join(name))).unwrap_or_else(|| name.into())
}

/// Asks for the cartridge files; they come as an event.
#[cfg(not(target_arch = "wasm32"))]
fn choose(proxy: &EventLoopProxy<Outside>) {
    let proxy = proxy.clone();
    std::thread::spawn(move || {
        let dialog = rfd::FileDialog::new().set_title("The cartridge: care.bin, or both chip dumps").add_filter("Cartridge", &["bin"]);
        if let Some(paths) = dialog.pick_files() {
            let files = paths.iter().filter_map(|p| std::fs::read(p).ok()).collect();
            let _ = proxy.send_event(Outside::Files(files));
        }
    });
}
#[cfg(target_arch = "wasm32")]
fn choose(_: &EventLoopProxy<Outside>) {
    web::choose();
}
