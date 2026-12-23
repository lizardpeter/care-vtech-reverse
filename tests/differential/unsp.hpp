#pragma once
// µ'nSP ISA 1.0 interpreter for differential tests: runs the cartridge's own
// code so a reconstructed function can be compared with the original.
//
// Written for this repository. Instruction behaviour follows the SunPlus
// µ'nSP documentation and was cross-checked against MAME's unsp core (which is
// GPL-2.0+ and is NOT copied here). Anything this interpreter does not
// implement stops the run with a fault naming the opcode, never a guess.
//
// Not modelled (on purpose, for function-level tests): interrupts, cycle
// timing, and hardware side effects of I/O registers. The I/O window is plain
// memory, which is also how the native reconstruction sees it. OriginalMachine
// (original_machine.hpp) adds them, through Bus::space/chip and on_reti.
#include <care/machine/Spg24x.hpp>

#include <array>
#include <functional>
#include <map>
#include <set>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <tuple>
#include <vector>

namespace care::differential {

using Word = std::uint16_t;

// Flat V.Smile word address space as the game sees it: 0x0000..0x7FFF is RAM
// plus the SPG24x register window, everything above comes from the assembled
// cartridge image (LOW then HIGH chip, word-addressed). Writes above 0x7FFF
// have no effect, as on the cartridge; they are counted.
class Unsp;

struct Bus {
    static constexpr std::uint32_t DataSegmentRegister = 0x3D2F; // SPG24x: reads/writes SR's DS

    std::vector<Word> rom;                 // assembled cartridge, word-indexed
    // When set, the cartridge image is read from here instead of `rom`, so
    // many buses can share one (it is never written: cartridge writes are
    // ignored).
    const std::vector<Word>* shared_rom{};
    bool ds_by_pointer{}; // the DS register window was reached through a pointer
    std::vector<Word> ram = std::vector<Word>(0x8000);
    // For a whole machine: the full word space (replaces ram and rom) and the
    // hardware behind 0x2800..0x3FFF.
    std::span<Word> space{};
    machine::Spg24x* chip{};
    std::uint64_t stores{};
    std::optional<std::string> fault;
    std::uint64_t ignored_writes{};        // writes above RAM (no effect on hardware)
    std::vector<std::uint32_t>* read_log{}; // when set, every data read address is appended
    Unsp* cpu{};                           // the CPU whose DS 0x3D2F reads and writes
    std::uint32_t guard_low{1}, guard_high{0}; // words nothing legitimate writes (a call's return PC/SR)
    bool guard_hit{};

    [[nodiscard]] Word read(std::uint32_t address);
    void write(std::uint32_t address, Word value);
};

class Unsp {
public:
    enum Reg : unsigned { SP = 0, R1 = 1, R2 = 2, R3 = 3, R4 = 4, BP = 5, SR = 6, PC = 7 };
    static constexpr Word N = 0x0200, Z = 0x0100, S = 0x0080, C = 0x0040;

    explicit Unsp(Bus& bus) noexcept : bus_(bus) { bus.cpu = this; }
    ~Unsp() { if (bus_.cpu == this) bus_.cpu = nullptr; }
    Unsp(const Unsp&) = delete;
    Unsp& operator=(const Unsp&) = delete;

    Word caller_ds{}; // DS the call starts with (the caller's), set before call()
    [[nodiscard]] Word ds() const noexcept { return static_cast<Word>(r[SR] >> 10); }
    void set_ds(Word ds) noexcept { r[SR] = static_cast<Word>((r[SR] & 0x03FF) | ((ds & 0x3F) << 10)); }

    std::array<Word, 8> r{};
    std::uint8_t sb{};          // shift buffer (4 bits)
    bool irq_enabled{}, fiq_enabled{};
    std::uint64_t steps{};
    Word lowest_sp{0xFFFF};
    // The locals an address-taken frame has, [locals_low, locals_high); 0 = not known.
    std::uint32_t locals_low{}, locals_high{};

