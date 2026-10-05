#pragma once

#include <cstdint>

namespace care::runtime {

enum class ModeId : std::uint16_t {
    StartupTransition = 0x00,

    // Activity-specific Learning Adventure completion/interstitial screens.
    FunshineCompletionInterstitial = 0x01,
    FriendCompletionInterstitial = 0x02,
    ShareCompletionInterstitial = 0x03,
    TenderheartCompletionInterstitial = 0x04,

    LearningAdventureSelector = 0x05,
    FunshineA = 0x06,
    FunshineInternal07 = 0x07,
    FunshineB = 0x08,
    FunshineInternal09 = 0x09,
    FriendMatching = 0x0A,
    ShareA = 0x0B,
    ShareB = 0x0C,
    BedtimeNumbers = 0x0D,
    TenderheartColors = 0x0E,
    AdventureDifficulty = 0x0F,
    NewGameContinue = 0x10,
    AdventurePlayerCount = 0x11,

    AlphabetAdventure = 0x12,
    ColorChampion = 0x13,
    ShapeSorterA = 0x14,
    ShapeSorterB = 0x15,
    ShapeSorterC = 0x16,
    ShapeSorterD = 0x17,
    NumberMatchingA = 0x18,
    NumberMatchingB = 0x19,
    LearningZoneDifficulty = 0x1A,
    LearningZoneSelector = 0x1B,
    LearningZonePlayerCount = 0x1C,

    MainMenu = 0x1D,
    PostActivityMenu = 0x1E,
    NewGameTransition = 0x1F,
    MusicOptions = 0x20,

    RatingCategory2 = 0x21,
    RatingCategory0 = 0x22,
    RatingCategory1 = 0x23,
    AllAdventureActivitiesComplete = 0x24,
    HiddenAudioTest = 0x25,
    RatingCategory3 = 0x26,
};

[[nodiscard]] constexpr std::uint16_t to_underlying(ModeId value) noexcept {
    return static_cast<std::uint16_t>(value);
}

enum class RatingCategory : std::uint8_t {
    Category0 = 0,
    Category1 = 1,
    Category2 = 2,
    Category3 = 3,
};

[[nodiscard]] constexpr ModeId rating_mode(RatingCategory category) noexcept {
    switch (category) {
    case RatingCategory::Category0: return ModeId::RatingCategory0;
    case RatingCategory::Category1: return ModeId::RatingCategory1;
    case RatingCategory::Category2: return ModeId::RatingCategory2;
    case RatingCategory::Category3: return ModeId::RatingCategory3;
    }
    return ModeId::RatingCategory3;
}

[[nodiscard]] constexpr ModeId rating_mode(std::uint8_t category) noexcept {
    switch (category) {
    case 0: return ModeId::RatingCategory0;
    case 1: return ModeId::RatingCategory1;
    case 2: return ModeId::RatingCategory2;
    default: return ModeId::RatingCategory3;
    }
}

} // namespace care::runtime
