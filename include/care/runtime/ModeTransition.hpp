#pragma once

#include <cstdint>

#include <care/runtime/ModeId.hpp>

namespace care::runtime {

// Payload carried by retail runtime event 0x2003.
//
// The target mode is proven. The second word controls transition timing/style,
// but its individual bits are intentionally left raw until their semantics are
// separately recovered from the ROM.
struct ModeTransitionRequest final {
    ModeId target{};
    std::uint16_t control{};

    [[nodiscard]] constexpr bool operator==(const ModeTransitionRequest&) const noexcept = default;
};

inline constexpr std::uint16_t PostGameTransitionControl = 0x0804;

[[nodiscard]] constexpr ModeTransitionRequest
post_game_transition(bool all_adventure_activities_complete) noexcept {
    return {
        all_adventure_activities_complete
            ? ModeId::AllAdventureActivitiesComplete
            : ModeId::PostActivityMenu,
        PostGameTransitionControl,
    };
}

} // namespace care::runtime
