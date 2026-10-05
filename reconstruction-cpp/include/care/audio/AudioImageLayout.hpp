#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include <care/audio/AudioIds.hpp>

namespace care::audio {

inline constexpr std::size_t SequenceVoicePointerTableLowOffset = 0x1012B6;
inline constexpr std::uint32_t HighLogicalByteBase = 0x400000;
inline constexpr std::uint32_t HighLogicalWordBase = HighLogicalByteBase / 2U;

struct SequenceVoicePointerTable final {
    std::array<std::uint32_t, SequenceVoicePointerCount> word_addresses{};

    [[nodiscard]] constexpr bool monotonic() const noexcept {
        return std::is_sorted(word_addresses.begin(), word_addresses.end());
    }
};

[[nodiscard]] constexpr std::uint32_t read_le_u32_at(
    std::span<const std::uint8_t> bytes,
    std::size_t offset
) noexcept {
    return static_cast<std::uint32_t>(bytes[offset])
        | (static_cast<std::uint32_t>(bytes[offset + 1]) << 8U)
        | (static_cast<std::uint32_t>(bytes[offset + 2]) << 16U)
        | (static_cast<std::uint32_t>(bytes[offset + 3]) << 24U);
}

[[nodiscard]] constexpr std::optional<SequenceVoicePointerTable>
parse_sequence_voice_pointer_table(
    std::span<const std::uint8_t> low_image,
    std::size_t table_offset = SequenceVoicePointerTableLowOffset
) noexcept {
    constexpr std::size_t bytes_needed = SequenceVoicePointerCount * sizeof(std::uint32_t);
    if (table_offset > low_image.size() || low_image.size() - table_offset < bytes_needed) {
        return std::nullopt;
    }

    SequenceVoicePointerTable table{};
    for (std::size_t i = 0; i < table.word_addresses.size(); ++i) {
        table.word_addresses[i] = read_le_u32_at(low_image, table_offset + i * 4U);
    }

    if (!table.monotonic()) {
        return std::nullopt;
    }
    return table;
}

[[nodiscard]] constexpr std::optional<std::size_t>
high_offset_from_word_address(std::uint32_t word_address) noexcept {
    if (word_address < HighLogicalWordBase) {
        return std::nullopt;
    }
    return static_cast<std::size_t>(word_address - HighLogicalWordBase) * 2U;
}

[[nodiscard]] constexpr std::optional<std::span<const std::uint8_t>>
sequence_bytes(
    std::span<const std::uint8_t> high_image,
    const SequenceVoicePointerTable& table,
    std::uint16_t sequence_index
) noexcept {
    if (!valid_sequence_index(sequence_index)) {
        return std::nullopt;
    }

    const auto start = high_offset_from_word_address(table.word_addresses[sequence_index]);
    const auto end = high_offset_from_word_address(table.word_addresses[sequence_index + 1U]);
    if (!start || !end || *start >= *end || *end > high_image.size()) {
        return std::nullopt;
    }
    return high_image.subspan(*start, *end - *start);
}

[[nodiscard]] constexpr std::optional<std::size_t>
voice_sfx_high_offset(
    const SequenceVoicePointerTable& table,
    std::uint16_t voice_index
) noexcept {
    const auto table_index = voice_sfx_pointer_table_index(voice_index);
    if (!table_index) {
        return std::nullopt;
    }
    return high_offset_from_word_address(table.word_addresses[*table_index]);
}

} // namespace care::audio
