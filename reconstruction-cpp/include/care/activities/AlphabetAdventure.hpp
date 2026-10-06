#pragma once

#include <array>
#include <cstdint>

#include <care/runtime/ActivityRules.hpp>
#include <care/runtime/ClassId.hpp>
#include <care/runtime/ModeId.hpp>

namespace care::activities {

inline constexpr care::runtime::ModeId AlphabetAdventureMode =
    care::runtime::ModeId::AlphabetAdventure;
inline constexpr std::uint16_t AlphabetAdventureControllerDescriptorWord =
    care::runtime::to_underlying(
        care::runtime::ClassId::AlphabetAdventureController
    );
inline constexpr std::uint32_t AlphabetAdventureInitializerWord = 0x2AD74;

inline constexpr std::uint16_t AlphabetSharedStateFirstWord = 0x0008;
inline constexpr std::uint16_t AlphabetSharedStateLastWord = 0x0009;
inline constexpr std::uint16_t AlphabetPlayer1ProgressWord = 0x008A;
inline constexpr std::uint16_t AlphabetPlayer2ProgressWord = 0x008B;

struct AlphabetAdventureRuntimeContract final {
    std::uint16_t target_star_buddies{};
    std::uint8_t active_player_progress_slots{};

    [[nodiscard]] static constexpr AlphabetAdventureRuntimeContract
    for_settings(
        care::runtime::Difficulty difficulty,
        bool two_player
    ) noexcept {
        return {
            .target_star_buddies =
                care::runtime::AlphabetAdventureRules::target_star_buddies(difficulty),
            .active_player_progress_slots =
                care::runtime::AlphabetAdventureRules::player_progress_slots(two_player),
        };
    }
};

} // namespace care::activities
