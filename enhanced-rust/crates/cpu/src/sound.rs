//! The SPG24x sound processor: sixteen voices of 8 or 16-bit samples or ADPCM
//! with envelopes, and the beat counter the music runs on.
use crate::chip::{Chip, Memory, change, get, put};

const CHANNEL_ENABLE: u16 = 0x3400;
const MAIN_VOLUME: u16 = 0x3401;
const FIQ_STATUS: u16 = 0x3403;
const BEAT_BASE: u16 = 0x3404;
const BEAT_COUNT: u16 = 0x3405;
const ENVELOPE_CLOCK: u16 = 0x3406; // four registers, 4 bits a voice
const RAMP_DOWN: u16 = 0x340A;
const CHANNEL_STOP: u16 = 0x340B;
const CONTROL: u16 = 0x340D;
const CHANNEL_STATUS: u16 = 0x340F;
const ENVELOPE_MODE: u16 = 0x3415;
const TONE_RELEASE: u16 = 0x3416;
const ENVELOPE_IRQ: u16 = 0x3417;

// A voice's registers from 0x3000 + 16 * voice.
const WAVE_ADDRESS: u16 = 0;
const MODE: u16 = 1;
const LOOP_ADDRESS: u16 = 2;
const PAN_VOLUME: u16 = 3;
const ENVELOPE_0: u16 = 4;
const ENVELOPE_DATA: u16 = 5;
const ENVELOPE_1: u16 = 6;
const ENVELOPE_HIGH: u16 = 7;
const ENVELOPE_ADDRESS: u16 = 8;
const PREVIOUS_SAMPLE: u16 = 9;
const ENVELOPE_LOOP: u16 = 10;
const SAMPLE: u16 = 11;
const ADPCM_SELECT: u16 = 13;
// And from 0x3200.
const PHASE_HIGH: u16 = 0x200;
const RAMP_CLOCK: u16 = 0x203;
const PHASE_LOW: u16 = 0x204;

#[derive(Default)]
pub(crate) struct Voice {
    phase: u32,    // 19-bit accumulator
    envelope: u32, // word address of the next envelope entry
    shift: u32,    // bit position in the current word
    envelope_ticks: u32,
    ramp_ticks: u32,
    predictor: i32, // IMA ADPCM
    step: i32,
    history: [i32; 2], // ADPCM36
    header: u16,
    remaining: u32,
}

pub(crate) fn beat_due(m: &Memory) -> bool {
    get(m, BEAT_COUNT) & 0xC000 == 0xC000
}
pub(crate) fn fiq_due(m: &Memory) -> bool {
    get(m, FIQ_STATUS) != 0
}

fn voice(c: usize, register: u16) -> u16 {
    0x3000 + c as u16 * 16 + register
}
/// A word of the 22-bit space.
fn fetch(m: &Memory, a: u32) -> u16 {
    m.get(a as usize).map_or(0, |w| w.get())
}
fn envelope_period(m: &Memory, c: usize) -> u32 {
    let clock = get(m, ENVELOPE_CLOCK + c as u16 / 4) >> (4 * (c % 4)) & 15;
    4 << clock.min(11)
}
fn ramp_period(m: &Memory, c: usize) -> u32 {
    [52, 208, 832, 3328, 13312, 53248, 106_496, 106_496][get(m, voice(c, RAMP_CLOCK)) as usize & 7]
}
fn envelope_start(m: &Memory, c: usize) -> u32 {
    (get(m, voice(c, ENVELOPE_HIGH)) as u32 & 0x3F) << 16 | get(m, voice(c, ENVELOPE_ADDRESS)) as u32
}

const IMA_STEPS: [i32; 89] = [
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157,
    173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878,
    2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289,
    16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767,
];

impl Voice {
    fn ima(&mut self, nibble: u16) -> i32 {
        let step = IMA_STEPS[self.step as usize];
        let mut by = step >> 3;
        for (bit, shift) in [(1, 2), (2, 1), (4, 0)] {
            if nibble & bit != 0 {
                by += step >> shift;
            }
        }
        self.predictor = (self.predictor + if nibble & 8 != 0 { -by } else { by }).clamp(-32768, 32767);
        self.step = (self.step + [-1, -1, -1, -1, 2, 4, 6, 8][nibble as usize & 7]).clamp(0, 88);
        self.predictor
    }
}

