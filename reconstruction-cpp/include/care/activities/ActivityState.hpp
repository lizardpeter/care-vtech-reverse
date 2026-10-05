#pragma once

#include <cstdint>

#include <care/runtime/ActivityRules.hpp>

namespace care::activities {

struct FriendMatchingState final {
    // Retail globals: current_pair_index = 0x0028, target_pairs = 0x002A.
    std::uint16_t current_pair_index{};
    std::uint16_t target_pairs{};

    [[nodiscard]] static constexpr FriendMatchingState
    for_difficulty(runtime::Difficulty difficulty) noexcept {
        return {0, runtime::FriendMatchingRules::target_pairs(difficulty)};
    }

    [[nodiscard]] constexpr bool complete() const noexcept {
        return current_pair_index == target_pairs;
    }

    enum class ProgressAction : std::uint8_t {
        ContinueBoard,
        CompleteActivity,
    };

    // Retail 0x21A96 compares [0x0028] directly against [0x002A].
    // Equality is the completed/exhausted path; otherwise the current
    // progress index continues to address the active board/object entry.
    [[nodiscard]] constexpr ProgressAction progress_action() const noexcept {
        return complete()
            ? ProgressAction::CompleteActivity
            : ProgressAction::ContinueBoard;
    }
};

struct TenderheartColorState final {
    // Recovered BD91 instance field +1.
    std::uint16_t missing_colors{};

    [[nodiscard]] static constexpr TenderheartColorState
    for_difficulty(runtime::Difficulty difficulty) noexcept {
        return {runtime::TenderheartColorRules::missing_colors(difficulty)};
    }
};

struct BedtimeNumberState final {
    // Retail global 0x0057.
    std::uint16_t requested_number{};

    [[nodiscard]] static constexpr std::uint16_t
    choose_requested_number(runtime::Difficulty difficulty, std::uint16_t random_value) noexcept {
        if (difficulty == runtime::Difficulty::Easy) {
            return static_cast<std::uint16_t>((random_value % 3U) + 8U);
        }
        return static_cast<std::uint16_t>((random_value % 10U) + 11U);
    }
};

struct FunshineLetterState final {
    // Retail global 0x0020.
    std::uint16_t target_letters{};

    [[nodiscard]] static constexpr FunshineLetterState
    for_difficulty(runtime::Difficulty difficulty) noexcept {
        return {runtime::FunshineLetterRules::target_letters(difficulty)};
    }
};

struct AlphabetAdventureState final {
    std::uint16_t target_star_buddies{};
    // Retail globals 0x008A/0x008B on the proven paired-player path.
    std::uint16_t player1_progress{};
    std::uint16_t player2_progress{};

    [[nodiscard]] static constexpr AlphabetAdventureState
    for_difficulty(runtime::Difficulty difficulty) noexcept {
        return {
            runtime::AlphabetAdventureRules::target_star_buddies(difficulty),
            0,
            0,
        };
    }

    [[nodiscard]] static constexpr std::uint8_t
    active_player_progress_slots(bool two_player) noexcept {
        return runtime::AlphabetAdventureRules::player_progress_slots(two_player);
    }
};

struct NumberMatchingState final {
    std::uint16_t target_pairs{};

    [[nodiscard]] static constexpr NumberMatchingState
    for_difficulty(runtime::Difficulty difficulty) noexcept {
        return {runtime::NumberMatchingRules::target_pairs(difficulty)};
    }

    [[nodiscard]] static constexpr std::uint8_t
    player_setup_passes(bool two_player) noexcept {
        return runtime::NumberMatchingRules::player_setup_passes(two_player);
    }
};

struct ColorChampionState final {
    // Retail globals: target_rounds = 0x0033, completed_rounds = 0x0034.
    std::uint16_t target_rounds{};
    std::uint16_t completed_rounds{};

    // Retail player-state globals 0x0043/0x0044. The second slot is used on
    // the proven two-player path.
    std::uint16_t player1_state{};
    std::uint16_t player2_state{};

    // Retail global 0x0045: Easy initializes it to 4, Difficult to 1.
    // Its narrower player-facing meaning remains intentionally unresolved.
    std::uint16_t color_state{};

    [[nodiscard]] static constexpr ColorChampionState
    for_difficulty(runtime::Difficulty difficulty) noexcept {
        return {
            runtime::ColorChampionRules::target_rounds(difficulty),
            0,
            0,
            0,
            runtime::ColorChampionRules::initial_color_state(difficulty),
        };
    }

    [[nodiscard]] static constexpr std::uint8_t
    active_player_state_slots(bool two_player) noexcept {
        return runtime::ColorChampionRules::player_state_slots(two_player);
    }

    [[nodiscard]] constexpr bool complete() const noexcept {
        return completed_rounds == target_rounds;
    }

    enum class ProgressAction : std::uint8_t {
        ContinueActivity,
        CompleteActivity,
    };

    [[nodiscard]] constexpr ProgressAction progress_action() const noexcept {
        return complete()
            ? ProgressAction::CompleteActivity
            : ProgressAction::ContinueActivity;
    }
};

} // namespace care::activities
