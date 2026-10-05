#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

#include <care/runtime/Input.hpp>
#include <care/runtime/MenuConfig.hpp>
#include <care/runtime/ModeId.hpp>

namespace care::runtime {

inline constexpr std::uint16_t MenuVerticalStyleBit = 0x0001;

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
