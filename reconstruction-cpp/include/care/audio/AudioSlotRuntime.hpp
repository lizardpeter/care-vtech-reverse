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
inline constexpr std::uint16_t AudioSlotFreeSentinel = 0xFFFF;

struct AudioSlotMetadata final {
    std::uint16_t field_065e{AudioSlotFreeSentinel};
    std::uint16_t field_065f{AudioSlotFreeSentinel};
    std::uint16_t field_0660{AudioSlotFreeSentinel};

    [[nodiscard]] constexpr bool free() const noexcept {
        return field_065e == AudioSlotFreeSentinel
            && field_065f == AudioSlotFreeSentinel
            && field_0660 == AudioSlotFreeSentinel;
    }

    constexpr void clear() noexcept {
        field_065e = AudioSlotFreeSentinel;
        field_065f = AudioSlotFreeSentinel;
        field_0660 = AudioSlotFreeSentinel;
    }
};

struct AudioSlotRuntime final {
    std::array<AudioSlotMetadata, RuntimeAudioSlotCount> slots{};

    [[nodiscard]] constexpr bool valid_index(std::uint16_t index) const noexcept {
        return index < slots.size();
    }

    [[nodiscard]] constexpr std::optional<std::uint16_t>
    first_free_slot() const noexcept {
        for (std::uint16_t i = 0; i < slots.size(); ++i) {
            if (slots[i].free()) {
                return i;
            }
        }
        return std::nullopt;
    }

    constexpr bool force_release(std::uint16_t index) noexcept {
        if (!valid_index(index)) {
            return false;
        }
        slots[index].clear();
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
