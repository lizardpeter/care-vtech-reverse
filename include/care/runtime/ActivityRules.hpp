#pragma once

#include <cstdint>

namespace care::runtime {

enum class Difficulty : std::uint8_t { Easy, Difficult };

struct FriendMatchingRules {
    [[nodiscard]] static constexpr std::uint16_t target_pairs(Difficulty difficulty) noexcept {
        return difficulty == Difficulty::Easy ? 9 : 15;
    }
};

struct ShareBearRules {
    [[nodiscard]] static constexpr std::uint16_t target_kites(Difficulty difficulty) noexcept {
        return difficulty == Difficulty::Easy ? 12 : 18;
    }
};

struct TenderheartColorRules {
    [[nodiscard]] static constexpr std::uint16_t missing_colors(Difficulty difficulty) noexcept {
        return difficulty == Difficulty::Easy ? 4 : 6;
    }
};

struct BedtimeNumberRules {
    static constexpr std::uint16_t EasyMin = 8;
    static constexpr std::uint16_t EasyMax = 10;
    static constexpr std::uint16_t DifficultMin = 11;
    static constexpr std::uint16_t DifficultMax = 20;
};

struct FunshineLetterRules {
    [[nodiscard]] static constexpr std::uint16_t target_letters(Difficulty difficulty) noexcept {
        return difficulty == Difficulty::Easy ? 12 : 16;
    }
};

struct AlphabetAdventureRules {
    [[nodiscard]] static constexpr std::uint16_t target_star_buddies(Difficulty difficulty) noexcept {
        return difficulty == Difficulty::Easy ? 10 : 15;
    }

    [[nodiscard]] static constexpr std::uint8_t player_progress_slots(bool two_player) noexcept {
        return two_player ? 2 : 1;
    }
};

struct NumberMatchingRules {
    [[nodiscard]] static constexpr std::uint16_t target_pairs(Difficulty difficulty) noexcept {
        return difficulty == Difficulty::Easy ? 6 : 9;
    }

    // Retail initializer 0x25316 always calls 0x2536E once, then repeats it
    // for player two when persistent-state bit 0x0002 is set.
    [[nodiscard]] static constexpr std::uint8_t player_setup_passes(bool two_player) noexcept {
        return two_player ? 2 : 1;
    }
};

struct ColorChampionRules {
    [[nodiscard]] static constexpr std::uint16_t target_rounds(Difficulty difficulty) noexcept {
        return difficulty == Difficulty::Easy ? 6 : 10;
    }

    [[nodiscard]] static constexpr std::uint16_t initial_color_state(Difficulty difficulty) noexcept {
        return difficulty == Difficulty::Easy ? 4 : 1;
    }

    [[nodiscard]] static constexpr std::uint8_t player_state_slots(bool two_player) noexcept {
        return two_player ? 2 : 1;
    }
};

} // namespace care::runtime
