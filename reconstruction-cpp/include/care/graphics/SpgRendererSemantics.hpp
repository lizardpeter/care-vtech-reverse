#pragma once

#include <array>
#include <cstdint>

#include <care/graphics/Rgb555.hpp>
#include <care/graphics/Spg2xxPpu.hpp>

namespace care::graphics {

// SPG2xx register 0x282A low two bits select these hardware blend weights.
// Values are expressed on the renderer's 0x20 = 100% scale.
inline constexpr std::array<std::uint8_t, 4> SpgBlendWeights{
    0x08, // 25%
    0x10, // 50%
    0x18, // 75%
    0x20, // 100%
};

[[nodiscard]] constexpr std::uint8_t
spg_blend_weight(std::uint16_t blend_register) noexcept {
    return SpgBlendWeights[blend_register & 0x0003U];
}

[[nodiscard]] constexpr std::uint8_t
mix_spg_5bit_channel(
    std::uint8_t bottom,
    std::uint8_t top,
    std::uint8_t alpha
) noexcept {
    return static_cast<std::uint8_t>(
        ((0x20U - alpha) * (bottom & 0x1FU)
            + alpha * (top & 0x1FU)) >> 5U
    );
}

[[nodiscard]] constexpr std::uint16_t
spg_composite_rgb555(
    std::uint16_t bottom,
    std::uint16_t top,
    bool blend,
    std::uint16_t blend_register
) noexcept {
    // A transparent source pixel leaves the existing line buffer untouched.
    if ((top & SpgPaletteTransparentMask) != 0) {
        return bottom;
    }

    // Hardware blending only combines two opaque pixels. If the destination
    // is transparent, the source replaces it even when blending is enabled.
    if (!blend || (bottom & SpgPaletteTransparentMask) != 0) {
        return static_cast<std::uint16_t>(top & SpgPaletteColorMask);
    }

    const auto alpha = spg_blend_weight(blend_register);
    const auto red = mix_spg_5bit_channel(
        static_cast<std::uint8_t>((bottom >> 10U) & 0x1FU),
        static_cast<std::uint8_t>((top >> 10U) & 0x1FU),
        alpha
    );
    const auto green = mix_spg_5bit_channel(
        static_cast<std::uint8_t>((bottom >> 5U) & 0x1FU),
        static_cast<std::uint8_t>((top >> 5U) & 0x1FU),
        alpha
    );
    const auto blue = mix_spg_5bit_channel(
        static_cast<std::uint8_t>(bottom & 0x1FU),
        static_cast<std::uint8_t>(top & 0x1FU),
        alpha
    );

    return static_cast<std::uint16_t>(
        (static_cast<std::uint16_t>(red) << 10U)
        | (static_cast<std::uint16_t>(green) << 5U)
        | blue
    );
}

[[nodiscard]] constexpr std::uint16_t
spg_palette_index(
    std::uint16_t attributes,
    std::uint8_t indexed_pixel
) noexcept {
    const auto bits = page_bits_per_pixel(attributes);
    const auto pixel_mask = static_cast<std::uint16_t>((1U << bits) - 1U);
    return static_cast<std::uint16_t>(
        palette_base_index(attributes)
        + (static_cast<std::uint16_t>(indexed_pixel) & pixel_mask)
    );
}

[[nodiscard]] constexpr std::uint16_t
spg_words_per_tile(
    std::uint16_t attributes
) noexcept {
    const auto width = tile_width_pixels(attributes);
    const auto height = tile_height_pixels(attributes);
    const auto bpp = page_bits_per_pixel(attributes);
    return static_cast<std::uint16_t>(
        (static_cast<std::uint32_t>(width) * height * bpp) / 16U
    );
}

} // namespace care::graphics
