//! Keyboard and gamepads as the console's two joysticks.
use care_game::PadInput;
use gilrs::{Axis, Button, Gilrs};
use serde::{Deserialize, Serialize};
use std::collections::{HashMap, HashSet};
use winit::keyboard::KeyCode;

#[derive(Clone, Copy, PartialEq, Eq, Hash, Debug, Serialize, Deserialize)]
pub enum Action {
    Up,
    Down,
    Left,
    Right,
    Ok,
    Back,
    Help,
    LearningZone,
    Green,
    Blue,
    Yellow,
    Red,
}
use Action::*;

impl Action {
    pub const ALL: [Action; 12] = [Up, Down, Left, Right, Ok, Back, Help, LearningZone, Green, Blue, Yellow, Red];
    pub fn name(self) -> &'static str {
        ["Up", "Down", "Left", "Right", "OK", "Back / quit", "Help", "Learning Zone", "Green", "Blue", "Yellow", "Red"][self as usize]
    }
}

/// What each key does: the joystick (0 or 1) and the button on it.
#[derive(Clone, PartialEq, Debug, Serialize, Deserialize)]
pub struct Binding {
    pub key: KeyCode,
    pub player: usize,
    pub action: Action,
}

pub fn default_bindings() -> Vec<Binding> {
    use KeyCode::*;
    let first = [
        (ArrowUp, Up), (KeyW, Up), (ArrowDown, Down), (KeyS, Down), (ArrowLeft, Left), (KeyA, Left), (ArrowRight, Right), (KeyD, Right),
        (Enter, Ok), (Space, Ok), (Backspace, Back), (KeyH, Action::Help), (KeyZ, LearningZone),
        (Digit1, Green), (Digit2, Blue), (Digit3, Yellow), (Digit4, Red),
    ];
    let second = [
        (KeyI, Up), (KeyK, Down), (KeyJ, Left), (KeyL, Right), (KeyP, Ok), (KeyO, Back), (KeyU, Action::Help), (KeyM, LearningZone),
        (Digit7, Green), (Digit8, Blue), (Digit9, Yellow), (Digit0, Red),
    ];
    let all = |player, keys: &[(KeyCode, Action)]| keys.iter().map(|&(key, action)| Binding { key, player, action }).collect::<Vec<_>>();
    [all(0, &first), all(1, &second)].concat()
}

/// A key as people read it.
pub fn key_name(key: KeyCode) -> String {
    let name = format!("{key:?}");
    for prefix in ["Key", "Digit", "Arrow"] {
        if let Some(rest) = name.strip_prefix(prefix) {
            return rest.to_owned();
        }
    }
    name
}

/// What a gamepad did to the menu.
#[derive(Clone, Copy, PartialEq, Debug)]
pub enum MenuKey {
    Toggle,
    Up,
    Down,
    Left,
    Right,
    Choose,
}

/// A joystick only reports a new state once it has sent the last one, so a tap
/// of a frame or two could go by unseen.
const SHORTEST: u32 = 4;

#[derive(Default)]
pub struct Controls {
    held: HashSet<KeyCode>,
    /// The frames for which a key counts as held at least.
    tapped: HashMap<KeyCode, u32>,
    /// The buttons on a touch screen, and the same for them.
    touched: HashSet<Action>,
    touch_tapped: HashMap<Action, u32>,
    pads: Option<Gilrs>,
    /// The gamepads in the order they came: the first is joystick 1.
    order: Vec<gilrs::GamepadId>,
}

impl Controls {
    pub fn new() -> Controls {
        let pads = Gilrs::new().map_err(|e| log::warn!("no gamepads: {e}")).ok();
        let order = pads.iter().flat_map(|g| g.gamepads()).map(|(id, _)| id).collect();
        Controls { pads, order, ..Controls::default() }
    }
    pub fn key(&mut self, key: KeyCode, down: bool) {
        if down {
            self.held.insert(key);
            self.tapped.insert(key, SHORTEST);
        } else {
            self.held.remove(&key);
        }
    }
    pub fn touch(&mut self, action: Action, down: bool) {
        if down {
            self.touched.insert(action);
            self.touch_tapped.insert(action, SHORTEST);
        } else {
            self.touched.remove(&action);
        }
    }
    pub fn let_go(&mut self) {
        self.held.clear();
        self.tapped.clear();
        self.touched.clear();
        self.touch_tapped.clear();
    }

