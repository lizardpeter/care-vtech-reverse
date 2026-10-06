#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include <care/graphics/Rgb555.hpp>
#include <care/graphics/SpgRendererSemantics.hpp>

namespace care::graphics {

inline constexpr std::size_t SpgLineBufferWidth = 320;
inline constexpr std::uint16_t SpgTransparentPixel = SpgPaletteTransparentMask;
inline constexpr std::uint16_t SpgDrawCoordinateMask = 0x01FF;

using SpgLineBuffer = std::array<std::uint16_t, SpgLineBufferWidth>;

[[nodiscard]] constexpr SpgLineBuffer
new_spg_line_buffer() noexcept {
    SpgLineBuffer line{};
    line.fill(SpgTransparentPixel);
    return line;
}

// Draw one already-resolved RGB555 row using the same 9-bit horizontal
// wrapping rule used by SPG2xx page and sprite tile strips. Positions that
// wrap into the hidden 320..511 region are clipped rather than folded into the
// visible 0..319 framebuffer.
constexpr void composite_spg_row(
    SpgLineBuffer& line,
    std::span<const std::uint16_t> source_rgb555,
    std::int32_t draw_x,
    bool flip_x,
    bool blend,
    std::uint16_t blend_register
) noexcept {
    const auto width = source_rgb555.size();

    for (std::size_t output_x = 0; output_x < width; ++output_x) {
        const auto source_x = flip_x
            ? (width - 1U - output_x)
            : output_x;

        const auto wrapped = static_cast<std::uint16_t>(
            (draw_x + static_cast<std::int32_t>(output_x))
            & SpgDrawCoordinateMask
        );
        if (wrapped >= line.size()) {
            continue;
        }

        line[wrapped] = spg_composite_rgb555(
            line[wrapped],
            source_rgb555[source_x],
            blend,
            blend_register
        );
    }
}

[[nodiscard]] constexpr std::size_t
spg_tile_row_index(
    std::size_t logical_row,
    std::size_t tile_height,
    bool flip_y
) noexcept {
    return flip_y
        ? (logical_row ^ (tile_height - 1U))
        : logical_row;
}

} // namespace care::graphics
