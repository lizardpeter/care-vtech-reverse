#pragma once

#include <array>
#include <cstdint>

namespace care::audio {

// Verified against all 27 pointer-delimited retail streams.
inline constexpr std::uint32_t SunMidiRetailNoteCount = 7'979;
inline constexpr std::uint32_t SunMidiRetailDurationCount = 3'053;
inline constexpr std::uint32_t SunMidiRetailProgramChangeCount = 144;
inline constexpr std::uint32_t SunMidiRetailTempoCount = 27;
inline constexpr std::uint32_t SunMidiRetailEndCount = 27;
inline constexpr std::uint32_t SunMidiRetailPitchOrExtendedCount = 0;
inline constexpr std::uint32_t SunMidiRetailUnknownWordCount = 0;

inline constexpr std::array<std::uint8_t, 7> SunMidiObservedChannels{
    0, 1, 2, 3, 4, 5, 9,
};

inline constexpr std::uint8_t SunMidiProgramMin = 0;
inline constexpr std::uint8_t SunMidiProgramMax = 13;
inline constexpr std::uint8_t SunMidiDistinctProgramCount = 14;

inline constexpr std::uint8_t SunMidiNoteMin = 0;
inline constexpr std::uint8_t SunMidiNoteMax = 92;
inline constexpr std::uint8_t SunMidiDistinctNoteCount = 83;

inline constexpr std::uint8_t SunMidiVolumeMin = 60;
inline constexpr std::uint8_t SunMidiVolumeMax = 127;
inline constexpr std::uint8_t SunMidiDistinctVolumeCount = 14;

inline constexpr std::uint32_t SunMidiFamily8Notes = 7'956;
inline constexpr std::uint32_t SunMidiFamily9Notes = 23;

inline constexpr std::uint8_t SunMidiTempoHighByte = 0x28;
inline constexpr std::uint8_t SunMidiDistinctTempoWordCount = 17;

} // namespace care::audio
