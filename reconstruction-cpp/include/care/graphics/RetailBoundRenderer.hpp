#pragma once
#include <care/graphics/RetailFrameBinding.hpp>
#include <care/graphics/FrameRenderer.hpp>

namespace care::graphics::retail {
inline SpgPageScanlineSource page_source(const PageBinding& p) noexcept {
    return {
        .state={.x_scroll=p.x,.y_scroll=p.y,.attributes=p.attributes,
                .control=p.control,.graphics_segment=p.segment,.blend_register=p.blend},
        .tilemap_words=p.map,.attribute_words=p.extra
    };
}
// All memory is borrowed, and remains valid throughout the renderer call.
// Caller must check the binding first; no missing RAM is synthesized.
inline SpgLogicalFrameResult render_bound_frame(
    const FrameBinding& f,std::span<const std::uint8_t> graphics_bytes) {
    if(!f.ok()){
        SpgLogicalFrameResult error{};error.failed=true;return error;
    }
    const SpgSpriteScanlineSource sprites{
        .control=f.sprite_control,.graphics_segment=f.sprite_segment,
        .blend_register=f.blend,.sprite_ram=f.sprites
    };
    return render_spg_logical_frame(page_source(f.pages[0]),page_source(f.pages[1]),
                                   sprites,graphics_bytes,f.palette);
}
} // namespace care::graphics::retail
