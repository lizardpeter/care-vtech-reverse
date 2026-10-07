#pragma once

#include <cstdint>
#include <optional>

#include <care/runtime/ActivityRules.hpp>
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

inline constexpr std::uint32_t LearningZonePlayerCountGateWord = 0x2B8A3;
inline constexpr std::uint16_t GpioPortCRegister = 0x3D0B;
inline constexpr std::uint16_t GpioPortCIoc5Mask = 0x0020;

[[nodiscard]] constexpr bool
learning_zone_player_count_available(std::uint16_t gpio_port_c) noexcept {
    return (gpio_port_c & GpioPortCIoc5Mask) != 0;
}

// After Learning Zone difficulty selection, helper 0x2B8A3 gates whether the
// one/two-player screen is shown. A clear gate skips directly to selector 0x1B.
[[nodiscard]] constexpr ModeId
learning_zone_after_difficulty(bool player_count_screen_available) noexcept {
    return player_count_screen_available
        ? ModeId::LearningZonePlayerCount
        : ModeId::LearningZoneSelector;
}


constexpr void set_difficulty(PersistentState& state, Difficulty difficulty) noexcept {
    state.set_difficult(difficulty == Difficulty::Difficult);
}

inline constexpr std::uint32_t SharedPlayerCountConfirmHandlerWord = 0x18ADF;

constexpr void set_player_count(PersistentState& state, bool two_player) noexcept {
    state.set_two_player(two_player);
}

// Adventure-side mode 0x11 and Learning-Zone mode 0x1C both reach the same
// B4D4 confirmation handler at 0x18ADF. Their data-driven action lists then
// diverge: 0x11 has the deterministic target [0x05], while 0x1C has [0x1B].
[[nodiscard]] constexpr ModeId
choose_adventure_player_count(
    PersistentState& state,
    bool two_player
) noexcept {
    set_player_count(state, two_player);
    return ModeId::LearningAdventureSelector;
}

// Adventure Easy/Difficult mode 0x0F writes bit 0 and proceeds through the
// new-game transition screen 0x1F.
[[nodiscard]] constexpr ModeId
choose_adventure_difficulty(PersistentState& state, Difficulty difficulty) noexcept {
    set_difficulty(state, difficulty);
    return ModeId::NewGameTransition;
}

// B99C mode 0x1F establishes Continue/progress bit 0x0100 before entering the
// five-bear selector.
[[nodiscard]] constexpr ModeId
establish_new_adventure_progress(PersistentState& state) noexcept {
    state.set_continue_available(true);
    return ModeId::LearningAdventureSelector;
}

// Learning Zone Easy/Difficult mode 0x1A writes the same difficulty bit, then
// the IOC5-backed platform gate decides whether player-count mode 0x1C appears.
[[nodiscard]] constexpr ModeId
choose_learning_zone_difficulty(
    PersistentState& state,
    Difficulty difficulty,
    bool player_count_screen_available
) noexcept {
    set_difficulty(state, difficulty);
    return learning_zone_after_difficulty(player_count_screen_available);
}

[[nodiscard]] constexpr ModeId
choose_learning_zone_difficulty_from_gpio(
    PersistentState& state,
    Difficulty difficulty,
    std::uint16_t gpio_port_c
) noexcept {
    return choose_learning_zone_difficulty(
        state,
        difficulty,
        learning_zone_player_count_available(gpio_port_c)
    );
}

// Learning Zone one/two-player mode 0x1C writes bit 0x0002 and enters 0x1B.
[[nodiscard]] constexpr ModeId
choose_learning_zone_player_count(PersistentState& state, bool two_player) noexcept {
    set_player_count(state, two_player);
    return ModeId::LearningZoneSelector;
}

// Options mode 0x20 sets/clears music bit 0x0004 and both choices return 0x1D.
[[nodiscard]] constexpr ModeId
choose_music_enabled(PersistentState& state, bool enabled) noexcept {
    state.set_music_enabled(enabled);
    return ModeId::MainMenu;
}


enum class MainMenuChoice : std::uint8_t {
    LearningAdventure = 0,
    LearningZone = 1,
    Options = 2,
};

[[nodiscard]] constexpr ModeId
main_menu_target(MainMenuChoice choice, const PersistentState& state) noexcept {
    switch (choice) {
    case MainMenuChoice::LearningAdventure:
        return learning_adventure_entry(state);
    case MainMenuChoice::LearningZone:
        return ModeId::LearningZoneDifficulty;
    case MainMenuChoice::Options:
        return ModeId::MusicOptions;
    }
    return ModeId::MainMenu;
}

// B4D4 handler 0x18EE8 accepts the hidden-test event only on main-menu mode
// 0x1D, and only argument 2 takes the proven transition to mode 0x25.
[[nodiscard]] constexpr std::optional<ModeId>
hidden_audio_test_entry(ModeId current_mode, std::uint16_t event_argument) noexcept {
    if (current_mode == ModeId::MainMenu && event_argument == 2) {
        return ModeId::HiddenAudioTest;
    }
    return std::nullopt;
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
