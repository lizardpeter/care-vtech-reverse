#pragma once

#include <array>
#include <cstdint>

namespace care::graphics {

// SunPlus SPG2xx palette words:
//   bit 15    = transparent when set
//   bits 14:10 = red
//   bits  9:5  = green
//   bits  4:0  = blue
//
// This matches the hardware renderer used by V.Smile/SPG24x.
inline constexpr std::uint16_t SpgPaletteTransparentMask = 0x8000;
inline constexpr std::uint16_t SpgPaletteColorMask = 0x7FFF;

struct Rgb8 final {
    std::uint8_t red{};
    std::uint8_t green{};
    std::uint8_t blue{};

    friend constexpr bool operator==(Rgb8, Rgb8) noexcept = default;
};

struct SpgPaletteColor final {
    Rgb8 rgb{};
    bool transparent{};

    friend constexpr bool operator==(SpgPaletteColor, SpgPaletteColor) noexcept = default;
};

[[nodiscard]] constexpr std::uint8_t
expand_5_to_8(std::uint8_t value) noexcept {
    value &= 0x1FU;
    return static_cast<std::uint8_t>((value << 3U) | (value >> 2U));
}

[[nodiscard]] constexpr SpgPaletteColor
decode_spg_palette_word(std::uint16_t word) noexcept {
    return {
        .rgb = {
            .red = expand_5_to_8(static_cast<std::uint8_t>((word >> 10U) & 0x1FU)),
            .green = expand_5_to_8(static_cast<std::uint8_t>((word >> 5U) & 0x1FU)),
            .blue = expand_5_to_8(static_cast<std::uint8_t>(word & 0x1FU)),
        },
        .transparent = (word & SpgPaletteTransparentMask) != 0,
    };
}

[[nodiscard]] constexpr std::uint32_t
rgb888_packed(const Rgb8& color) noexcept {
    return (static_cast<std::uint32_t>(color.red) << 16U)
        | (static_cast<std::uint32_t>(color.green) << 8U)
        | static_cast<std::uint32_t>(color.blue);
}

[[nodiscard]] constexpr std::uint32_t
spg_palette_rgb888(std::uint16_t word) noexcept {
    return rgb888_packed(decode_spg_palette_word(word).rgb);
}

// Build the same 0x8000-entry color conversion domain used by the hardware
// renderer. Transparency is separate because bit 15 is not a color bit.
[[nodiscard]] constexpr std::array<std::uint32_t, 0x8000>
make_spg_rgb555_to_rgb888_table() noexcept {
    std::array<std::uint32_t, 0x8000> table{};
    for (std::uint32_t i = 0; i < table.size(); ++i) {
        table[i] = spg_palette_rgb888(static_cast<std::uint16_t>(i));
    }
    return table;
}

} // namespace care::graphics
