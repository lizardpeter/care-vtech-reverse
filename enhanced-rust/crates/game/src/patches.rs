//! Deliberate changes to the original game (records/patches.tsv; the C++
//! enhanced build has the same ones in enhanced/src/machine/Patches.cpp).
//! A function here replaces the original's at its address.
use care_cpu::{Args, Cpu, Entry, Later, Regs, Run, W, regs};

const NONE: W = W(0xFFFF);

/// P0001, 0x02B224: puts the event in R1 on the queue. A full queue loses the
/// new event; the original's looked empty after it, and lost all of them.
fn post_event(m: &Cpu, _: Args, i: Regs) -> Regs {
    const QUEUE: u16 = 0x2144;
    const HEAD: W = W(0x2176);
    const TAIL: W = W(0x2177);
    let tail = m.at(TAIL);
    let next = if tail + 1 == 50 { W(0) } else { tail + 1 };
    if next != m.at(HEAD) {
        m.set(tail + QUEUE, i.r1);
        m.set(TAIL, next);
    }
    Regs::default()
}

/// P0002, 0x0258EA: plays a sound (volume, priority, kind | 0x8000 to replace
/// one), or with bit 0x2000 the sequence of that number. Gives its slot. With
/// every sequence record taken it gives NONE; the original wrote the record
/// anyway, over the track table and other sound variables.
fn play_sound(m: &Cpu, a: Args, _: Regs) -> Later<'_> {
    const BUSY: u16 = 0x218D;
    const PRIORITY: u16 = 0x2191;
    const TRACK: u16 = 0x2195;
    const RECORDS: u16 = 0x219C;
    const SEGMENT: W = W(8);
    Box::pin(async move {
        let _ds = m.ds_scope();
        let kind = a[3] & 0x7FFF;
        if a[0] & 0x2000 == 0 {
            let voice = m.call(0x01C578, [a[0], a[1], a[2], kind]).await.r1;
            return regs([if voice == NONE { NONE } else { voice + 4 }]);
        }
        if a[3].s() < 0 {
            // It needs a slot whose sound may be stopped.
            for slot in (0..4).map(W) {
                let track = m.at(slot + TRACK);
                if track != NONE && m.call(0x025B1F, [track]).await.r1 != 1 {
                    m.set(slot + BUSY, W(0));
                }
                if m.at(slot + BUSY) == 0 {
                    continue;
                }
                let (new, playing) = (a[2].s(), m.at(slot + PRIORITY).s());
                let stop = if kind == 1 { new > playing } else { kind != 2 || new >= playing };
                if !stop {
                    return regs([NONE]);
                }
                m.call(0x025B3F, [m.at(slot + TRACK)]).await;
                m.set(slot + BUSY, W(0));
                m.set(slot + TRACK, NONE);
                m.set(slot + PRIORITY, W(0));
            }
        }
        m.set(W(0x3D2F), SEGMENT);
        let sequence = m.far(SEGMENT, a[0] & 0xDFFF);
        let voice = m.call(0x01C578, [m.far(SEGMENT, sequence), a[1], a[2], kind]).await.r1;
        if voice == NONE {
            return regs([NONE]);
        }
        let mine = m.call(0x01C709, []).await.r1;
        let owner = |slot: W| m.at(slot * 7 + (RECORDS + 2));
        let Some(slot) = (0..4).map(W).find(|&slot| owner(slot) == NONE || owner(slot) == mine) else {
            return regs([NONE]);
        };
        let record = slot * 7 + RECORDS;
        // The original's order.
        for (i, v) in [(0, SEGMENT), (1, sequence + 1), (3, a[1]), (2, voice), (4, a[2]), (5, kind), (6, W(0))] {
            m.set(record + i, v);
        }
        m.set(slot + BUSY, W(1));
        for i in (0..4).map(W) {
            if m.at(i + BUSY) == 1 {
                m.set(i + PRIORITY, a[2]);
                m.set(i + TRACK, slot);
            }
        }
        regs([slot])
    })
}

/// P0003, 0x01B390: sends a character (object a[0]) jumping a random way, inside
/// the playfield unless others still wait to come. For those the original never
/// looked up where the character is, and jumped from whatever the stack held.
fn jump_away(m: &Cpu, a: Args, _: Regs) -> Later<'_> {
    let timers = || m.at(W(0x3D2C)) + m.at(W(0x3D2D));
    let keep = |by: W, at: W, low: W, high: W| {
        if by + at < low {
            low - at
        } else if by + at > high {
            high - at
        } else {
            by
        }
    };
    Box::pin(async move {
        let mut x = m.call(0x02BB0B, [timers(), W(50)]).await.r1 + 70;
        let mut y = m.call(0x02BB0B, [timers(), W(50)]).await.r1 + 60;
        if timers() & 1 != 0 {
            x = -x;
        }
        if timers() & 1 != 0 {
            y = -y;
        }
        let pose = match (a[1] != 0, x.s() < 0) {
            (true, true) => 0,
            (true, false) => 1,
            (false, true) => 7,
            (false, false) => 6,
        };
        let inside = a[1] != 0 || m.at(W(0x58)) >= m.at(W(0x57)) - 2;
        let mut field = W(0);
        if inside {
            field = m.call(0x0149BD, []).await.r1;
            for (i, inset) in [(0, 25), (2, -25), (1, 25), (3, -25)] {
                m.set(field + i, m.at(field + i) + W(inset as u16));
            }
        }
        let from = m.call(0x00EEE8, [m.at(a[0] + 7)]).await;
        if inside {
            x = keep(x, from.r1, m.at(field), m.at(field + 2));
            y = keep(y, from.r2, m.at(field + 1), m.at(field + 3));
            if a[1] != 0 {
                m.call(0x01C278, [W(0x2034), m.at(W(0x52)), m.at(W(0x53)), W(8), W(0), W(0), W(0)]).await;
            }
        }
        m.call(0x028411, [a[0] + 11, from.r1, from.r2, from.r1 + x, from.r2 + y, W(12)]).await;
        regs([W(pose)])
    })
}

pub static FUNCTIONS: &[Entry] = &[
    Entry { address: 0x02B224, run: Run::Now(post_event) },
    Entry { address: 0x0258EA, run: Run::Later(play_sound) },
    Entry { address: 0x01B390, run: Run::Later(jump_away) },
];
