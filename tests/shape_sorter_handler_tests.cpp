#include <care/activities/ShapeSorterRuntime.hpp>

#include <array>
#include <cstdint>
#include <stdexcept>

namespace {
void require(bool passed) {
    if (!passed) throw std::runtime_error("Shape Sorter event ABI regression");
}
}

int main() {
    using namespace care::activities;
    using care::runtime::retail_event_frame;

    // Original constructors establish the shared handles and fixed instance fields.
    std::array<std::uint16_t, 0x50> shared{};
    std::array<std::uint16_t, 0x23> coordinator{};
    require(retail_b8e1_construct_prefix(shared, coordinator, 0x1234, 0x5678, 0x0042));
    require(shared[0x10] == 0x1234 && shared[0x11] == 0x5678);
    require(coordinator[0] == 0x42 && coordinator[1] == 0xFFFF);
    require(coordinator[0x1A] == 1 && coordinator[0x1B] == 1 && coordinator[0x22] == 0);

    std::array<std::uint16_t, 8> falling{};
    require(retail_bab8_construct_prefix(shared, falling, 2, 0xAAAA, 0xBBBB, 0x0037));
    require(falling[0] == 2 && falling[1] == 0x37 && falling[3] == 0 && falling[7] == 0);
    require(shared[0x48] == 0xAAAA && shared[0x49] == 0xBBBB && shared[0x4A] == 0xFFFF);
    require(!retail_bab8_construct_prefix(shared, falling, 4, 0, 0, 0));

    // 02324A chooses a generated coordinate at random+0x48/0xB8 and
    // derives a signed one-word direction from the reference coordinate.
    require(retail_b8e1_direction_02324A(0x60, 0x40) == 1);
    require(retail_b8e1_direction_02324A(0x40, 0x60) == -1);
    require(retail_b8e1_direction_02324A(0x40, 0x40) == 0);
    require(retail_b8e1_direction_02324A(0xFFFF, 1) == -1);
    require(retail_b8e1_direction_02324A(1, 0xFFFF) == 1);
    coordinator[0x1A] = coordinator[0x1B] = 1;
    coordinator[0x1C] = 0x4C; coordinator[0x1E] = 0x4B; coordinator[0x20] = 1;
    coordinator[0x1D] = 0xBC; coordinator[0x1F] = 0xBB; coordinator[0x21] = 1;
    const auto pair = retail_b8e1_advance_pair_0232CA(coordinator, {0x10, 0x20});
    require(pair.ok && pair.aligned_count == 2);
    require(pair.aligned_sides[0] == 0 && pair.aligned_sides[1] == 1);
    require(coordinator[0x1E] == 0x4C && coordinator[0x1F] == 0xBC);
    require(coordinator[0x1C] == 0x58 && coordinator[0x1D] == 0xD8);
    require(coordinator[0x20] == 1 && coordinator[0x21] == 1);
    require(retail_b8e1_pause_2014(coordinator));
    const auto paused_pair = retail_b8e1_advance_pair_0232CA(coordinator, {1, 1});
    require(paused_pair.ok && paused_pair.aligned_count == 0);
    require(coordinator[0x1E] == 0x4C && coordinator[0x1F] == 0xBC);
    require(retail_b8e1_resume_2015(coordinator));

    // 027F77 copies event payload[0] to BAB8 +4 and payload[2]
    // to +5; it does not copy the child handle from +1.
    std::array<std::uint16_t, 8> bab8{};
    bab8[ShapeSorterBab8ChildHandleOffset] = 0x0033;
    require(retail_bab8_begin_201E(bab8, 1, 0x1234));
    require(bab8[2] == 2 && bab8[3] == 1);
    require(bab8[4] == 1 && bab8[5] == 0x1234 && bab8[6] == 0x28);
    require(bab8[1] == 0x0033);
    const auto emitted = retail_bab8_audio_released_emission(bab8);
    require(emitted && emitted->event_id == ShapeSorterEvent2010);
    require(emitted->side == 1);
    require(!retail_bab8_begin_201E(std::span(bab8).first(7), 0, 0));
    require(!retail_bab8_audio_released_emission(
        std::span<const std::uint16_t>(bab8).first(4)).has_value());

    // 0232BD uses param_2/payload[0], not the receiver key.
    std::array<std::uint16_t, 0x24> b8e1{};
    const auto event = retail_event_frame(
        emitted->event_id, {0x1234, 0x5678}, {emitted->side, 8, 7, 6}
    );
    require(retail_b8e1_dispatch_2010(b8e1, event)
        == ShapeSorter2010DispatchResult::Applied);
    require(b8e1[0x1B] == 1 && b8e1[0x1A] == 0 && b8e1[0x1C] == 0);

    require(retail_b8e1_pause_2014(b8e1));
    require(b8e1[0x22] == 1);
    require(retail_b8e1_tick_gate_0001(
        b8e1, retail_event_frame(1, {0, 0}, {})) == ShapeSorterTickGate::Paused);
    require(retail_b8e1_resume_2015(b8e1));
    b8e1[1] = 0x0042;
    require(retail_b8e1_tick_gate_0001(
        b8e1, retail_event_frame(1, {0x1234, 0x5678}, {0x0042, 0, 0, 0})) == ShapeSorterTickGate::Ready);
    require(retail_b8e1_tick_gate_0001(
        b8e1, retail_event_frame(1, {0x0042, 0}, {0x0041, 0, 0, 0})) == ShapeSorterTickGate::WrongTimer);
    require(retail_b8e1_tick_gate_0001(
        b8e1, retail_event_frame(1, {}, {0x0042, 1, 0, 0})) == ShapeSorterTickGate::NonzeroSecondaryContext);
    require(retail_b8e1_tick_gate_0001(
        b8e1, retail_event_frame(0x2011, {}, {})) == ShapeSorterTickGate::IgnoredEvent);
    require(retail_b8e1_tick_gate_0001(
        std::span<const std::uint16_t>(b8e1).first(2),
        retail_event_frame(1, {}, {})) == ShapeSorterTickGate::InstanceTooSmall);

    // 23238/23241 and 27E63/27E6C are pause/resume latches.
    require(retail_bab8_pause_2014(bab8));
    require(bab8[7] == 1);
    bab8[7] = 3;
    require(!retail_bab8_resume_2015(bab8));
    require(bab8[7] == 3);
    bab8[7] = 1;
    require(retail_bab8_resume_2015(bab8));
    require(bab8[7] == 0);

    // The original CPU's 16-bit indexed address wraps: 0x1A+0xFFFF=0x19.
    require(retail_b8e1_dispatch_2010(
        b8e1, retail_event_frame(ShapeSorterEvent2010, {}, {0xFFFF, 0, 0, 0})
    ) == ShapeSorter2010DispatchResult::Applied);
    require(b8e1[0x19] == 1);
    require(retail_b8e1_dispatch_2010(
        b8e1, retail_event_frame(ShapeSorterEvent2010, {}, {0x20, 0, 0, 0})
    ) == ShapeSorter2010DispatchResult::InstanceOutOfBounds);
}
