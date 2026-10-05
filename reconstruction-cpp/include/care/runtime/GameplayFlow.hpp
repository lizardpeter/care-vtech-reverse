#pragma once

#include <cstdint>
#include <optional>

#include <care/runtime/ModeId.hpp>
#include <care/runtime/PersistentState.hpp>

namespace care::runtime {

struct AdventureCompletionTransition final {
    AdventureActivity activity{};
    std::uint16_t compact_completion_flag{};
    std::optional<ModeId> interstitial_mode{};
};

[[nodiscard]] constexpr ModeId
learning_adventure_entry(const PersistentState& state) noexcept {
    return state.continue_available()
        ? ModeId::NewGameContinue
        : ModeId::AdventureDifficulty;
}

[[nodiscard]] constexpr ModeId
new_game_continue_target(bool continue_existing_game) noexcept {
    return continue_existing_game
        ? ModeId::LearningAdventureSelector
        : ModeId::AdventureDifficulty;
}

// After Learning Zone difficulty selection, helper 0x2B8A3 gates whether the
// one/two-player screen is shown. A clear gate skips directly to selector 0x1B.
[[nodiscard]] constexpr ModeId
learning_zone_after_difficulty(bool player_count_screen_available) noexcept {
    return player_count_screen_available
        ? ModeId::LearningZonePlayerCount
        : ModeId::LearningZoneSelector;
}

[[nodiscard]] constexpr AdventureCompletionTransition
adventure_completion_transition(AdventureActivity activity) noexcept {
    switch (activity) {
    case AdventureActivity::Friend:
        return {activity, 0x01, ModeId::FriendCompletionInterstitial};
    case AdventureActivity::Share:
        return {activity, 0x02, ModeId::ShareCompletionInterstitial};
    case AdventureActivity::Tenderheart:
        return {activity, 0x04, ModeId::TenderheartCompletionInterstitial};
    case AdventureActivity::Bedtime:
        return {activity, 0x08, std::nullopt};
    case AdventureActivity::Funshine:
        return {activity, 0x10, ModeId::FunshineCompletionInterstitial};
    }
    return {};
}

// Helper 0x295EC performs this exact all-five-complete branch after the
// activity completion bit has been merged into persistent state.
[[nodiscard]] constexpr ModeId
post_adventure_completion_target(const PersistentState& state) noexcept {
    return state.all_adventure_activities_complete()
        ? ModeId::AllAdventureActivitiesComplete
        : ModeId::PostActivityMenu;
}

// Record the completion bit and return the retail *immediate* transition.
constexpr ModeId
record_adventure_completion(PersistentState& state, AdventureActivity activity) noexcept {
    state.set_adventure_complete(activity);
    const auto transition = adventure_completion_transition(activity);
    if (transition.interstitial_mode.has_value()) {
        return *transition.interstitial_mode;
    }
    // Bedtime is the one inlined exception: it has no activity-specific
    // interstitial and immediately executes the common all-five check.
    return post_adventure_completion_target(state);
}

} // namespace care::runtime
