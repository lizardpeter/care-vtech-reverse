#pragma once
#include <care/runtime/RetailMenuNative.hpp>
#include <array>

namespace care::runtime::menu_native {
// 0x00C021 first copies 0x2C words from the resource pointer table.
// Stack labels uStack_7c..uStack_51 are consecutive word slots; preserve
// the literal layout instead of inventing a new scene file format.
struct PageHeader {
    Word attributes{},control{},tilemap{},attribute_map{},tile_width{},tile_height{};
};
struct ResourceHeader {
    std::uint32_t address{};
    std::array<Word,0x2C> raw{};
    Word width{},height{};
    PageHeader first{},second{};
    // Original segment values are produced by implicit-register 0x02BA5D.
    // Keep the pairs raw until that helper's call-site ABI is proven.
    std::array<std::array<Word,2>,3> segment_inputs{};
};
inline std::optional<ResourceHeader> decode_resource_header(
    std::span<const Word> rom,std::uint32_t address) noexcept {
    if(!address||!room(rom,address,0x2C))return std::nullopt;
    ResourceHeader h{};h.address=address;
    std::copy_n(rom.begin()+address,h.raw.size(),h.raw.begin());
    const auto& a=h.raw;
    h.width=a[0];h.height=a[1];
    h.first.attributes=static_cast<Word>(a[0xC]|a[0xE]|a[0xF]|a[0x10]|a[0x11]|a[0x12]);
    h.first.control=static_cast<Word>(a[0xD]|a[0x13]);
    h.first.tilemap=a[0x15];h.first.attribute_map=a[0x16];
    h.second.attributes=static_cast<Word>(a[0x17]|a[0x19]|a[0x1A]|a[0x1B]|a[0x1C]|a[0x1D]);
    h.second.control=static_cast<Word>(a[0x18]|a[0x1E]);
    h.second.tilemap=a[0x20];h.second.attribute_map=a[0x21];
    for(auto* page:{&h.first,&h.second}){
        page->tile_width=static_cast<Word>(1u<<(((page->attributes>>4)&3)+3));
        page->tile_height=static_cast<Word>(1u<<(((page->attributes>>6)&3)+3));
    }
    for(unsigned i=0;i<3;++i)h.segment_inputs[i]={a[6+i*2],a[7+i*2]};
    return h;
}
// Literal shared-RAM prefix up to the first unresolved original division
// at 0x02B930. No later PPU setup or tile transfer is claimed. Host
// snapshot decoding replaces the original DMA read; DMA timing is not modeled.
inline bool apply_resource_prefix_00C021(std::span<Word> ram,Word mode,
                                         const ResourceHeader& h) noexcept {
    if(mode>=ModeCount||!room(ram,0x22D4))return false;
    ram[0x140B]=0;ram[0x140A]=0;ram[0x2099]=0;ram[0x22D4]=0xF0;
    ram[0x2051]=0;ram[0x2052]=mode;
    ram[0x203D]=h.width;ram[0x203E]=h.height;
    ram[0x201D]=h.first.tilemap;ram[0x201E]=h.first.attribute_map;
    ram[0x201F]=h.first.attributes;ram[0x2020]=h.first.control;
    ram[0x2021]=0;ram[0x2022]=0;
    ram[0x2023]=h.first.tile_width;ram[0x2024]=h.first.tile_height;
    return true;
}
} // namespace care::runtime::menu_native
