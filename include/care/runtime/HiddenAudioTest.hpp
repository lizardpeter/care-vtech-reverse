#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace care::runtime {

inline constexpr std::uint16_t HiddenAudioInputMask = 0x0520;
inline constexpr std::uint16_t HiddenAudioNeutralBase = 0x0500;
inline constexpr std::uint16_t HiddenAudioDownBit = 0x0020;

inline constexpr std::uint16_t HiddenAudioSelectorResourceFirst = 0x046E;
inline constexpr std::uint16_t HiddenAudioSelectorResourceLast = 0x0480;
inline constexpr std::uint8_t HiddenAudioSelectorCount = 19;

[[nodiscard]] constexpr bool
hidden_audio_input_gate(std::uint16_t joystick_word) noexcept {
    return (joystick_word & HiddenAudioInputMask) == HiddenAudioInputMask;
}

[[nodiscard]] constexpr std::optional<std::uint8_t>
hidden_audio_selector_index(std::uint16_t resource_id) noexcept {
    if (resource_id < HiddenAudioSelectorResourceFirst
        || resource_id > HiddenAudioSelectorResourceLast) {
        return std::nullopt;
    }
    return static_cast<std::uint8_t>(resource_id - HiddenAudioSelectorResourceFirst);
}

enum class HiddenAudioTestRow : std::uint8_t {
    MusicSequences = 0,
    Row1 = 1,
    Row2 = 2,
};

struct IdRange final {
    std::uint16_t first{};
    std::uint16_t last{};

    [[nodiscard]] constexpr bool contains(std::uint16_t value) const noexcept {
        return value >= first && value <= last;
    }

    [[nodiscard]] constexpr std::uint16_t count() const noexcept {
        return static_cast<std::uint16_t>(last - first + 1U);
    }
};

// B6E1 constructor 0x2350D initializes these exact inclusive bounds.
// Only row 0 has a fully proven namespace name today.
inline constexpr std::array<IdRange, 3> HiddenAudioTestRanges{{
    {0x8000, 0x801A},
    {0x2000, 0x218C},
    {0xC000, 0xC01F},
}};

[[nodiscard]] constexpr IdRange
hidden_audio_test_range(HiddenAudioTestRow row) noexcept {
    return HiddenAudioTestRanges[static_cast<std::size_t>(row)];
}

[[nodiscard]] constexpr std::optional<std::uint8_t>
hidden_audio_music_sequence_index(std::uint16_t id) noexcept {
    const auto range = hidden_audio_test_range(HiddenAudioTestRow::MusicSequences);
    if (!range.contains(id)) {
        return std::nullopt;
    }
    return static_cast<std::uint8_t>(id - range.first);
}

struct HiddenAudioTestState final {
    HiddenAudioTestRow row{HiddenAudioTestRow::MusicSequences};

    // B6E1 initializes and maintains one independent current ID per row.
    std::array<std::uint16_t, 3> current_ids{
        HiddenAudioTestRanges[0].first,
        HiddenAudioTestRanges[1].first,
        HiddenAudioTestRanges[2].first,
    };

    [[nodiscard]] constexpr std::size_t row_index() const noexcept {
        return static_cast<std::size_t>(row);
    }

    [[nodiscard]] constexpr std::uint16_t selected_id() const noexcept {
        return current_ids[row_index()];
    }

    [[nodiscard]] constexpr bool selection_in_range() const noexcept {
        return hidden_audio_test_range(row).contains(selected_id());
    }

    constexpr void select_row(HiddenAudioTestRow new_row) noexcept {
        row = new_row;
    }

    constexpr void set_selected_id(std::uint16_t id) noexcept {
        if (hidden_audio_test_range(row).contains(id)) {
            current_ids[row_index()] = id;
        }
    }

    constexpr void next_id_wrapped() noexcept {
        const auto range = hidden_audio_test_range(row);
        auto& current = current_ids[row_index()];
        current = current == range.last
            ? range.first
            : static_cast<std::uint16_t>(current + 1U);
    }

    constexpr void previous_id_wrapped() noexcept {
        const auto range = hidden_audio_test_range(row);
        auto& current = current_ids[row_index()];
        current = current == range.first
            ? range.last
            : static_cast<std::uint16_t>(current - 1U);
    }
};

} // namespace care::runtime
