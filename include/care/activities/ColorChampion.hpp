#pragma once

#include <cstdint>

#include <care/activities/ActivityState.hpp>
#include <care/runtime/ClassId.hpp>
#include <care/runtime/ModeId.hpp>

namespace care::activities {

inline constexpr care::runtime::ModeId ColorChampionMode =
    care::runtime::ModeId::ColorChampion;
inline constexpr std::uint16_t ColorChampionControllerDescriptorWord =
    care::runtime::to_underlying(
        care::runtime::ClassId::ColorChampionController
    );

inline constexpr std::uint32_t ColorChampionDifficultyInitWord = 0x17E39;
inline constexpr std::uint32_t ColorChampionCompletionCompareWord = 0x181A2;
inline constexpr std::uint32_t ColorChampionCompletionPathWord = 0x18469;
inline constexpr std::uint16_t ColorChampionContinueEvent = 0x200F;

inline constexpr std::uint16_t ColorChampionTargetRoundsWord = 0x0033;
inline constexpr std::uint16_t ColorChampionCompletedRoundsWord = 0x0034;
inline constexpr std::uint16_t ColorChampionRawState0035 = 0x0035;
inline constexpr std::uint16_t ColorChampionRawState0042 = 0x0042;
inline constexpr std::uint16_t ColorChampionPlayer1StateWord = 0x0043;
inline constexpr std::uint16_t ColorChampionPlayer2StateWord = 0x0044;
inline constexpr std::uint16_t ColorChampionColorStateWord = 0x0045;

enum class ColorChampionBranchAction : std::uint8_t {
    EmitContinueEvent200F,
    EnterCompletionPath18469,
};

[[nodiscard]] constexpr ColorChampionBranchAction
color_champion_branch_action(const ColorChampionState& state) noexcept {
    return state.complete()
        ? ColorChampionBranchAction::EnterCompletionPath18469
        : ColorChampionBranchAction::EmitContinueEvent200F;
}

} // namespace care::activities
