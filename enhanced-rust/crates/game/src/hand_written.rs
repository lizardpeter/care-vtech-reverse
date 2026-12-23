//! Cartridge functions tools/lift does not translate, written from the
//! disassembly: reset, the music interrupt (which ends its interrupt half
//! way), and the tail jumps through a caller's argument. The same as the
//! faithful build's src/machine/HandWritten.cpp.
use care_cpu::*;

/// 0x00AFEC: reset. Never returns.
fn reset(m: &Cpu, _: Args, _: Regs) -> Later<'_> {
    Box::pin(async move {
        m.interrupts(0);
        m.set(0x3D24, 0x55AA);
        m.set(0x3D23, m.at(0x3D23) | 4);
        m.set(0x3D20, m.at(0x3D20) & 0x7FFF);
        m.set(0x3D20, 0x4006);
        m.set(0x3D25, 2);
        m.set(0x3D00, 8);
        m.set(0x3D0A, m.at(0x3D0A) | 7);
        m.set(0x3D08, m.at(0x3D08) & 7 | 0x17);
        m.set(0x3D09, m.at(0x3D09) & 7 | 0x17);
        m.set(0x3D07, m.at(0x3D07) & 0xF | 0xFF);
        m.set(0x3D0E, 0x88C0);
        m.set(0x3D0D, 0x88C0);
        m.set(0x3D0B, 0xF77F);
        m.set(0x3D04, 0x3000);
        m.set(0x3D03, 0x3000);
        m.set(0x3D01, 0xCFFF);
        m.call(0x00B3E0, []).await;
        m.call(0x0287C4, []).await;
        for a in (8..=0x271F).rev() {
            m.set(a, 0);
        }
        for a in 0x2C00..0x3000 {
            m.set(a, 0);
        }
        // Initialised variables: a count at 0x8000, then per block the target,
        // the source's segment and offset, and its length.
        let mut at = W(0x8001);
        for _ in 0..m.at(0x8000).s() {
            let (mut to, mut segment, mut from) = (m.at(at), m.at(at + 1) & 0x3F, m.at(at + 2));
            for _ in 0..m.at(at + 3).s() {
                let v = m.far(segment, from);
                segment = ds_step(segment, from == 0xFFFF, 1);
                from += 1;
                m.set(to, v);
                to += 1;
            }
            at += 4;
        }
        m.set_ds(W(0));
        m.call(0x02B9A5, []).await // the original jumps here
    })
}

/// 0x00B064: start over when the restart switch is pressed.
fn restart_if_pressed(m: &Cpu, _: Args, _: Regs) -> Later<'_> {
    Box::pin(async move {
        if m.call(0x025CD9, []).await.r1 != 0 {
            m.stop::<()>(Stop::Restart).await;
        }
        Regs::default()
    })
}

/// 0x0286D5: puts the console to sleep until its power button is pressed.
fn power_off(m: &Cpu, _: Args, _: Regs) -> Later<'_> {
    Box::pin(m.stop(Stop::PoweredOff))
}

/// 0x00A239, from the IRQ4 handler 0x00AF1A: one step of the music sequencer.
/// It returns from the interrupt first, so that others can run during the rest.
fn music_interrupt(m: &Cpu, _: Args, _: Regs) -> Later<'_> {
    Box::pin(async move {
        let done = Regs::default();
        let beat = m.at(0x3405);
        if m.at(0x2232) & 1 == 0 || beat & 0x4000 == 0 {
            return done;
        }
        m.set(0x3405, beat & 0x7FFF);
        m.end_interrupt();

        m.set(0x340A, m.at(0x220E) | m.at(0x340A));
        let wait = |beats: W| {
            m.set(0x3405, beats | 0xC000);
            done
        };
        if m.at(m.at(0x220F) + 0x2210) != 0 {
            return wait(m.call(0x00A6E9, []).await.r1);
        }
        loop {
            let mut e = m.call(0x00A63D, []).await.r1; // the next event word
            if e & 0x8000 != 0 {
                // A note: three words.
                m.set(0x223A, e & 0xF);
                m.set(0x2239, (e & 0x7FF0) >> 4);
                e = m.call(0x00A63D, []).await.r1;
                m.set(0x223B, (e & 0x7F00) >> 8);
                m.set(0x223C, e & 0x7F);
                e = m.call(0x00A63D, []).await.r1;
                m.set(0x223D, (e & 0x7F00) >> 8);
                let volume = (e & 0x7F).0 as i32 * m.at(0x225E).s() as i32;
                m.set(0x223E, (volume >> 7) as u16 & 0x7F);
                m.call(0x00A31B, []).await;
                continue;
            }
            match e.0 & 0xF000 {
                0x0000 => m.set((e >> 8) + 0x225F, e & 0x7F),
                0x1000 => {
                    m.set(0x225C, (e & 0xF0) >> 4);
                    let high = e & 7;
                    e = m.call(0x00A63D, []).await.r1;
                    m.call_with(regs([e, W(0), W(0), high]), 0x00A629, []).await;
                }
                0x2000 => {
                    // The end.
                    if e & 0x0800 != 0 {
                        continue;
                    }
                    if m.at(0x2232) & 0x0100 != 0 {
                        m.call_slot(0x2237, []).await;
                        return done;
                    }
                    if m.at(0x2232) & 0x0200 != 0 {
                        // From the start again.
                        m.set(0x2235, m.at(0x2233));
                        m.set(0x2236, m.at(0x2234));
                        return wait(W(0));
                    }
                    m.set(0x2232, m.at(0x2232) & 0xFFFE);
                    m.set(0x3405, 0x4000);
                    return done;
                }
                0x4000 => {
                    // A rest.
                    m.set(m.at(0x220F) + 0x2210, e & 0x3FFF);
                    let beats = m.call(0x00A6E9, []).await.r1;
                    let started = m.at(0x2221);
                    m.set(0x340B, started);
                    m.set(0x3400, m.at(0x340F) | started);
                    m.set(0x2221, 0);
                    return wait(beats);
                }
                _ => return wait(e),
            }
        }
    })
}
/// 0x00AF1A
fn irq4(m: &Cpu, _: Args, _: Regs) -> Later<'_> {
    Box::pin(m.call(0x00A239, []))
}

/// 0x02A561, 0x02A565, 0x02A569, 0x02A56D: jump to the (SR, PC) pair in
/// arguments N and N + 1, leaving the caller's arguments where they are.
fn jump_argument<const N: usize>(m: &Cpu, a: Args, i: Regs) -> Later<'_> {
    Box::pin(m.call_far(a[N], a[N + 1], a, i))
}

pub static FUNCTIONS: &[Entry] = &[
    Entry { address: 0x00A239, run: Run::Later(music_interrupt) },
    Entry { address: 0x00AF1A, run: Run::Later(irq4) },
    Entry { address: 0x00AFEC, run: Run::Later(reset) },
    Entry { address: 0x00B064, run: Run::Later(restart_if_pressed) },
    Entry { address: 0x0286D5, run: Run::Later(power_off) },
    Entry { address: 0x02A561, run: Run::Later(jump_argument::<0>) },
    Entry { address: 0x02A565, run: Run::Later(jump_argument::<8>) },
    Entry { address: 0x02A569, run: Run::Later(jump_argument::<1>) },
    Entry { address: 0x02A56D, run: Run::Later(jump_argument::<1>) },
];
