#pragma once

#include <cstdint>
#include <optional>

#include <care/runtime/ActivityRules.hpp>
#include <care/runtime/LearningAdventureSelector.hpp>

namespace care::runtime {

enum class LearningAdventureObjectiveKind : std::uint8_t {
    MatchingPairs,
    Kites,
    MissingColors,
    RequestedNumber,
    Letters,
};

struct LearningAdventureContract final {
    LearningAdventureActivity activity{};
    ModeId mode{};
    LearningAdventureObjectiveKind objective{};
    std::uint16_t target_min{};
    std::uint16_t target_max{};
    std::uint16_t completion_mask{};
    std::optional<ModeId> completion_interstitial{};
};

// Objective ranges come from the activity-specific initializers. Bedtime
// generates a requested number in a range; the other four have a fixed
// target count for the selected difficulty.
[[nodiscard]] constexpr std::optional<LearningAdventureContract>
learning_adventure_contract_for_index(
    std::uint8_t index,
    const PersistentState& persistent,
    std::uint16_t io_3d2c,
    std::uint16_t io_3d2d
) noexcept {
    const auto activity = learning_adventure_activity_for_index(index);
    const auto mode = learning_adventure_mode_for_index(
        index, persistent, io_3d2c, io_3d2d);
    if (!activity || !mode) {
        return std::nullopt;
    }

    const auto difficulty = persistent.difficult()
        ? Difficulty::Difficult : Difficulty::Easy;
    const auto completion_mask = PersistentState::completion_mask(
        persistent_activity(*activity));

    switch (*activity) {
    case LearningAdventureActivity::Friend: {
        const auto target = FriendMatchingRules::target_pairs(difficulty);
        return LearningAdventureContract{
            *activity, *mode, LearningAdventureObjectiveKind::MatchingPairs,
            target, target, completion_mask, ModeId::FriendCompletionInterstitial
        };
    }
    case LearningAdventureActivity::Share: {
        const auto target = ShareBearRules::target_kites(difficulty);
        return LearningAdventureContract{
            *activity, *mode, LearningAdventureObjectiveKind::Kites,
            target, target, completion_mask, ModeId::ShareCompletionInterstitial
        };
    }
    case LearningAdventureActivity::Tenderheart: {
        const auto target = TenderheartColorRules::missing_colors(difficulty);
        return LearningAdventureContract{
            *activity, *mode, LearningAdventureObjectiveKind::MissingColors,
            target, target, completion_mask, ModeId::TenderheartCompletionInterstitial
        };
    }
    case LearningAdventureActivity::Bedtime:
        return LearningAdventureContract{
            *activity, *mode, LearningAdventureObjectiveKind::RequestedNumber,
            difficulty == Difficulty::Easy ? BedtimeNumberRules::EasyMin : BedtimeNumberRules::DifficultMin,
            difficulty == Difficulty::Easy ? BedtimeNumberRules::EasyMax : BedtimeNumberRules::DifficultMax,
            completion_mask, std::nullopt
        };
    case LearningAdventureActivity::Funshine: {
        const auto target = FunshineLetterRules::target_letters(difficulty);
        return LearningAdventureContract{
            *activity, *mode, LearningAdventureObjectiveKind::Letters,
            target, target, completion_mask, ModeId::FunshineCompletionInterstitial
        };
    }
    }
    return std::nullopt;
}

struct LearningAdventureCompletionTransition final {
    PersistentState persistent{};
    ModeId immediate_mode{ModeId::PostActivityMenu};
    ModeId post_interstitial_mode{ModeId::PostActivityMenu};
    std::optional<ModeId> interstitial_mode{};
};

[[nodiscard]] constexpr std::optional<ModeId>
learning_adventure_interstitial_for_activity(
    LearningAdventureActivity activity
) noexcept {
    switch (activity) {
    case LearningAdventureActivity::Friend: return ModeId::FriendCompletionInterstitial;
    case LearningAdventureActivity::Share: return ModeId::ShareCompletionInterstitial;
    case LearningAdventureActivity::Tenderheart: return ModeId::TenderheartCompletionInterstitial;
    case LearningAdventureActivity::Bedtime: return std::nullopt;
    case LearningAdventureActivity::Funshine: return ModeId::FunshineCompletionInterstitial;
    }
    return std::nullopt;
}

// Four activities enter their original 0x01..0x04 interstitial first.
// Bedtime proceeds directly to the shared check. Once that check runs,
// all five completion bits select 0x24; otherwise it selects 0x1E.
[[nodiscard]] constexpr LearningAdventureCompletionTransition
complete_learning_adventure(
    PersistentState persistent,
    LearningAdventureActivity activity
) noexcept {
    persistent.set_adventure_complete(persistent_activity(activity));
    const auto final_mode = persistent.all_adventure_activities_complete()
        ? ModeId::AllAdventureActivitiesComplete
        : ModeId::PostActivityMenu;
    const auto interstitial = learning_adventure_interstitial_for_activity(activity);
    return {
        persistent,
        interstitial.value_or(final_mode),
        final_mode,
        interstitial,
    };
}

} // namespace care::runtime