    /// Takes in what the gamepads did, and gives what of it is for the menu.
    pub fn poll(&mut self) -> Vec<MenuKey> {
        let mut out = vec![];
        let Some(pads) = &mut self.pads else { return out };
        while let Some(event) = pads.next_event() {
            match event.event {
                gilrs::EventType::Connected if !self.order.contains(&event.id) => self.order.push(event.id),
                gilrs::EventType::Disconnected => self.order.retain(|&id| id != event.id),
                gilrs::EventType::ButtonPressed(button, _) => out.extend(match button {
                    Button::Start => Some(MenuKey::Toggle),
                    Button::DPadUp => Some(MenuKey::Up),
                    Button::DPadDown => Some(MenuKey::Down),
                    Button::DPadLeft => Some(MenuKey::Left),
                    Button::DPadRight => Some(MenuKey::Right),
                    Button::South => Some(MenuKey::Choose),
                    _ => None,
                }),
                _ => {}
            }
        }
        out
    }

    /// Both joysticks for the next frame.
    pub fn joysticks(&mut self, bindings: &[Binding]) -> [PadInput; 2] {
        let mut on: [HashSet<Action>; 2] = [self.touched.iter().chain(self.touch_tapped.keys()).copied().collect(), HashSet::new()];
        for b in bindings.iter().filter(|b| self.held.contains(&b.key) || self.tapped.contains_key(&b.key)) {
            on[b.player & 1].insert(b.action);
        }
        let last = |frames: &mut u32| {
            *frames -= 1;
            *frames > 0
        };
        self.tapped.retain(|_, frames| last(frames));
        self.touch_tapped.retain(|_, frames| last(frames));
        if let Some(pads) = &self.pads {
            for (&id, on) in self.order.iter().zip(&mut on) {
                let Some(pad) = pads.connected_gamepad(id) else { continue };
                let buttons = [
                    (Button::DPadUp, Up), (Button::DPadDown, Down), (Button::DPadLeft, Left), (Button::DPadRight, Right),
                    (Button::South, Ok), (Button::East, Back), (Button::North, Help), (Button::West, LearningZone),
                    (Button::LeftTrigger, Green), (Button::RightTrigger, Blue), (Button::LeftTrigger2, Yellow), (Button::RightTrigger2, Red),
                ];
                on.extend(buttons.iter().filter(|(b, _)| pad.is_pressed(*b)).map(|(_, a)| *a));
                let (x, y) = (pad.value(Axis::LeftStickX), pad.value(Axis::LeftStickY));
                for (far, action) in [(x < -0.5, Left), (x > 0.5, Right), (y > 0.5, Up), (y < -0.5, Down)] {
                    if far {
                        on.insert(action);
                    }
                }
            }
        }
        on.map(|on| {
            let bits = |actions: [Action; 4]| (0..4).map(|i| u8::from(on.contains(&actions[i])) << i).sum();
            PadInput {
                up: on.contains(&Up),
                down: on.contains(&Down),
                left: on.contains(&Left),
                right: on.contains(&Right),
                colors: bits([Green, Blue, Yellow, Red]),
                buttons: bits([Ok, Back, Help, LearningZone]),
            }
        })
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn wasd_and_arrows_move_the_first_joystick() {
        let keys = default_bindings();
        for (key, want) in [(KeyCode::KeyW, Up), (KeyCode::ArrowUp, Up), (KeyCode::KeyA, Left), (KeyCode::KeyD, Right)] {
            let mut c = Controls::default();
            c.key(key, true);
            let [one, two] = c.joysticks(&keys);
            assert_eq!((one.up, one.left, one.right), (want == Up, want == Left, want == Right));
            assert_eq!(two, PadInput::default());
        }
    }

    #[test]
    fn a_tap_between_frames_is_seen() {
        let keys = default_bindings();
        let mut c = Controls::default();
        c.key(KeyCode::Enter, true);
        c.key(KeyCode::Enter, false);
        for _ in 0..SHORTEST {
            assert_eq!(c.joysticks(&keys)[0].buttons, 1);
        }
        assert_eq!(c.joysticks(&keys)[0].buttons, 0);
    }

    #[test]
    fn no_key_has_two_uses() {
        let keys: HashSet<_> = default_bindings().iter().map(|b| b.key).collect();
        assert_eq!(keys.len(), default_bindings().len());
    }
}
