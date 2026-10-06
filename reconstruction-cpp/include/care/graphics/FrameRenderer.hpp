#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include <care/graphics/PageRenderer.hpp>
#include <care/graphics/SceneScanlineRenderer.hpp>

namespace care::graphics {

inline constexpr std::size_t SpgLogicalFrameWidth = SpgVisibleWidth;
inline constexpr std::size_t SpgLogicalFrameHeight = SpgPageLogicalHeight;
inline constexpr std::size_t SpgLogicalFramePixels =
    SpgLogicalFrameWidth * SpgLogicalFrameHeight;

struct SpgLogicalFrameResult final {
    std::vector<std::uint16_t> pixels =
        std::vector<std::uint16_t>(
            SpgLogicalFramePixels,
            SpgTransparentPixel
        );
    bool failed{};
    std::uint16_t failed_scanline{};
    SpgSceneRenderFailedLayer failed_layer{SpgSceneRenderFailedLayer::None};
    std::uint8_t failed_priority{};

    [[nodiscard]] bool ok() const noexcept {
        return !failed;
    }

    [[nodiscard]] std::span<const std::uint16_t>
    scanline(std::uint16_t y) const noexcept {
        if (y >= SpgLogicalFrameHeight) {
            return {};
        }
        return std::span<const std::uint16_t>{
            pixels.data() + static_cast<std::size_t>(y) * SpgLogicalFrameWidth,
            SpgLogicalFrameWidth,
        };
    }
};

[[nodiscard]] inline SpgLogicalFrameResult
render_spg_logical_frame(
    const SpgPageScanlineSource& page1_base,
    const SpgPageScanlineSource& page2_base,
    const SpgSpriteScanlineSource& sprites,
    std::span<const std::uint8_t> logical_graphics_bytes,
    std::span<const std::uint16_t> palette,
    std::span<const std::int16_t> page1_row_scroll = {},
    std::span<const std::int16_t> page2_row_scroll = {}
) {
    SpgLogicalFrameResult frame{};

    for (std::uint16_t y = 0; y < SpgLogicalFrameHeight; ++y) {
        auto page1 = page1_base;
        auto page2 = page2_base;

        if (y < page1_row_scroll.size()) {
            page1.row_scroll_value = page1_row_scroll[y];
        }
        if (y < page2_row_scroll.size()) {
            page2.row_scroll_value = page2_row_scroll[y];
        }

        const auto line = render_spg_scene_scanline(
            y,
            page1,
            page2,
            sprites,
            logical_graphics_bytes,
            palette
        );
        if (!line.ok()) {
            frame.failed = true;
            frame.failed_scanline = y;
            frame.failed_layer = line.failed_layer;
            frame.failed_priority = line.failed_priority;
            return frame;
        }

        const auto destination =
            frame.pixels.begin()
            + static_cast<std::ptrdiff_t>(
                static_cast<std::size_t>(y) * SpgLogicalFrameWidth
            );
        std::copy(line.line.begin(), line.line.end(), destination);
    }

    return frame;
}

} // namespace care::graphics
