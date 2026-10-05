#include <cassert>

#include <care/activities/ActivityState.hpp>

#include <care/runtime/ActivityRules.hpp>
#include <care/runtime/EventId.hpp>
#include <care/runtime/ModeId.hpp>
#include <care/runtime/ModeLifecycle.hpp>
#include <care/runtime/ModeTransition.hpp>
#include <care/runtime/PersistentState.hpp>

using namespace care::runtime;
using namespace care::activities;

static_assert(to_underlying(EventId::OkConfirm) == 0x2101);
static_assert(to_underlying(EventId::HiddenTestGesture) == 0x2108);
static_assert(to_underlying(EventId::RequestModeTransition) == 0x2003);
static_assert(to_underlying(EventId::ModeResourcesLoaded) == 0x0100);
static_assert(to_underlying(EventId::PreUnloadRelease) == 0x0101);
static_assert(to_underlying(EventId::ModeObjectsUnloaded) == 0x0102);
static_assert(to_underlying(EventId::ModeEnter) == 0x201A);
static_assert(ModeTransitionLifecycleEvents[0] == EventId::RequestModeTransition);
static_assert(ModeTransitionLifecycleEvents[1] == EventId::PreUnloadRelease);
static_assert(ModeTransitionLifecycleEvents[2] == EventId::ModeObjectsUnloaded);
static_assert(ModeTransitionLifecycleEvents[3] == EventId::ModeResourcesLoaded);
static_assert(ModeTransitionLifecycleEvents[4] == EventId::ModeEnter);
static_assert(to_underlying(ModeId::MainMenu) == 0x1D);
static_assert(to_underlying(ModeId::HiddenAudioTest) == 0x25);

static_assert(to_underlying(rating_mode(0)) == 0x22);
static_assert(to_underlying(rating_mode(1)) == 0x23);
static_assert(to_underlying(rating_mode(2)) == 0x21);
static_assert(to_underlying(rating_mode(3)) == 0x26);

static_assert(post_game_transition(false)
    == ModeTransitionRequest{ModeId::PostActivityMenu, 0x0804});
static_assert(post_game_transition(true)
    == ModeTransitionRequest{ModeId::AllAdventureActivitiesComplete, 0x0804});

static_assert(FriendMatchingRules::target_pairs(Difficulty::Easy) == 9);
static_assert(FriendMatchingRules::target_pairs(Difficulty::Difficult) == 15);
static_assert(TenderheartColorRules::missing_colors(Difficulty::Easy) == 4);
static_assert(TenderheartColorRules::missing_colors(Difficulty::Difficult) == 6);
static_assert(FunshineLetterRules::target_letters(Difficulty::Easy) == 12);
static_assert(FunshineLetterRules::target_letters(Difficulty::Difficult) == 16);
static_assert(AlphabetAdventureRules::target_star_buddies(Difficulty::Easy) == 10);
static_assert(AlphabetAdventureRules::target_star_buddies(Difficulty::Difficult) == 15);
static_assert(AlphabetAdventureRules::player_progress_slots(false) == 1);
static_assert(AlphabetAdventureRules::player_progress_slots(true) == 2);
static_assert(NumberMatchingRules::target_pairs(Difficulty::Easy) == 6);
static_assert(NumberMatchingRules::target_pairs(Difficulty::Difficult) == 9);
static_assert(NumberMatchingRules::player_setup_passes(false) == 1);
static_assert(NumberMatchingRules::player_setup_passes(true) == 2);
static_assert(ColorChampionRules::target_rounds(Difficulty::Easy) == 6);
static_assert(ColorChampionRules::target_rounds(Difficulty::Difficult) == 10);
static_assert(ColorChampionRules::initial_color_state(Difficulty::Easy) == 4);
static_assert(ColorChampionRules::initial_color_state(Difficulty::Difficult) == 1);
static_assert(ColorChampionRules::player_state_slots(false) == 1);
static_assert(ColorChampionRules::player_state_slots(true) == 2);

static_assert(FriendMatchingState::for_difficulty(Difficulty::Easy).target_pairs == 9);
static_assert(FriendMatchingState::for_difficulty(Difficulty::Difficult).target_pairs == 15);
static_assert(FriendMatchingState{9, 9}.complete());
static_assert(!FriendMatchingState{8, 9}.complete());

static_assert(BedtimeNumberState::choose_requested_number(Difficulty::Easy, 0) == 8);
static_assert(BedtimeNumberState::choose_requested_number(Difficulty::Easy, 5) == 10);
static_assert(BedtimeNumberState::choose_requested_number(Difficulty::Difficult, 0) == 11);
static_assert(BedtimeNumberState::choose_requested_number(Difficulty::Difficult, 19) == 20);

static_assert(AlphabetAdventureState::active_player_progress_slots(false) == 1);
static_assert(AlphabetAdventureState::active_player_progress_slots(true) == 2);
static_assert(NumberMatchingState::player_setup_passes(false) == 1);
static_assert(NumberMatchingState::player_setup_passes(true) == 2);

static_assert(ColorChampionState::for_difficulty(Difficulty::Easy).target_rounds == 6);
static_assert(ColorChampionState::for_difficulty(Difficulty::Easy).color_state == 4);
static_assert(ColorChampionState::for_difficulty(Difficulty::Difficult).target_rounds == 10);
static_assert(ColorChampionState::for_difficulty(Difficulty::Difficult).color_state == 1);
static_assert(ColorChampionState::active_player_state_slots(false) == 1);
static_assert(ColorChampionState::active_player_state_slots(true) == 2);
static_assert(ColorChampionState{6, 6, 0, 0, 4}.complete());
static_assert(!ColorChampionState{10, 9, 0, 0, 1}.complete());

constexpr bool persistent_state_round_trip() {
    PersistentState state{};
    state.set_difficult(true);
    state.set_two_player(true);
    state.set_music_enabled(true);
    state.set_continue_available(true);
    state.set_adventure_complete(AdventureActivity::Friend);
    state.set_adventure_complete(AdventureActivity::Share);
    state.set_adventure_complete(AdventureActivity::Tenderheart);
    state.set_adventure_complete(AdventureActivity::Bedtime);
    state.set_adventure_complete(AdventureActivity::Funshine);
    return state.difficult()
        && state.two_player()
        && state.music_enabled()
        && state.continue_available()
        && state.all_adventure_activities_complete()
        && state.raw() == 0x01FF;
}

static_assert(persistent_state_round_trip());

int main() {
    PersistentState state{0x00F8};
    assert(state.all_adventure_activities_complete());
    assert(!state.continue_available());
    return 0;
}
