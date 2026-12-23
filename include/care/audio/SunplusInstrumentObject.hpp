#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <variant>
#include <vector>

#include <care/audio/AudioImageLayout.hpp>

namespace care::audio {

inline constexpr std::size_t SunplusInstrumentHeaderSize = 0x28;
inline constexpr std::array<std::uint8_t, 16> SunplusInstrumentSignature{
    'S','u','n','p','l','u','s',' ','T','e','c','h','.','0','2','.',
};

struct SunplusInstrumentHeader final {
    std::uint32_t sample_rate{};
    std::uint32_t declared_size{};
    std::uint32_t field_u1{};
    std::uint32_t field_u2{};
    std::uint32_t field_u3{};
    std::uint32_t field_u4{};
};

[[nodiscard]] constexpr std::uint32_t
instrument_read_le_u32(
    std::span<const std::uint8_t> bytes,
    std::size_t offset
) noexcept {
    return static_cast<std::uint32_t>(bytes[offset])
        | (static_cast<std::uint32_t>(bytes[offset + 1U]) << 8U)
        | (static_cast<std::uint32_t>(bytes[offset + 2U]) << 16U)
        | (static_cast<std::uint32_t>(bytes[offset + 3U]) << 24U);
}

[[nodiscard]] constexpr bool
has_sunplus_instrument_signature(
    std::span<const std::uint8_t> bytes
) noexcept {
    if (bytes.size() < SunplusInstrumentSignature.size()) {
        return false;
    }
    for (std::size_t i = 0; i < SunplusInstrumentSignature.size(); ++i) {
        if (bytes[i] != SunplusInstrumentSignature[i]) {
            return false;
        }
    }
    return true;
}

[[nodiscard]] constexpr std::optional<SunplusInstrumentHeader>
parse_sunplus_instrument_header(
    std::span<const std::uint8_t> object
) noexcept {
    if (object.size() < SunplusInstrumentHeaderSize
        || !has_sunplus_instrument_signature(object)) {
        return std::nullopt;
    }

    return SunplusInstrumentHeader{
        .sample_rate = instrument_read_le_u32(object, 0x10),
        .declared_size = instrument_read_le_u32(object, 0x14),
        .field_u1 = instrument_read_le_u32(object, 0x18),
        .field_u2 = instrument_read_le_u32(object, 0x1C),
        .field_u3 = instrument_read_le_u32(object, 0x20),
        .field_u4 = instrument_read_le_u32(object, 0x24),
    };
}

// Unlike voice/SFX objects, instrument boundaries are not proven by a common
// u1==u2 physical-size invariant. Do not derive an object end from this header.
inline constexpr std::size_t InstrumentTableLowByteStart = 0x101832;
inline constexpr std::size_t InstrumentTableLowByteEnd = 0x1018EE;
inline constexpr std::uint16_t InstrumentFarSegmentMin = 0x0020;
inline constexpr std::uint16_t InstrumentFarSegmentMax = 0x002F;

struct InstrumentFarPointerEntry final {
    std::size_t low_byte_offset{};
    std::uint16_t segment{};
    std::uint16_t offset_word{};
    std::uint32_t pointer_word{};
    std::optional<std::size_t> high_offset{};
};

struct InstrumentMetadataWord final {
    std::size_t low_byte_offset{};
    std::uint16_t value{};
};

using InstrumentTableEntry = std::variant<
    InstrumentFarPointerEntry,
    InstrumentMetadataWord
>;

[[nodiscard]] constexpr std::uint16_t
instrument_read_le_u16(
    std::span<const std::uint8_t> bytes,
    std::size_t offset
) noexcept {
    return static_cast<std::uint16_t>(
        static_cast<std::uint16_t>(bytes[offset])
        | (static_cast<std::uint16_t>(bytes[offset + 1U]) << 8U)
    );
}

[[nodiscard]] inline std::optional<std::vector<InstrumentTableEntry>>
parse_instrument_pointer_table(
    std::span<const std::uint8_t> low_image,
    std::size_t start = InstrumentTableLowByteStart,
    std::size_t end = InstrumentTableLowByteEnd
) {
    if (start > end || end > low_image.size() || ((end - start) & 1U) != 0) {
        return std::nullopt;
    }

    std::vector<InstrumentTableEntry> entries;
    for (std::size_t offset = start; offset < end;) {
        const auto word = instrument_read_le_u16(low_image, offset);

        if (word >= InstrumentFarSegmentMin && word <= InstrumentFarSegmentMax) {
            if (end - offset < 4U) return std::nullopt;
            const auto offset_word = instrument_read_le_u16(
                low_image,
                offset + 2U
            );
            const auto pointer_word =
                (static_cast<std::uint32_t>(word) << 16U)
                | offset_word;

            entries.emplace_back(InstrumentFarPointerEntry{
                .low_byte_offset = offset,
                .segment = word,
                .offset_word = offset_word,
                .pointer_word = pointer_word,
                .high_offset = high_offset_from_word_address(pointer_word),
            });
            offset += 4U;
            continue;
        }

        entries.emplace_back(InstrumentMetadataWord{
            .low_byte_offset = offset,
            .value = word,
        });
        offset += 2U;
    }

    return entries;
}

} // namespace care::audio
