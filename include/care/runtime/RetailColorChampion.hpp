#pragma once
#include <care/runtime/RetailAnimation.hpp>
#include <care/runtime/RetailColorRules.hpp>
#include <care/runtime/RetailCameraScene.hpp>

namespace care::runtime::menu_native {
// Independent page-two origin from 0x1441F: during reveal, the timer
// branch 0x17F5A adds 9 to its y position on each of 16 events.
inline bool color_board_scroll(std::span<Word> ram,std::span<const Word> rom,unsigned reveal) noexcept {
    if(reveal>16||ram.size()<0x3000)return false;
    const auto bg=plan_background(rom,0x13);if(!bg)return false;
    const auto& p=bg->pages[1];if(!p.enabled||p.width!=32||p.height!=24||p.visible_height!=16)return false;
    const unsigned y=reveal*9,origin=y/16*16;
    if(!copy_ring_00C982(ram,rom,{p.source,p.destination,p.width,p.height,p.visible_width,p.visible_height,
                            0,origin/16,0,0,p.visible_width,p.visible_height}))return false;
    ram[0x2817]=static_cast<Word>(y-origin);return true;
}
} // namespace care::runtime::menu_native
