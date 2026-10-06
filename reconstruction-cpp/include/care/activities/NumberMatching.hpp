#pragma once

#include <array>
#include <cstdint>

#include <care/runtime/ActivityRules.hpp>
#include <care/runtime/ClassId.hpp>
#include <care/runtime/ModeId.hpp>
#include <care/runtime/PersistentState.hpp>

namespace care::activities {

inline constexpr std::array<care::runtime::ModeId, 2> NumberMatchingModes{
    care::runtime::ModeId::NumberMatchingA,
    care::runtime::ModeId::NumberMatchingB,
};

inline constexpr std::array<std::uint16_t, 2> NumberMatchingControllerDescriptors{
    care::runtime::to_underlying(
        care::runtime::ClassId::NumberMatchingControllerA
    ),
    care::runtime::to_underlying(
        care::runtime::ClassId::NumberMatchingControllerB
    ),
};

inline constexpr std::uint32_t NumberMatchingInitializerWord = 0x25316;
inline constexpr std::uint32_t NumberMatchingPlayerSetupWord = 0x2536E;

[[nodiscard]] constexpr care::runtime::ModeId
number_matching_runtime_mode(bool two_player) noexcept {
    return two_player
        ? care::runtime::ModeId::NumberMatchingB
        : care::runtime::ModeId::NumberMatchingA;
}

[[nodiscard]] constexpr care::runtime::ModeId
number_matching_runtime_mode(
    const care::runtime::PersistentState& persistent
) noexcept {
    return number_matching_runtime_mode(persistent.two_player());
}

struct NumberMatchingRuntimeContract final {
    care::runtime::ModeId mode{};
    std::uint16_t target_pairs{};
    std::uint8_t player_setup_passes{};

    [[nodiscard]] static constexpr NumberMatchingRuntimeContract
    for_settings(
        care::runtime::Difficulty difficulty,
        bool two_player
    ) noexcept {
        return {
            .mode = number_matching_runtime_mode(two_player),
            .target_pairs =
                care::runtime::NumberMatchingRules::target_pairs(difficulty),
            .player_setup_passes =
                care::runtime::NumberMatchingRules::player_setup_passes(two_player),
        };
    }
};

} // namespace care::activities
