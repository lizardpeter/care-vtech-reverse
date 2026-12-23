//! The game as a thing a program can hold: give it the cartridge, step it a
//! frame at a time, look at its memory for the picture, take its sound.
mod cartridge;
mod hand_written;
mod patches;

pub use patches::FUNCTIONS as PATCHES;

pub use care_cpu::{Cpu, FRAME_CYCLES, PadInput, Stop, W};
pub use cartridge::{Cartridge, CartridgeError};

use std::cell::Cell;
use std::future::Future;
use std::pin::Pin;
use std::rc::Rc;
use std::task::{Context, Poll, Waker};

/// Frames a second: 27 MHz over 262 lines of 1716 cycles.
pub const FRAME_RATE: f64 = 27_000_000.0 / FRAME_CYCLES as f64;
/// The sound chip's rate, stereo.
pub const SOUND_RATE: f64 = 70_312.5;

pub struct Options {
    pub two_players: bool,
    /// The original's behaviour, without the changes in records/patches.tsv.
    pub faithful: bool,
}

pub struct Game {
    cpu: Rc<Cpu>,
    running: Pin<Box<dyn Future<Output = ()>>>,
}

impl Game {
    pub fn new(cartridge: &Cartridge, options: Options) -> Game {
        Game::watched(cartridge, options, |cpu| cpu)
    }
    /// `prepare` gets the machine before it starts (tests).
    pub fn watched(cartridge: &Cartridge, options: Options, prepare: impl FnOnce(Cpu) -> Cpu) -> Game {
        let changes = if options.faithful { &[] } else { patches::FUNCTIONS };
        let cpu = Rc::new(prepare(Cpu::new(cartridge.words(), &[care_lifted::FUNCTIONS, hand_written::FUNCTIONS, changes])));
        if !options.two_players {
            cpu.plug_pad(1, false);
        }
        Game { running: cpu.run(), cpu }
    }

    /// Runs to the next vertical blank.
    pub fn run_frame(&mut self) -> Result<(), Stop> {
        loop {
            match self.running.as_mut().poll(&mut Context::from_waker(Waker::noop())) {
                Poll::Pending => {}
                Poll::Ready(()) => return Err(Stop::PoweredOff),
            }
            match self.cpu.stopped() {
                None => return Ok(()),
                Some(Stop::Restart) => self.running = self.cpu.run(),
                Some(why) => return Err(why),
            }
        }
    }
    pub fn cpu(&self) -> &Rc<Cpu> {
        &self.cpu
    }
    pub fn memory(&self) -> &[Cell<u16>] {
        self.cpu.memory()
    }
    pub fn frames(&self) -> u64 {
        self.cpu.frames()
    }
    /// The screen the game is on (docs/MODE_REGISTRY.md).
    pub fn mode(&self) -> u16 {
        self.memory()[0x21FE].get()
    }
    pub fn set_pad(&self, player: usize, input: PadInput) {
        self.cpu.set_pad(player, input);
    }
}
