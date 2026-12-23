//! The SPG24x hardware: video interrupt and sprite DMA, timebases, GPIO,
//! UART, ADC, system DMA. The sound processor is in sound.rs, the joysticks
//! in pad.rs.
//!
//! Registers live in the machine's memory (0x2800..0x3FFF), so the renderer
//! and the game see the same words; `read` and `write` add what the chip does
//! beyond storing a word. Time is in 27 MHz cycles and only moves in
//! `advance`, so a run is a pure function of its inputs. The same model as
//! the C++ care::machine::Spg24x, and compared with it word for word.
use crate::PadInput;
use crate::pad::{Joystick, Signal};
use crate::sound::Voice;
use std::cell::Cell;
use std::collections::VecDeque;

pub(crate) type Memory = [Cell<u16>];

pub(crate) const NEVER: u64 = u64::MAX;
pub(crate) const CLOCK: u64 = 27_000_000;
pub(crate) const BYTE_CYCLES: u64 = CLOCK * 10 / 9600;
const LINE_CYCLES: u64 = 1716;
/// 262 lines: 60.05 frames a second.
pub const FRAME_CYCLES: u64 = LINE_CYCLES * 262;
const SAMPLE_CYCLES: u64 = 384; // the mixer runs at 70,312.5 Hz
const DISPLAY_LINES: u64 = 240;

const VIDEO_LINE: u16 = 0x2838;
const VIDEO_IRQ_ENABLE: u16 = 0x2862;
const VIDEO_IRQ_STATUS: u16 = 0x2863;
const SPRITE_DMA_SOURCE: u16 = 0x2870;
const SPRITE_DMA_TARGET: u16 = 0x2871;
const SPRITE_DMA_LENGTH: u16 = 0x2872;
const SPRITE_RAM: usize = 0x2C00;
const PORT_A: u16 = 0x3D01; // then B and C, five registers each
const PORT_C: u16 = 0x3D0B;
const TIMEBASE_SETUP: u16 = 0x3D10;
const TIMEBASE_CLEAR: u16 = 0x3D11;
const VERTICAL_LINE: u16 = 0x3D1C;
const IRQ_ENABLE: u16 = 0x3D21;
const IRQ_STATUS: u16 = 0x3D22;
const ADC_CONTROL: u16 = 0x3D25;
const ADC_DATA: u16 = 0x3D27;
const TV_STANDARD: u16 = 0x3D2B;
const RANDOM_1: u16 = 0x3D2C;
const RANDOM_2: u16 = 0x3D2D;
const FIQ_SOURCE: u16 = 0x3D2E;
const UART_CONTROL: u16 = 0x3D30;
const UART_STATUS: u16 = 0x3D31;
const UART_TX: u16 = 0x3D35;
const UART_RX: u16 = 0x3D36;
const UART_FIFO: u16 = 0x3D37;
const DMA_SOURCE: u16 = 0x3E00;
const DMA_SEGMENT: u16 = 0x3E01;
const DMA_LENGTH: u16 = 0x3E02;
const DMA_TARGET: u16 = 0x3E03;

const IRQ_UART: u16 = 0x0100;
const IRQ_EXT: [u16; 2] = [0x0200, 0x1000];
const IRQ_ADC: u16 = 0x2000;
const GOOD_BATTERY: u16 = 0x0300; // as the game's own 0x02B2F1 classes it
const US_REGION: u16 = 0x000F;
const SHOW_INTRO: u16 = 0x0010;

pub(crate) fn get(m: &Memory, a: u16) -> u16 {
    m[a as usize].get()
}
pub(crate) fn put(m: &Memory, a: u16, v: u16) {
    m[a as usize].set(v);
}
/// Sets the bits of `on`, clears those of `off`.
pub(crate) fn change(m: &Memory, a: u16, on: u16, off: u16) {
    put(m, a, get(m, a) & !off | on);
}

pub struct Chip {
    now: u64,
    frames: u64,
    next_blank: u64,
    next_sample: u64,
    slow_at: [u64; 2], // the two selectable timebases
    slow_every: [u64; 2],
    tick_at: u64, // 4096 Hz
    ticks: u32,
    tx_at: u64,
    rx_at: u64,
    adc_at: u64,
    rx: VecDeque<u8>,
    rx_irq: bool,
    tx_irq: bool,
    pads: [Joystick; 2],
    pub(crate) voices: [Voice; 16],
    pub(crate) beat_base: u16,
    pub(crate) beat_divider: u32,
    pub record_audio: bool,
    pub audio: Vec<i16>,
}

