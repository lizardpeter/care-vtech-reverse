use crate::{Chip, PadInput, W};
use std::cell::{Cell, RefCell};
use std::future::{Future, poll_fn};
use std::ops::Index;
use std::pin::Pin;
use std::rc::Rc;
use std::task::Poll;

/// Registers going into or out of a call.
#[derive(Clone, Copy, Default, Debug, PartialEq)]
pub struct Regs {
    pub r1: W,
    pub r2: W,
    pub r3: W,
    pub r4: W,
    pub bp: W,
}
/// The first few registers, the rest zero.
pub fn regs<const N: usize>(v: [W; N]) -> Regs {
    let at = |i: usize| v.get(i).copied().unwrap_or_default();
    Regs { r1: at(0), r2: at(1), r3: at(2), r4: at(3), bp: at(4) }
}

/// The words a caller pushed; zero past the last.
#[derive(Clone, Copy, Default, Debug)]
pub struct Args {
    words: [W; 16],
    count: usize,
}
impl<const N: usize> From<[W; N]> for Args {
    fn from(v: [W; N]) -> Args {
        let mut words = [W(0); 16];
        words[..N].copy_from_slice(&v);
        Args { words, count: N }
    }
}
impl Index<usize> for Args {
    type Output = W;
    fn index(&self, i: usize) -> &W {
        &self.words[i]
    }
}

pub type Later<'a> = Pin<Box<dyn Future<Output = Regs> + 'a>>;

/// A cartridge function. One that calls or waits can be paused at the end of
/// a frame, so it is a future.
#[derive(Clone, Copy)]
pub enum Run {
    Now(fn(&Cpu, Args, Regs) -> Regs),
    Later(for<'a> fn(&'a Cpu, Args, Regs) -> Later<'a>),
}
pub struct Entry {
    pub address: u32,
    pub run: Run,
}

/// Why the game cannot go on.
#[derive(Clone, Debug, PartialEq)]
pub enum Stop {
    /// It reached cartridge code that has no Rust.
    Missing(u32),
    /// It switched the console off.
    PoweredOff,
    /// It jumped back to its reset code; `Cpu::run` starts over by itself.
    Restart,
}

const SPACE: usize = 0x40_0000;
const RAM: usize = 0x8000; // RAM and the register window
const CODE: usize = 0x3_0000;
const DS_REGISTER: u16 = 0x3D2F;
const STACK_TOP: W = W(0x271F);
const RESET_VECTOR: u32 = 0xFFF7;
const FIQ_VECTOR: u32 = 0xFFF6;
const IRQ_VECTOR: u32 = 0xFFF8;

/// Time is tied to what the code does, not to its cycles: every call costs
/// this much, and a loop that waits lets time run until an interrupt. The
/// faithful C++ machine follows the same rules (include/care/machine/Timing.hpp),
/// so the two can be compared call by call.
const CALL_CYCLES: u64 = 400;
const WAIT_SLICE: u64 = 384;
const WAIT_SLICES: u32 = 64;

/// The whole machine. Everything is in cells: the cartridge's functions share
/// one `&Cpu`, as the originals shared the console.
pub struct Cpu {
    memory: Box<[Cell<u16>]>,
    sp: Cell<W>,
    ds: Cell<W>,
    irq: Cell<bool>,
    fiq: Cell<bool>,
    in_irq: Cell<bool>,
    in_fiq: Cell<bool>,
    chip: RefCell<Chip>,
    functions: Box<[Option<Run>]>,
    shown: Cell<u64>, // the frame last given out
    stop: RefCell<Option<Stop>>,
    /// Told each call before it is made (tests). False ends the game.
    watch: Option<Box<dyn Fn(&Cpu, u32) -> bool>>,
}

impl Cpu {
    /// `cartridge`: the assembled image as words. Later tables override
    /// earlier ones, address by address.
    pub fn new(cartridge: &[u16], tables: &[&[Entry]]) -> Cpu {
        let mut memory = vec![0u16; SPACE];
        let end = cartridge.len().min(SPACE);
        memory[RAM..end].copy_from_slice(&cartridge[RAM..end]);
        memory[0x30_0000..].fill(0);
        install_system_rom(&mut memory);
        let mut functions = vec![None; CODE];
        for e in tables.iter().copied().flatten() {
            functions[e.address as usize] = Some(e.run);
        }
        Cpu {
            memory: memory.into_iter().map(Cell::new).collect(),
            sp: Cell::new(STACK_TOP),
            ds: Cell::default(),
            irq: Cell::default(),
            fiq: Cell::default(),
            in_irq: Cell::default(),
            in_fiq: Cell::default(),
            chip: RefCell::new(Chip::new()),
            functions: functions.into(),
            shown: Cell::new(0),
            stop: RefCell::new(None),
            watch: None,
        }
    }
    pub fn watch(&mut self, f: impl Fn(&Cpu, u32) -> bool + 'static) {
        self.watch = Some(Box::new(f));
    }

