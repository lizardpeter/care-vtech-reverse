#include <care/runtime/RetailMenuFlow.hpp>
#include <care/runtime/LearningAdventureRuntime.hpp>

#include <array>
#include <cstdint>
#include <iostream>
#include <stdexcept>

namespace rt = care::runtime;
namespace mn = care::runtime::menu_native;
#define CHECK(condition) do { if (!(condition)) throw std::runtime_error(#condition); } while (false)

int main() {
    constexpr std::array<std::uint16_t, 5> prompt_ids{
        0x2031, 0x202E, 0x202D, 0x2030, 0x202F
    };
    constexpr std::array<std::array<std::uint16_t, 2>, 5> prompt_sequences{{
        {{0xC0BC, 0xC0BB}},
        {{0xC0B8, 0xC0BB}},
        {{0xC0B7, 0xC0BB}},
        {{0xC0BA, 0xC0BB}},
        {{0xC0B9, 0xC0BB}},
    }};
    constexpr std::array<std::uint8_t, 5> family_sizes{1, 2, 1, 1, 2};
    constexpr std::array<rt::ModeId, 5> even_parity_modes{
        rt::ModeId::FriendMatching,
        rt::ModeId::ShareA,
        rt::ModeId::TenderheartColors,
        rt::ModeId::BedtimeNumbers,
        rt::ModeId::FunshineB,
    };
    constexpr std::array<std::uint8_t, 5> left{4, 0, 1, 2, 3};
    constexpr std::array<std::uint8_t, 5> right{1, 2, 3, 4, 0};
    constexpr std::array<std::uint8_t, 5> up{0, 1, 2, 0, 1};
    constexpr std::array<std::uint8_t, 5> down{3, 4, 4, 3, 4};

    for (std::uint8_t index = 0; index < 5; ++index) {
        rt::LearningAdventureSelectorState selector{index};
        CHECK(selector.valid());
        const auto prompt = selector.prompt();
        CHECK(prompt.has_value());
        CHECK(prompt->event_id == prompt_ids[index]);
        CHECK(prompt->resource_sequence == prompt_sequences[index]);
        CHECK(selector.selected_activity() ==
              std::optional<rt::LearningAdventureActivity>{
                  static_cast<rt::LearningAdventureActivity>(index)});
        const auto family = selector.selected_mode_family();
        CHECK(family.has_value());
        CHECK(family->count == family_sizes[index]);

        rt::PersistentState no_completions{};
        CHECK(!selector.selected_activity_complete(no_completions));
        for (std::uint16_t mask = 0; mask < 32; ++mask) {
            rt::PersistentState persistent{};
            for (std::uint8_t activity = 0; activity < 5; ++activity) {
                persistent.set_adventure_complete(
                    static_cast<rt::AdventureActivity>(activity),
                    (mask & (1U << activity)) != 0);
            }
            CHECK(selector.selected_activity_complete(persistent) ==
                  ((mask & (1U << index)) != 0));
        }
        CHECK(selector.selected_mode(rt::PersistentState{}, 0, 0) ==
              std::optional<rt::ModeId>{even_parity_modes[index]});

        CHECK(mn::adventure_direction(index, 0x0001) == left[index]);
        CHECK(mn::adventure_direction(index, 0x0002) == right[index]);
        CHECK(mn::adventure_direction(index, 0x0010) == up[index]);
        CHECK(mn::adventure_direction(index, 0x0020) == down[index]);
    }

    rt::LearningAdventureSelectorState invalid{5};
    CHECK(!invalid.valid());
    CHECK(!invalid.move(0x0001));
    CHECK(!invalid.prompt().has_value());
    CHECK(!invalid.selected_mode(rt::PersistentState{}, 0, 0).has_value());
    CHECK(mn::adventure_direction(5, 0x0001) == 5);

    // The live menu-flow adapter must use the same variant polarity.
    mn::MenuFlowState flow{};
    auto selected = mn::adventure_confirm(4, flow, false);
    CHECK(selected.ok && selected.mode == 0x08);
    CHECK(flow.last_activity == 0x08);
    selected = mn::adventure_confirm(4, flow, true);
    CHECK(selected.ok && selected.mode == 0x06);
    CHECK(flow.last_activity == 0x06);
    flow.settings = 0;
    selected = mn::adventure_confirm(1, flow, false);
    CHECK(selected.ok && selected.mode == 0x0B);
    flow.settings = 1;
    selected = mn::adventure_confirm(1, flow, false);
    CHECK(selected.ok && selected.mode == 0x0C);
    CHECK(!mn::adventure_confirm(5, flow, false).ok);

    // Share follows difficulty for every possible 16-bit persistent word.
    for (std::uint32_t raw = 0; raw <= 0xFFFF; ++raw) {
        const rt::PersistentState persistent{static_cast<std::uint16_t>(raw)};
        const auto share = rt::learning_adventure_mode_for_index(1, persistent, 0, 0);
        CHECK(share == std::optional<rt::ModeId>{
            (raw & rt::PersistentState::DifficultyMask)
                ? rt::ModeId::ShareB : rt::ModeId::ShareA});
    }
    CHECK(rt::funshine_variant_mode(0, 0) == rt::ModeId::FunshineB);
    CHECK(rt::funshine_variant_mode(1, 0) == rt::ModeId::FunshineA);
    CHECK(rt::funshine_variant_mode(0, 1) == rt::ModeId::FunshineA);
    CHECK(rt::funshine_variant_mode(1, 1) == rt::ModeId::FunshineB);
    CHECK(rt::learning_adventure_mode_for_index(4, rt::PersistentState{}, 0, 1) ==
          std::optional<rt::ModeId>{rt::ModeId::FunshineA});
    CHECK(rt::learning_adventure_mode_for_index(5, rt::PersistentState{}, 0, 0) ==
          std::nullopt);

    // One source-backed contract ties each selected character to its objective,
    // saved completion bit, and activity-specific completion interstitial.
    constexpr std::array<rt::LearningAdventureObjectiveKind, 5> objective_kinds{
        rt::LearningAdventureObjectiveKind::MatchingPairs,
        rt::LearningAdventureObjectiveKind::Kites,
        rt::LearningAdventureObjectiveKind::MissingColors,
        rt::LearningAdventureObjectiveKind::RequestedNumber,
        rt::LearningAdventureObjectiveKind::Letters,
    };
    constexpr std::array<std::uint16_t, 5> easy_min{9, 12, 4, 8, 12};
    constexpr std::array<std::uint16_t, 5> easy_max{9, 12, 4, 10, 12};
    constexpr std::array<std::uint16_t, 5> difficult_min{15, 18, 6, 11, 16};
    constexpr std::array<std::uint16_t, 5> difficult_max{15, 18, 6, 20, 16};
    constexpr std::array<std::uint16_t, 5> completion_masks{
        0x0008, 0x0010, 0x0020, 0x0040, 0x0080
    };
    constexpr std::array<std::optional<rt::ModeId>, 5> interstitials{
        rt::ModeId::FriendCompletionInterstitial,
        rt::ModeId::ShareCompletionInterstitial,
        rt::ModeId::TenderheartCompletionInterstitial,
        std::nullopt,
        rt::ModeId::FunshineCompletionInterstitial,
    };
    for (bool difficult : {false, true}) {
        rt::PersistentState persistent{};
        persistent.set_difficult(difficult);
        for (std::uint8_t index = 0; index < 5; ++index) {
            const auto contract = rt::learning_adventure_contract_for_index(
                index, persistent, 0, 0);
            CHECK(contract.has_value());
            CHECK(contract->objective == objective_kinds[index]);
            CHECK(contract->target_min == (difficult ? difficult_min[index] : easy_min[index]));
            CHECK(contract->target_max == (difficult ? difficult_max[index] : easy_max[index]));
            CHECK(contract->completion_mask == completion_masks[index]);
            CHECK(contract->completion_interstitial == interstitials[index]);
            CHECK(contract->mode == static_cast<rt::ModeId>(
                index == 0 ? 0x0A : index == 1 ? (difficult ? 0x0C : 0x0B)
                : index == 2 ? 0x0E : index == 3 ? 0x0D : 0x08));
        }
    }
    const auto odd_funshine=rt::learning_adventure_contract_for_index(
        4,rt::PersistentState{},0,1);
    CHECK(odd_funshine&&odd_funshine->mode==rt::ModeId::FunshineA);
    CHECK(rt::learning_adventure_contract_for_index(5,rt::PersistentState{},0,0)==std::nullopt);

    // Completion routing preserves the five one-hot flags and sends the four
    // interstitial activities through their original 0x01..0x04 modes.
    for (std::uint8_t index = 0; index < 5; ++index) {
        const auto activity=static_cast<rt::LearningAdventureActivity>(index);
        const auto ordinary=rt::complete_learning_adventure(rt::PersistentState{},activity);
        CHECK(ordinary.persistent.adventure_complete(
            static_cast<rt::AdventureActivity>(index)));
        CHECK(ordinary.immediate_mode==interstitials[index].value_or(rt::ModeId::PostActivityMenu));
        CHECK(ordinary.post_interstitial_mode==rt::ModeId::PostActivityMenu);
        rt::PersistentState all_but_one{};
        for(std::uint8_t other=0;other<5;++other)if(other!=index)
            all_but_one.set_adventure_complete(static_cast<rt::AdventureActivity>(other));
        const auto final=rt::complete_learning_adventure(all_but_one,activity);
        CHECK(final.persistent.all_adventure_activities_complete());
        CHECK(final.post_interstitial_mode==rt::ModeId::AllAdventureActivitiesComplete);
        CHECK(final.immediate_mode==interstitials[index].value_or(
            rt::ModeId::AllAdventureActivitiesComplete));
    }

    // Exhaust every persisted 16-bit word against all five completion paths.
    // Completion must OR exactly the activity's bit and preserve all other settings.
    for (std::uint32_t raw = 0; raw <= 0xFFFF; ++raw) {
        for (std::uint8_t index = 0; index < 5; ++index) {
            const auto activity = static_cast<rt::LearningAdventureActivity>(index);
            const auto expected_raw = static_cast<std::uint16_t>(raw | completion_masks[index]);
            const auto completion = rt::complete_learning_adventure(
                rt::PersistentState{static_cast<std::uint16_t>(raw)}, activity);
            CHECK(completion.persistent.raw() == expected_raw);
            const auto expected_final = (expected_raw & rt::PersistentState::AdventureCompletionMask)
                == rt::PersistentState::AdventureCompletionMask
                ? rt::ModeId::AllAdventureActivitiesComplete : rt::ModeId::PostActivityMenu;
            CHECK(completion.post_interstitial_mode == expected_final);
            CHECK(completion.immediate_mode == interstitials[index].value_or(expected_final));
        }
    }

    std::cout << "5 selector entries, objective contracts, completion routing, prompt/resource mappings, "
                 "all completion combinations, navigation transitions, Funshine parity, and all "
                 "65,536 persistent words / 327,680 completion transitions passed\\n";
}
