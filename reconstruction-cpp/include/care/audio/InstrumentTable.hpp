#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace care::audio {

// Raw LOW byte offsets of the mixed instrument/ToneMaker table.
inline constexpr std::size_t InstrumentTableLowByteStart = 0x101832;
inline constexpr std::size_t InstrumentTableLowByteEndExclusive = 0x1018EE;

inline constexpr std::uint16_t InstrumentFarSegmentMin = 0x0020;
inline constexpr std::uint16_t InstrumentFarSegmentMax = 0x002F;

inline constexpr std::uint16_t InstrumentObjectCount = 35;
inline constexpr std::uint16_t ToneMakerObjectCount = 1;

// Instrument pointers use logical cartridge word addresses into HIGH.
inline constexpr std::uint32_t InstrumentHighLogicalWordBase = 0x200000;

enum class InstrumentTableEntryKind : std::uint8_t {
    FarPointer,
    MetadataWord,
};

struct InstrumentFarPointer final {
    std::size_t low_byte_offset{};
    std::uint16_t segment{};
    std::uint16_t offset_word{};
    std::uint32_t pointer_word{};
    std::size_t high_byte_offset{};
};

struct InstrumentMetadataWord final {
    std::size_t low_byte_offset{};
    std::uint16_t value{};
};

struct InstrumentTableEntry final {
    InstrumentTableEntryKind kind{};
    std::optional<InstrumentFarPointer> pointer{};
    std::optional<InstrumentMetadataWord> metadata{};
};

struct InstrumentTable final {
    std::vector<InstrumentTableEntry> entries{};

    [[nodiscard]] std::size_t pointer_count() const noexcept {
        std::size_t count = 0;
        for (const auto& entry : entries) {
            count += entry.kind == InstrumentTableEntryKind::FarPointer ? 1U : 0U;
        }
        return count;
    }
};

[[nodiscard]] constexpr std::uint16_t read_low_u16(
    std::span<const std::uint8_t> low,
    std::size_t byte_offset
) noexcept {
    return static_cast<std::uint16_t>(
        static_cast<std::uint16_t>(low[byte_offset])
        | (static_cast<std::uint16_t>(low[byte_offset + 1U]) << 8U)
    );
}

[[nodiscard]] constexpr std::optional<std::size_t>
instrument_high_offset(std::uint32_t pointer_word) noexcept {
    if (pointer_word < InstrumentHighLogicalWordBase) {
        return std::nullopt;
    }
    return static_cast<std::size_t>(
        pointer_word - InstrumentHighLogicalWordBase
    ) * 2U;
}

[[nodiscard]] inline std::optional<InstrumentTable>
parse_instrument_table(
    std::span<const std::uint8_t> low,
    std::size_t start = InstrumentTableLowByteStart,
    std::size_t end_exclusive = InstrumentTableLowByteEndExclusive
) {
    if (start > end_exclusive || end_exclusive > low.size()
        || ((end_exclusive - start) & 1U) != 0) {
        return std::nullopt;
    }

    InstrumentTable table{};
    auto offset = start;
    while (offset < end_exclusive) {
        if (offset + 2U > end_exclusive) {
            return std::nullopt;
        }

        const auto first = read_low_u16(low, offset);
        if (first >= InstrumentFarSegmentMin
            && first <= InstrumentFarSegmentMax) {
            if (offset + 4U > end_exclusive) {
                return std::nullopt;
            }

            const auto second = read_low_u16(low, offset + 2U);
            const auto pointer_word =
                (static_cast<std::uint32_t>(first) << 16U) | second;
            const auto high_offset = instrument_high_offset(pointer_word);
            if (!high_offset) {
                return std::nullopt;
            }

            table.entries.push_back({
                .kind = InstrumentTableEntryKind::FarPointer,
                .pointer = InstrumentFarPointer{
                    .low_byte_offset = offset,
                    .segment = first,
                    .offset_word = second,
                    .pointer_word = pointer_word,
                    .high_byte_offset = *high_offset,
                },
                .metadata = std::nullopt,
            });
            offset += 4U;
            continue;
        }

        table.entries.push_back({
            .kind = InstrumentTableEntryKind::MetadataWord,
            .pointer = std::nullopt,
            .metadata = InstrumentMetadataWord{
                .low_byte_offset = offset,
                .value = first,
            },
        });
        offset += 2U;
    }

    return table;
}

} // namespace care::audio
