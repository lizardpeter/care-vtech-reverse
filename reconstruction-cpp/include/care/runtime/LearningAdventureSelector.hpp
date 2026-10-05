#pragma once

#include <cstdint>
#include <optional>

#include <care/runtime/ActivitySelection.hpp>
#include <care/runtime/ModeId.hpp>
#include <care/runtime/PersistentState.hpp>

namespace care::runtime {

inline constexpr std::uint16_t LearningAdventureSelectorDescriptorWord = 0xB448;
inline constexpr std::uint8_t LearningAdventureSelectorEntryCount = 5;
inline constexpr ModeId LearningAdventureSelectorExitTarget = ModeId::MainMenu;
inline constexpr ModeId LearningAdventureSelectorAbcTarget = ModeId::LearningZoneDifficulty;

[[nodiscard]] constexpr std::optional<LearningAdventureActivity>
learning_adventure_activity_for_index(std::uint8_t index) noexcept {
    if (index >= LearningAdventureSelectorEntryCount) {
        return std::nullopt;
    }
    return static_cast<LearningAdventureActivity>(index);
}

[[nodiscard]] constexpr AdventureActivity
persistent_activity(LearningAdventureActivity activity) noexcept {
    switch (activity) {
    case LearningAdventureActivity::Friend: return AdventureActivity::Friend;
    case LearningAdventureActivity::Share: return AdventureActivity::Share;
    case LearningAdventureActivity::Tenderheart: return AdventureActivity::Tenderheart;
    case LearningAdventureActivity::Bedtime: return AdventureActivity::Bedtime;
    case LearningAdventureActivity::Funshine: return AdventureActivity::Funshine;
    }
    return AdventureActivity::Friend;
}

struct LearningAdventureSelectorState final {
    std::uint8_t selected_index{};

    [[nodiscard]] constexpr bool valid() const noexcept {
        return selected_index < LearningAdventureSelectorEntryCount;
    }

    [[nodiscard]] constexpr std::optional<LearningAdventureActivity>
    selected_activity() const noexcept {
        return learning_adventure_activity_for_index(selected_index);
    }

    [[nodiscard]] constexpr std::optional<ModeFamily>
    selected_mode_family() const noexcept {
        const auto activity = selected_activity();
        if (!activity) {
            return std::nullopt;
        }
        return learning_adventure_mode_family(*activity);
    }

    [[nodiscard]] constexpr bool
    selected_activity_complete(const PersistentState& persistent) const noexcept {
        const auto activity = selected_activity();
        return activity
            && persistent.adventure_complete(persistent_activity(*activity));
    }
};

} // namespace care::runtime