    // ---- memory

    pub fn at(&self, a: impl Into<W>) -> W {
        let a = a.into().0;
        W(match a {
            DS_REGISTER => self.ds.get().0,
            0x2800..0x4000 => self.chip.borrow_mut().read(&self.memory, a),
            _ => self.memory[a as usize].get(),
        })
    }
    /// The cartridge ignores writes.
    pub fn set(&self, a: impl Into<W>, v: impl Into<W>) {
        let (a, v) = (a.into().0, v.into());
        match a {
            DS_REGISTER => {
                self.memory[a as usize].set(v.0);
                self.ds.set(v & 0x3F);
            }
            0x2800..0x4000 => self.chip.borrow_mut().write(&self.memory, a, v.0),
            0..0x2800 | 0x4000..0x8000 => self.memory[a as usize].set(v.0),
            _ => {}
        }
    }
    pub fn far(&self, segment: impl Into<W>, a: impl Into<W>) -> W {
        let (segment, a) = (segment.into() & 0x3F, a.into());
        if segment == 0 {
            return if a == DS_REGISTER { W(0) } else { self.at(a) };
        }
        W(self.memory[(segment.0 as usize) << 16 | a.0 as usize].get())
    }
    /// Only bank 0 can be written.
    pub fn set_far(&self, segment: impl Into<W>, a: impl Into<W>, v: impl Into<W>) {
        if segment.into() & 0x3F == 0 {
            self.set(a, v);
        }
    }
    pub fn memory(&self) -> &[Cell<u16>] {
        &self.memory
    }

    // ---- registers

