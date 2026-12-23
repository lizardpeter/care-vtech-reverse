#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include <care/graphics/Spg2xxPpu.hpp>

namespace care::graphics {

inline constexpr std::uint16_t PaletteTransparencyBit = 0x8000;
inline constexpr std::uint16_t VideoIrqMaskBits = 0x0007;
inline constexpr std::uint16_t GraphicsDataSegmentValue = 0x003F;

inline constexpr std::uint16_t PaletteDescriptorOffsetGlobal = 0x0015;
inline constexpr std::uint16_t PaletteDescriptorSegmentGlobal = 0x0016;

inline constexpr std::uint16_t SystemInterfacePaletteOffset = 0xFFC2;
inline constexpr std::uint16_t SystemInterfacePaletteSegment = 0xFFC3;
inline constexpr std::uint16_t SystemInterfaceGraphicsSegment = 0xFFC4;

[[nodiscard]] constexpr std::uint16_t
palette_set_transparency_bit(std::uint16_t value) noexcept {
    return static_cast<std::uint16_t>(value | PaletteTransparencyBit);
}

constexpr void palette_write_entry(
    std::array<std::uint16_t, FullPaletteWords>& palette,
    std::uint8_t index,
    std::uint16_t value
) noexcept {
    palette[index] = value;
}

constexpr void fill_palette(
    std::array<std::uint16_t, FullPaletteWords>& palette,
    std::uint16_t value
) noexcept {
    for (auto& entry : palette) {
        entry = value;
    }
}

constexpr void mark_palette_entry_transparent(
    std::array<std::uint16_t, FullPaletteWords>& palette,
    std::uint8_t index
) noexcept {
    palette[index] = palette_set_transparency_bit(palette[index]);
}

struct VideoIrqDisableResult final {
    std::uint16_t irq_enable{};
    std::uint16_t status_ack{};
};

// Retail 0x25C9F clears bits 0..2 of video IRQ enable and acknowledges all
// three status bits by writing 0x0007.
[[nodiscard]] constexpr VideoIrqDisableResult
disable_and_ack_video_irqs(std::uint16_t current_enable) noexcept {
    return {
        .irq_enable = static_cast<std::uint16_t>(
            current_enable & static_cast<std::uint16_t>(~VideoIrqMaskBits)
        ),
        .status_ack = VideoIrqMaskBits,
    };
}

struct SharedGraphicsSegmentState final {
    std::uint16_t page1_segment{};
    std::uint16_t page2_segment{};
    std::uint16_t sprite_segment{};
};

// Retail 0x1A145 reads one DS=0x3F:[0xFFC4] value and writes that same value
// to all three graphics-segment registers.
[[nodiscard]] constexpr SharedGraphicsSegmentState
shared_graphics_segments(std::uint16_t segment) noexcept {
    return {
        .page1_segment = segment,
        .page2_segment = segment,
        .sprite_segment = segment,
    };
}

} // namespace care::graphics
