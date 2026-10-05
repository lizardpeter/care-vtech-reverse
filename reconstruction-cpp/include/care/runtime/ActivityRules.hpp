#pragma once

#include <cstdint>

namespace care::runtime {

enum class Difficulty : std::uint8_t { Easy, Difficult };

struct FriendMatchingRules {
    [[nodiscard]] static constexpr std::uint16_t target_pairs(Difficulty difficulty) noexcept {
        return difficulty == Difficulty::Easy ? 9 : 15;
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
};

struct NumberMatchingRules {
    [[nodiscard]] static constexpr std::uint16_t target_pairs(Difficulty difficulty) noexcept {
        return difficulty == Difficulty::Easy ? 6 : 9;
    }
};

struct ColorChampionRules {
    [[nodiscard]] static constexpr std::uint16_t target_rounds(Difficulty difficulty) noexcept {
        return difficulty == Difficulty::Easy ? 6 : 10;
    }
};

} // namespace care::runtime
