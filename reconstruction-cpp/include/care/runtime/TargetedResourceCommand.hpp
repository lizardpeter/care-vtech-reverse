#pragma once

#include <array>
#include <cstdint>

namespace care::runtime {

// Event 0x2034 is intentionally left numerically named. The receiver/sender
// evidence proves a targeted command contract, but not yet a sufficiently
// narrow player-facing semantic name.
inline constexpr std::uint16_t TargetedResourceCommandEvent2034 = 0x2034;
inline constexpr std::uint32_t Generic2034ReceiverWord = 0x26C78;

// Matching receivers observed in this command family route through these
// shared resource/audio/visual services. Their presence is evidence about the
// command family; it does not imply every receiver calls every service.
inline constexpr std::array<std::uint32_t, 5> TargetedCommandRelatedServices{
    0x0EEBE,
    0x0EF45,
    0x0DFF9,
    0x0F23F,
    0x0F525,
};

// B4D4 menu traffic has directly observed subcommand/state values 4, 5, and 6.
// Their narrower meanings remain deliberately unresolved.
inline constexpr std::array<std::uint16_t, 3> ObservedMenu2034Subcommands{
    4, 5, 6,
};

// Source-facing semantic representation of the contract proven by BB92
// handler 0x26C78. This does NOT claim a final binary payload word layout:
// the dispatcher ABI/argument placement remains under reverse engineering.
struct TargetedResourceCommand2034 final {
    std::uint16_t target_key{};
    std::uint16_t subcommand{};

    [[nodiscard]] constexpr bool targets(std::uint16_t receiver_key) const noexcept {
        return target_key == receiver_key;
    }
};

[[nodiscard]] constexpr bool
is_observed_menu_2034_subcommand(std::uint16_t value) noexcept {
    for (const auto observed : ObservedMenu2034Subcommands) {
        if (value == observed) {
            return true;
        }
    }
    return false;
}

} // namespace care::runtime