impl Chip {
    pub(crate) fn sound_write(&mut self, m: &Memory, a: u16, v: u16) {
        match a {
            0x3000..0x3200 => {
                let mask = match a & 15 {
                    PAN_VOLUME => 0x7F7F,
                    ENVELOPE_DATA => 0xFF7F,
                    ADPCM_SELECT => 0xFE00,
                    _ => 0xFFFF,
                };
                put(m, a, v & mask);
            }
            0x3200..0x3400 => {
                put(m, a, if a & 15 < 4 { v & 7 } else { v });
                if matches!(a & 15, 0 | 4) && a >> 4 & 0x1F < 16 {
                    self.voices[a as usize >> 4 & 15].phase = 0;
                }
            }
            CHANNEL_ENABLE => {
                let changed = get(m, a) ^ v;
                put(m, a, v);
                for c in 0..16 {
                    let bit = 1 << c;
                    if changed & bit == 0 {
                        continue;
                    }
                    let playing = get(m, CHANNEL_STATUS) & bit != 0;
                    if v & bit != 0 && !playing && get(m, CHANNEL_STOP) & bit == 0 {
                        self.start(m, c);
                    } else if v & bit == 0 && playing {
                        stop(m, c);
                    }
                }
            }
            MAIN_VOLUME => put(m, a, v & 0x7F),
            FIQ_STATUS | ENVELOPE_IRQ => change(m, a, 0, v),
            BEAT_BASE => {
                put(m, a, v & 0x7FF);
                self.beat_base = v & 0x7FF;
            }
            BEAT_COUNT => put(m, a, get(m, a) & !v & 0x4000 | v & 0xBFFF),
            0x3406..=0x3409 => {
                let changed = get(m, a) ^ v;
                put(m, a, v);
                for i in 0..4 {
                    if changed >> (4 * i) & 15 != 0 {
                        let c = (a - ENVELOPE_CLOCK) as usize * 4 + i;
                        self.voices[c].envelope_ticks = envelope_period(m, c);
                    }
                }
            }
            RAMP_DOWN => {
                let old = get(m, a);
                put(m, a, v & get(m, CHANNEL_STATUS));
                let changed = (old ^ get(m, a)) & v;
                for c in (0..16).filter(|c| changed >> c & 1 != 0) {
                    self.voices[c].ramp_ticks = ramp_period(m, c);
                }
            }
            CHANNEL_STOP => {
                let old = get(m, a);
                put(m, a, old & !v);
                for c in 0..16 {
                    let bit = 1 << c;
                    if old & v & bit != 0 && get(m, CHANNEL_ENABLE) & bit != 0 && get(m, CHANNEL_STATUS) & bit == 0 {
                        self.start(m, c);
                    }
                }
            }
            CONTROL => put(m, a, v & 0x9FE8),
            CHANNEL_STATUS => {}
            _ => put(m, a, v),
        }
    }

    fn start(&mut self, m: &Memory, c: usize) {
        change(m, CHANNEL_STATUS, 1 << c, 0);
        let v = &mut self.voices[c];
        *v = Voice { envelope_ticks: v.envelope_ticks, envelope: envelope_start(m, c), ..Voice::default() };
        let data = voice(c, ENVELOPE_DATA);
        put(m, data, get(m, data) & 0x7F | get(m, voice(c, ENVELOPE_1)) << 8);
    }

    fn beat(&mut self, m: &Memory) {
        self.beat_base = self.beat_base.saturating_sub(1);
        if self.beat_base != 0 {
            return;
        }
        self.beat_base = get(m, BEAT_BASE);
        let mut count = get(m, BEAT_COUNT) & 0x3FFF;
        if count > 0 {
            count -= 1;
            put(m, BEAT_COUNT, get(m, BEAT_COUNT) & 0xC000 | count);
        }
        if count == 0 && get(m, BEAT_COUNT) & 0x8000 != 0 {
            change(m, BEAT_COUNT, 0x4000, 0);
        }
    }

