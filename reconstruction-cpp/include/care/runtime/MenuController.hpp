#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

#include <care/runtime/Input.hpp>
#include <care/runtime/MenuConfig.hpp>
#include <care/runtime/ModeId.hpp>
#include <care/runtime/PersistentState.hpp>

namespace care::runtime {

inline constexpr std::uint16_t MenuVerticalStyleBit = 0x0001;

inline constexpr std::uint32_t DifficultyMenuConfirmHandlerWord = 0x18A89;
inline constexpr std::uint32_t PlayerCountMenuConfirmHandlerWord = 0x18ADF;
inline constexpr std::uint32_t MusicMenuConfirmHandlerWord = 0x18AF9;

enum class BitBackedMenuSetting : std::uint8_t {
    Difficulty,
    PlayerCount,
};

struct BitBackedMenuState final {
    BitBackedMenuSetting setting{};
    std::uint8_t selected_index{};

    [[nodiscard]] constexpr bool valid() const noexcept {
        return selected_index <= 1;
    }
};

[[nodiscard]] constexpr BitBackedMenuState
bit_backed_menu_initial_state(
    BitBackedMenuSetting setting,
    const PersistentState& persistent
) noexcept {
    const auto selected = [&]() constexpr -> std::uint8_t {
        switch (setting) {
        case BitBackedMenuSetting::Difficulty:
            return persistent.difficult() ? 1 : 0;
        case BitBackedMenuSetting::PlayerCount:
            return persistent.two_player() ? 1 : 0;
        }
        return 0;
    }();

    return {
        .setting = setting,
        .selected_index = selected,
    };
}

constexpr void apply_bit_backed_menu_selection(
    PersistentState& persistent,
    BitBackedMenuState state
) noexcept {
    const auto enabled = state.selected_index != 0;
    switch (state.setting) {
    case BitBackedMenuSetting::Difficulty:
        persistent.set_difficult(enabled);
        break;
    case BitBackedMenuSetting::PlayerCount:
        persistent.set_two_player(enabled);
        break;
    }
}

struct MenuDirectionMasks final {
    DirectionMask decrement{};
    DirectionMask increment{};
};

[[nodiscard]] constexpr MenuDirectionMasks
menu_direction_masks(std::uint16_t style_state) noexcept {
    if ((style_state & MenuVerticalStyleBit) != 0) {
        return {
            .decrement = DirectionMask::Up,
            .increment = DirectionMask::Down,
        };
    }
    return {
        .decrement = DirectionMask::Left,
        .increment = DirectionMask::Right,
    };
}

// The retail confirm handler uses a remainder helper over the N candidate
// mode IDs. N=1 is deterministic. N=0 is the separately recovered
// mode-specific special-handling path.
[[nodiscard]] inline std::optional<ModeId>
menu_action_target(
    const MenuAction& action,
    std::uint32_t selector_value
) noexcept {
    if (action.kind != MenuActionKind::RuntimeModeTargets
        || action.targets.empty()) {
        return std::nullopt;
    }

    const auto index = static_cast<std::size_t>(
        selector_value % action.targets.size()
    );
    return action.targets[index];
}

[[nodiscard]] constexpr std::optional<ModeId>
menu_exit_target(const MenuConfig& config) noexcept {
    return config.exit_back_target;
}

[[nodiscard]] constexpr std::optional<ModeId>
menu_learning_zone_target(const MenuConfig& config) noexcept {
    return config.learning_zone_target;
}

} // namespace care::runtime
