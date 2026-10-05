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
inline constexpr std::uint16_t PageEnableMask = 0x0008;
inline constexpr std::uint16_t PagePriorityMask = 0x3000;
inline constexpr std::uint16_t SpriteEnableMask = 0x0001;

inline constexpr std::uint16_t FullPaletteWords = 256;
inline constexpr std::uint16_t PaletteBankWords = 16;
inline constexpr std::uint16_t ScrollRamWords = 256;

[[nodiscard]] constexpr std::uint8_t page_bits_per_pixel(
    std::uint16_t attributes
) noexcept {
    return static_cast<std::uint8_t>(2U * ((attributes & PageBppMask) + 1U));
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