    /// Moves a voice on; false when its sound ended.
    fn step(&mut self, m: &Memory, c: usize) -> bool {
        let rate = (get(m, voice(c, PHASE_HIGH)) as u32 & 7) << 16 | get(m, voice(c, PHASE_LOW)) as u32;
        let v = &mut self.voices[c];
        v.phase += rate * 4; // the accumulator runs at 281,250 Hz, four times the mixer
        while v.phase >= 1 << 19 {
            v.phase -= 1 << 19;
            if !next_sample(m, c, v) {
                return false;
            }
        }
        true
    }

    /// One tick of the mixer.
    pub(crate) fn sample(&mut self, m: &Memory) {
        self.beat_divider += 1;
        if self.beat_divider == 4 {
            self.beat_divider = 0;
            self.beat(m);
        }
        let mut mix = [0i32; 2];
        for c in 0..16 {
            let bit = 1 << c;
            if get(m, CHANNEL_STATUS) & bit == 0 || !self.step(m, c) {
                continue;
            }
            let v = &mut self.voices[c];
            if self.record_audio {
                let signed = |r| (get(m, voice(c, r)) ^ 0x8000) as i16 as i32;
                let mut s = signed(SAMPLE);
                if get(m, CONTROL) & 0x0200 == 0 {
                    let part = (v.phase >> 11) as i32; // 0..255
                    s = (signed(PREVIOUS_SAMPLE) * (256 - part) + s * part) >> 8;
                }
                s = s * (get(m, voice(c, ENVELOPE_DATA)) & 0x7F) as i32 >> 7;
                let (pan, volume) = (get(m, voice(c, PAN_VOLUME)) as i32 >> 8 & 0x7F, get(m, voice(c, PAN_VOLUME)) as i32 & 0x7F);
                mix[0] += s * ((if pan < 0x40 { 0x7F } else { (0x7F - pan) * 2 }) * volume) >> 14;
                mix[1] += s * ((if pan < 0x40 { pan * 2 } else { 0x7F }) * volume) >> 14;
            }
            if get(m, RAMP_DOWN) & bit != 0 {
                v.ramp_ticks = v.ramp_ticks.saturating_sub(1);
                if v.ramp_ticks == 0 {
                    ramp_down(m, c, v);
                }
            } else if get(m, ENVELOPE_MODE) & bit == 0 {
                v.envelope_ticks = v.envelope_ticks.saturating_sub(1);
                if v.envelope_ticks == 0 {
                    envelope(m, c, v);
                    v.envelope_ticks = envelope_period(m, c);
                }
            }
        }
        if self.record_audio {
            let shift = if get(m, CONTROL) >> 6 & 3 == 0 { 4 } else { 2 };
            let volume = get(m, MAIN_VOLUME) as i32;
            self.audio.extend(mix.map(|t| ((t >> shift) * volume >> 7).clamp(-32768, 32767) as i16));
        }
    }
}

fn stop(m: &Memory, c: usize) {
    for a in [CHANNEL_STATUS, TONE_RELEASE, RAMP_DOWN] {
        change(m, a, 0, 1 << c);
    }
    change(m, voice(c, MODE), 0, 0x8000);
}
/// A sound that ended by itself.
fn finish(m: &Memory, c: usize) {
    change(m, CHANNEL_STOP, 1 << c, 0);
    stop(m, c);
}

