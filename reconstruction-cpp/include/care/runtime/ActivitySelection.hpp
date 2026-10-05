#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include <care/runtime/ModeId.hpp>

namespace care::runtime {

enum class LearningAdventureActivity : std::uint8_t {
    Friend = 0,
    Share = 1,
    Tenderheart = 2,
    Bedtime = 3,
    Funshine = 4,
};

enum class LearningZoneActivity : std::uint8_t {
    AlphabetAdventure = 0,
    NumberMatching = 1,
    ShapeSorter = 2,
    ColorChampion = 3,
};

struct ModeFamily final {
    std::array<ModeId, 4> modes{};
    std::uint8_t count{};

    [[nodiscard]] constexpr ModeId operator[](std::size_t index) const noexcept {
        return modes[index];
    }
};

// These are the exact mode families selected by the two retail game selectors.
// Variant-selection conditions remain separate where their semantics are not
// fully proven, so this table does not invent a generic selector algorithm.
[[nodiscard]] constexpr ModeFamily
learning_adventure_mode_family(LearningAdventureActivity activity) noexcept {
    switch (activity) {
    case LearningAdventureActivity::Friend:
        return {{{ModeId::FriendMatching}}, 1};
    case LearningAdventureActivity::Share:
        return {{{ModeId::ShareA, ModeId::ShareB}}, 2};
    case LearningAdventureActivity::Tenderheart:
        return {{{ModeId::TenderheartColors}}, 1};
    case LearningAdventureActivity::Bedtime:
        return {{{ModeId::BedtimeNumbers}}, 1};
    case LearningAdventureActivity::Funshine:
        return {{{ModeId::FunshineA, ModeId::FunshineB}}, 2};
    }
    return {};
}

[[nodiscard]] constexpr ModeFamily
learning_zone_mode_family(LearningZoneActivity activity) noexcept {
    switch (activity) {
    case LearningZoneActivity::AlphabetAdventure:
        return {{{ModeId::AlphabetAdventure}}, 1};
    case LearningZoneActivity::NumberMatching:
        return {{{ModeId::NumberMatchingA, ModeId::NumberMatchingB}}, 2};
    case LearningZoneActivity::ShapeSorter:
        return {{{ModeId::ShapeSorterA, ModeId::ShapeSorterB,
                  ModeId::ShapeSorterC, ModeId::ShapeSorterD}}, 4};
    case LearningZoneActivity::ColorChampion:
        return {{{ModeId::ColorChampion}}, 1};
    }
    return {};
}

} // namespace care::runtime
