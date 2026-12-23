#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include <care/graphics/Spg2xxPpu.hpp>
#include <care/graphics/SpgRendererSemantics.hpp>

namespace care::graphics {

inline constexpr std::uint16_t PageUseGlobalAttributesMask = PageRegisterSetMask;
inline constexpr std::uint16_t PageSingleTileMask = PageWallpaperMask;

struct EffectiveTileState final {
    std::uint16_t attributes{};
    std::uint16_t control{};
};

[[nodiscard]] constexpr EffectiveTileState
apply_spg_extended_attribute(
    std::uint16_t page_attributes,
    std::uint16_t page_control,
    std::uint8_t extended_attribute
) noexcept {
    // When control bit 1 is set, the page-level attributes/control are used
    // directly and the extra-attribute map does not override per-tile state.
    if ((page_control & PageUseGlobalAttributesMask) != 0) {
        return {
            .attributes = page_attributes,
            .control = page_control,
        };
    }

    auto attributes = static_cast<std::uint16_t>(
        page_attributes & static_cast<std::uint16_t>(~(FlipXMask | FlipYMask))
    );
    attributes = static_cast<std::uint16_t>(
        attributes
        | ((static_cast<std::uint16_t>(extended_attribute) >> 2U)
            & (FlipXMask | FlipYMask))
    );

    attributes = static_cast<std::uint16_t>(
        attributes & static_cast<std::uint16_t>(~PaletteSelectMask)
    );
    attributes = static_cast<std::uint16_t>(
        attributes
        | ((static_cast<std::uint16_t>(extended_attribute) << 8U)
            & PaletteSelectMask)
    );

    auto control = static_cast<std::uint16_t>(
        page_control & static_cast<std::uint16_t>(~PageBlendMask)
    );
    control = static_cast<std::uint16_t>(
        control
        | ((static_cast<std::uint16_t>(extended_attribute) << 2U)
            & PageBlendMask)
    );

    return {
        .attributes = attributes,
        .control = control,
    };
}

[[nodiscard]] constexpr std::uint8_t
spg_extended_attribute_byte(
    std::uint16_t packed_word,
    bool odd_tile
) noexcept {
    return odd_tile
        ? static_cast<std::uint8_t>(packed_word >> 8U)
        : static_cast<std::uint8_t>(packed_word & 0x00FFU);
}

struct SpgSpriteEntry final {
    std::uint16_t tile{};
    std::int16_t raw_x{};
    std::int16_t raw_y{};
    std::uint16_t attributes{};

    [[nodiscard]] constexpr bool visible() const noexcept {
        return tile != 0;
    }

    [[nodiscard]] constexpr std::uint8_t priority() const noexcept {
        return page_priority(attributes);
    }

    [[nodiscard]] constexpr std::uint16_t width() const noexcept {
        return tile_width_pixels(attributes);
    }

    [[nodiscard]] constexpr std::uint16_t height() const noexcept {
        return tile_height_pixels(attributes);
    }

    [[nodiscard]] constexpr std::uint8_t bits_per_pixel() const noexcept {
        return page_bits_per_pixel(attributes);
    }

    [[nodiscard]] constexpr std::uint16_t palette_base() const noexcept {
        return palette_base_index(attributes);
    }

    [[nodiscard]] constexpr bool flipped_x() const noexcept {
        return flip_x(attributes);
    }

    [[nodiscard]] constexpr bool flipped_y() const noexcept {
        return flip_y(attributes);
    }

    [[nodiscard]] constexpr bool blended() const noexcept {
        return sprite_blending(attributes);
    }
};

[[nodiscard]] constexpr std::optional<SpgSpriteEntry>
read_spg_sprite_entry(
    std::span<const std::uint16_t> sprite_ram,
    std::size_t sprite_index
) noexcept {
    const auto base = sprite_index * 4U;
    if (base + 4U > sprite_ram.size()) {
        return std::nullopt;
    }

    return SpgSpriteEntry{
        .tile = sprite_ram[base + 0U],
        .raw_x = static_cast<std::int16_t>(sprite_ram[base + 1U]),
        .raw_y = static_cast<std::int16_t>(sprite_ram[base + 2U]),
        .attributes = sprite_ram[base + 3U],
    };
}

struct SpgSpritePosition final {
    std::uint16_t x{};
    std::uint16_t y{};
    constexpr bool operator==(const SpgSpritePosition&) const noexcept = default;
};

inline constexpr std::uint16_t SpgSpriteCoordinateMask = 0x01FF;
inline constexpr std::uint16_t SpgRendererWidth = 320;
inline constexpr std::uint16_t SpgRendererHeight = 256;
inline constexpr std::uint16_t SpriteDirectCoordinateMask = 0x0002;

[[nodiscard]] constexpr SpgSpritePosition
spg_sprite_position(
    const SpgSpriteEntry& sprite,
    std::uint16_t sprite_control
) noexcept {
    std::int32_t x = sprite.raw_x;
    std::int32_t y = sprite.raw_y;

    if ((sprite_control & SpriteDirectCoordinateMask) == 0) {
        x = (SpgRendererWidth / 2) + x - (sprite.width() / 2);
        y = (SpgRendererHeight / 2) - y - (sprite.height() / 2);
    }

    return {
        .x = static_cast<std::uint16_t>(static_cast<std::uint16_t>(x) & SpgSpriteCoordinateMask),
        .y = static_cast<std::uint16_t>(static_cast<std::uint16_t>(y) & SpgSpriteCoordinateMask),
    };
}

} // namespace care::graphics