    pub fn ds(&self) -> W {
        self.ds.get()
    }
    pub fn set_ds(&self, v: W) {
        self.ds.set(v);
    }
    /// Puts the data segment back at the end of a function that changes it.
    pub fn ds_scope(&self) -> DsScope<'_> {
        DsScope(self, self.ds())
    }
    /// A frame in RAM of `depth` words, for a function that takes the address
    /// of a local or an argument.
    pub fn frame(&self, depth: u16, _locals: u16) -> Frame<'_> {
        let fp = self.sp.get();
        self.sp.set(fp - depth);
        Frame { fp, m: self }
    }
    /// The INT, IRQ and FIQ instructions, by their low digit.
    pub fn interrupts(&self, code: u16) {
        match code {
            0..4 => {
                self.irq.set(code & 1 != 0);
                self.fiq.set(code & 2 != 0);
            }
            8 | 9 => self.irq.set(code & 1 != 0),
            _ => self.fiq.set(code == 0xE),
        }
    }
    /// RETI: the rest of the handler can be interrupted itself.
    pub fn end_interrupt(&self) {
        if self.in_fiq.get() { self.in_fiq.set(false) } else { self.in_irq.set(false) }
    }

    // ---- calls

    pub async fn call<const N: usize>(&self, target: u32, args: [W; N]) -> Regs {
        self.dispatch(target, args.into(), Regs::default()).await
    }
    pub async fn call_with<const N: usize>(&self, i: Regs, target: u32, args: [W; N]) -> Regs {
        self.dispatch(target, args.into(), i).await
    }
    /// A far call through a two-word slot: SR (code segment in bits 5..0, data
    /// segment in 15..10), then PC.
    pub async fn call_slot<const N: usize>(&self, slot: impl Into<W>, args: [W; N]) -> Regs {
        let slot = slot.into();
        self.call_far(self.at(slot), self.at(slot + 1), args.into(), Regs::default()).await
    }
    pub async fn call_far(&self, sr: W, pc: W, args: Args, i: Regs) -> Regs {
        let _ds = self.ds_scope();
        self.set_ds(sr >> 10);
        self.dispatch((sr.0 as u32 & 0x3F) << 16 | pc.0 as u32, args, i).await
    }
    async fn dispatch(&self, target: u32, args: Args, i: Regs) -> Regs {
        let sp = self.sp.get();
        self.sp.set(sp - args.count as u16); // where the caller pushed them
        self.chip.borrow_mut().advance(&self.memory, CALL_CYCLES);
        self.deliver().await;
        self.show_frame().await;
        if let Some(watch) = &self.watch
            && !watch(self, target)
        {
            self.stop::<()>(Stop::PoweredOff).await;
        }
        self.sp.set(self.sp.get() - 2); // return PC and SR
        let out = self.enter(target, args, i).await;
        self.sp.set(sp);
        out
    }
    async fn enter(&self, target: u32, args: Args, i: Regs) -> Regs {
        match self.functions.get(target as usize).copied().flatten() {
            Some(Run::Now(f)) => f(self, args, i),
            Some(Run::Later(f)) => f(self, args, i).await,
            None => self.stop(Stop::Missing(target)).await,
        }
    }
    /// A loop that only waits for an interrupt to change memory.
    pub async fn spin(&self) {
        for _ in 0..WAIT_SLICES {
            self.chip.borrow_mut().advance(&self.memory, WAIT_SLICE);
            if self.deliver().await {
                break;
            }
        }
        self.show_frame().await;
    }
    pub fn bad_switch(&self) -> ! {
        unreachable!("a jump-table index past the bound the code checked")
    }
    /// Ends the game here.
    pub async fn stop<T>(&self, why: Stop) -> T {
        *self.stop.borrow_mut() = Some(why);
        std::future::pending().await
    }

    // ---- interrupts and frames

    /// The vector to take now, 0 for none. One handler runs at a time.
    fn accept(&self) -> u32 {
        let lines = Chip::lines(&self.memory);
        if self.in_fiq.get() {
            return 0;
        }
        if self.fiq.get() && lines & 0x100 != 0 {
            return FIQ_VECTOR;
        }
        if !self.irq.get() || self.in_irq.get() || lines & 0xFF == 0 {
            return 0;
        }
        IRQ_VECTOR + lines.trailing_zeros()
    }
    async fn deliver(&self) -> bool {
        let mut any = false;
        loop {
            let vector = self.accept();
            if vector == 0 {
                return any;
            }
            any = true;
            let (sp, ds) = (self.sp.get(), self.ds());
            let active = if vector == FIQ_VECTOR { &self.in_fiq } else { &self.in_irq };
            active.set(true);
            self.sp.set(sp - 2);
            self.enter(self.memory[vector as usize].get() as u32, Args::default(), Regs::default()).await;
            self.sp.set(sp);
            self.ds.set(ds);
            active.set(false);
        }
    }
    async fn show_frame(&self) {
        let now = self.frames();
        if self.shown.get() == now || self.in_irq.get() || self.in_fiq.get() {
            return;
        }
        self.shown.set(now);
        let mut given = false;
        poll_fn(|_| if std::mem::replace(&mut given, true) { Poll::Ready(()) } else { Poll::Pending }).await
    }

    // ---- outside

    /// The game from its reset vector. Polled once, it runs to the end of the
    /// next frame, or until `stopped` says why it ended.
    pub fn run(self: &Rc<Cpu>) -> Pin<Box<dyn Future<Output = ()>>> {
        for flag in [&self.irq, &self.fiq, &self.in_irq, &self.in_fiq] {
            flag.set(false);
        }
        self.sp.set(STACK_TOP);
        self.ds.set(W(0));
        *self.stop.borrow_mut() = None;
        let m = self.clone();
        Box::pin(async move {
            let reset = m.memory[RESET_VECTOR as usize].get() as u32;
            m.enter(reset, Args::default(), Regs::default()).await;
        })
    }
    pub fn stopped(&self) -> Option<Stop> {
        self.stop.borrow().clone()
    }
    /// Vertical blanks so far.
    pub fn frames(&self) -> u64 {
        self.chip.borrow().frames()
    }
    pub fn set_pad(&self, player: usize, input: PadInput) {
        self.chip.borrow_mut().set_pad(&self.memory, player, input);
    }
    /// Both joysticks are plugged in at first.
    pub fn plug_pad(&self, player: usize, on: bool) {
        self.chip.borrow_mut().plug_pad(&self.memory, player, on);
    }
    pub fn record_audio(&self, on: bool) {
        self.chip.borrow_mut().record_audio = on;
    }
    /// Moves out the sound made since the last time: stereo, 70,312.5 Hz.
    pub fn take_audio(&self, into: &mut Vec<i16>) {
        into.append(&mut self.chip.borrow_mut().audio);
    }
}

pub struct DsScope<'a>(&'a Cpu, W);
impl Drop for DsScope<'_> {
    fn drop(&mut self) {
        self.0.ds.set(self.1);
    }
}
pub struct Frame<'a> {
    /// The original's SP on entry: arguments from fp + 3, locals below.
    pub fp: W,
    m: &'a Cpu,
}
impl Frame<'_> {
    /// All of them, not only those the function names: it may walk past those
    /// through a pointer to the first.
    pub fn arguments(&self, a: &Args) {
        for (i, &v) in a.words[..a.count].iter().enumerate() {
            self.m.set(self.fp + 3 + i as u16, v);
        }
    }
}
impl Drop for Frame<'_> {
    fn drop(&mut self) {
        self.m.sp.set(self.fp);
    }
}


/// The cartridge checks a few words of the console's system ROM, which is not
/// part of it. This supplies those marker words and zeros, nothing else.
fn install_system_rom(memory: &mut [u16]) {
    for offset in (0xFFFC0..0xFFFDE).step_by(2) {
        memory[0x30_0000 + offset + 1] = 0x0031;
    }
}
