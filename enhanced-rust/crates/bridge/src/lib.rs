//! The Rust game for the C++ side-by-side test (tests/differential/
//! machine_diff.cpp, built as rust_machine_diff): plain C functions.
use care_game::{Cartridge, Cpu, Game, Options, PadInput, Stop};
use std::ffi::c_void;
use std::rc::Rc;

type OnCall = extern "C" fn(user: *mut c_void, target: u32) -> bool;

/// `on_call` runs in the middle of `care_run_frame`, which has `game`; what may
/// be called from there uses only the other fields.
pub struct Bridge {
    game: Game,
    cpu: Rc<Cpu>,
    audio: Vec<i16>,
}

/// # Safety
/// `rom` holds `bytes` bytes; `user` stays valid until `care_free`.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn care_new(rom: *const u8, bytes: usize, faithful: bool, on_call: OnCall, user: *mut c_void) -> *mut Bridge {
    let file = unsafe { std::slice::from_raw_parts(rom, bytes) };
    let Ok(cartridge) = Cartridge::from_files(&[file]) else { return std::ptr::null_mut() };
    let game = Game::watched(&cartridge, Options { two_players: true, faithful }, |mut cpu| {
        cpu.watch(move |_, target| on_call(user, target));
        cpu
    });
    game.cpu().record_audio(true);
    Box::into_raw(Box::new(Bridge { cpu: game.cpu().clone(), game, audio: Vec::new() }))
}
/// # Safety
/// From `care_new`, once.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn care_free(b: *mut Bridge) {
    drop(unsafe { Box::from_raw(b) });
}
/// Runs one frame. False when the game ended; `why` then gets the address of
/// missing code, or 0.
/// # Safety
/// Pointers from this library; `why` may be null.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn care_run_frame(b: *mut Bridge, why: *mut u32) -> bool {
    match unsafe { &mut (*b).game }.run_frame() {
        Ok(()) => true,
        Err(stop) => {
            if !why.is_null() {
                unsafe { *why = if let Stop::Missing(a) = stop { a } else { 0 } };
            }
            false
        }
    }
}

/// The machine's 0x400000 words. They change while it runs.
/// # Safety
/// From `care_new`.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn care_memory(b: *const Bridge) -> *mut u16 {
    unsafe { &(*b).cpu }.memory().as_ptr().cast_mut().cast()
}
/// # Safety
/// From `care_new`.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn care_frames(b: *const Bridge) -> u64 {
    unsafe { &(*b).cpu }.frames()
}
/// `held`: bits 0..3 up, down, left, right; 4..7 colours; 8..11 buttons.
/// # Safety
/// From `care_new`.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn care_set_pad(b: *const Bridge, player: u32, held: u32) {
    let on = |bit: u32| held >> bit & 1 != 0;
    let input = PadInput { up: on(0), down: on(1), left: on(2), right: on(3), colors: (held >> 4 & 15) as u8, buttons: (held >> 8 & 15) as u8 };
    unsafe { &(*b).cpu }.set_pad(player as usize & 1, input);
}
/// The sound since the last time: stereo samples, valid until the next call.
/// # Safety
/// From `care_new`; `count` is writable.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn care_take_audio(b: *mut Bridge, count: *mut usize) -> *const i16 {
    let (cpu, audio) = unsafe { (&(*b).cpu, &mut (*b).audio) };
    audio.clear();
    cpu.take_audio(audio);
    unsafe { *count = audio.len() };
    audio.as_ptr()
}
