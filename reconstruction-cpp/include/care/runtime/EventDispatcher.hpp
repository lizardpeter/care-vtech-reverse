#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include <care/runtime/EventId.hpp>
#include <care/runtime/ObjectRuntime.hpp>

namespace care::runtime {

inline constexpr std::uint32_t SharedEventDispatcherWord = 0x1C278;

inline constexpr std::size_t RetailEventFrameWordCount = 7;
inline constexpr std::size_t RetailEventPayloadWordCount = 4;

// Retail 0x1C278 consumes exactly seven caller-supplied words:
//
//   word 0     event ID
//   words 1-2 routing/context pair
//   words 3-6 four handler payload words
//
// 0x1C278 copies this into the queue rooted at 0x1BA4. When a class handler
// is invoked, the receiver object pointer is supplied separately as `this`
// followed by words 3-6. Words 1-2 are therefore not ordinary handler
// payload. This ABI is independently confirmed by root event 0x2003:
// payload[0]=target mode and payload[1]=transition control.
struct RetailEventFrame final {
    std::uint16_t event_id{};
    std::array<std::uint16_t, 2> routing_context{};
    std::array<std::uint16_t, RetailEventPayloadWordCount> payload{};

    [[nodiscard]] constexpr std::array<
        std::uint16_t,
        RetailEventFrameWordCount
    > words() const noexcept {
        return {
            event_id,
            routing_context[0],
            routing_context[1],
            payload[0],
            payload[1],
            payload[2],
            payload[3],
        };
    }
};

[[nodiscard]] constexpr RetailEventFrame
retail_event_frame(
    std::uint16_t event_id,
    std::array<std::uint16_t, 2> routing_context = {},
    std::array<std::uint16_t, RetailEventPayloadWordCount> payload = {}
) noexcept {
    return {
        .event_id = event_id,
        .routing_context = routing_context,
        .payload = payload,
    };
}

// Source-level broadcast request. This higher-level form remains convenient
// for descriptor fan-out, while RetailEventFrame preserves the exact seven
// words used by the cartridge dispatcher.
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
