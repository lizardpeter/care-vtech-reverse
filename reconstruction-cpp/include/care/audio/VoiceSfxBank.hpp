#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include <care/audio/AudioIds.hpp>
#include <care/audio/AudioImageLayout.hpp>
#include <care/audio/SunplusVoiceObject.hpp>

namespace care::audio {

struct VoiceSfxObjectView final {
    std::uint16_t index{};
    std::size_t high_offset{};
    std::size_t high_end{};
    SunplusVoiceHeader header{};
    std::span<const std::uint8_t> payload{};
};

[[nodiscard]] constexpr std::optional<VoiceSfxObjectView>
locate_voice_sfx_object(
    std::span<const std::uint8_t> high_image,
    const SequenceVoicePointerTable& table,
    std::uint16_t voice_index
) noexcept {
    const auto offset = voice_sfx_high_offset(table, voice_index);
    if (!offset || *offset >= high_image.size()) {
        return std::nullopt;
    }

    const auto remaining = high_image.subspan(*offset);
    const auto header = parse_sunplus_voice_header(remaining);
    if (!header || header->sample_rate != VoiceSampleRateHz) {
        return std::nullopt;
    }

    const auto physical_size = static_cast<std::size_t>(header->physical_size_bytes());
    const auto end = *offset + physical_size;
    if (end > high_image.size()) {
        return std::nullopt;
    }

    if (voice_index + 1U < VoiceSfxCount) {
        const auto next = voice_sfx_high_offset(
            table, static_cast<std::uint16_t>(voice_index + 1U)
        );
        if (!next || *next != end) {
            return std::nullopt;
        }
    }

    return VoiceSfxObjectView{
        .index = voice_index,
        .high_offset = *offset,
        .high_end = end,
        .header = *header,
        .payload = sunplus_voice_payload(remaining, *header),
    };
}

// In the verified retail dump all 298 pointer-table entries form one exact
// physical chain and the final object lands exactly on the end of HIGH.
[[nodiscard]] constexpr bool validate_retail_voice_sfx_bank(
    std::span<const std::uint8_t> high_image,
    const SequenceVoicePointerTable& table
) noexcept {
    std::size_t final_end = 0;
    for (std::uint16_t i = 0; i < VoiceSfxCount; ++i) {
        const auto object = locate_voice_sfx_object(high_image, table, i);
        if (!object) {
            return false;
        }
        final_end = object->high_end;
    }
    return final_end == high_image.size();
}

} // namespace care::audio
