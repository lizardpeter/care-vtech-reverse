#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include <care/graphics/IndexedRenderer.hpp>
#include <care/graphics/PageRenderer.hpp>
#include <care/graphics/ScanlineComposer.hpp>
#include <care/graphics/SceneAttributes.hpp>
#include <care/graphics/Spg2xxPpu.hpp>

namespace care::graphics {

enum class SpgSpriteRenderError : std::uint8_t {
    None,
    TruncatedSpriteRam,
    GraphicsOutsideRange,
    PaletteDecodeFailed,
};

struct SpgSpriteRenderResult final {
    std::size_t sprites_considered{};
    std::size_t visible_sprites{};
    std::size_t sprites_matching_priority{};
    std::size_t sprites_crossing_scanline{};
    std::size_t sprites_drawn{};
    SpgSpriteRenderError error{SpgSpriteRenderError::None};

    [[nodiscard]] bool ok() const noexcept {
        return error == SpgSpriteRenderError::None;
    }
};

[[nodiscard]] constexpr std::optional<std::uint16_t>
spg_sprite_logical_row(
    std::uint16_t scanline,
    const SpgSpritePosition& position,
    std::uint16_t sprite_height
) noexcept {
    // Sprite/page coordinates are 9-bit. Taking the wrapped difference
    // preserves objects that cross the 511 -> 0 boundary.
    const auto relative = static_cast<std::uint16_t>(
        (scanline - position.y) & SpgSpriteCoordinateMask
    );
    if (relative >= sprite_height) {
        return std::nullopt;
    }
    return relative;
}

[[nodiscard]] inline SpgSpriteRenderResult
render_spg_sprite_priority_scanline(
    SpgLineBuffer& line,
    std::uint16_t logical_scanline,
    std::uint8_t requested_priority,
    std::uint16_t sprite_control,
    std::uint16_t graphics_segment,
    std::uint16_t blend_register,
    std::span<const std::uint16_t> sprite_ram,
    std::span<const std::uint8_t> logical_graphics_bytes,
    std::span<const std::uint16_t> palette
) {
    SpgSpriteRenderResult result{};

    if (!sprites_enabled(sprite_control)) {
        return result;
    }

    if ((sprite_ram.size() % 4U) != 0) {
        result.error = SpgSpriteRenderError::TruncatedSpriteRam;
        return result;
    }

    const auto sprite_count = sprite_ram.size() / 4U;
    for (std::size_t index = 0; index < sprite_count; ++index) {
        ++result.sprites_considered;

        const auto entry = read_spg_sprite_entry(sprite_ram, index);
        if (!entry) {
            result.error = SpgSpriteRenderError::TruncatedSpriteRam;
            return result;
        }
        if (!entry->visible()) {
            continue;
        }
        ++result.visible_sprites;

        if (entry->priority() != (requested_priority & 0x03U)) {
            continue;
        }
        ++result.sprites_matching_priority;

        const auto position = spg_sprite_position(*entry, sprite_control);
        const auto row = spg_sprite_logical_row(
            logical_scanline,
            position,
            entry->height()
        );
        if (!row) {
            continue;
        }
        ++result.sprites_crossing_scanline;

        const auto graphics = spg_tile_graphics_address(
            graphics_segment,
            entry->tile,
            *row,
            entry->attributes,
            entry->flipped_y()
        );

        const auto row_bytes =
            static_cast<std::size_t>(graphics.row_words) * 2U;
        if (graphics.byte_offset > logical_graphics_bytes.size()
            || row_bytes > logical_graphics_bytes.size() - graphics.byte_offset) {
            result.error = SpgSpriteRenderError::GraphicsOutsideRange;
            return result;
        }

        const auto samples = decode_spg_indexed_samples(
            logical_graphics_bytes.subspan(graphics.byte_offset, row_bytes),
            0,
            entry->width(),
            entry->attributes,
            palette
        );
        if (!samples) {
            result.error = SpgSpriteRenderError::PaletteDecodeFailed;
            return result;
        }

        std::vector<std::uint16_t> source;
        source.reserve(samples->size());
        for (const auto& sample : *samples) {
            source.push_back(sample.palette_word);
        }

        composite_spg_row(
            line,
            source,
            position.x,
            entry->flipped_x(),
            entry->blended(),
            blend_register
        );
        ++result.sprites_drawn;
    }

    return result;
}

} // namespace care::graphics
