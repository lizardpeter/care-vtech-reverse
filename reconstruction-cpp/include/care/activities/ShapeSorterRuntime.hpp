#pragma once

#include <cstdint>
#include <optional>
#include <span>

#include <care/activities/ShapeSorter.hpp>
#include <care/runtime/EventDispatcher.hpp>

namespace care::activities {

// Linked implementations of three directly decoded retail handler bodies.
//
// BAB8 0x27F77: copy instance[+1] (child handle) to instance[+4].
// BAB8 0x27E98: use instance[+4] as payload[0] of outgoing event 0x2010.
// B8E1 0x232BD: write instance[0x1A + payload[0]] = 1.
//
// These calls deliberately do not invent the still-unproven two-word event
// routing context or the retail object-table handle encoding.
struct ShapeSorter2010Emission final {
    std::uint16_t event_id{ShapeSorterEvent2010};
    std::uint16_t payload0{};
};

[[nodiscard]] bool retail_bab8_configure_feedback_handle(
    std::span<std::uint16_t> instance_words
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

} // namespace care::activities
