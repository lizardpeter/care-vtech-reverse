#pragma once

#include <array>
#include <cstdint>
#include <optional>

#include <care/runtime/ModeId.hpp>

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
    NumberMatchingSpecialVariant,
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
        if (kind == LearningZoneSelectionKind::NumberMatchingSpecialVariant) {
            // The retail B4D4 N=0 special branch decides 0x18 vs 0x19.
            // Its exact branch input/polarity remains unresolved.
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
            .kind = LearningZoneSelectionKind::NumberMatchingSpecialVariant,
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

[[nodiscard]] constexpr std::optional<ModeId>
learning_zone_direct_target(
    LearningZoneSelectorChoice choice,
    std::uint32_t selector_value = 0
) noexcept {
    return learning_zone_selection_plan(choice).select_by_remainder(selector_value);
}

} // namespace care::runtime
