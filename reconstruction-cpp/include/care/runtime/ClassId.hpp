#pragma once

#include <cstdint>

namespace care::runtime {

// Semantic class IDs are added only where role/activity identity is already
// independently established from mode, event, and gameplay behavior.
enum class ClassId : std::uint16_t {
    RootRuntime = 0xBB62,
    MenuNavigationController = 0xB4D4,
    LearningAdventureSelector = 0xB448,
    SharedFeedbackController = 0xB99C,
    HiddenAudioTestController = 0xB6E1,

    FriendMatchingController = 0xB5D3,
    ShareDynamicGameplayObject = 0xB500,
    TenderheartPrimaryController = 0xBD91,
    BedtimeNumbersController = 0xB7B9,
    FunshineLettersController = 0xBAEA,

    AlphabetAdventureController = 0xBD1F,
    NumberMatchingControllerA = 0xBA2C,
    NumberMatchingControllerB = 0xBBC2,
    ShapeSorterFallingObject = 0xBAB8,
    ColorChampionController = 0xB9D8,
    ColorChampionResourceObject = 0xB3A8,
};

[[nodiscard]] constexpr std::uint16_t to_underlying(ClassId value) noexcept {
    return static_cast<std::uint16_t>(value);
}

} // namespace care::runtime
