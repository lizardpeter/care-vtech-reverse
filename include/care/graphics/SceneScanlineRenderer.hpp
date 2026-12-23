#pragma once

#include <array>
#include <cstdint>
#include <span>

#include <care/graphics/PageRenderer.hpp>
#include <care/graphics/PageScanlineRenderer.hpp>
#include <care/graphics/ScanlineComposer.hpp>
#include <care/graphics/SpriteScanlineRenderer.hpp>

namespace care::graphics {

struct SpgPageScanlineSource final {
    SpgPageRuntimeState state{};
    std::span<const std::uint16_t> tilemap_words{};
    std::span<const std::uint16_t> attribute_words{};
    std::int16_t row_scroll_value{};
};

struct SpgSpriteScanlineSource final {
    std::uint16_t control{};
    std::uint16_t graphics_segment{};
    std::uint16_t blend_register{};
    std::span<const std::uint16_t> sprite_ram{};
};

enum class SpgSceneRenderFailedLayer : std::uint8_t {
    None,
    Page1,
    Page2,
    Sprites,
};

struct SpgSceneScanlineResult final {
    SpgLineBuffer line{new_spg_line_buffer()};
    std::array<SpgPageRenderResult, 4> page1{};
    std::array<SpgPageRenderResult, 4> page2{};
    std::array<SpgSpriteRenderResult, 4> sprites{};
    SpgSceneRenderFailedLayer failed_layer{SpgSceneRenderFailedLayer::None};
    std::uint8_t failed_priority{};

    [[nodiscard]] bool ok() const noexcept {
        return failed_layer == SpgSceneRenderFailedLayer::None;
    }
};

[[nodiscard]] inline SpgSceneScanlineResult
render_spg_scene_scanline(
    std::uint16_t logical_scanline,
    const SpgPageScanlineSource& page1,
    const SpgPageScanlineSource& page2,
    const SpgSpriteScanlineSource& sprites,
    std::span<const std::uint8_t> logical_graphics_bytes,
    std::span<const std::uint16_t> palette
) {
    SpgSceneScanlineResult result{};

    for (const auto step : spg_scanline_render_order()) {
        switch (step.layer) {
        case SpgRenderLayer::Page1:
            result.page1[step.priority] = render_spg_page_priority_scanline(
                result.line,
                logical_scanline,
                step.priority,
                page1.state,
                page1.tilemap_words,
                page1.attribute_words,
                logical_graphics_bytes,
                palette,
                page1.row_scroll_value
            );
            if (!result.page1[step.priority].ok()) {
                result.failed_layer = SpgSceneRenderFailedLayer::Page1;
                result.failed_priority = step.priority;
                return result;
            }
            break;

        case SpgRenderLayer::Page2:
            result.page2[step.priority] = render_spg_page_priority_scanline(
                result.line,
                logical_scanline,
                step.priority,
                page2.state,
                page2.tilemap_words,
                page2.attribute_words,
                logical_graphics_bytes,
                palette,
                page2.row_scroll_value
            );
            if (!result.page2[step.priority].ok()) {
                result.failed_layer = SpgSceneRenderFailedLayer::Page2;
                result.failed_priority = step.priority;
                return result;
            }
            break;

        case SpgRenderLayer::Sprites:
            result.sprites[step.priority] = render_spg_sprite_priority_scanline(
                result.line,
                logical_scanline,
                step.priority,
                sprites.control,
                sprites.graphics_segment,
                sprites.blend_register,
                sprites.sprite_ram,
                logical_graphics_bytes,
                palette
            );
            if (!result.sprites[step.priority].ok()) {
                result.failed_layer = SpgSceneRenderFailedLayer::Sprites;
                result.failed_priority = step.priority;
                return result;
            }
            break;
        }
    }

    return result;
}

} // namespace care::graphics
