#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include <care/rom/WordView.hpp>
#include <care/runtime/ModeId.hpp>
#include <care/runtime/ModeRegistry.hpp>

namespace care::runtime {

inline constexpr std::uint16_t B4D4MenuDescriptorWord = 0xB4D4;
inline constexpr std::uint16_t NoModeTargetWord = 0xFFFF;
inline constexpr std::size_t MenuHeaderWords = 5;
inline constexpr std::size_t MenuChoiceWords = 6;
inline constexpr std::uint16_t MaxMenuActionTargets = 32;

enum class MenuActionKind : std::uint8_t {
    ModeSpecificSpecialHandling,
    RuntimeModeTargets,
};

struct MenuAction final {
    std::uint32_t pointer_word{};
    MenuActionKind kind{MenuActionKind::ModeSpecificSpecialHandling};
    std::vector<ModeId> targets{};
};

struct MenuChoice final {
    std::array<std::uint16_t, 4> fields{};
    std::uint32_t action_pointer_word{};
    MenuAction action{};
};

struct MenuConfig final {
    std::uint32_t config_word{};
    std::uint16_t style_state{};
    std::uint16_t help_event{};
    std::optional<ModeId> learning_zone_target{};
    std::optional<ModeId> exit_back_target{};
    std::vector<MenuChoice> choices{};
};

[[nodiscard]] constexpr bool valid_mode_word(std::uint16_t value) noexcept {
    return value < ModeCount;
}

[[nodiscard]] constexpr std::optional<ModeId>
optional_mode_target(std::uint16_t value) noexcept {
    if (value == NoModeTargetWord) {
        return std::nullopt;
    }
    if (!valid_mode_word(value)) {
        return std::nullopt;
    }
    return static_cast<ModeId>(value);
}

[[nodiscard]] inline std::optional<MenuAction>
parse_menu_action(
    const rom::WordView& rom,
    std::uint32_t pointer_word
) {
    const auto count_word = rom.word(pointer_word);
    if (!count_word || *count_word > MaxMenuActionTargets) {
        return std::nullopt;
    }

    MenuAction action{
        .pointer_word = pointer_word,
        .kind = *count_word == 0
            ? MenuActionKind::ModeSpecificSpecialHandling
            : MenuActionKind::RuntimeModeTargets,
    };

    if (*count_word == 0) {
        return action;
    }

    action.targets.reserve(*count_word);
    for (std::uint16_t i = 0; i < *count_word; ++i) {
        const auto target = rom.word(pointer_word + 1U + i);
        if (!target || !valid_mode_word(*target)) {
            return std::nullopt;
        }
        action.targets.push_back(static_cast<ModeId>(*target));
    }
    return action;
}

[[nodiscard]] inline std::optional<MenuConfig>
parse_menu_config(
    const rom::WordView& rom,
    std::uint32_t config_word,
    std::size_t max_choices = 32
) {
    std::array<std::uint16_t, MenuHeaderWords> header{};
    for (std::size_t i = 0; i < MenuHeaderWords; ++i) {
        const auto value = rom.word(config_word + static_cast<std::uint32_t>(i));
        if (!value) {
            return std::nullopt;
        }
        header[i] = *value;
    }

    if (header[4] > max_choices) {
        return std::nullopt;
    }

    if (header[2] != NoModeTargetWord && !valid_mode_word(header[2])) {
        return std::nullopt;
    }
    if (header[3] != NoModeTargetWord && !valid_mode_word(header[3])) {
        return std::nullopt;
    }

    MenuConfig config{
        .config_word = config_word,
        .style_state = header[0],
        .help_event = header[1],
        .learning_zone_target = optional_mode_target(header[2]),
        .exit_back_target = optional_mode_target(header[3]),
    };
    config.choices.reserve(header[4]);

    auto choice_word = config_word + static_cast<std::uint32_t>(MenuHeaderWords);
    for (std::uint16_t choice_index = 0; choice_index < header[4]; ++choice_index) {
        std::array<std::uint16_t, MenuChoiceWords> row{};
        for (std::size_t field = 0; field < MenuChoiceWords; ++field) {
            const auto value = rom.word(choice_word + static_cast<std::uint32_t>(field));
            if (!value) {
                return std::nullopt;
            }
            row[field] = *value;
        }

        const auto action_pointer = rom::far_word_address(row[4], row[5]);
        const auto action = parse_menu_action(rom, action_pointer);
        if (!action) {
            return std::nullopt;
        }

        config.choices.push_back({
            .fields = {row[0], row[1], row[2], row[3]},
            .action_pointer_word = action_pointer,
            .action = *action,
        });

        choice_word += static_cast<std::uint32_t>(MenuChoiceWords);
    }

    return config;
}

[[nodiscard]] inline std::optional<MenuConfig>
parse_b4d4_menu_from_spawn(
    const rom::WordView& rom,
    const SpawnRecord& spawn
) {
    if (spawn.descriptor_word != B4D4MenuDescriptorWord) {
        return std::nullopt;
    }
    return parse_menu_config(
        rom,
        rom::far_word_address(spawn.arg0, spawn.arg1)
    );
}

} // namespace care::runtime
