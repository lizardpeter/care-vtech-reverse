#pragma once

#include <array>
#include <cstdint>

namespace care::runtime {

struct EventReceiverCorpusEntry final {
    std::uint16_t event_id{};
    std::uint16_t receiver_classes{};
};

// Verified against the 95-descriptor 92180-US corpus. Unresolved events remain
// numeric here by design.
inline constexpr std::array<EventReceiverCorpusEntry, 14> HotEventReceiverCorpus{{
    {0x0101, 79},
    {0x0103, 69},
    {0x2014, 40},
    {0x2015, 40},
    {0x201A, 33},
    {0x0001, 27},
    {0x2034, 21},
    {0x2004, 16},
    {0x2102, 14},
    {0x2104, 14},
    {0x2105, 13},
    {0x2107, 13},
    {0x2103, 13},
    {0x2101, 12},
}};

[[nodiscard]] constexpr std::uint16_t
event_receiver_count(std::uint16_t event_id) noexcept {
    for (const auto& entry : HotEventReceiverCorpus) {
        if (entry.event_id == event_id) {
            return entry.receiver_classes;
        }
    }
    return 0;
}

inline constexpr std::uint16_t AudioSlotReleasedUniqueHandlers = 64;
inline constexpr std::uint16_t AudioSlotReleasedHandlersCallingSlotService = 62;

} // namespace care::runtime
