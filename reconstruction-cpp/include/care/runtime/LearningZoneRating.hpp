#pragma once

#include <cstdint>

#include <care/runtime/ActivityRules.hpp>
#include <care/runtime/ModeId.hpp>
#include <care/runtime/PersistentState.hpp>

namespace care::runtime {

inline constexpr std::uint32_t LearningZoneRatingMapperWord = 0x295B9;

enum class LearningZoneRatingCode : std::uint16_t {
    Code0 = 0,
    Code1 = 1,
    Code2 = 2,
    Code3 = 3,
};

// Retail 0x295B9:
//   3 -> 0x26
//   2 -> 0x21
//   1 -> 0x23
//   other -> 0x22
[[nodiscard]] constexpr ModeId
learning_zone_rating_mode(std::uint16_t code) noexcept {
    switch (code) {
    case 3: return ModeId::RatingCategory3;
    case 2: return ModeId::RatingCategory0;
    case 1: return ModeId::RatingCategory2;
    default: return ModeId::RatingCategory1;
    }
}

[[nodiscard]] constexpr ModeId
learning_zone_rating_mode(LearningZoneRatingCode code) noexcept {
    return learning_zone_rating_mode(static_cast<std::uint16_t>(code));
}

// Number Matching rating path 0x13F05..0x13F50.
// The player-facing meaning of globals 0x0016/0x0017 remains deliberately
// unnamed; the comparisons and thresholds are exact.
inline constexpr std::uint16_t NumberMatchingRatingMetricP1Word = 0x0016;
inline constexpr std::uint16_t NumberMatchingRatingMetricP2Word = 0x0017;
inline constexpr std::uint32_t NumberMatchingRatingCallWord = 0x13F50;

[[nodiscard]] constexpr LearningZoneRatingCode
number_matching_rating_code(
    bool two_player,
    std::uint16_t player1_metric,
    std::uint16_t player2_metric = 0
) noexcept {
    if (two_player) {
        if (player1_metric < player2_metric) {
            return LearningZoneRatingCode::Code2;
        }
        if (player1_metric == player2_metric) {
            return LearningZoneRatingCode::Code1;
        }
        return LearningZoneRatingCode::Code0;
    }

    if (player1_metric <= 1) {
        return LearningZoneRatingCode::Code2;
    }
    if (player1_metric <= 4) {
        return LearningZoneRatingCode::Code1;
    }
    return LearningZoneRatingCode::Code0;
}

// Shape Sorter rating path 0x22839..0x22884.
inline constexpr std::uint16_t ShapeSorterRatingMetricP1Word = 0x0031;
inline constexpr std::uint16_t ShapeSorterRatingMetricP2Word = 0x003F;
inline constexpr std::uint32_t ShapeSorterRatingCallWord = 0x22884;

[[nodiscard]] constexpr LearningZoneRatingCode
shape_sorter_rating_code(
    bool two_player,
    std::uint16_t player1_metric,
    std::uint16_t player2_metric = 0
) noexcept {
    if (two_player) {
        if (player1_metric < player2_metric) {
            return LearningZoneRatingCode::Code2;
        }
        if (player1_metric == player2_metric) {
            return LearningZoneRatingCode::Code1;
        }
        return LearningZoneRatingCode::Code0;
    }

    if (player1_metric <= 4) {
        return LearningZoneRatingCode::Code2;
    }
    if (player1_metric <= 10) {
        return LearningZoneRatingCode::Code1;
    }
    return LearningZoneRatingCode::Code0;
}

// Alphabet Adventure rating path 0x193A0..0x1942B.
inline constexpr std::uint16_t AlphabetRatingMetricP1Word = 0x008A;
inline constexpr std::uint16_t AlphabetRatingMetricP2Word = 0x008B;
inline constexpr std::uint32_t AlphabetRatingCallWord = 0x1942B;

[[nodiscard]] constexpr LearningZoneRatingCode
alphabet_rating_code(
    Difficulty difficulty,
    bool two_player,
    std::uint16_t player1_metric,
    std::uint16_t player2_metric = 0
) noexcept {
    const auto lower_threshold =
        difficulty == Difficulty::Difficult ? 6U : 4U;
    const auto upper_threshold =
        difficulty == Difficulty::Difficult ? 11U : 7U;

    if (two_player) {
        if (player1_metric <= lower_threshold
            && player2_metric <= lower_threshold) {
            return LearningZoneRatingCode::Code3;
        }
        if (player1_metric > player2_metric) {
            return LearningZoneRatingCode::Code2;
        }
        if (player1_metric == player2_metric) {
            return LearningZoneRatingCode::Code1;
        }
        return LearningZoneRatingCode::Code0;
    }

    if (player1_metric <= lower_threshold) {
        return LearningZoneRatingCode::Code0;
    }
    if (player1_metric <= upper_threshold) {
        return LearningZoneRatingCode::Code1;
    }
    return LearningZoneRatingCode::Code2;
}

// Color Champion completion/rating path 0x18469..0x184E0.
inline constexpr std::uint16_t ColorChampionRatingMetricP1Word = 0x0043;
inline constexpr std::uint16_t ColorChampionRatingMetricP2Word = 0x0044;
inline constexpr std::uint32_t ColorChampionRatingCallWord = 0x184E0;

[[nodiscard]] constexpr LearningZoneRatingCode
color_champion_rating_code(
    Difficulty difficulty,
    bool two_player,
    std::uint16_t player1_metric,
    std::uint16_t player2_metric = 0
) noexcept {
    const auto lower_threshold =
        difficulty == Difficulty::Difficult ? 4U : 2U;
    const auto upper_threshold =
        difficulty == Difficulty::Difficult ? 7U : 4U;
    const auto two_player_joint_threshold =
        difficulty == Difficulty::Difficult ? 3U : 2U;

    if (two_player) {
        if (player1_metric <= two_player_joint_threshold
            && player2_metric <= two_player_joint_threshold) {
            return LearningZoneRatingCode::Code3;
        }
        if (player1_metric < player2_metric) {
            return LearningZoneRatingCode::Code0;
        }
        if (player1_metric == player2_metric) {
            return LearningZoneRatingCode::Code1;
        }
        return LearningZoneRatingCode::Code2;
    }

    if (player1_metric <= lower_threshold) {
        return LearningZoneRatingCode::Code0;
    }
    if (player1_metric <= upper_threshold) {
        return LearningZoneRatingCode::Code1;
    }
    return LearningZoneRatingCode::Code2;
}

} // namespace care::runtime
