#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include <care/graphics/PackedPixels.hpp>
#include <care/graphics/Rgb555.hpp>
#include <care/graphics/Spg2xxPpu.hpp>
#include <care/graphics/SpgRendererSemantics.hpp>

namespace care::graphics {

struct IndexedPaletteSample final {
    std::uint8_t pixel_index{};
    std::uint16_t palette_index{};
    std::uint16_t palette_word{};
    SpgPaletteColor color{};
};

[[nodiscard]] inline std::optional<std::vector<IndexedPaletteSample>>
decode_spg_indexed_samples(
    std::span<const std::uint8_t> packed_pixels,
    std::size_t bit_offset,
    std::size_t pixel_count,
    std::uint16_t effective_attributes,
    std::span<const std::uint16_t> palette
) {
    if (palette.size() < FullPaletteWords) {
        return std::nullopt;
    }

    const auto bpp = page_bits_per_pixel(effective_attributes);
    const auto indices = read_packed_indices(
        packed_pixels,
        bit_offset,
        pixel_count,
        bpp
    );
    if (!indices) {
        return std::nullopt;
    }

    std::vector<IndexedPaletteSample> samples;
    samples.reserve(indices->size());

    for (const auto pixel : *indices) {
        const auto palette_index = spg_palette_index(
            effective_attributes,
            pixel
        );
        if (palette_index >= palette.size()) {
            return std::nullopt;
        }

        const auto palette_word = palette[palette_index];
        samples.push_back({
            .pixel_index = pixel,
            .palette_index = palette_index,
            .palette_word = palette_word,
            .color = decode_spg_palette_word(palette_word),
        });
    }

    return samples;
}

[[nodiscard]] inline std::optional<std::vector<IndexedPaletteSample>>
decode_spg_tile_samples(
    std::span<const std::uint8_t> packed_tile,
    std::uint16_t effective_attributes,
    std::span<const std::uint16_t> palette
) {
    const auto width = tile_width_pixels(effective_attributes);
    const auto height = tile_height_pixels(effective_attributes);
    const auto required = packed_tile_bytes(
        width,
        height,
        page_bits_per_pixel(effective_attributes)
    );
    if (!required || packed_tile.size() < *required) {
        return std::nullopt;
    }

    return decode_spg_indexed_samples(
        packed_tile.first(*required),
        0,
        static_cast<std::size_t>(width) * height,
        effective_attributes,
        palette
    );
}

} // namespace care::graphics
