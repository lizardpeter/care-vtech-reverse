#pragma once

#include <cstdint>
#include <optional>

#include <care/runtime/ModeId.hpp>
#include <care/runtime/PersistentState.hpp>

namespace care::runtime {

enum class FeedbackScreenRole : std::uint8_t {
    StartupTransition,
    AdventureCompletionInterstitial,
    NewAdventureTransition,
    ActivityRating,
    AllAdventureComplete,
};

[[nodiscard]] constexpr std::optional<FeedbackScreenRole>
feedback_screen_role(ModeId mode) noexcept {
    switch (mode) {
    case ModeId::StartupTransition:
        return FeedbackScreenRole::StartupTransition;

    case ModeId::FunshineCompletionInterstitial:
    case ModeId::FriendCompletionInterstitial:
    case ModeId::ShareCompletionInterstitial:
    case ModeId::TenderheartCompletionInterstitial:
        return FeedbackScreenRole::AdventureCompletionInterstitial;

    case ModeId::NewGameTransition:
        return FeedbackScreenRole::NewAdventureTransition;

    case ModeId::RatingCategory0:
    case ModeId::RatingCategory1:
    case ModeId::RatingCategory2:
    case ModeId::RatingCategory3:
        return FeedbackScreenRole::ActivityRating;

    case ModeId::AllAdventureActivitiesComplete:
        return FeedbackScreenRole::AllAdventureComplete;

    default:
        return std::nullopt;
    }
}

// Proven B99C destinations that do not depend on activity-specific state.
[[nodiscard]] constexpr std::optional<ModeId>
feedback_fixed_target(ModeId mode) noexcept {
    switch (mode) {
    case ModeId::StartupTransition:
    case ModeId::AllAdventureActivitiesComplete:
        return ModeId::MainMenu;

    case ModeId::RatingCategory0:
    case ModeId::RatingCategory1:
    case ModeId::RatingCategory2:
    case ModeId::RatingCategory3:
        return ModeId::PostActivityMenu;

    default:
        return std::nullopt;
    }
}

// Mode 0x1F's B99C handler at 0x28B09 performs this exact state mutation
// before routing to the five-bear selector.
[[nodiscard]] constexpr ModeId
complete_new_adventure_transition(PersistentState& state) noexcept {
    state.set_continue_available(true);
    return ModeId::LearningAdventureSelector;
}

enum class PostActivityChoice : std::uint8_t {
    ReturnToSelector = 0,
    ReplayCurrentActivity = 1,
};

// Mode 0x1E has two behaviors. The selector destination depends on saved
// Adventure-vs-Learning-Zone runtime context; replay uses global 0x21FA's
// saved current activity mode. The context's backing field remains unnamed.
[[nodiscard]] constexpr ModeId
post_activity_target(
    PostActivityChoice choice,
    bool learning_adventure_context,
    ModeId saved_current_activity_mode
) noexcept {
    if (choice == PostActivityChoice::ReplayCurrentActivity) {
        return saved_current_activity_mode;
    }
    return learning_adventure_context
        ? ModeId::LearningAdventureSelector
        : ModeId::LearningZoneSelector;
}

} // namespace care::runtime
