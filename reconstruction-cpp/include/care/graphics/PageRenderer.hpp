#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include <care/graphics/SceneAttributes.hpp>
#include <care/graphics/Spg2xxPpu.hpp>

namespace care::graphics {

inline constexpr std::uint16_t SpgPageLogicalWidth = 512;
inline constexpr std::uint16_t SpgPageLogicalHeight = 256;
inline constexpr std::uint16_t SpgVisibleWidth = 320;

[[nodiscard]] constexpr std::uint16_t
spg_tile_row_words(std::uint16_t attributes) noexcept {
    return static_cast<std::uint16_t>(
        (static_cast<std::uint32_t>(page_bits_per_pixel(attributes))
            * tile_width_pixels(attributes)) / 16U
    );
}

struct SpgTileGraphicsAddress final {
    std::uint32_t word_address{};
    std::uint32_t byte_offset{};
    std::uint16_t row_words{};
    std::uint16_t words_per_tile{};
    std::uint16_t source_row{};
};

[[nodiscard]] constexpr SpgTileGraphicsAddress
spg_tile_graphics_address(
    std::uint16_t segment,
    std::uint16_t tile,
    std::uint16_t logical_tile_row,
    std::uint16_t attributes,
    bool flip_vertical
) noexcept {
    const auto height = tile_height_pixels(attributes);
    const auto row_words = spg_tile_row_words(attributes);
    const auto words_per_tile = static_cast<std::uint16_t>(
        row_words * height
    );
    const auto source_row = static_cast<std::uint16_t>(
        flip_vertical
            ? (logical_tile_row ^ (height - 1U))
            : logical_tile_row
    );
    const auto address =
        graphics_segment_word_base(segment)
        + static_cast<std::uint32_t>(words_per_tile) * tile
        + static_cast<std::uint32_t>(row_words) * source_row;

    return {
        .word_address = address,
        .byte_offset = address * 2U,
        .row_words = row_words,
        .words_per_tile = words_per_tile,
        .source_row = source_row,
    };
}

struct SpgPageTileLookup final {
    std::uint16_t logical_scanline{};
    std::uint16_t bitmap_y{};
    std::uint16_t tile_row{};
    std::uint16_t tile_scanline{};

    std::int32_t effective_x_scroll{};
    std::uint16_t tile_column{};
    std::uint16_t tile_address{};
    std::uint16_t tilemap_word_offset{};
    std::uint16_t attribute_word_offset{};
    bool attribute_high_byte{};
    std::int32_t draw_x{};
};

[[nodiscard]] constexpr SpgPageTileLookup
spg_page_tile_lookup(
    std::uint16_t logical_scanline,
    std::uint16_t screen_tile_slot,
    std::uint16_t x_scroll,
    std::uint16_t y_scroll,
    std::uint16_t attributes,
    std::uint16_t control,
    std::int16_t row_scroll_value = 0
) noexcept {
    const auto tile_width = tile_width_pixels(attributes);
    const auto tile_height = tile_height_pixels(attributes);
    const auto tile_count_x = static_cast<std::uint16_t>(
        SpgPageLogicalWidth / tile_width
    );

    const auto bitmap_y = static_cast<std::uint16_t>(
        (logical_scanline + y_scroll) & 0x00FFU
    );
    const auto tile_row = static_cast<std::uint16_t>(
        bitmap_y / tile_height
    );
    const auto tile_scanline = static_cast<std::uint16_t>(
        bitmap_y % tile_height
    );

    std::int32_t effective_x_scroll = x_scroll;
    if (page_row_scroll(control)) {
        effective_x_scroll += row_scroll_value;
    }

    const auto tile_width_shift = static_cast<std::uint8_t>(
        ((attributes & TileWidthMask) >> 4U) + 3U
    );
    const auto upper_scroll_tiles = static_cast<std::int32_t>(
        effective_x_scroll >> tile_width_shift
    );
    const auto tile_column = static_cast<std::uint16_t>(
        (static_cast<std::int32_t>(screen_tile_slot) + upper_scroll_tiles)
        & (tile_count_x - 1U)
    );
    const auto tile_address = static_cast<std::uint16_t>(
        tile_column + tile_count_x * tile_row
    );

    const auto wallpaper = (control & PageWallpaperMask) != 0;
    const auto tilemap_word_offset = static_cast<std::uint16_t>(
        wallpaper ? 0U : tile_address
    );
    const auto attribute_word_offset = static_cast<std::uint16_t>(
        wallpaper ? 0U : tile_address / 2U
    );

    const auto draw_x = static_cast<std::int32_t>(
        screen_tile_slot * tile_width
    ) - (
        effective_x_scroll
        & static_cast<std::int32_t>(tile_width - 1U)
    );

    return {
        .logical_scanline = logical_scanline,
        .bitmap_y = bitmap_y,
        .tile_row = tile_row,
        .tile_scanline = tile_scanline,
        .effective_x_scroll = effective_x_scroll,
        .tile_column = tile_column,
        .tile_address = tile_address,
        .tilemap_word_offset = tilemap_word_offset,
        .attribute_word_offset = attribute_word_offset,
        .attribute_high_byte = (tile_column & 1U) != 0,
        .draw_x = draw_x,
    };
}

enum class SpgRenderLayer : std::uint8_t {
    Page1,
    Page2,
    Sprites,
};

struct SpgRenderStep final {
    std::uint8_t priority{};
    SpgRenderLayer layer{};

    friend constexpr bool operator==(SpgRenderStep, SpgRenderStep) noexcept = default;
};

[[nodiscard]] constexpr std::array<SpgRenderStep, 12>
spg_scanline_render_order() noexcept {
    std::array<SpgRenderStep, 12> order{};
    std::size_t out = 0;
    for (std::uint8_t priority = 0; priority < 4; ++priority) {
        order[out++] = {priority, SpgRenderLayer::Page1};
        order[out++] = {priority, SpgRenderLayer::Page2};
        order[out++] = {priority, SpgRenderLayer::Sprites};
    }
    return order;
}

} // namespace care::graphics
