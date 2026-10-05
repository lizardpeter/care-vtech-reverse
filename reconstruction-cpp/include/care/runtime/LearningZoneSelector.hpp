#pragma once

#include <array>
#include <cstdint>
#include <optional>

#include <care/runtime/ModeId.hpp>
#include <care/runtime/PersistentState.hpp>

namespace care::runtime {

inline constexpr ModeId LearningZoneSelectorMode = ModeId::LearningZoneSelector;
inline constexpr std::uint8_t LearningZoneSelectorChoiceCount = 4;

enum class LearningZoneSelectorChoice : std::uint8_t {
    AlphabetAdventure = 0,
    NumberMatching = 1,
    ShapeSorter = 2,
    ColorChampion = 3,
};

enum class LearningZoneSelectionKind : std::uint8_t {
    Deterministic,
    NumberMatchingPlayerCountVariant,
    RemainderSelectedFamily,
};

struct LearningZoneSelectionPlan final {
    LearningZoneSelectionKind kind{};
    std::array<ModeId, 4> candidates{};
    std::uint8_t candidate_count{};

    [[nodiscard]] constexpr std::optional<ModeId>
    select_by_remainder(std::uint32_t selector_value) const noexcept {
        if (candidate_count == 0) {
            return std::nullopt;
        }
        if (kind == LearningZoneSelectionKind::NumberMatchingPlayerCountVariant) {
            // This path requires saved player-count state and therefore cannot
            // be selected from a remainder value alone.
            return std::nullopt;
        }
        return candidates[selector_value % candidate_count];
    }
};

[[nodiscard]] constexpr LearningZoneSelectionPlan
learning_zone_selection_plan(LearningZoneSelectorChoice choice) noexcept {
    switch (choice) {
    case LearningZoneSelectorChoice::AlphabetAdventure:
        return {
            .kind = LearningZoneSelectionKind::Deterministic,
            .candidates = {ModeId::AlphabetAdventure},
            .candidate_count = 1,
        };

    case LearningZoneSelectorChoice::NumberMatching:
        return {
            .kind = LearningZoneSelectionKind::NumberMatchingPlayerCountVariant,
            .candidates = {ModeId::NumberMatchingA, ModeId::NumberMatchingB},
            .candidate_count = 2,
        };

    case LearningZoneSelectorChoice::ShapeSorter:
        return {
            .kind = LearningZoneSelectionKind::RemainderSelectedFamily,
            .candidates = {
                ModeId::ShapeSorterA,
                ModeId::ShapeSorterB,
                ModeId::ShapeSorterC,
                ModeId::ShapeSorterD,
            },
            .candidate_count = 4,
        };

    case LearningZoneSelectorChoice::ColorChampion:
        return {
            .kind = LearningZoneSelectionKind::Deterministic,
            .candidates = {ModeId::ColorChampion},
            .candidate_count = 1,
        };
    }
    return {};
}

// Number Matching's two retail variants converge with two independent proofs:
// - settings bit 0x0002 triggers the second 0x2536E player-state setup;
// - mode 0x19 contains approximately doubled BEA2/BEAE gameplay populations
//   compared with mode 0x18.
// Therefore the player-count flag is the semantic selector for this N=0
// B4D4 special branch.
[[nodiscard]] constexpr ModeId
number_matching_mode(const PersistentState& persistent) noexcept {
    return persistent.two_player()
        ? ModeId::NumberMatchingB
        : ModeId::NumberMatchingA;
}

[[nodiscard]] constexpr std::optional<ModeId>
learning_zone_target(
    LearningZoneSelectorChoice choice,
    const PersistentState& persistent,
    std::uint32_t selector_value = 0
) noexcept {
    if (choice == LearningZoneSelectorChoice::NumberMatching) {
        return number_matching_mode(persistent);
    }
    return learning_zone_selection_plan(choice).select_by_remainder(selector_value);
}

[[nodiscard]] constexpr std::optional<ModeId>
learning_zone_direct_target(
    LearningZoneSelectorChoice choice,
    std::uint32_t selector_value = 0
) noexcept {
    return learning_zone_selection_plan(choice).select_by_remainder(selector_value);
}

} // namespace care::runtime
