// Cartridge functions tools/lift does not translate, written from the
// disassembly: reset, the music interrupt (which ends its interrupt half way),
// and the tail jumps through a caller's argument. Compared with the original
// by tests/differential/machine_diff, which runs both machines side by side.
#include <care/machine/NativeMachine.hpp>

namespace care::machine {
namespace {
using namespace lifted;

// 0x00AFEC: reset. Never returns.
Regs reset(Cpu& m, Args, Regs) {
    m.interrupts(0);
    m.set(0x3D24, 0x55AA);
    m.set(0x3D23, m[0x3D23] | 4);
    m.set(0x3D20, m[0x3D20] & 0x7FFF);
    m.set(0x3D20, 0x4006);
    m.set(0x3D25, 2);
    m.set(0x3D00, 8);
    m.set(0x3D0A, m[0x3D0A] | 7);
    m.set(0x3D08, (m[0x3D08] & 7) | 0x17);
    m.set(0x3D09, (m[0x3D09] & 7) | 0x17);
    m.set(0x3D07, (m[0x3D07] & 0xF) | 0xFF);
    m.set(0x3D0E, 0x88C0);
    m.set(0x3D0D, 0x88C0);
    m.set(0x3D0B, 0xF77F);
    m.set(0x3D04, 0x3000);
    m.set(0x3D03, 0x3000);
    m.set(0x3D01, 0xCFFF);
    m.call(0x00B3E0);
    m.call(0x0287C4);
    for (int a = 0x271F; a > 7; --a) m.set(a, 0);
    for (int a = 0x2C00; a != 0x3000; ++a) m.set(a, 0);
    // Initialised variables: a count at 0x8000, then per block the target,
    // the source's segment and offset, and its length.
    Word at = 0x8000;
    for (int blocks = s(m[at++]); blocks > 0; --blocks) {
        Word to = m[at];
        Word segment = m[at + 1] & 0x3F, from = m[at + 2];
        for (int n = s(m[at + 3]); n > 0; --n) {
            const Word v = m.far(segment, from);
            segment = ds_step(segment, from == 0xFFFF, 1);
            ++from;
            m.set(to++, v);
        }
        at = static_cast<Word>(at + 4);
    }
    m.ds = 0;
    m.call(0x02B9A5); // the original jumps here
    return {};
}

// 0x00B064: start over when the restart switch is pressed.
Regs restart_if_pressed(Cpu& m, Args, Regs) {
    if (m.call(0x025CD9).r1 != 0) throw Restart{};
    return {};
}

// 0x0286D5: puts the console to sleep until its power button is pressed.
Regs power_off(Cpu&, Args, Regs) { throw Stopped(0x0286D5, "the game switched the console off"); }

// 0x00A239, entered from the IRQ4 handler 0x00AF1A: one step of the music
// sequencer. It returns from the interrupt first, so that others can run
// during the rest.
Regs music_interrupt(Cpu& m, Args, Regs) {
    if (!(m[0x2232] & 1)) return {};
    const Word beat = m[0x3405];
    if (!(beat & 0x4000)) return {};
    m.set(0x3405, beat & 0x7FFF);
    NativeMachine::of(m).end_interrupt();

    m.set(0x340A, m[0x220E] | m[0x340A]);
    const auto wait = [&](Word beats) { m.set(0x3405, beats | 0xC000); return Regs{}; };
    if (m[0x2210 + m[0x220F]] != 0) return wait(m.call(0x00A6E9).r1);
    for (;;) {
        Word e = m.call(0x00A63D).r1; // the next event word
        if (e & 0x8000) { // a note: three words
            m.set(0x223A, e & 0xF);
            m.set(0x2239, (e & 0x7FF0) >> 4);
            e = m.call(0x00A63D).r1;
            m.set(0x223B, (e & 0x7F00) >> 8);
            m.set(0x223C, e & 0x7F);
            e = m.call(0x00A63D).r1;
            m.set(0x223D, (e & 0x7F00) >> 8);
            const std::uint32_t volume = (e & 0x7Fu) * static_cast<std::uint32_t>(s(m[0x225E]));
            m.set(0x223E, (volume >> 7) & 0x7F);
            m.call(0x00A31B);
            continue;
        }
        switch (e & 0xF000) {
        case 0x0000: m.set(0x225F + (e >> 8), e & 0x7F); continue;
        case 0x1000: {
            m.set(0x225C, (e & 0xF0) >> 4);
            const Word high = e & 7;
            e = m.call(0x00A63D).r1;
            m.call_with(regs(e, 0, 0, high), 0x00A629);
            continue;
        }
        case 0x2000: // the end
            if (e & 0x0800) continue;
            if (m[0x2232] & 0x0100) { m.call_slot(0x2237); return {}; }
            if (m[0x2232] & 0x0200) { // from the start again
                m.set(0x2235, m[0x2233]);
                m.set(0x2236, m[0x2234]);
                return wait(0);
            }
            m.set(0x2232, m[0x2232] & 0xFFFE);
            m.set(0x3405, 0x4000);
            return {};
        case 0x4000: { // rest
            m.set(0x2210 + m[0x220F], e & 0x3FFF);
            const Word beats = m.call(0x00A6E9).r1, started = m[0x2221];
            m.set(0x340B, started);
            m.set(0x3400, m[0x340F] | started);
            m.set(0x2221, 0);
            return wait(beats);
        }
        default: return wait(e);
        }
    }
}
// 0x00AF1A
Regs irq4(Cpu& m, Args, Regs) { m.call(0x00A239); return {}; }

// 0x02A561, 0x02A565, 0x02A569, 0x02A56D: jump to the (SR, PC) pair in
// arguments n and n + 1, leaving the caller's arguments where they are.
template <int N> Regs jump_argument(Cpu& m, Args a, Regs in) {
    const Word ds = m.ds;
    m.ds = static_cast<Word>(a[N] >> 10);
    const Regs out = m.dispatch(m.user, m, (static_cast<std::uint32_t>(a[N] & 0x3F) << 16) | a[N + 1], a, in, true);
    m.ds = ds;
    return out;
}

constexpr HandWritten table[] = {
    {0x00A239, music_interrupt}, {0x00AF1A, irq4}, {0x00AFEC, reset}, {0x00B064, restart_if_pressed},
    {0x0286D5, power_off}, {0x02A561, jump_argument<0>}, {0x02A565, jump_argument<8>},
    {0x02A569, jump_argument<1>}, {0x02A56D, jump_argument<1>},
};
} // namespace

std::span<const HandWritten> hand_written() { return table; }

} // namespace care::machine
