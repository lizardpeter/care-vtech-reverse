#pragma once

#include <array>
#include <cstdint>
#include <optional>

#include <care/audio/AudioIds.hpp>
#include <care/runtime/EventId.hpp>

namespace care::audio {

inline constexpr std::uint32_t AudioSlotServiceWord = 0x0F330;
inline constexpr std::uint32_t ForcedAudioSlotReleaseWord = 0x0F525;
inline constexpr std::uint32_t EffectAudioServiceWord = 0x258EA;
inline constexpr std::uint32_t SequenceAudioServiceWord = 0x1C7D1;

inline constexpr std::uint16_t AudioSlotTableRangeFirst = 0x0655;
inline constexpr std::uint16_t AudioSlotTableRangeLast = 0x0661;

inline constexpr std::uint16_t AudioSlotMetadataTable0 = 0x065E;
inline constexpr std::uint16_t AudioSlotMetadataTable1 = 0x065F;
inline constexpr std::uint16_t AudioSlotMetadataTable2 = 0x0660;
inline constexpr std::uint16_t AudioSlotClearedSentinel = 0xFFFF;

struct AudioSlotMetadata final {
    std::uint16_t field_065e{};
    std::uint16_t field_065f{};
    std::uint16_t field_0660{};

    [[nodiscard]] constexpr bool cleared() const noexcept {
        return field_065e == AudioSlotClearedSentinel
            && field_065f == AudioSlotClearedSentinel
            && field_0660 == AudioSlotClearedSentinel;
    }

    constexpr void clear_after_release() noexcept {
        field_065e = AudioSlotClearedSentinel;
        field_065f = AudioSlotClearedSentinel;
        field_0660 = AudioSlotClearedSentinel;
    }
};

struct AudioSlotRuntime final {
    std::array<AudioSlotMetadata, RuntimeAudioSlotCount> slots{};

    [[nodiscard]] constexpr bool valid_index(std::uint16_t index) const noexcept {
        return index < slots.size();
    }

    // Forced-release routine 0xF525 converges on 0x0103 notification and then
    // writes 0xFFFF to these metadata tables. This models that proven final
    // state only; it does not assume how 0xF330 finds/allocates a free slot.
    constexpr bool clear_metadata_after_forced_release(
        std::uint16_t index
    ) noexcept {
        if (!valid_index(index)) {
            return false;
        }
        slots[index].clear_after_release();
        return true;
    }
};

enum class AudioPlaybackBackend : std::uint8_t {
    Sequence,
    Effect,
};

// The proven sequence test namespace maps exactly to the 27 recovered
// SunMidi streams. Other IDs entering the shared slot service route through
// the effect/event audio service.
[[nodiscard]] constexpr std::optional<AudioPlaybackBackend>
known_audio_playback_backend(std::uint16_t id) noexcept {
    if (id >= 0x8000 && id <= 0x801A) {
        return AudioPlaybackBackend::Sequence;
    }
    if ((id >= 0x2000 && id <= 0x218C)
        || (id >= 0xC000 && id <= 0xC01F)) {
        return AudioPlaybackBackend::Effect;
    }
    return std::nullopt;
}

[[nodiscard]] constexpr std::optional<std::uint32_t>
known_audio_playback_service(std::uint16_t id) noexcept {
    const auto backend = known_audio_playback_backend(id);
    if (!backend) {
        return std::nullopt;
    }
    return *backend == AudioPlaybackBackend::Sequence
        ? SequenceAudioServiceWord
        : EffectAudioServiceWord;
}

inline constexpr care::runtime::EventId AudioSlotReleaseEvent =
    care::runtime::EventId::AudioSlotReleased;

} // namespace care::audio
