#include <care/runtime/RetailMenuFlow.hpp>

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

    std::cout << "5 selector entries, prompt/resource mappings, all completion combinations, "
                 "navigation transitions, Funshine parity, and all 65,536 persistent words passed\n";
}
