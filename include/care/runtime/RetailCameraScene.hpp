#pragma once
#include <care/runtime/RetailBackgroundLoad.hpp>

namespace care::runtime::menu_native {
// Initial camera subset of 0x014568 and 0x00C809. The logical page window
// aligns horizontally to two tiles and vertically to one tile, then wraps
// the source tilemap. This does not model camera motion, object culling or
// the original dynamic DMA updates.
inline unsigned camera_origin(unsigned position,unsigned extent,unsigned window,unsigned unit) noexcept {
    if(!unit)return 0;
    const auto aligned=position/unit*unit;
    if(aligned+window<=extent)return aligned;
    if(extent<=window)return 0;
    return ((extent-window+unit-1)/unit)*unit;
}
inline bool load_camera_background(std::span<Word> ram,std::span<const Word> rom,Word mode) noexcept {
    const auto plan=plan_background(rom,mode);
    if(!plan||ram.size()<0x3000)return false;
    const auto h=decode_resource_header(rom,plan->resource);if(!h)return false;
    const auto& a=h->raw;
    if(unsigned(a[2])+320>h->width||unsigned(a[3])+240>h->height)return false;
    struct Transfer {RingCopy copy{};Word x{},y{};};
    std::array<Transfer,2> transfers{};
    for(unsigned i=0;i<2;++i){
        const auto& p=plan->pages[i];if(!p.enabled)continue;
        const auto& page=i?h->second:h->first;
        const unsigned divisor=a[i?31:20];if(!divisor)return false;
        const unsigned x=a[2]/divisor,y=a[3]/divisor;
        const auto ox=camera_origin(x,h->width,512,2u*page.tile_width);
        const auto oy=camera_origin(y,h->height,256,page.tile_height);
        auto& t=transfers[i];
        t.copy={p.source,p.destination,p.width,p.height,p.visible_width,p.visible_height,
                (ox/page.tile_width)%p.width,(oy/page.tile_height)%p.height,0,0,p.visible_width,p.visible_height};
        t.x=static_cast<Word>(x-ox);t.y=static_cast<Word>(y-oy);
    }
    if(!load_background(ram,rom,mode))return false;
    for(unsigned i=0;i<2;++i)if(plan->pages[i].enabled){
        const auto& t=transfers[i];if(!copy_ring_00C982(ram,rom,t.copy))return false;
        const unsigned reg=0x2810+6*i;ram[reg]=t.x;ram[reg+1]=t.y;
    }
    return true;
}
// Original Color Champion controller 0x017DF8 before the two child
// constructors 0xBC2F/0xBE15. The random remainder input is external.
inline bool color_champion_init_prefix(std::span<Word> ram,std::span<Word> object,
        Word key_low,Word key_high,Word settings,Word random_remainder) noexcept {
    if(ram.size()<=0x45||object.size()<19)return false;
    object[0x10]=key_low;object[0x11]=key_high;
    ram[0xD]=key_low;ram[0xE]=key_high;
    std::fill_n(ram.begin()+0x1B,12,Word{10});std::fill_n(ram.begin()+0x17,4,Word{0xFFFF});
    ram[0x42]=ram[0x34]=ram[0x43]=ram[0x44]=0;ram[8]=random_remainder;ram[0x35]=1;
    ram[0x33]=(settings&1)?10:6;ram[0x45]=(settings&1)?1:4;
    object[0x12]=0;object[0xF]=0xFFFF;std::fill_n(object.begin(),7,Word{0xFFFF});
    return true;
}
} // namespace care::runtime::menu_native
