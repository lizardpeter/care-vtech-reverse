#pragma once

#include <array>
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

struct LearningAdventurePrompt final {
    std::uint16_t event_id{};
    std::array<std::uint16_t, 2> resource_sequence{};
};

// Proven B448 selection-name prompt mapping. The first resource component is
// selection-specific; 0xC0BB is the common second component.
inline constexpr std::array<
    LearningAdventurePrompt,
    LearningAdventureSelectorEntryCount
> LearningAdventurePrompts{{
    {0x2031, {0xC0BC, 0xC0BB}}, // Friend
    {0x202E, {0xC0B8, 0xC0BB}}, // Share
    {0x202D, {0xC0B7, 0xC0BB}}, // Tenderheart
    {0x2030, {0xC0BA, 0xC0BB}}, // Bedtime
    {0x202F, {0xC0B9, 0xC0BB}}, // Funshine
}};

[[nodiscard]] constexpr std::optional<LearningAdventurePrompt>
learning_adventure_prompt_for_index(std::uint8_t index) noexcept {
    if (index >= LearningAdventurePrompts.size()) {
        return std::nullopt;
    }
    return LearningAdventurePrompts[index];
}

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

// The selector condition for Share is exactly the saved difficulty bit.
// Which polarity selects 0x0B vs 0x0C is intentionally left unresolved here.
[[nodiscard]] constexpr bool
share_variant_selector_bit(const PersistentState& persistent) noexcept {
    return persistent.difficult();
}

// Funshine uses platform status derived from the sum of I/O words
// 0x3D2C + 0x3D2D. The recovered branch is parity/status based, but the
// 0x06/0x08 polarity is intentionally not guessed.
[[nodiscard]] constexpr bool
funshine_variant_selector_parity(
    std::uint16_t io_3d2c,
    std::uint16_t io_3d2d
) noexcept {
    return ((static_cast<std::uint32_t>(io_3d2c)
        + static_cast<std::uint32_t>(io_3d2d)) & 1U) != 0;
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
