#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include <care/runtime/EventId.hpp>
#include <care/runtime/ObjectRuntime.hpp>

namespace care::runtime {

inline constexpr std::uint32_t SharedEventDispatcherWord = 0x1C278;

// Source-level broadcast request. The retail dispatcher register/stack ABI is
// intentionally not represented here yet; payload words are preserved as raw
// values until the ABI probe proves their placement and narrower semantics.
struct EventBroadcastRequest final {
    std::uint16_t event_id{};
    std::vector<std::uint16_t> payload_words{};
};

[[nodiscard]] inline EventBroadcastRequest
event_broadcast(EventId event) {
    return {
        .event_id = to_underlying(event),
        .payload_words = {},
    };
}

[[nodiscard]] inline EventBroadcastRequest
event_broadcast_raw(
    std::uint16_t event_id,
    std::span<const std::uint16_t> payload_words = {}
) {
    return {
        .event_id = event_id,
        .payload_words = {
            payload_words.begin(),
            payload_words.end(),
        },
    };
}

[[nodiscard]] inline std::vector<EventDispatchPlan>
plan_event_broadcast(
    const ClassCatalog& catalog,
    std::span<const std::uint16_t> active_descriptor_words,
    const EventBroadcastRequest& request
) {
    return broadcast_event_plans(
        catalog,
        active_descriptor_words,
        request.event_id
    );
}

} // namespace care::runtime
