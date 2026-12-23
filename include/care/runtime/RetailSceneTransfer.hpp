#pragma once
#include <care/runtime/RetailModeResourcePrefix.hpp>
#include <cstdint>
#include <span>

namespace care::runtime::menu_native {
// 0x02B93D, the game's unsigned divide, exactly as the original runs it (it
// reads dividend/divisor from its caller's frame). a == 0 gives 0 r 0, a == b
// gives 1 r 0, a < b gives 0 r a. Otherwise sixteen restoring shift-subtract
// steps; each one first clears bit 6 of RAM word 0x2200, which the routine
// uses as a saved-carry slot. A zero divisor ends as 0xFFFF r a.
struct Division {Word quotient{},remainder{};};
inline std::optional<Division> divide_02B93D(std::span<Word> r,Word a,Word b) noexcept {
    if(!room(r,0x2200))return std::nullopt;
    if(a==0)return Division{0,0};
    if(a==b)return Division{1,0};
    if(a<b)return Division{0,a};
    Word quotient=a,remainder=0;
    for(unsigned step=0;step<16;++step){
        r[0x2200]=static_cast<Word>(r[0x2200]&0xFFBF);
        const bool top=quotient&0x8000;
        quotient=static_cast<Word>(quotient<<1);
        remainder=static_cast<Word>(remainder<<1);
        if(top)remainder|=1;
        if(remainder<b)continue;          // borrow: restore (nothing subtracted)
        remainder=static_cast<Word>(remainder-b);
        quotient|=1;
    }
    return Division{quotient,remainder};
}
// 0x02BB0B: remainder of a / b through 0x02B93D; 0xFFFF for b == 0.
inline std::optional<Word> remainder_02BB0B(std::span<Word> r,Word a,Word b) noexcept {
    if(b==0)return Word{0xFFFF};
    const auto d=divide_02B93D(r,a,b);
    if(!d)return std::nullopt;
    return d->remainder;
}
// Geometry-only subset of 0x00C021, not a sequential full prefix.
// The implicit 0x02BA5D segment conversion is deliberately not guessed.
// No map contents, palette or PPU enable is fabricated.
inline bool apply_resource_geometry_00C021(std::span<Word> r,Word mode,
                                            const ResourceHeader& h) noexcept {
    if(!room(r,0x281B)||mode>=ModeCount)return false;
    for(auto* page:{&h.first,&h.second}){
        if(page->tile_width!=(8u<<((page->attributes>>4)&3))||
           page->tile_height!=(8u<<((page->attributes>>6)&3)))return false;
    }
    if(!apply_resource_prefix_00C021(r,mode,h))return false;
    for(unsigned i=0;i<2;++i){
        const auto& page=i?h.second:h.first;
        const unsigned p=0x201D+16*i;
        r[p]=page.tilemap;r[p+1]=page.attribute_map;
        r[p+2]=page.attributes;r[p+3]=page.control;r[p+4]=0;r[p+5]=0;
        r[p+6]=page.tile_width;r[p+7]=page.tile_height;
        r[p+8]=divide_02B93D(r,h.height,page.tile_height)->quotient;
        r[p+9]=divide_02B93D(r,h.width,page.tile_width)->quotient;
    }
    // These four PPU address writes are interleaved with unresolved segment
    // helper calls in retail; only the geometry subset is applied here.
    r[0x2814]=h.first.tilemap;r[0x2815]=h.first.attribute_map;
    r[0x281A]=h.second.tilemap;r[0x281B]=h.second.attribute_map;
    return true;
}
// 0x00C809 copies camera positions and computes scroll differences with
// 16-bit word wrap. Stop before its per-page DMA preparation.
inline bool apply_scroll_prefix_00C809(std::span<Word> r) noexcept {
    if(!room(r,0x2817))return false;
    for(unsigned i=0;i<2;++i){
        const auto camera=0x0DDE + 8*i;
        const auto state=0x2027+16*i;
        const auto x=r[camera+4],y=r[camera+5],ox=r[camera],oy=r[camera+1];
        r[state+2]=x;r[state+3]=y;r[state+4]=ox;r[state+5]=oy;
        r[state]=static_cast<Word>(x-ox);r[state+1]=static_cast<Word>(y-oy);
        r[0x2810+6*i]=r[state];r[0x2811+6*i]=r[state+1];
    }
    return true;
}
// 0x00BF93 iterates the far source using 0x017518 (offset carry into
// segment). Caller supplies resolved source; preflight rejects a transfer
// crossing the logical cartridge or near-RAM boundary before any write.
inline bool copy_far_00BF93(std::span<Word> ram,std::span<const Word> rom,
                            Word dest,Word segment,Word offset,Word count) noexcept {
    const auto source=far(segment,offset);
    if(!source||*source<0x8000||*source>0x400000u||count>0x400000u-*source||
       dest>0x8000||count>0x8000u-dest||!room(rom,*source,count)||!room(ram,dest,count))return false;
    // ROM is immutable and the destination is logical near RAM. The
    // two spans may share the same logical backing array in the router.
    for(unsigned i=0;i<count;++i)ram[dest+i]=rom[*source+i];
    return true;
}
// Normalized bounded 0x00C982 row-copy candidate. Explicit extents and
// origins replace the unresolved implicit DMA argument registers. Copies
// the rectangle with independent source and destination ring wrap.
// A caller must prove the original inclusive loop bound and source
// pointer/stride before constructing this plan from live retail state.
struct RingCopy {
    std::uint32_t source{},destination{};
    unsigned source_width{},source_height{},dest_width{},dest_height{};
    unsigned source_x{},source_y{},dest_x{},dest_y{},width{},height{};
};
inline bool copy_ring_00C982(std::span<Word> ram,std::span<const Word> rom,
                             const RingCopy& p) noexcept {
    if(p.source<0x8000||p.source>=0x400000||p.destination>=0x2800||
       !p.source_width||!p.source_height||!p.dest_width||!p.dest_height||
       p.source_width>0xFFFF||p.source_height>0xFFFF||p.dest_width>512||p.dest_height>256||
       p.source_x>=p.source_width||p.source_y>=p.source_height||
       p.dest_x>=p.dest_width||p.dest_y>=p.dest_height||
       p.width>p.dest_width||p.height>p.dest_height)return false;
    const auto source_size=std::uint64_t(p.source_width)*p.source_height;
    const auto dest_size=std::uint64_t(p.dest_width)*p.dest_height;
    if(source_size>0x400000u-p.source||dest_size>0x2800u-p.destination||
       !room(rom,p.source,static_cast<unsigned>(source_size))||
       !room(ram,p.destination,static_cast<unsigned>(dest_size)))return false;
    for(unsigned y=0;y<p.height;++y){
        const auto src=p.source+((p.source_y+y)%p.source_height)*p.source_width;
        const auto dst=p.destination+((p.dest_y+y)%p.dest_height)*p.dest_width;
        for(unsigned x=0;x<p.width;++x)
            ram[dst+(p.dest_x+x)%p.dest_width]=rom[src+(p.source_x+x)%p.source_width];
    }
    return true;
}
} // namespace care::runtime::menu_native