    // Called for every far CALL the code under test makes, before anything
    // is pushed. Return true to treat the call as already done (the callee
    // is not run; execution continues after the CALL), false to run it.
    // The callee's stack arguments are at [sp+1], [sp+2], ...
    std::function<bool(std::uint32_t target, Unsp& cpu)> on_call;
    // A far call through a pointer slot (see alu): slot address, target, its DS.
    std::function<void(Word slot, std::uint32_t target, Word ds, Unsp& cpu)> on_slot_call;
    // RETI, after SR and PC are popped. Without it RETI is a fault.
    std::function<void()> on_reti;
    // Any far jump through a pointer slot, before it happens (whole machine).
    std::function<void()> on_far_jump;
    // Coverage of the function under test's own code (call depth 0): every
    // conditional branch it executes, keyed by address, with bit 0 set once
    // taken and bit 1 once not taken; and every computed PC write (jump
    // tables), as (instruction address << 22) | target.
    std::map<std::uint32_t, std::uint8_t>* branch_log{};
    std::set<std::uint64_t>* indirect_log{};
    // Operands the function under test compares or tests against.
    std::set<Word>* compare_log{};
    // Each compare: its address and its two sides (value, operand), in order.
    std::vector<std::tuple<std::uint32_t, Word, Word>>* compare_pairs{};
    // Words the code under test has pushed for the call it is making: the
    // stack below the frame base (set by the prologue `bp = sp + 1`, raised
    // when the caller pops or cleans up, reset after each intercepted call).
    // Follows deferred cleanup, where arguments of several calls stay on the
    // stack until one `sp += n`.
    [[nodiscard]] unsigned pending_arguments() const { return static_cast<Word>(argument_base_ - r[SP]); }
    [[nodiscard]] Word stack_word(unsigned index) const { return bus_.read(static_cast<Word>(r[SP] + 1 + index)); }

    [[nodiscard]] std::uint32_t lpc() const noexcept {
        return (static_cast<std::uint32_t>(r[SR] & 0x3F) << 16) | r[PC];
    }
    // Execute one instruction. Returns false on a fault (see bus.fault).
    bool step();

    struct CallResult {
        bool ok{};
        Word r1{}, r2{};
        std::string fault;
        std::uint64_t steps{};
        bool return_clobbered{}; // the code overwrote the saved return PC/SR
        bool stack_written{};    // it stored through a pointer into the live stack
        bool stack_read{};       // it read its live stack through a pointer that is not a stack address
        bool step_limit{};
    };
    // Call the original function at `entry` the way the game's compiler does:
    // arguments on the stack (first argument at the lowest address, read by the
    // callee as [bp+3] after its prologue), CALL pushes PC then SR, return
    // value in R1 (R1:R2 for 32-bit). Runs until the matching RETF.
    // `registers` are the starting R1..R4 (some routines take arguments in
    // registers; others must simply not depend on them).
    CallResult call(std::uint32_t entry, std::span<const Word> args, Word stack_top,
                    std::uint64_t max_steps = 2'000'000, std::array<Word, 4> registers = {});

private:
    Bus& bus_;
    Word argument_base_{};
    unsigned depth_{}; // calls entered from the function under test
    std::uint32_t at_{}; // address of the instruction being executed
    std::uint32_t stack_top_{};
    bool stack_written_{};
    bool stack_read_{};
    // Provenance: whether a register or near word holds a value derived from
    // SP or BP (a stack address), to tell an out-parameter from a data
    // pointer that happens to reach the stack.
    std::array<bool, 8> rt_{};
    std::vector<std::uint8_t> mt_ = std::vector<std::uint8_t>(0x10000);
    [[nodiscard]] bool derived(unsigned reg) const noexcept { return reg == SP || reg == BP || rt_[reg]; }
    [[nodiscard]] bool marked(std::uint32_t address) const noexcept { return address < mt_.size() && mt_[address]; }
    void mark(std::uint32_t address, bool on) noexcept { if (address < mt_.size()) mt_[address] = on; }
    bool frame_set_{};

    void add_lpc(std::uint32_t delta) noexcept;
    Word fetch() noexcept;
    void push(Word value, Word& sp, bool stack_derived = false);
    Word pop(Word& sp);
    [[nodiscard]] std::uint32_t ds_address(unsigned reg) const noexcept {
        return ((static_cast<std::uint32_t>(r[SR]) << 6) & 0x3F0000u) | r[reg];
    }
    void set_nz(std::uint32_t value) noexcept;
    void set_nzsc(std::uint32_t value, Word a, Word b) noexcept;
    bool fail(std::string why);

    bool jump(Word op);
    bool alu(Word op);
    bool group_f(Word op);
};

} // namespace care::differential
