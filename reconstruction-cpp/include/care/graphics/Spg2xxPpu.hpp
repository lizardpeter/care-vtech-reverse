#pragma once

#include <cstdint>

namespace care::graphics {

enum class PpuRegister : std::uint16_t {
    Page1XScroll = 0x2810,
    Page1YScroll = 0x2811,
    Page1Attributes = 0x2812,
    Page1Control = 0x2813,
    Page1TileAddress = 0x2814,
    Page1AttributeAddress = 0x2815,

    Page2XScroll = 0x2816,
    Page2YScroll = 0x2817,
    Page2Attributes = 0x2818,
    Page2Control = 0x2819,
    Page2TileAddress = 0x281A,
    Page2AttributeAddress = 0x281B,

    Page1Segment = 0x2820,
    Page2Segment = 0x2821,
    SpriteSegment = 0x2822,

    BlendLevelControl = 0x282A,
    FadeEffectControl = 0x2830,
    TvControl1 = 0x283C,
    SpriteControl = 0x2842,

    VideoIrqEnable = 0x2862,
    VideoIrqStatus = 0x2863,

    SpriteDmaSource = 0x2870,
    SpriteDmaDestination = 0x2871,
    SpriteDmaStatusLength = 0x2872,
};

inline constexpr std::uint16_t ScrollRamStart = 0x2900;
inline constexpr std::uint16_t ScrollRamEnd = 0x29FF;
inline constexpr std::uint16_t HorizontalCompressionRamStart = 0x2A00;
inline constexpr std::uint16_t HorizontalCompressionRamEnd = 0x2AFF;
inline constexpr std::uint16_t PaletteRamStart = 0x2B00;
inline constexpr std::uint16_t PaletteRamEnd = 0x2BFF;
inline constexpr std::uint16_t SpriteRamStart = 0x2C00;
inline constexpr std::uint16_t SpriteRamEnd = 0x2FFF;

inline constexpr std::uint16_t PageBppMask = 0x0003;
inline constexpr std::uint16_t FlipXMask = 0x0004;
inline constexpr std::uint16_t FlipYMask = 0x0008;
inline constexpr std::uint16_t TileWidthMask = 0x0030;
inline constexpr std::uint16_t TileHeightMask = 0x00C0;
inline constexpr std::uint16_t PaletteSelectMask = 0x0F00;
inline constexpr std::uint16_t PagePriorityMask = 0x3000;

inline constexpr std::uint16_t PageBitmapModeMask = 0x0001;
inline constexpr std::uint16_t PageRegisterSetMask = 0x0002;
inline constexpr std::uint16_t PageWallpaperMask = 0x0004;
inline constexpr std::uint16_t PageEnableMask = 0x0008;
inline constexpr std::uint16_t PageRowScrollMask = 0x0010;
inline constexpr std::uint16_t PageHorizontalCompressionMask = 0x0020;
inline constexpr std::uint16_t PageVerticalCompressionMask = 0x0040;
inline constexpr std::uint16_t PageHiColorMask = 0x0080;
inline constexpr std::uint16_t PageBlendMask = 0x0100;

inline constexpr std::uint16_t SpriteEnableMask = 0x0001;
inline constexpr std::uint16_t SpriteBlendMask = 0x4000;

inline constexpr std::uint16_t FullPaletteWords = 256;
inline constexpr std::uint16_t PaletteBankWords = 16;
inline constexpr std::uint16_t ScrollRamWords = 256;

[[nodiscard]] constexpr std::uint8_t page_bits_per_pixel(
    std::uint16_t attributes
) noexcept {
    return static_cast<std::uint8_t>(2U * ((attributes & PageBppMask) + 1U));
}

[[nodiscard]] constexpr std::uint16_t
tile_width_pixels(std::uint16_t attributes) noexcept {
    return static_cast<std::uint16_t>(
        8U << ((attributes & TileWidthMask) >> 4U)
    );
}

[[nodiscard]] constexpr std::uint16_t
tile_height_pixels(std::uint16_t attributes) noexcept {
    return static_cast<std::uint16_t>(
        8U << ((attributes & TileHeightMask) >> 6U)
    );
}

[[nodiscard]] constexpr bool flip_x(std::uint16_t attributes) noexcept {
    return (attributes & FlipXMask) != 0;
}

[[nodiscard]] constexpr bool flip_y(std::uint16_t attributes) noexcept {
    return (attributes & FlipYMask) != 0;
}

// SPG2xx forms an initial 16-color-bank-aligned base from attribute bits
// 8..11, then aligns that base down to the active 2^bpp palette span.
// Consequently 6-bpp palettes align to 64 entries and 8-bpp to entry 0.
[[nodiscard]] constexpr std::uint16_t
palette_base_index(std::uint16_t attributes) noexcept {
    const auto bpp = page_bits_per_pixel(attributes);
    const auto span = static_cast<std::uint16_t>(1U << bpp);
    auto base = static_cast<std::uint16_t>(
        (attributes & PaletteSelectMask) >> 4U
    );
    return static_cast<std::uint16_t>(base & static_cast<std::uint16_t>(~(span - 1U)));
}

[[nodiscard]] constexpr bool page_bitmap_mode(std::uint16_t control) noexcept {
    return (control & PageBitmapModeMask) != 0;
}

[[nodiscard]] constexpr bool page_register_set(std::uint16_t control) noexcept {
    return (control & PageRegisterSetMask) != 0;
}

[[nodiscard]] constexpr bool page_wallpaper(std::uint16_t control) noexcept {
    return (control & PageWallpaperMask) != 0;
}

[[nodiscard]] constexpr bool page_row_scroll(std::uint16_t control) noexcept {
    return (control & PageRowScrollMask) != 0;
}

[[nodiscard]] constexpr bool page_horizontal_compression(std::uint16_t control) noexcept {
    return (control & PageHorizontalCompressionMask) != 0;
}

[[nodiscard]] constexpr bool page_vertical_compression(std::uint16_t control) noexcept {
    return (control & PageVerticalCompressionMask) != 0;
}

[[nodiscard]] constexpr bool page_hi_color(std::uint16_t control) noexcept {
    return (control & PageHiColorMask) != 0;
}

[[nodiscard]] constexpr bool page_blending(std::uint16_t control) noexcept {
    return (control & PageBlendMask) != 0;
}

[[nodiscard]] constexpr bool sprite_blending(std::uint16_t attributes) noexcept {
    return (attributes & SpriteBlendMask) != 0;
}

[[nodiscard]] constexpr bool page_enabled(std::uint16_t control) noexcept {
    return (control & PageEnableMask) != 0;
}

[[nodiscard]] constexpr bool sprites_enabled(std::uint16_t control) noexcept {
    return (control & SpriteEnableMask) != 0;
}

[[nodiscard]] constexpr std::uint8_t page_priority(std::uint16_t attributes) noexcept {
    return static_cast<std::uint8_t>((attributes & PagePriorityMask) >> 12U);
}

[[nodiscard]] constexpr std::uint16_t
with_page_priority(std::uint16_t attributes, std::uint8_t priority) noexcept {
    return static_cast<std::uint16_t>(
        (attributes & static_cast<std::uint16_t>(~PagePriorityMask))
        | ((static_cast<std::uint16_t>(priority) & 0x0003U) << 12U)
    );
}

// MAME/SPG2xx renderer semantics: page/sprite segment register * 0x40 gives
// the word-address base for graphics data.
[[nodiscard]] constexpr std::uint32_t
graphics_segment_word_base(std::uint16_t segment) noexcept {
    return static_cast<std::uint32_t>(segment) * 0x40U;
}

} // namespace care::graphics
