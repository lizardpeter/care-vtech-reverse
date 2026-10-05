#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <variant>
#include <vector>

namespace care::audio {

struct SunMidiProgramChange final {
    std::uint8_t channel{};
    std::uint8_t program{};
};

struct SunMidiPitchOrExtended final {
    std::uint16_t command_word{};
    std::uint16_t argument_word{};
};

struct SunMidiTempo final {
    std::uint16_t raw_word{};
};

struct SunMidiDuration final {
    std::uint8_t value{};
};

struct SunMidiNote final {
    std::uint8_t family{};
    std::uint8_t dt{};
    std::uint8_t channel{};
    std::uint8_t note{};
    std::uint8_t volume{};

    // Upper bytes of the second and third words are structurally present but
    // still intentionally raw until their semantics are recovered.
    std::uint8_t note_word_upper{};
    std::uint8_t volume_word_upper{};
};

struct SunMidiEnd final {};

using SunMidiEvent = std::variant<
    SunMidiProgramChange,
    SunMidiPitchOrExtended,
    SunMidiTempo,
    SunMidiDuration,
    SunMidiNote,
    SunMidiEnd
>;

enum class SunMidiParseError : std::uint8_t {
    None,
    TruncatedWord,
    TruncatedExtendedCommand,
    TruncatedNote,
    UnknownWord,
    MissingEndMarker,
    TrailingBytesAfterEnd,
};

struct SunMidiParseResult final {
    std::vector<SunMidiEvent> events{};
    std::size_t parsed_bytes{};
    SunMidiParseError error{SunMidiParseError::None};

    [[nodiscard]] bool ok() const noexcept {
        return error == SunMidiParseError::None;
    }
};

[[nodiscard]] constexpr std::uint16_t
read_le_u16(std::span<const std::uint8_t> bytes, std::size_t offset) noexcept {
    return static_cast<std::uint16_t>(
        static_cast<std::uint16_t>(bytes[offset])
        | (static_cast<std::uint16_t>(bytes[offset + 1]) << 8U)
    );
}

// Faithful structural parser for the retail SunMidi/SunMidiAr streams.
// It deliberately preserves the still-unresolved fields instead of inventing
// MIDI semantics for them.
[[nodiscard]] inline SunMidiParseResult
parse_sunmidi(std::span<const std::uint8_t> data) {
    SunMidiParseResult result{};
    std::size_t pos = 0;
    bool saw_end = false;

    while (pos < data.size()) {
        if (pos + 2U > data.size()) {
            result.parsed_bytes = pos;
            result.error = SunMidiParseError::TruncatedWord;
            return result;
        }

        const std::uint16_t word = read_le_u16(data, pos);
        const auto hi = static_cast<std::uint8_t>(word >> 8U);
        const auto lo = static_cast<std::uint8_t>(word & 0x00FFU);

        // 0x00PP..0x0FPP: high byte = channel, low byte = program selector.
        if (hi <= 0x0FU) {
            result.events.emplace_back(SunMidiProgramChange{hi, lo});
            pos += 2U;
            continue;
        }

        // 0x10XY YYYY: structurally a two-word command. The retail corpus does
        // not use it, so both words remain raw until semantics are proven.
        if (hi == 0x10U) {
            if (pos + 4U > data.size()) {
                result.parsed_bytes = pos;
                result.error = SunMidiParseError::TruncatedExtendedCommand;
                return result;
            }
            result.events.emplace_back(SunMidiPitchOrExtended{
                word,
                read_le_u16(data, pos + 2U),
            });
            pos += 4U;
            continue;
        }

        if (word == 0x2000U) {
            result.events.emplace_back(SunMidiEnd{});
            pos += 2U;
            saw_end = true;
            break;
        }

        // Tempo family proven structurally as high byte 0x28..0x2F.
        if (hi >= 0x28U && hi <= 0x2FU) {
            result.events.emplace_back(SunMidiTempo{word});
            pos += 2U;
            continue;
        }

        // 0x40DD: duration/hold value.
        if (hi == 0x40U) {
            result.events.emplace_back(SunMidiDuration{lo});
            pos += 2U;
            continue;
        }

        // Note family is three words. The channel is the low nibble of word 1;
        // family is its high nibble; DT is the intervening 8 bits.
        if (hi >= 0x80U) {
            if (pos + 6U > data.size()) {
                result.parsed_bytes = pos;
                result.error = SunMidiParseError::TruncatedNote;
                return result;
            }

            const std::uint16_t word2 = read_le_u16(data, pos + 2U);
            const std::uint16_t word3 = read_le_u16(data, pos + 4U);
            result.events.emplace_back(SunMidiNote{
                .family = static_cast<std::uint8_t>(word >> 12U),
                .dt = static_cast<std::uint8_t>((word >> 4U) & 0x00FFU),
                .channel = static_cast<std::uint8_t>(word & 0x000FU),
                .note = static_cast<std::uint8_t>(word2 & 0x00FFU),
                .volume = static_cast<std::uint8_t>(word3 & 0x00FFU),
                .note_word_upper = static_cast<std::uint8_t>(word2 >> 8U),
                .volume_word_upper = static_cast<std::uint8_t>(word3 >> 8U),
            });
            pos += 6U;
            continue;
        }

        result.parsed_bytes = pos;
        result.error = SunMidiParseError::UnknownWord;
        return result;
    }

    result.parsed_bytes = pos;
    if (!saw_end) {
        result.error = SunMidiParseError::MissingEndMarker;
    } else if (pos != data.size()) {
        result.error = SunMidiParseError::TrailingBytesAfterEnd;
    }
    return result;
}

} // namespace care::audio
