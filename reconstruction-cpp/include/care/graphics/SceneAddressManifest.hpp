#pragma once

#include <cstdint>

#include <care/graphics/GraphicsHardware.hpp>
#include <care/graphics/PageRenderer.hpp>
#include <care/rom/WordView.hpp>

namespace care::graphics {

// The three words read by retail graphics init from DS=0x3F:[0xFFC2..0xFFC4].
// Offset/segment polarity for the palette-table root is independently proven
// by the writes into globals 0x0015/0x0016.
struct SystemGraphicsRoots final {
    std::uint16_t palette_table_offset{};
    std::uint16_t palette_table_segment{};
    std::uint16_t graphics_segment{};

    [[nodiscard]] constexpr std::uint32_t
    palette_descriptor_table_word() const noexcept {
        return care::rom::far_word_address(
            palette_table_segment,
            palette_table_offset
        );
    }

    [[nodiscard]] constexpr std::uint32_t
    graphics_word_base() const noexcept {
        return graphics_segment_word_base(graphics_segment);
    }

    [[nodiscard]] constexpr SharedGraphicsSegmentState
    shared_segments() const noexcept {
        return shared_graphics_segments(graphics_segment);
    }
};

// 0x1A10F indexes the palette descriptor table by two words per palette ID.
// The two words inside the selected descriptor are intentionally kept raw
// because their serialized offset/segment order has not yet been independently
// pinned from the instruction stream.
struct PaletteDescriptorSlot final {
    std::uint16_t palette_id{};
    std::uint32_t descriptor_word{};
};

[[nodiscard]] constexpr PaletteDescriptorSlot
palette_descriptor_slot(
    const SystemGraphicsRoots& roots,
    std::uint16_t palette_id
) noexcept {
    return {
        .palette_id = palette_id,
        .descriptor_word =
            roots.palette_descriptor_table_word()
            + static_cast<std::uint32_t>(palette_id) * 2U,
    };
}

struct RawPaletteDescriptor final {
    std::uint16_t word0{};
    std::uint16_t word1{};
};

[[nodiscard]] constexpr RawPaletteDescriptor
read_raw_palette_descriptor(
    const care::rom::WordView& rom,
    PaletteDescriptorSlot slot
) noexcept {
    return {
        .word0 = rom.word(slot.descriptor_word).value_or(0),
        .word1 = rom.word(slot.descriptor_word + 1U).value_or(0),
    };
}

struct TileGraphicsSpan final {
    std::uint32_t first_word{};
    std::uint32_t end_word_exclusive{};
    std::uint32_t first_byte{};
    std::uint32_t end_byte_exclusive{};
    std::uint16_t words_per_tile{};
};

[[nodiscard]] constexpr TileGraphicsSpan
tile_graphics_span(
    std::uint16_t segment,
    std::uint16_t tile,
    std::uint16_t attributes
) noexcept {
    const auto words_per_tile = spg_words_per_tile(attributes);
    const auto first_word =
        graphics_segment_word_base(segment)
        + static_cast<std::uint32_t>(tile) * words_per_tile;
    const auto end_word = first_word + words_per_tile;
    return {
        .first_word = first_word,
        .end_word_exclusive = end_word,
        .first_byte = first_word * 2U,
        .end_byte_exclusive = end_word * 2U,
        .words_per_tile = words_per_tile,
    };
}

struct SceneAddressManifest final {
    SystemGraphicsRoots roots{};
    PaletteDescriptorSlot palette{};
    SharedGraphicsSegmentState segments{};
};

[[nodiscard]] constexpr SceneAddressManifest
scene_address_manifest(
    SystemGraphicsRoots roots,
    std::uint16_t palette_id
) noexcept {
    return {
        .roots = roots,
        .palette = palette_descriptor_slot(roots, palette_id),
        .segments = roots.shared_segments(),
    };
}

} // namespace care::graphics
