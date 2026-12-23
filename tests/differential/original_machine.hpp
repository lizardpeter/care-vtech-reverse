#pragma once
// The original cartridge code, from reset, in the interpreter on the same
// hardware model and the same timing rules as the native machine.
#include "unsp.hpp"

#include <care/machine/Timing.hpp>
#include <care/runtime/RetailSystemRom.hpp>

#include <algorithm>
#include <functional>
#include <set>
#include <vector>

namespace care::differential {

class OriginalMachine {
public:
    explicit OriginalMachine(const std::vector<Word>& cartridge) : memory_(0x400000), chip_(memory_), cpu_(bus_) {
        std::copy(cartridge.begin() + 0x8000, cartridge.begin() + static_cast<std::ptrdiff_t>(std::min(cartridge.size(), memory_.size())),
                  memory_.begin() + 0x8000);
        static_cast<void>(runtime::startup::GameCompatibleSystemRom::install(memory_));
        bus_.space = memory_;
        bus_.chip = &chip_;
        cpu_.on_call = [this](std::uint32_t target, Unsp&) { call(target); return false; };
        cpu_.on_far_jump = [this] { call(slot_target(cpu_)); };
        cpu_.on_reti = [this] { (in_fiq_ ? in_fiq_ : in_irq_) = false; };
    }
    OriginalMachine(const OriginalMachine&) = delete;
    OriginalMachine& operator=(const OriginalMachine&) = delete;

    // Runs from reset until the code faults.
    void run() {
        cpu_.r = {};
        cpu_.r[Unsp::SP] = 0x271F; // as the reset code sets it: lowest_sp then tells the stack's depth
        cpu_.r[Unsp::PC] = memory_[machine::ResetVector];
        while (step()) {}
    }
    std::function<void(std::uint32_t target)> on_call;
    // Functions that use a local they never set (records/unset_locals.tsv): they
    // get zeros instead of what earlier calls left on the stack, as the C++ does.
    std::set<std::uint32_t> clear_locals;

    [[nodiscard]] std::span<Word> memory() { return memory_; }
    [[nodiscard]] machine::Spg24x& chip() { return chip_; }
    [[nodiscard]] Unsp& cpu() { return cpu_; }
    [[nodiscard]] Bus& bus() { return bus_; }
    [[nodiscard]] machine::InterruptState interrupts() const { return {cpu_.irq_enabled, cpu_.fiq_enabled, in_irq_, in_fiq_}; }
    [[nodiscard]] std::uint64_t calls() const { return calls_; }

    void interrupt(std::uint32_t vector) {
        const auto r = cpu_.r;
        const auto sb = cpu_.sb;
        bool& active = vector == machine::FiqVector ? in_fiq_ : in_irq_;
        active = true;
        auto push = [&](Word v) { memory_[cpu_.r[Unsp::SP]] = v; --cpu_.r[Unsp::SP]; };
        push(cpu_.r[Unsp::PC]);
        push(cpu_.r[Unsp::SR]);
        cpu_.r[Unsp::PC] = memory_[vector];
        cpu_.r[Unsp::SR] &= 0xFFC0;
        while (cpu_.lpc() != lpc(r) || cpu_.r[Unsp::SP] != r[Unsp::SP])
            if (!step()) return;
        active = false;
        cpu_.r = r;
        cpu_.sb = sb;
    }

private:
    // Two places far-jump by pushing the target and returning to it.
    static constexpr std::uint32_t ResetLeaves = 0x00B063, MusicCallback = 0x00A2BE;

    static std::uint32_t lpc(const std::array<Word, 8>& r) { return (static_cast<std::uint32_t>(r[Unsp::SR] & 0x3F) << 16) | r[Unsp::PC]; }
    std::uint32_t slot_target(Unsp& c) {
        const Word at = c.r[memory_[c.lpc() - 1] & 7];
        return (static_cast<std::uint32_t>(memory_[static_cast<Word>(at + 1)] & 0x3F) << 16) | memory_[static_cast<Word>(at + 2)];
    }
    void call(std::uint32_t target) {
        machine::call_passes(*this);
        ++calls_;
        loop_ = {};
        if (clear_locals.count(target))
            for (Word i = 0; i < 48; ++i) memory_[static_cast<Word>(cpu_.r[Unsp::SP] - i)] = 0;
        if (on_call) on_call(target);
    }
    bool step() {
        const std::uint32_t at = cpu_.lpc();
        if (at == ResetLeaves || at == MusicCallback) {
            const Word sp = cpu_.r[Unsp::SP];
            call((static_cast<std::uint32_t>(memory_[sp + 1u] & 0x3F) << 16) | memory_[sp + 2u]);
        }
        if (!cpu_.step()) return false;
        // The same place with the same registers, and nothing stored or called
        // since: the loop can only wait for something outside it.
        if (cpu_.lpc() <= at && at - cpu_.lpc() < 64) {
            Loop here{cpu_.lpc(), bus_.stores, {}};
            std::copy_n(cpu_.r.begin(), 6, here.r.begin());
            if (here == loop_) machine::wait_passes(*this);
            else loop_ = here;
        }
        return true;
    }
    struct Loop {
        std::uint32_t at{};
        std::uint64_t stores{};
        std::array<Word, 6> r{};
        bool operator==(const Loop&) const = default;
    };

    std::vector<Word> memory_;
    machine::Spg24x chip_;
    Bus bus_;
    Unsp cpu_;
    bool in_irq_{}, in_fiq_{};
    std::uint64_t calls_{};
    Loop loop_{};
};

} // namespace care::differential
