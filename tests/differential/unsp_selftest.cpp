// Self-tests for the µ'nSP interpreter: hand-assembled programs whose results
// were worked out from the instruction set, independent of any game code.
#include "unsp.hpp"

#include <cstdio>
#include <initializer_list>
#include <stdexcept>
#include <string>

namespace dt = care::differential;
using W = dt::Word;

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("line ") + std::to_string(__LINE__) + ": " #x); } while (false)

namespace {
constexpr std::uint32_t Code = 0x010000; // bank 1, so near jumps and CS handling are exercised
constexpr W RETF = 0x9A90;              // pop sr,pc from [sp]
constexpr W StoreSr = 0xDD1E;           // [imm16] = sr

struct Rig {
    dt::Bus bus;
    Rig() { bus.rom.assign(0x400000, 0); }
    void put(std::uint32_t at, std::initializer_list<W> words) {
        for (W w : words) bus.rom[at++] = w;
    }
    dt::Unsp::CallResult run(dt::Unsp& cpu, std::initializer_list<W> args = {}) {
        return cpu.call(Code, std::span(args.begin(), args.size()), 0x271F, 10'000);
    }
};
} // namespace

int main() try {
    { // ADD / flags: 0x7FFF + 1 overflows to negative: N set, C clear, S set (signed a<b semantics of the carry rule)
        Rig g;
        g.put(Code, {0x9308, 0x7FFF,   // r1 = 0x7FFF        (LOAD imm16, opb=r0 ignored)
                     0x0241,           // r1 += 1            (ADD imm6)
                     StoreSr, 0x2300,  // [0x2300] = sr (RETF restores SR, so keep the flags)
                     RETF});
        dt::Unsp cpu(g.bus);
        auto r = g.run(cpu);
        const W sr = g.bus.ram[0x2300];
        CHECK(r.ok && r.r1 == 0x8000);
        CHECK((sr & dt::Unsp::N) && !(sr & dt::Unsp::C) && !(sr & dt::Unsp::Z));
    }
    { // CMP + JG is signed, JA is unsigned: r1=0xFFFF vs 1
        Rig g;
        g.put(Code, {0x9308, 0xFFFF,   // r1 = 0xFFFF
                     0x4241,           // cmp r1, 1
                     0xBE02,           // jg +2 (signed: -1 > 1 is false)
                     0x9441,           // r2 = 1
                     0xEE01,           // jmp +1
                     0x9442,           // r2 = 2
                     0x4241,           // cmp r1, 1
                     0x9E01,           // ja +1 (unsigned: 0xFFFF > 1 is true)
                     0x9641,           // r3 = 1 (skipped)
                     0x9302,           // r1 = r2 (LOAD rB form) so the call returns r2
                     RETF});
        dt::Unsp cpu(g.bus);
        auto r = g.run(cpu);
        CHECK(r.ok && r.r1 == 1);       // JG not taken
        CHECK(cpu.r[dt::Unsp::R3] == 0); // JA taken, r3 untouched
    }
    { // SUB sets C when there is no borrow; JB (no carry) taken on borrow
        Rig g;
        g.put(Code, {0x9245,           // r1 = 5
                     0x2247,           // r1 -= 7  -> 0xFFFE, borrow -> C clear
                     StoreSr, 0x2300,
                     RETF});
        dt::Unsp cpu(g.bus);
        auto r = g.run(cpu);
        CHECK(r.ok && r.r1 == 0xFFFE && !(g.bus.ram[0x2300] & dt::Unsp::C));
        Rig h;
        h.put(Code, {0x9247, 0x2245, StoreSr, 0x2300, RETF}); // 7 - 5 = 2, no borrow -> C set
        dt::Unsp cpu2(h.bus);
        auto r2 = h.run(cpu2);
        CHECK(r2.ok && r2.r1 == 2 && (h.bus.ram[0x2300] & dt::Unsp::C));
    }
    { // stack argument at [bp+3], push/pop of bp, return value
        Rig g;
        g.put(Code, {0xDA88,           // push bp to [sp]
                     0x0B08, 0x0001,   // bp = sp + 1
                     0x9203,           // r1 = [bp+3]  (first argument)
                     0x0204,           // r1 += [bp+4] (second argument)
                     0x9888,           // pop bp from [sp]
                     RETF});
        dt::Unsp cpu(g.bus);
        auto r = g.run(cpu, {0x1234, 0x0101});
        CHECK(r.ok && r.r1 == 0x1335);
        CHECK(cpu.r[dt::Unsp::SP] == 0x271F - 2); // only the two arguments remain (caller pops them)
    }
    { // CALL far into another bank and back, SR/CS restored
        Rig g;
        g.put(Code, {0xF042, 0x0000,   // call 0x020000
                     0x0241,           // r1 += 1
                     RETF});
        g.put(0x020000, {0x924A, RETF}); // r1 = 10
        dt::Unsp cpu(g.bus);
        auto r = g.run(cpu);
        CHECK(r.ok && r.r1 == 11);
    }
    { // store [imm16], indirect post-increment, and [imm6]
        Rig g;
        g.put(Code, {0x9308, 0x2000,   // r1 = 0x2000
                     0x9445,           // r2 = 5
                     0xD4D1,           // [r1++] = r2   (ST indirect, opn=2)
                     0xD4D1,           // [r1++] = r2
                     0xD51A, 0x2100,   // [0x2100] = r2 (ST [imm16], opn=3)
                     0x95C5,           // r2 = [0x05] (direct imm6)
                     RETF});
        g.bus.ram[0x0005] = 0xBEEF;
        dt::Unsp cpu(g.bus);
        auto r = g.run(cpu);
        CHECK(r.ok && r.r1 == 0x2002);
        CHECK(g.bus.ram[0x2000] == 5 && g.bus.ram[0x2001] == 5 && g.bus.ram[0x2100] == 5);
        CHECK(cpu.r[dt::Unsp::R2] == 0xBEEF);
    }
    { // [imm16] = rB op rA (memory result form): [0x2200] = r1 + r2, registers unchanged
        Rig g;
        g.put(Code, {0x9243, 0x9444, 0x031A, 0x2200, RETF}); // r1=3, r2=4, [0x2200] = r2 + r1
        dt::Unsp cpu(g.bus);
        auto r = g.run(cpu);
        CHECK(r.ok && g.bus.ram[0x2200] == 7 && r.r1 == 3);
    }
    { // shifts through the 4-bit shift buffer: ASR keeps the sign, LSL/LSR move bits
        Rig g;
        g.put(Code, {0x9308, 0x8010,   // r1 = 0x8010
                     0x9521,           // r2 = r1 asr 1      (op1=4 opn=4)
                     0x9749,           // r3 = r1 lsl 2      (op1=5 opn=1)
                     0x9961,           // r4 = r1 lsr 1      (op1=5 opn=4)
                     RETF});
        dt::Unsp cpu(g.bus);
        auto r = g.run(cpu);
        CHECK(r.ok);
        CHECK(cpu.r[dt::Unsp::R2] == 0xC008);
        CHECK(cpu.r[dt::Unsp::R3] == 0x0040);
        CHECK(cpu.r[dt::Unsp::R4] == 0x4008);
    }
    { // MUL: unsigned*signed and signed*signed into R4:R3
        Rig g;
        g.put(Code, {0x9308, 0xFFFF,   // r1 = 0xFFFF
                     0x9442,           // r2 = 2
                     0xF20A,           // mul.us r1, r2 -> 0xFFFF * 2 = 0x0001FFFE
                     RETF});
        dt::Unsp cpu(g.bus);
        auto r = g.run(cpu);
        CHECK(r.ok && cpu.r[dt::Unsp::R4] == 0x0001 && cpu.r[dt::Unsp::R3] == 0xFFFE);
        Rig h;
        h.put(Code, {0x9308, 0xFFFF, 0x9442, 0xF30A, RETF}); // mul.ss: -1 * 2 = -2
        dt::Unsp cpu2(h.bus);
        auto r2 = h.run(cpu2);
        CHECK(r2.ok && cpu2.r[dt::Unsp::R4] == 0xFFFF && cpu2.r[dt::Unsp::R3] == 0xFFFE);
    }
    { // DS-relative indirect read: DS from SR bits 15..10
        // Writing SR also sets CS, so this program runs from bank 0.
        Rig h;
        h.bus.rom[0x030010] = 0x4321;
        const std::uint32_t at = 0x8000;
        h.put(at, {0x9308, 0x0010,     // r1 = 0x0010
                   0x9D08, 0x0C00,     // sr = 0x0C00: DS = 3, CS = 0
                   0x94E1,             // r2 = ds:[r1]
                   RETF});
        dt::Unsp cpu(h.bus);
        auto r = cpu.call(at, {}, 0x271F, 10'000);
        CHECK(r.ok && cpu.r[dt::Unsp::R2] == 0x4321);
    }
    { // 0x3D2F is the SPG24x data-segment register: writing it sets DS
        Rig h;
        h.bus.rom[0x050123] = 0x9999;
        h.put(0x8000, {0x9245,               // r1 = 5
                       0xD319, 0x3D2F,       // [3D2F] = r1  -> DS = 5
                       0x9308, 0x0123,       // r1 = 0x0123
                       0x94E1,               // r2 = ds:[r1]
                       0x9711, 0x3D2F,       // r3 = [3D2F]  (reads DS back)
                       RETF});
        dt::Unsp cpu(h.bus);
        auto r = cpu.call(0x8000, {}, 0x271F, 10'000);
        CHECK(r.ok && cpu.r[dt::Unsp::R2] == 0x9999 && cpu.r[dt::Unsp::R3] == 5);
    }
    { // an unimplemented opcode stops with a fault instead of guessing
        Rig g;
        g.put(Code, {0xF0C0, RETF});
        dt::Unsp cpu(g.bus);
        auto r = g.run(cpu);
        CHECK(!r.ok && r.fault.find("unimplemented") != std::string::npos);
    }
    { // a POP past R7 or a PUSH below R0 is a fault, not memory corruption
        Rig g;
        g.put(Code, {0x9C98, RETF}); // pop r7..r9 (opa=6, n=3)
        dt::Unsp cpu(g.bus);
        auto r = g.run(cpu);
        CHECK(!r.ok && r.fault.find("pop register range") != std::string::npos);
    }
    { // writes to cartridge space have no effect and are counted
        Rig g;
        g.put(Code, {0x9245, 0xD319, 0x9000, RETF}); // r1 = 5; [0x9000] = r1
        dt::Unsp cpu(g.bus);
        auto r = g.run(cpu);
        CHECK(r.ok && g.bus.rom[0x9000] == 0 && g.bus.ignored_writes == 1);
    }
    std::puts("unsp selftest: all passed");
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "unsp selftest FAILED: %s\n", e.what());
    return 1;
}
