#pragma once
#include <care/runtime/RetailModeResourcePrefix.hpp>
#include <care/runtime/RetailSceneTransfer.hpp>
#include <array>
#include <cstdint>
#include <span>

namespace care::runtime::menu_native {
// Retail ROM evidence: all 39 resource headers use zero-origin single
// rectangular map records or an empty page, plus a 256-word palette.
// This is an initial background-only load, not the full 0x00C021 body.
struct BackgroundPage {
    bool enabled{};
    Word attributes{},control{},segment{},destination{},attribute_map{};
    unsigned width{},height{},visible_width{},visible_height{};
    std::uint32_t source{};
};
struct BackgroundPlan {
    std::uint32_t resource{},palette{};
    std::array<BackgroundPage,2> pages{};
};
inline std::optional<BackgroundPlan> plan_background(std::span<const Word> rom,Word mode) noexcept {
    if(mode>=ModeCount||!room(rom,0xADA7u+2u*mode,2))return std::nullopt;
    const auto address=far(rom[0xADA7u+2u*mode],rom[0xADA8u+2u*mode]);
    if(!address||*address<0x8000||!room(rom,*address,0x12C))return std::nullopt;
    const auto h=decode_resource_header(rom,*address);
    if(!h)return std::nullopt;
    BackgroundPlan plan{*address,*address+0x2C,{}};
    for(unsigned i=0;i<2;++i){
        const auto& page=i?h->second:h->first;
        auto& p=plan.pages[i];p.attributes=page.attributes;p.control=page.control;
        p.destination=page.tilemap;p.attribute_map=page.attribute_map;
        // 0x02BA5D/0x02BA67 is a two-word logical right shift. The
        // scene pair is low/high, and the PPU unit is 64 words.
        const auto& pair=h->segment_inputs[i];
        const auto base=far(pair[1],pair[0]);
        if(!base||(*base&63)||(*base>>6)>0xFFFF)return std::nullopt;
        p.segment=static_cast<Word>(*base>>6);
        const unsigned off=0x24+2*i;
        const std::uint32_t relative=std::uint32_t(h->raw[off])|(std::uint32_t(h->raw[off+1])<<16);
        if(relative>0x3FFFFFu-*address)return std::nullopt;
        const auto table=*address+relative;
        if(!room(rom,table))return std::nullopt;
        if(rom[table]==0)continue;
        if(rom[table]!=1||!room(rom,table,5)||rom[table+1]||rom[table+2])return std::nullopt;
        const unsigned pixel_width=unsigned(rom[table+3])+1,pixel_height=unsigned(rom[table+4])+1;
        if(page.control!=2||pixel_width%page.tile_width||pixel_height%page.tile_height)return std::nullopt;
        p.width=pixel_width/page.tile_width;p.height=pixel_height/page.tile_height;
        p.visible_width=512/page.tile_width;p.visible_height=256/page.tile_height;
        if(!p.width||!p.height||p.width<p.visible_width||p.height<p.visible_height)return std::nullopt;
        p.source=table+5;
        const auto words=std::uint64_t(p.width)*p.height;
        const auto dest_words=p.visible_width*p.visible_height;
        if(words>0x400000u-p.source||!room(rom,p.source,static_cast<unsigned>(words))||
           p.destination>=0x2800||dest_words>0x2800u-p.destination)return std::nullopt;
        p.enabled=true;p.control|=8;
    }
    if(!plan.pages[0].enabled&&!plan.pages[1].enabled)return std::nullopt;
    return plan;
}
// Populate only initial page and palette memory; no sprites, UI state,
// object handlers, scroll animation, fade or DMA timing is implied.
inline bool load_background(std::span<Word> ram,std::span<const Word> rom,Word mode) noexcept {
    const auto plan=plan_background(rom,mode);
    if(!plan||ram.size()<0x3000)return false;
    std::copy_n(rom.begin()+plan->palette,256,ram.begin()+0x2B00);
    for(unsigned i=0;i<2;++i){
        const auto& p=plan->pages[i];const auto reg=0x2810+6*i;
        if(p.enabled&&!copy_ring_00C982(ram,rom,{p.source,p.destination,p.width,p.height,
                p.visible_width,p.visible_height,0,0,0,0,p.visible_width,p.visible_height}))return false;
        ram[reg]=ram[reg+1]=0;ram[reg+2]=p.attributes;ram[reg+3]=p.control;
        ram[reg+4]=p.destination;ram[reg+5]=p.attribute_map;ram[0x2820+i]=p.segment;
    }
    ram[0x2842]=0;
    return true;
}
} // namespace care::runtime::menu_native
