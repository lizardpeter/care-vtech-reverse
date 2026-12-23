#pragma once
// The game running natively: the cartridge's own functions as C++ (src/lifted,
// plus the few written by hand in src/machine/HandWritten.cpp) on the SPG24x
// hardware model, from the cartridge's reset vector.
#include <care/lifted/Cpu.hpp>
#include <care/machine/Spg24x.hpp>
#include <care/machine/Timing.hpp>

#include <cstdint>
#include <functional>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

namespace care::machine {

// The game cannot go on: it reached code that has no C++ yet, or switched the
// console off.
struct Stopped : std::runtime_error {
    Stopped(std::uint32_t at, const std::string& why) : std::runtime_error(why), address(at) {}
    std::uint32_t address;
};

struct HandWritten;

class NativeMachine {
public:
    // `cartridge`: the assembled image as words, word address 0 first.
    explicit NativeMachine(std::span<const Word> cartridge);
    NativeMachine(const NativeMachine&) = delete;
    NativeMachine& operator=(const NativeMachine&) = delete;

    // Other code for some of the functions (the enhanced build's changes).
    void replace(std::span<const HandWritten> functions);

    // Runs from reset. Does not return: end it by throwing from a callback.
    [[noreturn]] void run();

    std::function<void()> on_frame;                    // after each vertical blank
    std::function<void(std::uint32_t target)> on_call; // before each call (tests)

    std::function<void(std::uint32_t handler)> on_interrupt; // before each (tests)

    [[nodiscard]] std::span<Word> memory() { return memory_; }
    [[nodiscard]] Spg24x& chip() { return chip_; }
    [[nodiscard]] InterruptState interrupts() const { return {cpu_.irq, cpu_.fiq, in_irq_, in_fiq_}; }
    void interrupt(std::uint32_t vector);
    void end_interrupt() { (in_fiq_ ? in_fiq_ : in_irq_) = false; } // RETI
    [[nodiscard]] std::uint64_t calls() const { return calls_; }
    [[nodiscard]] Word lowest_sp() const { return lowest_sp_; } // the deepest a call has started

    // Hand-written functions run on this too.
    [[nodiscard]] static NativeMachine& of(lifted::Cpu& cpu) { return *static_cast<NativeMachine*>(cpu.user); }
    using Function = lifted::Regs (*)(lifted::Cpu&, lifted::Args, lifted::Regs);

private:
    static lifted::Regs dispatch(void* user, lifted::Cpu&, std::uint32_t target, lifted::Args, lifted::Regs, bool indirect);
    lifted::Regs enter(std::uint32_t target, const lifted::Args&, const lifted::Regs&);
    void frame_passed();

    std::vector<Word> memory_;
    Spg24x chip_;
    lifted::Cpu cpu_;
    std::vector<Function> functions_; // by address
    bool in_irq_{}, in_fiq_{};
    std::uint64_t calls_{}, frame_{};
    Word lowest_sp_{0xFFFF};
};

struct HandWritten { std::uint32_t address; NativeMachine::Function run; };
[[nodiscard]] std::span<const HandWritten> hand_written();
struct Restart {}; // the game jumped back to its reset code

} // namespace care::machine
