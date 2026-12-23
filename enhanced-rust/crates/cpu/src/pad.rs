use crate::chip::{BYTE_CYCLES, CLOCK, NEVER};
use std::collections::VecDeque;

/// What the player holds.
#[derive(Clone, Copy, Default, PartialEq, Eq, Debug)]
pub struct PadInput {
    pub up: bool,
    pub down: bool,
    pub left: bool,
    pub right: bool,
    /// Bit 0 green, 1 blue, 2 yellow, 3 red.
    pub colors: u8,
    /// Bit 0 OK, 1 quit, 2 help, 3 Learning Zone.
    pub buttons: u8,
}

/// What a joystick does to the console.
pub(crate) enum Signal {
    Rts(bool),
    Byte(u8),
}

/// A V.Smile joystick: raises RTS when it has bytes, sends them while
/// selected, says 0x55 when idle and answers the console's probes.
pub(crate) struct Joystick {
    now: PadInput,
    sent: PadInput,
    out: VecDeque<u8>,
    probes: [u8; 2],
    plugged: bool,
    selected: bool,
    sending: bool,
    connected: bool,
    stale: bool,
    pub rts: bool,
    send_at: u64,
    give_up_at: u64,
    idle_at: u64,
    pub signals: Vec<Signal>,
}

impl Joystick {
    pub fn new() -> Joystick {
        Joystick {
            now: PadInput::default(),
            sent: PadInput::default(),
            out: VecDeque::new(),
            probes: [0; 2],
            plugged: true,
            selected: false,
            sending: false,
            connected: false,
            stale: true,
            rts: false,
            send_at: NEVER,
            give_up_at: NEVER,
            idle_at: CLOCK,
            signals: Vec::new(),
        }
    }
    /// Into the port or out of it, also while the game runs.
    pub fn plug(&mut self, on: bool, now: u64) {
        if on == self.plugged {
            return;
        }
        let (rts, selected, input) = (self.rts, self.selected, self.now);
        *self = Joystick { plugged: on, selected, now: input, idle_at: if on { now + CLOCK } else { NEVER }, ..Joystick::new() };
        if rts {
            self.signals.push(Signal::Rts(false));
        }
    }
    pub fn next(&self) -> u64 {
        self.send_at.min(self.give_up_at).min(self.idle_at)
    }

    fn queue(&mut self, byte: u8, now: u64) {
        self.idle_at = NEVER;
        let first = self.out.is_empty();
        if self.out.len() >= 16 {
            return;
        }
        self.out.push_back(byte);
        if !first {
            return;
        }
        self.rts = true;
        if self.selected {
            self.sending = true;
            self.send_at = now + BYTE_CYCLES;
        } else {
            self.give_up_at = now + CLOCK / 2;
        }
        self.signals.push(Signal::Rts(true));
    }

    /// Queues what changed since the last report, or everything.
    fn report(&mut self, all: bool, now: u64) {
        let (was, is) = (self.sent, self.now);
        self.sent = is;
        self.stale = false;
        if all || is.up != was.up || is.down != was.down {
            self.queue(if is.up { 0x87 } else if is.down { 0x8F } else { 0x80 }, now);
        }
        if all || is.left != was.left || is.right != was.right {
            self.queue(if is.left { 0xCF } else if is.right { 0xC7 } else { 0xC0 }, now);
        }
        if all || is.colors != was.colors {
            self.queue(0x90 | is.colors & 15, now);
        }
        if all || is.buttons != was.buttons {
            let pressed = is.buttons & !(if all { 0 } else { was.buttons });
            for i in (0..4).filter(|i| pressed >> i & 1 != 0) {
                self.queue(0xA1 + i, now);
            }
            if is.buttons == 0 {
                self.queue(0xA0, now);
            }
        }
    }

    pub fn set(&mut self, input: PadInput, now: u64) {
        if input == self.now {
            return;
        }
        self.now = input;
        if !self.connected {
            return;
        }
        if self.out.is_empty() {
            self.report(false, now);
        } else {
            self.stale = true;
        }
    }

    pub fn select(&mut self, on: bool, now: u64) {
        if on == self.selected {
            return;
        }
        self.selected = on;
        if on && !self.out.is_empty() && !self.sending {
            self.give_up_at = NEVER;
            self.sending = true;
            self.send_at = now + BYTE_CYCLES;
        }
    }

    /// A byte from the console: the probes want an answer.
    pub fn received(&mut self, byte: u8, now: u64) {
        if !self.plugged || !self.selected || !matches!(byte >> 4, 0x7 | 0xB) {
            return;
        }
        self.probes = [if byte >> 4 == 7 { 0 } else { self.probes[1] }, byte];
        let sum = self.probes[0].wrapping_add(self.probes[1]).wrapping_add(0x0F);
        self.queue(0xB0 | (sum & 0x0F) ^ 5, now);
    }

    /// Whatever is due now.
    pub fn run(&mut self, now: u64) {
        if self.send_at <= now {
            self.send_at = NEVER;
            if let Some(byte) = self.out.pop_front() {
                self.signals.push(Signal::Byte(byte));
            }
            if self.out.is_empty() {
                // Everything heard: now the console knows this joystick, and
                // gets whatever changed meanwhile, all of it the first time.
                let first = !self.connected;
                self.connected = true;
                if first {
                    self.report(true, now);
                } else if self.stale {
                    self.report(false, now);
                }
                if self.out.is_empty() {
                    self.idle_at = now + CLOCK;
                }
            }
            if self.out.is_empty() {
                self.sending = false;
                self.rts = false;
                self.signals.push(Signal::Rts(false));
            } else if self.selected {
                self.sending = true;
                self.send_at = now + BYTE_CYCLES;
            } else {
                self.sending = false;
            }
        }
        if self.give_up_at <= now {
            // Nobody selected it.
            self.give_up_at = NEVER;
            self.out.clear();
            self.connected = false;
            self.probes = [0; 2];
            self.rts = false;
            self.signals.push(Signal::Rts(false));
            self.queue(0x55, now);
        }
        if self.idle_at <= now {
            self.idle_at = NEVER;
            self.queue(0x55, now);
        }
    }
}