/// The next sample of a voice's word stream; false when the sound ended.
fn next_sample(m: &Memory, c: usize, v: &mut Voice) -> bool {
    let [address, mode, sample] = [WAVE_ADDRESS, MODE, SAMPLE].map(|r| voice(c, r));
    let flags = get(m, mode);
    let here = || (get(m, mode) as u32 & 0x3F) << 16 | get(m, address) as u32;
    let next_word = || {
        let a = here() + 1;
        put(m, address, a as u16);
        put(m, mode, get(m, mode) & !0x3F | (a >> 16) as u16 & 0x3F);
    };
    put(m, voice(c, PREVIOUS_SAMPLE), get(m, sample));
    let tone = flags >> 12 & 3; // 0 software, 1 one-shot, 2 and 3 looped
    let adpcm36 = get(m, voice(c, ADPCM_SELECT)) & 0x8000 != 0;
    let adpcm = flags & 0x8000 != 0;
    if adpcm36 && tone != 0 && v.remaining == 0 {
        v.header = fetch(m, here());
        v.remaining = 8;
        next_word();
    }
    let mut raw = if tone != 0 { fetch(m, here()) } else { get(m, sample) };
    let mut ended = tone != 0 && raw == 0xFFFF;
    let bits;
    if adpcm || adpcm36 {
        bits = 4;
        if !ended {
            let nibble = raw >> v.shift & 15;
            let s = if adpcm36 {
                let filter = ((v.header as i32 >> 4 & 0x3F) ^ 0x20) - 0x20;
                let s = ((nibble << 12) as i16 >> (v.header & 15)) as i32;
                let s = (s + ((v.history[0] * filter + 32) >> 12)) as i16 as i32;
                v.history = [s, v.history[0]];
                s
            } else {
                v.ima(nibble)
            };
            put(m, sample, s as u16 ^ 0x8000);
        }
    } else if flags & 0x4000 != 0 {
        bits = 16;
        if !ended {
            put(m, sample, raw);
        }
    } else {
        bits = 8;
        if tone != 0 {
            raw = if v.shift != 0 { raw & 0xFF00 } else { raw << 8 };
            raw |= raw >> 8;
            ended = raw == 0xFFFF;
            if !ended {
                put(m, sample, raw);
            }
        }
    }
    if ended {
        if tone == 1 {
            finish(m, c);
            return false;
        }
        put(m, address, get(m, voice(c, LOOP_ADDRESS)));
        change(m, mode, get(m, mode) >> 6 & 0x3F, 0x3F);
        v.shift = 0;
        if bits == 4 {
            change(m, mode, 0, 0x8000); // an ADPCM attack loops into plain samples
        }
    }
    v.shift += bits;
    if v.shift >= 16 {
        v.shift = 0;
        next_word();
        if adpcm36 && v.remaining > 0 {
            v.remaining -= 1;
        }
    }
    true
}

fn ramp_down(m: &Memory, c: usize, v: &mut Voice) {
    let data = voice(c, ENVELOPE_DATA);
    let level = (get(m, data) & 0x7F) as i32 - (get(m, voice(c, ENVELOPE_LOOP)) >> 9) as i32;
    if level <= 0 {
        finish(m, c);
        return;
    }
    put(m, data, get(m, data) & 0xFF00 | level as u16);
    v.ramp_ticks = ramp_period(m, c);
}

fn envelope(m: &Memory, c: usize, v: &mut Voice) {
    let [data, e0, e1] = [ENVELOPE_DATA, ENVELOPE_0, ENVELOPE_1].map(|r| voice(c, r));
    let mut count = get(m, data) >> 8;
    if count > 0 {
        count -= 1;
        put(m, data, get(m, data) & 0xFF | count << 8);
    }
    if count != 0 {
        return;
    }
    let e = get(m, e0) as i32;
    let (target, by) = (e >> 8 & 0x7F, e & 0x7F);
    let mut level = get(m, data) as i32 & 0x7F;
    if level != target {
        if e & 0x80 != 0 {
            level = (level - by).max(0).max(target);
            if level == 0 {
                finish(m, c);
                return;
            }
        } else {
            level = (level + by).min(target);
        }
    }
    if level == target {
        let now = get(m, e1);
        let left = (now >> 9).wrapping_sub(1) & 0x7F;
        if now & 0x100 != 0 && left != 0 {
            put(m, e1, now & 0x1FF | left << 9);
        } else {
            put(m, e0, fetch(m, v.envelope));
            put(m, e1, fetch(m, v.envelope + 1));
            if now & 0x100 == 0 {
                v.envelope += 2;
            } else {
                let repeat = voice(c, ENVELOPE_LOOP);
                put(m, repeat, fetch(m, v.envelope + 2));
                v.envelope = envelope_start(m, c) + (get(m, repeat) as u32 & 0x1FF);
            }
        }
    }
    put(m, data, level as u16 | get(m, e1) << 8);
}
