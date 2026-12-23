#include <care/enhanced/Patches.hpp>

namespace care::enhanced {
namespace {
using namespace lifted;
constexpr Word None = 0xFFFF;
constexpr int s(Word v) { return static_cast<std::int16_t>(v); }
constexpr Word w(int v) { return static_cast<Word>(v); }

// P0001, 0x02B224: puts the event in R1 on the queue. A full queue loses the
// new event; the original's looked empty after it, and lost all of them.
Regs post_event(Cpu& m, Args, Regs in) {
    constexpr int Queue = 0x2144, Head = 0x2176, Tail = 0x2177, Size = 50;
    const Word tail = m[Tail], next = tail + 1 == Size ? 0 : w(tail + 1);
    if (next == m[Head]) return {};
    m.set(Queue + tail, in.r1);
    m.set(Tail, next);
    return {};
}

// P0002, 0x0258EA: plays a sound (volume, priority, kind | 0x8000 to replace
// one), or with bit 0x2000 the sequence of that number. Gives its slot. With
// every sequence record taken it gives None; the original wrote the record
// anyway, over the track table and other sound variables.
Regs play_sound(Cpu& m, Args a, Regs) {
    constexpr int Busy = 0x218D, Priority = 0x2191, Track = 0x2195, Records = 0x219C, Segment = 8;
    const DsScope ds(m);
    const Word kind = a[3] & 0x7FFF;
    if (!(a[0] & 0x2000)) {
        const Word voice = m.call(0x01C578, a[0], a[1], a[2], kind).r1;
        return {voice == None ? None : w(voice + 4)};
    }
    if (s(a[3]) < 0) { // needs a slot whose sound may be stopped
        int slot = 0;
        for (;; ++slot) {
            if (slot > 3) break;
            if (const Word track = m[Track + slot]; track != None && m.call(0x025B1F, track).r1 != 1) m.set(Busy + slot, 0);
            if (m[Busy + slot] == 0) continue;
            const int playing = s(m[Priority + slot]);
            const bool stop = kind == 1 ? s(a[2]) > playing : kind != 2 || s(a[2]) >= playing;
            if (!stop) return {None};
            m.call(0x025B3F, m[Track + slot]);
            m.set(Busy + slot, 0);
            m.set(Track + slot, None);
            m.set(Priority + slot, 0);
        }
    }
    m.set(Cpu::DataSegmentRegister, Segment);
    const Word sequence = m.far(Segment, a[0] & 0xDFFF);
    const Word voice = m.call(0x01C578, m.far(Segment, sequence), a[1], a[2], kind).r1;
    if (voice == None) return {None};
    const Word mine = m.call(0x01C709).r1;
    int slot = 0;
    while (slot < 4 && m[Records + 7 * slot + 2] != None && m[Records + 7 * slot + 2] != mine) ++slot;
    if (slot == 4) return {None};
    const Word record[] = {Segment, w(sequence + 1), voice, a[1], a[2], kind, 0};
    // the original's order
    for (const int i : {0, 1, 3, 2, 4, 5, 6}) m.set(Records + 7 * slot + i, record[i]);
    m.set(Busy + slot, 1);
    for (int i = 0; i < 4; ++i)
        if (m[Busy + i] == 1) { m.set(Priority + i, a[2]); m.set(Track + i, w(slot)); }
    return {w(slot)};
}

// P0003, 0x01B390: sends a character (object a[0]) jumping a random way, inside
// the playfield unless others still wait to come. For those the original never
// looked up where the character is, and jumped from whatever the stack held.
Regs jump_away(Cpu& m, Args a, Regs) {
    const auto odd = [&] { return ((m[0x3D2C] + m[0x3D2D]) & 1) != 0; };
    const auto random = [&] { return m.call(0x02BB0B, w(m[0x3D2C] + m[0x3D2D]), 50).r1; };
    const Word far = random(), down = random();
    Word x = w(far + 70), y = w(down + 60);
    if (odd()) x = w(-x);
    if (odd()) y = w(-y);
    const bool left = s(x) < 0;
    const Word pose = a[1] ? (left ? 0 : 1) : (left ? 7 : 6);
    const bool inside = a[1] != 0 || m[0x58] >= w(m[0x57] - 2);
    const Word field = inside ? m.call(0x0149BD).r1 : Word{};
    if (inside)
        for (int i : {0, 2, 1, 3}) m.set(field + i, m[field + i] + (i < 2 ? 25 : -25));
    const Regs from = m.call(0x00EEE8, m[a[0] + 7]);
    if (inside) {
        const auto keep = [&](Word& by, Word at, Word low, Word high) {
            if (w(by + at) < low) by = w(low - at);
            else if (w(by + at) > high) by = w(high - at);
        };
        keep(x, from.r1, m[field], m[field + 2]);
        keep(y, from.r2, m[field + 1], m[field + 3]);
        if (a[1]) m.call(0x01C278, 0x2034, m[0x52], m[0x53], 8, 0, 0, 0);
    }
    m.call(0x028411, w(a[0] + 11), from.r1, from.r2, w(from.r1 + x), w(from.r2 + y), 12);
    return {pose};
}

constexpr machine::HandWritten All[] = {{0x02B224, post_event}, {0x0258EA, play_sound}, {0x01B390, jump_away}};
} // namespace

std::span<const machine::HandWritten> patches() { return All; }
} // namespace care::enhanced
