#pragma once
#include <array>
#include <cstdint>
#include <span>

namespace care::graphics::retail {
using Word=std::uint16_t;
// Views into the same logical RAM words used by the native runtime. A
// successful bind is a layout check, not evidence that a scene was loaded.
enum class BindError {None,ShortRam,UnsupportedRowScroll,MapRange,NoEnabledLayer};
struct PageBinding {
    Word x{},y{},attributes{},control{},segment{},blend{};
    std::span<const Word> map{},extra{};
};
struct FrameBinding {
    std::array<PageBinding,2> pages{};
    Word sprite_control{},sprite_segment{},blend{};
    std::span<const Word> palette{},sprites{};
    BindError error{BindError::None};
    unsigned failed_page{};
    [[nodiscard]] bool ok() const noexcept {return error==BindError::None;}
};
inline FrameBinding bind_frame(std::span<const Word> r) noexcept {
    FrameBinding f{};
    if(r.size()<0x3000){f.error=BindError::ShortRam;return f;}
    f.palette=r.subspan(0x2B00,256);f.sprites=r.subspan(0x2C00,1024);
    f.sprite_control=r[0x2842];f.sprite_segment=r[0x2822];f.blend=r[0x282A];
    bool enabled=(f.sprite_control&1)!=0;
    for(unsigned i=0;i<2;++i){
        auto& p=f.pages[i];const auto a=0x2810+6*i;
        p.x=r[a];p.y=r[a+1];p.attributes=r[a+2];p.control=r[a+3];
        p.segment=r[0x2820+i];p.blend=f.blend;
        if(!(p.control&8))continue;
        enabled=true;
        if(p.control&0x10){f.error=BindError::UnsupportedRowScroll;f.failed_page=i+1;return f;}
        // Existing renderer's 512x256 logical tilemap, with one packed
        // attribute byte per tile. Wallpaper repeats the first tile.
        const unsigned width=8u<<((p.attributes>>4)&3),height=8u<<((p.attributes>>6)&3);
        const unsigned n=(p.control&4)?1u:(512u/width)*(256u/height);
        const unsigned extra=(p.control&2)?0u:(n+1u)/2u;
        const unsigned tile=r[a+4],attr=r[a+5];
        // Only near ordinary RAM map addresses are bound. MMIO or ROM
        // mapped tables require a separately proven address interpretation.
        if(tile>=0x2800||n>0x2800-tile||
           (extra&&(attr>=0x2800||extra>0x2800-attr))){
            f.error=BindError::MapRange;f.failed_page=i+1;return f;
        }
        p.map=r.subspan(tile,n);
        if(extra)p.extra=r.subspan(attr,extra);
    }
    if(!enabled)f.error=BindError::NoEnabledLayer;
    return f;
}
} // namespace care::graphics::retail
