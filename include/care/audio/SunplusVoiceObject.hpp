#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace care::audio {

inline constexpr std::size_t SunplusVoiceHeaderSize = 0x28;
inline constexpr std::array<std::uint8_t, 16> SunplusVoiceSignature{
    'S','u','n','p','l','u','s','T','e','c','h','.','0','2','.',0,
};

struct SunplusVoiceHeader final {
    std::uint32_t sample_rate{};
    std::uint32_t declared_size{};
    std::uint32_t size_words_a{};
    std::uint32_t size_words_b{};
    std::uint32_t field_u3{};
    std::uint32_t field_u4{};

    [[nodiscard]] constexpr bool mirrored_size_valid() const noexcept {
        return size_words_a == size_words_b;
    }

    [[nodiscard]] constexpr std::uint64_t physical_size_bytes() const noexcept {
        return static_cast<std::uint64_t>(size_words_a) * 2U;
    }

    [[nodiscard]] constexpr bool physical_size_can_hold_header() const noexcept {
        return physical_size_bytes() >= SunplusVoiceHeaderSize;
    }
};

[[nodiscard]] constexpr std::uint32_t read_le_u32(
    std::span<const std::uint8_t> bytes,
    std::size_t offset
) noexcept {
    return static_cast<std::uint32_t>(bytes[offset])
        | (static_cast<std::uint32_t>(bytes[offset + 1]) << 8U)
        | (static_cast<std::uint32_t>(bytes[offset + 2]) << 16U)
        | (static_cast<std::uint32_t>(bytes[offset + 3]) << 24U);
}

[[nodiscard]] constexpr bool has_sunplus_voice_signature(
    std::span<const std::uint8_t> bytes
) noexcept {
    if (bytes.size() < SunplusVoiceSignature.size()) {
        return false;
    }
    for (std::size_t i = 0; i < SunplusVoiceSignature.size(); ++i) {
        if (bytes[i] != SunplusVoiceSignature[i]) {
            return false;
        }
    }
    return true;
}

[[nodiscard]] constexpr std::optional<SunplusVoiceHeader>
parse_sunplus_voice_header(std::span<const std::uint8_t> object) noexcept {
    if (object.size() < SunplusVoiceHeaderSize || !has_sunplus_voice_signature(object)) {
        return std::nullopt;
    }

    SunplusVoiceHeader header{
        .sample_rate = read_le_u32(object, 0x10),
        .declared_size = read_le_u32(object, 0x14),
        .size_words_a = read_le_u32(object, 0x18),
        .size_words_b = read_le_u32(object, 0x1C),
        .field_u3 = read_le_u32(object, 0x20),
        .field_u4 = read_le_u32(object, 0x24),
    };

    if (!header.mirrored_size_valid() || !header.physical_size_can_hold_header()) {
        return std::nullopt;
    }
    if (header.physical_size_bytes() > object.size()) {
        return std::nullopt;
    }

    return header;
}

[[nodiscard]] constexpr std::span<const std::uint8_t>
sunplus_voice_payload(
    std::span<const std::uint8_t> object,
    const SunplusVoiceHeader& header
) noexcept {
    const auto end = static_cast<std::size_t>(header.physical_size_bytes());
    return object.subspan(SunplusVoiceHeaderSize, end - SunplusVoiceHeaderSize);
}

} // namespace care::audio
