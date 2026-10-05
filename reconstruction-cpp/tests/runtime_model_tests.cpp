#include <cassert>

#include <care/runtime/ActivityRules.hpp>
#include <care/runtime/EventId.hpp>
#include <care/runtime/ModeId.hpp>
#include <care/runtime/PersistentState.hpp>

using namespace care::runtime;

static_assert(to_underlying(EventId::OkConfirm) == 0x2101);
static_assert(to_underlying(EventId::HiddenTestGesture) == 0x2108);
static_assert(to_underlying(ModeId::MainMenu) == 0x1D);
static_assert(to_underlying(ModeId::HiddenAudioTest) == 0x25);

static_assert(to_underlying(rating_mode(0)) == 0x22);
static_assert(to_underlying(rating_mode(1)) == 0x23);
static_assert(to_underlying(rating_mode(2)) == 0x21);
static_assert(to_underlying(rating_mode(3)) == 0x26);

static_assert(FriendMatchingRules::target_pairs(Difficulty::Easy) == 9);
static_assert(FriendMatchingRules::target_pairs(Difficulty::Difficult) == 15);
static_assert(TenderheartColorRules::missing_colors(Difficulty::Easy) == 4);
static_assert(TenderheartColorRules::missing_colors(Difficulty::Difficult) == 6);
static_assert(FunshineLetterRules::target_letters(Difficulty::Easy) == 12);
static_assert(FunshineLetterRules::target_letters(Difficulty::Difficult) == 16);
static_assert(AlphabetAdventureRules::target_star_buddies(Difficulty::Easy) == 10);
static_assert(AlphabetAdventureRules::target_star_buddies(Difficulty::Difficult) == 15);
static_assert(NumberMatchingRules::target_pairs(Difficulty::Easy) == 6);
static_assert(NumberMatchingRules::target_pairs(Difficulty::Difficult) == 9);
static_assert(ColorChampionRules::target_rounds(Difficulty::Easy) == 6);
static_assert(ColorChampionRules::target_rounds(Difficulty::Difficult) == 10);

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
