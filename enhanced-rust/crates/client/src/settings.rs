//! What the player chose. Kept in care-settings.json beside the program, or
//! in the browser's storage; nothing is written anywhere else.
use crate::controls::{Binding, default_bindings};
use serde::{Deserialize, Serialize};

#[derive(Clone, Copy, PartialEq, Debug, Serialize, Deserialize)]
pub enum Look {
    /// Square pixels at any window size.
    Sharp,
    /// The largest size with every pixel equally large.
    WholePixels,
    Smooth,
}

#[derive(Clone, PartialEq, Debug, Serialize, Deserialize)]
#[serde(default)]
pub struct Settings {
    pub look: Look,
    /// 0 to 100.
    pub volume: u32,
    pub fullscreen: bool,
    pub two_players: bool,
    /// The original game's own faults too (records/patches.tsv lists the changes).
    pub faithful: bool,
    pub keys: Vec<Binding>,
}

impl Default for Settings {
    fn default() -> Settings {
        Settings { look: Look::Sharp, volume: 100, fullscreen: false, two_players: false, faithful: false, keys: default_bindings() }
    }
}

const NAME: &str = "care-settings.json";

#[cfg(not(target_arch = "wasm32"))]
mod place {
    pub fn read(name: &str) -> Option<String> {
        std::fs::read_to_string(crate::beside_program(name)).ok()
    }
    pub fn write(name: &str, text: &str) {
        if let Err(e) = std::fs::write(crate::beside_program(name), text) {
            log::warn!("the settings were not saved: {e}");
        }
    }
}
#[cfg(target_arch = "wasm32")]
mod place {
    fn storage() -> Option<web_sys::Storage> {
        web_sys::window()?.local_storage().ok()?
    }
    pub fn read(name: &str) -> Option<String> {
        storage()?.get_item(name).ok()?
    }
    pub fn write(name: &str, text: &str) {
        let _ = storage().map(|s| s.set_item(name, text));
    }
}

impl Settings {
    pub fn load() -> Settings {
        place::read(NAME).and_then(|t| serde_json::from_str(&t).map_err(|e| log::warn!("{NAME}: {e}")).ok()).unwrap_or_default()
    }
    pub fn save(&self) {
        if let Ok(text) = serde_json::to_string_pretty(self) {
            place::write(NAME, &text);
        }
    }
}
