#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>

#include <care/activities/ShapeSorter.hpp>
#include <care/runtime/EventDispatcher.hpp>

namespace care::activities {

// The 201E and 2010 ABI is expressed in the original seven-word event
// frame. In particular, BAB8 +4 receives routing_context[0] (param_2),
// not the BAB8 child handle. B8E1 232BD indexes +0x1A with that same
// routing-context word.
struct ShapeSorter2010Emission final {
    std::uint16_t event_id{ShapeSorterEvent2010};
    std::uint16_t routing_context0{};
};

[[nodiscard]] bool retail_b8e1_construct_prefix(
    std::span<std::uint16_t> shared_ram,
    std::span<std::uint16_t> instance_words,
    std::uint16_t key_low,
    std::uint16_t key_high,
    std::uint16_t sprite_handle
) noexcept;

[[nodiscard]] bool retail_bab8_construct_prefix(
    std::span<std::uint16_t> shared_ram,
    std::span<std::uint16_t> instance_words,
    std::uint16_t index,
    std::uint16_t key_low,
    std::uint16_t key_high,
    std::uint16_t sprite_handle
) noexcept;

struct ShapeSorterPairTick final {
    bool ok{};
    std::array<std::uint16_t, 2> aligned_sides{};
    std::uint8_t aligned_count{};
};

[[nodiscard]] std::int16_t retail_b8e1_direction_02324A(
    std::uint16_t generated,
    std::uint16_t reference
) noexcept;

// Exact movement/retarget prefix of 0232CA. The caller supplies the two
// modulo results consumed by 02324A; candidate selection/spawn policy is
// deliberately kept separate until the random-register ABI is closed.
[[nodiscard]] ShapeSorterPairTick retail_b8e1_advance_pair_0232CA(
    std::span<std::uint16_t> coordinator_instance,
    std::array<std::uint16_t, 2> retarget_random
) noexcept;

[[nodiscard]] bool retail_bab8_begin_201E(
    std::span<std::uint16_t> instance_words,
    std::uint16_t routing_context0,
    std::uint16_t payload0
) noexcept;

[[nodiscard]] std::optional<ShapeSorter2010Emission>
retail_bab8_audio_released_emission(
    std::span<const std::uint16_t> instance_words
) noexcept;

enum class ShapeSorter2010DispatchResult : std::uint8_t {
    Applied,
    IgnoredEvent,
    InstanceOutOfBounds,
};

[[nodiscard]] ShapeSorter2010DispatchResult retail_b8e1_dispatch_2010(
    std::span<std::uint16_t> coordinator_instance,
    const care::runtime::RetailEventFrame& frame
) noexcept;

[[nodiscard]] bool retail_b8e1_pause_2014(
    std::span<std::uint16_t> coordinator_instance
) noexcept;
[[nodiscard]] bool retail_b8e1_resume_2015(
    std::span<std::uint16_t> coordinator_instance
) noexcept;

enum class ShapeSorterTickGate : std::uint8_t {
    Ready,
    IgnoredEvent,
    Paused,
    WrongTimer,
    NonzeroSecondaryContext,
    InstanceTooSmall,
};
[[nodiscard]] ShapeSorterTickGate retail_b8e1_tick_gate_0001(
    std::span<const std::uint16_t> coordinator_instance,
    const care::runtime::RetailEventFrame& frame
) noexcept;

[[nodiscard]] bool retail_bab8_pause_2014(
    std::span<std::uint16_t> falling_instance
) noexcept;
[[nodiscard]] bool retail_bab8_resume_2015(
    std::span<std::uint16_t> falling_instance
) noexcept;

} // namespace care::activities
