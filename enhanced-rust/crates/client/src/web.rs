//! In a web page: the page finds the cartridge file (and remembers it in the
//! browser), shows touch buttons, and calls these.
use crate::app::{App, Outside};
use crate::controls::Action;
use crate::settings::Settings;
use std::cell::RefCell;
use wasm_bindgen::prelude::*;
use winit::event_loop::{EventLoop, EventLoopProxy};
use winit::platform::web::{EventLoopExtWebSys, WindowAttributesExtWebSys};
use winit::window::WindowAttributes;

thread_local! {
    static GAME: RefCell<Option<EventLoopProxy<Outside>>> = const { RefCell::new(None) };
}

#[wasm_bindgen(raw_module = "./page.js")]
extern "C" {
    /// The page's file picker.
    #[wasm_bindgen(js_name = chooseCartridge)]
    pub fn choose();
    /// The files last given were the cartridge.
    #[wasm_bindgen(js_name = cartridgeAccepted)]
    pub fn accepted();
    /// Where sound goes.
    #[wasm_bindgen(js_name = soundContext, catch)]
    pub fn sound_context() -> Result<web_sys::AudioContext, JsValue>;
    #[wasm_bindgen(js_name = showMessage)]
    pub fn say(text: &str);
}

pub fn on_page(look: WindowAttributes) -> WindowAttributes {
    let canvas = web_sys::window().and_then(|w| w.document()).and_then(|d| d.get_element_by_id("game"));
    look.with_canvas(canvas.and_then(|c| c.dyn_into().ok())).with_focusable(true)
}

fn tell(event: Outside) {
    GAME.with_borrow(|g| g.as_ref().map(|g| g.send_event(event).ok()));
}

/// The cartridge: care.bin, or both chip dumps.
#[wasm_bindgen]
pub fn insert(files: Vec<js_sys::Uint8Array>) {
    tell(Outside::Files(files.iter().map(js_sys::Uint8Array::to_vec).collect()));
}
/// A touch button, by its number in `Action`.
#[wasm_bindgen]
pub fn touch(action: usize, down: bool) {
    if let Some(&action) = Action::ALL.get(action) {
        tell(Outside::Touch(action, down));
    }
}
#[wasm_bindgen]
pub fn menu() {
    tell(Outside::Menu);
}

#[wasm_bindgen(start)]
pub fn start() {
    console_error_panic_hook::set_once();
    let events = match EventLoop::with_user_event().build() {
        Ok(events) => events,
        Err(e) => return say(&format!("The game could not start: {e}")),
    };
    GAME.set(Some(events.create_proxy()));
    let app = App::new(&events, Settings::load());
    events.spawn_app(app);
}