impl Chip {
    pub(crate) fn new() -> Chip {
        Chip {
            now: 0,
            frames: 0,
            next_blank: LINE_CYCLES * DISPLAY_LINES,
            next_sample: SAMPLE_CYCLES,
            slow_at: [NEVER; 2],
            slow_every: [0; 2],
            tick_at: CLOCK / 4096,
            ticks: 0,
            tx_at: NEVER,
            rx_at: NEVER,
            adc_at: NEVER,
            rx: VecDeque::new(),
            rx_irq: false,
            tx_irq: false,
            pads: [Joystick::new(), Joystick::new()],
            voices: Default::default(),
            beat_base: 0,
            beat_divider: 0,
            record_audio: false,
            audio: Vec::new(),
        }
    }
    pub fn frames(&self) -> u64 {
        self.frames
    }

    // ---- registers

    pub(crate) fn read(&mut self, m: &Memory, a: u16) -> u16 {
        match a {
            0x3D01 | 0x3D06 | 0x3D0B => self.port_read(m, a),
            VERTICAL_LINE | VIDEO_LINE => (self.now % FRAME_CYCLES / LINE_CYCLES) as u16,
            TV_STANDARD | DMA_LENGTH => 0, // NTSC; a transfer is over before the next instruction
            RANDOM_1 | RANDOM_2 => {
                let v = get(m, a);
                put(m, a, (v << 1 | (v >> 14 ^ v >> 13) & 1) & 0x7FFF);
                v
            }
            UART_RX => {
                if let Some(byte) = self.rx.pop_front() {
                    put(m, a, byte as u16);
                    change(m, UART_STATUS, 0, 0x81);
                    if !self.rx.is_empty() && self.rx_at == NEVER {
                        self.rx_at = self.now + BYTE_CYCLES;
                    }
                }
                get(m, a)
            }
            UART_FIFO => get(m, a) & !0x70 | if self.rx.is_empty() { 0 } else { 0x70 },
            _ => get(m, a),
        }
    }

    pub(crate) fn write(&mut self, m: &Memory, a: u16, v: u16) {
        match a {
            0x3D01..=0x3D0F => {
                // A write to a port's data goes to its buffer.
                put(m, if (a - PORT_A) % 5 == 0 { a + 1 } else { a }, v);
                let port = PORT_A + (a - PORT_A) / 5 * 5;
                let data = self.port_read(m, port);
                if port == PORT_C {
                    let out = get(m, port + 2) & !get(m, port + 4);
                    for (i, bit) in [0x100, 0x200].into_iter().enumerate() {
                        if out & bit != 0 {
                            self.pads[i].select(data & bit != 0, self.now);
                            self.signals(m, i);
                        }
                    }
                }
            }
            0x3000..=0x38FF => self.sound_write(m, a, v),
            // video
            0x2810 | 0x2816 | 0x2836 | 0x2837 => put(m, a, v & 0x1FF),
            0x2811 | 0x2817 | 0x2830 => put(m, a, v & 0xFF),
            0x282A => put(m, a, v & 3),
            VIDEO_LINE | ADC_DATA | UART_RX => {}
            VIDEO_IRQ_ENABLE => put(m, a, v & 7),
            VIDEO_IRQ_STATUS => change(m, a, 0, v),
            SPRITE_DMA_SOURCE => put(m, a, v & 0x3FFF),
            SPRITE_DMA_TARGET => put(m, a, v & 0x3FF),
            SPRITE_DMA_LENGTH => sprite_dma(m, if v & 0x3FF != 0 { v & 0x3FF } else { 0x400 }),
            // system
            TIMEBASE_SETUP => {
                put(m, a, v);
                let fast = v & 16 != 0;
                let rate = [
                    if fast { [12000, 24000, 40000, 40000] } else { [8, 16, 32, 64] }[v as usize & 3],
                    if fast { [105_000, 210_000, 420_000, 840_000] } else { [128, 256, 512, 1024] }[v as usize >> 2 & 3],
                ];
                self.slow_every = rate.map(|r| CLOCK / r);
                self.slow_at = self.slow_every.map(|e| self.now + e);
            }
            TIMEBASE_CLEAR => self.ticks = 0,
            IRQ_STATUS => {
                change(m, a, 0, v);
                if self.rx_irq || self.tx_irq {
                    change(m, a, IRQ_UART, 0);
                }
            }
            ADC_CONTROL => {
                let old = get(m, a);
                put(m, a, v & !0x2000);
                if old & v & 0x2000 != 0 {
                    change(m, IRQ_STATUS, 0, IRQ_ADC);
                }
                if v & 1 == 0 {
                    self.adc_at = NEVER;
                    return;
                }
                change(m, a, 0x2000, 0); // ready, unless a conversion starts now
                if old & 0x1000 == 0 && v & 0x1000 != 0 {
                    change(m, a, 0, 0x3000);
                    change(m, ADC_DATA, 0, 0x8000);
                    self.adc_at = self.now + (16 << (v >> 2 & 3));
                }
            }
            RANDOM_1 | RANDOM_2 => put(m, a, v & 0x7FFF),
            UART_CONTROL => {
                let changed = get(m, a) ^ v;
                put(m, a, v);
                if v & 0x40 == 0 {
                    self.rx.clear();
                    put(m, UART_RX, 0);
                }
                if changed & 0x80 != 0 {
                    if v & 0x80 != 0 {
                        change(m, UART_STATUS, 2, 0);
                    } else {
                        change(m, UART_STATUS, 0, 0x42);
                        self.tx_at = NEVER;
                    }
                }
            }
            UART_STATUS => {
                if v & 1 != 0 {
                    change(m, a, 0, 1);
                    self.rx_irq = false;
                }
                if v & 2 != 0 {
                    change(m, a, 0, 2);
                    self.tx_irq = false;
                }
                if !self.rx_irq && !self.tx_irq {
                    change(m, IRQ_STATUS, 0, IRQ_UART);
                }
            }
            UART_TX => {
                put(m, a, v);
                if get(m, UART_CONTROL) & 0x80 != 0 {
                    self.tx_at = self.now + BYTE_CYCLES;
                    change(m, UART_STATUS, 0x40, 2);
                }
            }
            UART_FIFO => {
                if v & 0x8000 != 0 {
                    self.rx.clear();
                    put(m, UART_RX, 0);
                }
                put(m, a, get(m, a) & !v & 0x6000 | v & 7);
            }
            DMA_LENGTH => {
                if v & 0xC000 == 0 {
                    self.system_dma(m, v);
                }
            }
            _ => put(m, a, v),
        }
    }

