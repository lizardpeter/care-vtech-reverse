#pragma once
// When time passes and interrupts arrive. The lifted functions do not count
// cycles, so time is tied to what they do: every call costs a fixed amount,
// and a loop that waits lets time run until an interrupt. The interpreter
// running the original follows the same rules at the same calls, which is what
// makes the two comparable word for word (tests/differential/machine_diff.cpp).
#include <care/machine/Spg24x.hpp>

#include <cstdint>

namespace care::machine {

// The average the original spends per call, measured by machine_diff.
inline constexpr std::uint64_t CallCycles = 400;
inline constexpr std::uint64_t WaitSlice = Spg24x::SampleCycles;
inline constexpr unsigned WaitSlices = 64;

inline constexpr std::uint32_t FiqVector = 0xFFF6, ResetVector = 0xFFF7, IrqVector = 0xFFF8;

// Interrupts the CPU accepts now. One handler runs at a time until its RETI.
struct InterruptState {
    bool irq{}, fiq{};         // INT enables
    bool in_irq{}, in_fiq{};
    // The vector to take for the raised lines, 0 for none.
    [[nodiscard]] std::uint32_t accept(unsigned lines) const {
        if (in_fiq) return 0;
        if (fiq && (lines & 0x100)) return FiqVector;
        if (!irq || in_irq) return 0;
        for (unsigned n = 0; n < 8; ++n)
            if (lines >> n & 1) return IrqVector + n;
        return 0;
    }
};

// Machine: chip(), interrupts() -> InterruptState, interrupt(vector).
template <class Machine> bool deliver(Machine& m) {
    bool any = false;
    while (const std::uint32_t vector = m.interrupts().accept(m.chip().lines())) {
        any = true;
        m.interrupt(vector);
    }
    return any;
}
template <class Machine> void call_passes(Machine& m) {
    m.chip().advance(CallCycles);
    deliver(m);
}
template <class Machine> void wait_passes(Machine& m) {
    for (unsigned i = 0; i < WaitSlices; ++i) {
        m.chip().advance(WaitSlice);
        if (deliver(m)) return;
    }
}

} // namespace care::machine
