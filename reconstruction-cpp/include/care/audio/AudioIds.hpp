#pragma once

#include <cstdint>
#include <optional>

namespace care::audio {

inline constexpr std::uint16_t SequenceCount = 27;
inline constexpr std::uint16_t VoiceSfxCount = 298;
inline constexpr std::uint16_t SequenceVoicePointerCount = SequenceCount + VoiceSfxCount;
inline constexpr std::uint16_t InstrumentObjectCount = 35;
inline constexpr std::uint16_t ToneMakerObjectCount = 1;
inline constexpr std::uint16_t RuntimeAudioSlotCount = 100;

inline constexpr std::uint32_t VoiceSampleRateHz = 11'025;

inline constexpr std::uint16_t SequenceTestIdFirst = 0x8000;
inline constexpr std::uint16_t SequenceTestIdLast = 0x801A;

[[nodiscard]] constexpr bool valid_sequence_index(std::uint16_t index) noexcept {
    return index < SequenceCount;
}

[[nodiscard]] constexpr bool valid_voice_sfx_index(std::uint16_t index) noexcept {
    return index < VoiceSfxCount;
}

[[nodiscard]] constexpr std::optional<std::uint16_t>
sequence_test_id(std::uint16_t sequence_index) noexcept {
    if (!valid_sequence_index(sequence_index)) {
        return std::nullopt;
    }
    return static_cast<std::uint16_t>(SequenceTestIdFirst + sequence_index);
}

[[nodiscard]] constexpr std::optional<std::uint16_t>
sequence_index_from_test_id(std::uint16_t id) noexcept {
    if (id < SequenceTestIdFirst || id > SequenceTestIdLast) {
        return std::nullopt;
    }
    return static_cast<std::uint16_t>(id - SequenceTestIdFirst);
}

// LOW 0x1012B6 is one contiguous 325-entry table:
//   [0..26]   = sequence pointers
//   [27..324] = all 298 voice/SFX pointers.
[[nodiscard]] constexpr std::optional<std::uint16_t>
sequence_pointer_table_index(std::uint16_t sequence_index) noexcept {
    if (!valid_sequence_index(sequence_index)) {
        return std::nullopt;
    }
    return sequence_index;
}

[[nodiscard]] constexpr std::optional<std::uint16_t>
voice_sfx_pointer_table_index(std::uint16_t voice_index) noexcept {
    if (!valid_voice_sfx_index(voice_index)) {
        return std::nullopt;
    }
    return static_cast<std::uint16_t>(SequenceCount + voice_index);
}

} // namespace care::audio
