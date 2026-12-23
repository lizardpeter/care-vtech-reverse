#pragma once

#include <cstdint>
#include <optional>
#include <span>

#include <care/audio/AudioIds.hpp>
#include <care/audio/AudioImageLayout.hpp>

namespace care::audio {

struct HiddenAudioSequenceView final {
    std::uint16_t test_id{};
    std::uint16_t sequence_index{};
    std::span<const std::uint8_t> bytes{};
};

[[nodiscard]] constexpr std::optional<HiddenAudioSequenceView>
hidden_audio_sequence_from_test_id(
    std::span<const std::uint8_t> high_image,
    const SequenceVoicePointerTable& table,
    std::uint16_t test_id
) noexcept {
    const auto index = sequence_index_from_test_id(test_id);
    if (!index) {
        return std::nullopt;
    }

    const auto bytes = sequence_bytes(high_image, table, *index);
    if (!bytes) {
        return std::nullopt;
    }

    return HiddenAudioSequenceView{
        .test_id = test_id,
        .sequence_index = *index,
        .bytes = *bytes,
    };
}

} // namespace care::audio
