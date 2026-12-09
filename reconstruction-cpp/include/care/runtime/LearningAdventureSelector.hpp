#pragma once

#include <array>
#include <cstddef>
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

// The six literal prompt IDs of the 025816 jump table at near ROM 0xBE9A, in
// arm order. Arms 0..4 are the five selectable entries above; arm 5 (0x2032)
// is present in the ROM but no selector index reaches it.
inline constexpr std::array<std::uint16_t, 6> LearningAdventurePromptDispatch025816{
    0x2031, 0x202E, 0x202D, 0x2030, 0x202F, 0x2032,
};

static_assert([] {
    for (std::size_t i = 0; i < LearningAdventurePrompts.size(); ++i) {
        if (LearningAdventurePrompts[i].event_id != LearningAdventurePromptDispatch025816[i]) {
            return false;
        }
    }
    return true;
}(), "B448 prompts must match the selectable 025816 dispatch arms");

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

// B448::OK at 0x257A3 proves the complete Share polarity:
// difficulty bit clear -> 0x0B; difficulty bit set -> 0x0C.
[[nodiscard]] constexpr bool
share_variant_selector_bit(const PersistentState& persistent) noexcept {
    return persistent.difficult();
}

[[nodiscard]] constexpr ModeId
share_variant_mode(const PersistentState& persistent) noexcept {
    return persistent.difficult()
        ? ModeId::ShareB
        : ModeId::ShareA;
}

// B448::OK also proves the Funshine polarity from the platform-status sum:
// even parity -> mode 0x08; odd parity -> mode 0x06.
[[nodiscard]] constexpr bool
funshine_variant_selector_parity(
    std::uint16_t io_3d2c,
    std::uint16_t io_3d2d
) noexcept {
    return ((static_cast<std::uint32_t>(io_3d2c)
        + static_cast<std::uint32_t>(io_3d2d)) & 1U) != 0;
}

[[nodiscard]] constexpr ModeId
funshine_variant_mode(
    std::uint16_t io_3d2c,
    std::uint16_t io_3d2d
) noexcept {
    return funshine_variant_selector_parity(io_3d2c, io_3d2d)
        ? ModeId::FunshineA
        : ModeId::FunshineB;
}

[[nodiscard]] constexpr std::uint8_t
learning_adventure_next_index(std::uint8_t index, std::uint16_t direction_bits) noexcept {
    if (index >= LearningAdventureSelectorEntryCount) {
        return index;
    }
    switch (direction_bits) {
    case 0x0001: return index ? static_cast<std::uint8_t>(index - 1U) : 4U;
    case 0x0002: return index == 4U ? 0U : static_cast<std::uint8_t>(index + 1U);
    case 0x0010:
        return index >= 3U ? static_cast<std::uint8_t>(index - 3U) : index;
    case 0x0020:
        return index <= 2U
            ? static_cast<std::uint8_t>(index + 3U > 4U ? 4U : index + 3U)
            : index;
    default: return index;
    }
}

[[nodiscard]] constexpr std::optional<ModeId>
learning_adventure_mode_for_index(
    std::uint8_t index,
    const PersistentState& persistent,
    std::uint16_t io_3d2c,
    std::uint16_t io_3d2d
) noexcept {
    const auto activity = learning_adventure_activity_for_index(index);
    if (!activity) {
        return std::nullopt;
    }
    switch (*activity) {
    case LearningAdventureActivity::Friend:
        return ModeId::FriendMatching;
    case LearningAdventureActivity::Share:
        return share_variant_mode(persistent);
    case LearningAdventureActivity::Tenderheart:
        return ModeId::TenderheartColors;
    case LearningAdventureActivity::Bedtime:
        return ModeId::BedtimeNumbers;
    case LearningAdventureActivity::Funshine:
        return funshine_variant_mode(io_3d2c, io_3d2d);
    }
    return std::nullopt;
}

struct LearningAdventureSelectorState final {
    std::uint8_t selected_index{};

    [[nodiscard]] constexpr bool valid() const noexcept {
        return selected_index < LearningAdventureSelectorEntryCount;
    }

    [[nodiscard]] constexpr bool move(std::uint16_t direction_bits) noexcept {
        if (!valid()) {
            return false;
        }
        selected_index = learning_adventure_next_index(selected_index, direction_bits);
        return true;
    }

    [[nodiscard]] constexpr std::optional<LearningAdventurePrompt>
    prompt() const noexcept {
        return learning_adventure_prompt_for_index(selected_index);
    }

    [[nodiscard]] constexpr std::optional<ModeId>
    selected_mode(
        const PersistentState& persistent,
        std::uint16_t io_3d2c,
        std::uint16_t io_3d2d
    ) const noexcept {
        return learning_adventure_mode_for_index(
            selected_index, persistent, io_3d2c, io_3d2d
        );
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