    /// The interrupt lines: bit n is IRQn, bit 8 FIQ.
    pub(crate) fn lines(m: &Memory) -> u32 {
        let mut out = 0;
        if get(m, VIDEO_IRQ_ENABLE) & get(m, VIDEO_IRQ_STATUS) & 7 != 0 {
            out |= if get(m, FIQ_SOURCE) & 7 == 0 { 0x100 } else { 1 };
        }
        let io = get(m, IRQ_ENABLE) & get(m, IRQ_STATUS);
        for (mask, line) in [(0x0C00, 2), (0x6100, 3), (0x1200, 5), (0x0070, 6), (0x008B, 7)] {
            if io & mask != 0 {
                out |= 1 << line;
            }
        }
        if crate::sound::beat_due(m) {
            out |= 1 << 4;
        }
        if crate::sound::fiq_due(m) {
            out |= 0x100;
        }
        out
    }

    // ---- general-purpose pins

    /// A port: data, buffer, direction (1 = output), attribute, special use.
    fn port_read(&self, m: &Memory, port: u16) -> u16 {
        let [buffer, direction, attribute, special] = [1, 2, 3, 4].map(|i| get(m, port + i));
        let out = (buffer ^ direction & !attribute) & !special;
        let input = match port {
            0x3D06 => 0x00C8, // restart, power on and power off not pressed
            PORT_C => {
                let [a, b] = [self.pads[0].rts, self.pads[1].rts];
                let low = |on: bool, bit: u16| if on { 0 } else { bit };
                US_REGION | SHOW_INTRO | 0x0020 | low(a, 0x0400) | low(b, 0x1000) | low(a && b, 0x2000)
            }
            _ => 0,
        };
        put(m, port, out & direction | input & !direction & !special);
        get(m, port)
    }

    // ---- DMA

    fn system_dma(&mut self, m: &Memory, length: u16) {
        let mut from = (get(m, DMA_SEGMENT) as u32 & 0x3F) << 16 | get(m, DMA_SOURCE) as u32;
        let mut to = get(m, DMA_TARGET) & 0x3FFF;
        for _ in 0..length {
            let v = m[from as usize & 0x3F_FFFF].get();
            match to {
                0x2800..0x2900 | 0x3000.. => self.write(m, to, v),
                _ => put(m, to, v),
            }
            from += 1;
            to = (to + 1) & 0x3FFF;
        }
        put(m, DMA_SOURCE, from as u16);
        put(m, DMA_SEGMENT, (from >> 16) as u16 & 0x3F);
        put(m, DMA_TARGET, to);
    }

