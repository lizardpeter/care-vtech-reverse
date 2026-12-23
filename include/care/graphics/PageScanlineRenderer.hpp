#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include <care/graphics/IndexedRenderer.hpp>
#include <care/graphics/PageRenderer.hpp>
#include <care/graphics/ScanlineComposer.hpp>
#include <care/graphics/SceneAttributes.hpp>
#include <care/graphics/Spg2xxPpu.hpp>

namespace care::graphics {

struct SpgPageRuntimeState final {
    std::uint16_t x_scroll{};
    std::uint16_t y_scroll{};
    std::uint16_t attributes{};
    std::uint16_t control{};
    std::uint16_t graphics_segment{};
    std::uint16_t blend_register{};
};

enum class SpgPageRenderError : std::uint8_t {
    None,
    UnsupportedBitmapMode,
    UnsupportedHorizontalCompression,
    UnsupportedVerticalCompression,
    UnsupportedHiColor,
    TilemapOutsideRange,
    AttributeMapOutsideRange,
    GraphicsOutsideRange,
    PaletteDecodeFailed,
};

struct SpgPageRenderResult final {
    std::size_t tiles_considered{};
    std::size_t tiles_matching_priority{};
    std::size_t tiles_drawn{};
    SpgPageRenderError error{SpgPageRenderError::None};

    [[nodiscard]] bool ok() const noexcept {
        return error == SpgPageRenderError::None;
    }
};

[[nodiscard]] inline SpgPageRenderResult
render_spg_page_priority_scanline(
    SpgLineBuffer& line,
    std::uint16_t logical_scanline,
    std::uint8_t requested_priority,
    const SpgPageRuntimeState& page,
    std::span<const std::uint16_t> tilemap_words,
    std::span<const std::uint16_t> attribute_words,
    std::span<const std::uint8_t> logical_graphics_bytes,
    std::span<const std::uint16_t> palette,
    std::int16_t row_scroll_value = 0
) {
    SpgPageRenderResult result{};

    if (!page_enabled(page.control)) {
        return result;
    }

    // These hardware modes use different fetch/address/color semantics from
    // the reconstructed indexed tile-page path. Refuse them explicitly until
    // their retail behavior is implemented rather than silently drawing an
    // ordinary tilemap that merely looks plausible.
    if (page_bitmap_mode(page.control)) {
        result.error = SpgPageRenderError::UnsupportedBitmapMode;
        return result;
    }
    if (page_horizontal_compression(page.control)) {
        result.error = SpgPageRenderError::UnsupportedHorizontalCompression;
        return result;
    }
    if (page_vertical_compression(page.control)) {
        result.error = SpgPageRenderError::UnsupportedVerticalCompression;
        return result;
    }
    if (page_hi_color(page.control)) {
        result.error = SpgPageRenderError::UnsupportedHiColor;
        return result;
    }

    const auto tile_width = tile_width_pixels(page.attributes);
    const auto visible_slots =
        (SpgVisibleWidth + tile_width - 1U) / tile_width;
    // One extra slot is required because sub-tile X scroll can expose pixels
    // from the tile immediately to the right of the nominal visible span.
    const auto slots_to_visit = visible_slots + 1U;

    for (std::uint16_t slot = 0; slot < slots_to_visit; ++slot) {
        ++result.tiles_considered;

        const auto lookup = spg_page_tile_lookup(
            logical_scanline,
            slot,
            page.x_scroll,
            page.y_scroll,
            page.attributes,
            page.control,
            row_scroll_value
        );

        if (lookup.tilemap_word_offset >= tilemap_words.size()) {
            result.error = SpgPageRenderError::TilemapOutsideRange;
            return result;
        }

        const auto tile = tilemap_words[lookup.tilemap_word_offset];

        std::uint8_t extended_attribute = 0;
        if ((page.control & PageUseGlobalAttributesMask) == 0) {
            if (lookup.attribute_word_offset >= attribute_words.size()) {
                result.error = SpgPageRenderError::AttributeMapOutsideRange;
                return result;
            }
            extended_attribute = spg_extended_attribute_byte(
                attribute_words[lookup.attribute_word_offset],
                lookup.attribute_high_byte
            );
        }

        const auto effective = apply_spg_extended_attribute(
            page.attributes,
            page.control,
            extended_attribute
        );

        if (page_priority(effective.attributes) != (requested_priority & 0x03U)) {
            continue;
        }
        ++result.tiles_matching_priority;

        const auto graphics = spg_tile_graphics_address(
            page.graphics_segment,
            tile,
            lookup.tile_scanline,
            effective.attributes,
            flip_y(effective.attributes)
        );

        const auto row_bytes =
            static_cast<std::size_t>(graphics.row_words) * 2U;
        if (graphics.byte_offset > logical_graphics_bytes.size()
            || row_bytes > logical_graphics_bytes.size() - graphics.byte_offset) {
            result.error = SpgPageRenderError::GraphicsOutsideRange;
            return result;
        }

        const auto samples = decode_spg_indexed_samples(
            logical_graphics_bytes.subspan(graphics.byte_offset, row_bytes),
            0,
            tile_width_pixels(effective.attributes),
            effective.attributes,
            palette
        );
        if (!samples) {
            result.error = SpgPageRenderError::PaletteDecodeFailed;
            return result;
        }

        std::vector<std::uint16_t> row;
        row.reserve(samples->size());
        for (const auto& sample : *samples) {
            row.push_back(sample.palette_word);
        }

        composite_spg_row(
            line,
            row,
            lookup.draw_x,
            flip_x(effective.attributes),
            page_blending(effective.control),
            page.blend_register
        );
        ++result.tiles_drawn;
    }

    return result;
}

} // namespace care::graphics
