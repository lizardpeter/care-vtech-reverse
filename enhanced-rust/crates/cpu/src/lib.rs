//! What the cartridge's functions (care-lifted) run on: the word space, calls
//! by cartridge address, the console's hardware and its interrupts.
//!
//! In the generated code `a[n]` is a stack argument, `i.r1` an argument in a
//! register, `v3` a local, `fp - 5` a local that lives in RAM because its
//! address is taken, `m.at(x)` a near read, `m.far(segment, x)` a far one.
mod chip;
mod cpu;
mod pad;
mod sound;
mod word;

pub use chip::{Chip, FRAME_CYCLES};
pub use cpu::{Args, Cpu, Entry, Later, Regs, Run, Stop, regs};
pub use pad::PadInput;
pub use word::*;