    // ---- time

    pub(crate) fn advance(&mut self, m: &Memory, cycles: u64) {
        let until = self.now + cycles;
        loop {
            let at = [
                self.next_blank, self.next_sample, self.slow_at[0], self.slow_at[1], self.tick_at,
                self.tx_at, self.rx_at, self.adc_at, self.pads[0].next(), self.pads[1].next(),
            ]
            .into_iter()
            .fold(NEVER, u64::min);
            if at > until {
                break;
            }
            self.now = self.now.max(at);
            if at == self.next_blank {
                self.next_blank += FRAME_CYCLES;
                self.frames += 1;
                if get(m, VIDEO_IRQ_ENABLE) & 1 != 0 {
                    change(m, VIDEO_IRQ_STATUS, 1, 0);
                }
            }
            if at == self.next_sample {
                self.next_sample += SAMPLE_CYCLES;
                self.sample(m);
            }
            for i in 0..2 {
                if at == self.slow_at[i] {
                    self.slow_at[i] += self.slow_every[i];
                    change(m, IRQ_STATUS, 1 << i, 0);
                }
            }
            if at == self.tick_at {
                self.tick_at += CLOCK / 4096;
                self.ticks = self.ticks.wrapping_add(1);
                for (every, bit) in [(1, 0x40), (2, 0x20), (4, 0x10), (1024, 0x08)] {
                    if self.ticks % every == 0 {
                        change(m, IRQ_STATUS, bit, 0);
                    }
                }
            }
            if at == self.tx_at {
                self.tx_at = NEVER;
                change(m, UART_STATUS, 2, 0x40);
                if get(m, UART_CONTROL) & 2 != 0 {
                    self.tx_irq = true;
                    change(m, IRQ_STATUS, IRQ_UART, 0);
                }
                for i in 0..2 {
                    self.pads[i].received(get(m, UART_TX) as u8, self.now);
                    self.signals(m, i);
                }
            }
            if at == self.rx_at {
                self.rx_at = NEVER;
                if !self.rx.is_empty() {
                    change(m, UART_STATUS, 0x81, 0);
                    if get(m, UART_CONTROL) & 1 != 0 {
                        self.rx_irq = true;
                        change(m, IRQ_STATUS, IRQ_UART, 0);
                    }
                }
            }
            if at == self.adc_at {
                self.adc_at = NEVER;
                put(m, ADC_DATA, GOOD_BATTERY | 0x8000);
                change(m, ADC_CONTROL, 0x2000, 0);
                if get(m, ADC_CONTROL) & 0x200 != 0 {
                    change(m, IRQ_STATUS, IRQ_ADC, 0);
                }
            }
            for i in 0..2 {
                if self.pads[i].next() <= self.now {
                    self.pads[i].run(self.now);
                    self.signals(m, i);
                }
            }
        }
        self.now = until;
    }

    // ---- joysticks

    pub(crate) fn set_pad(&mut self, m: &Memory, player: usize, input: PadInput) {
        self.pads[player].set(input, self.now);
        self.signals(m, player);
    }
    pub(crate) fn plug_pad(&mut self, m: &Memory, player: usize, on: bool) {
        self.pads[player].plug(on, self.now);
        self.signals(m, player);
    }
    /// What the joystick just did, on the console's pins and UART.
    fn signals(&mut self, m: &Memory, player: usize) {
        for s in std::mem::take(&mut self.pads[player].signals) {
            match s {
                Signal::Rts(true) => change(m, IRQ_STATUS, IRQ_EXT[player], 0),
                Signal::Rts(false) => change(m, IRQ_STATUS, 0, IRQ_EXT[player]),
                Signal::Byte(byte) => {
                    if get(m, UART_CONTROL) & 0x40 != 0 && self.rx.len() < 8 {
                        self.rx.push_back(byte);
                        if self.rx_at == NEVER {
                            self.rx_at = self.now; // the joystick already took the byte's time
                        }
                    }
                }
            }
        }
    }
}

fn sprite_dma(m: &Memory, length: u16) {
    let from = get(m, SPRITE_DMA_SOURCE) as usize & 0x3FFF;
    let to = get(m, SPRITE_DMA_TARGET) as usize;
    for i in 0..(length as usize).min(0x400 - to) {
        m[SPRITE_RAM + to + i].set(m[from + i].get());
    }
    put(m, SPRITE_DMA_LENGTH, 0);
    if get(m, VIDEO_IRQ_ENABLE) & 4 != 0 {
        change(m, VIDEO_IRQ_STATUS, 4, 0);
    }
}
