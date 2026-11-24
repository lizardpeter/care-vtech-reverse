#pragma once
#include <care/runtime/RetailSceneTransfer.hpp>
#include <care/runtime/RetailCameraPosition.hpp>
#include <care/runtime/RetailStartupCore.hpp>
#include <array>

namespace care::runtime::startup {
// 0294D8 -> 0160EE/016182/01610D: cold, empty settings-store path.
// Existing saved records stop here; packed-record update and eviction are
// not reconstructed. 0161B5 sums 150 words, skips 27B6 and includes 27B7.
inline constexpr Word settings_checksum_0161B5(std::span<const Word> r) noexcept {
    Word sum{};
    for(unsigned i=0;i<150;++i)sum=static_cast<Word>(sum+r[0x2720+i]);
    return static_cast<Word>(sum+r[0x27B7]);
}
inline CoreResult cold_settings_0294D8(std::span<Word> r) noexcept {
    if(!near_room(r,0x27F0,10)||!near_room(r,0x2305,2))return {};
    constexpr std::array<Word,10> id{0x38,0x30,0x39,0x32,0x31,0x38,0x30,0x30,0x30,0x30};
    std::copy(id.begin(),id.end(),r.begin()+0x27F0); // 01FEC0
    std::copy(id.begin(),id.end(),r.begin()+0x27E0); // 01FED6
    r[0x2305]=10;r[0x2306]=14;
    if(r[0x27B6]!=settings_checksum_0161B5(r))
        std::fill_n(r.begin()+0x2720,152,Word{0}); // 016207
    if(std::any_of(r.begin()+0x2720,r.begin()+0x27B8,[](Word w){return w!=0;}))return {};
    // Empty store: lookup returns 200, free-space search returns 200 with
    // zero used entries. 016895 stores record ID 10 and the 14-bit value 4.
    r[0x21FD]=4;
    r[0x2720]=static_cast<Word>((10u<<14)|4u);r[0x2721]=10u>>2;
    r[0x27B6]=settings_checksum_0161B5(r);
    r[0x21FB]=0;r[0x21FC]=0;r[0x21FF]=0x10;
    return {true,0};
}

// 00C1FD..00C3C4: both page descriptor counts, rectangle extents and
// per-page dimensions. The raw 00C237 branch skips empty pages. The two
// divisions are deliberately cross-axis (width/height-tile, height/width-tile).
// All retail headers have at most one rectangle per page; reject others.
struct MapScan {
    Word width{},height{};
    std::array<Word,2> count{},columns{},rows{};
    std::array<Word,2> pair{};
};
inline std::optional<MapScan> scan_maps_00C1FD(std::span<Word> r,
        const menu_native::ResourceHeader& h) noexcept {
    using namespace menu_native;
    if(!near_room(r,0x204A)||h.address>=0x400000||!h.width||!h.height)return {};
    auto relative=[&](unsigned off,unsigned words)->std::optional<std::uint32_t>{
        const auto offset=std::uint32_t(h.raw[off])|(std::uint32_t(h.raw[off+1])<<16);
        if(offset>=0x400000-h.address)return {};
        const auto addr=h.address+offset;
        if(!room(r,addr,words))return {};
        return addr;
    };
    const auto pair=relative(0x22,2);if(!pair)return {};
    MapScan out{h.width,h.height};out.pair={r[*pair],r[*pair+1]};
    unsigned min_x=0xFFFF,min_y=0xFFFF,max_x=0,max_y=0;
    for(unsigned i=0;i<2;++i){
        const auto& p=i?h.second:h.first;
        if(!p.tile_width||!p.tile_height)return {};
        out.columns[i]=static_cast<Word>(h.width/p.tile_width);
        out.rows[i]=static_cast<Word>(h.height/p.tile_height);
        const auto table=relative(0x24+2*i,1);if(!table)return {};
        out.count[i]=r[*table];if(!out.count[i])continue;
        if(out.count[i]!=1||!room(r,*table,5))return {};
        const unsigned x0=r[*table+1],y0=r[*table+2],x1=r[*table+3],y1=r[*table+4];
        if(x1<x0||y1<y0||x1-x0==0xFFFF||y1-y0==0xFFFF)return {};
        min_x=std::min(min_x,x0);min_y=std::min(min_y,y0);
        max_x=std::max(max_x,x1);max_y=std::max(max_y,y1);
        out.columns[i]=static_cast<Word>((x1-x0+1)/p.tile_height);
        out.rows[i]=static_cast<Word>((y1-y0+1)/p.tile_width);
    }
    if(!out.count[0]&&!out.count[1])return {};
    if(max_x-min_x==0xFFFF||max_y-min_y==0xFFFF)return {};
    out.width=static_cast<Word>(std::max<unsigned>(h.width,max_x-min_x+1));
    out.height=static_cast<Word>(std::max<unsigned>(h.height,max_y-min_y+1));
    for(unsigned i=0;i<2;++i){r[0x2049+i]=out.count[i];r[0x2025+16*i]=out.rows[i];r[0x2026+16*i]=out.columns[i];}
    return out;
}
// 0141D4 initializes the 50-word camera block and its bounds before
// invoking 014568 with the initial scene coordinates.
inline bool camera_prefix_0141D4(std::span<Word> r,
        const menu_native::ResourceHeader& h,const MapScan& map) noexcept {
    if(!near_room(r,0x22DE)||!near_room(r,0x0DD6,0x32))return false;
    r[0x22D4]=0xF0;std::fill_n(r.begin()+0x0DD6,0x32,Word{0});
    r[0x0DD6]=h.raw[2];r[0x0DD7]=h.raw[3];r[0x0DF2]=map.width;r[0x0DF3]=map.height;
    r[0x0DF6]=static_cast<Word>(0u-(h.raw[4]>>1));
    r[0x0DF7]=static_cast<Word>(h.raw[4]+r[0x0DF6]-1);
    r[0x0DF8]=static_cast<Word>(0u-(h.raw[5]>>1));
    r[0x0DF9]=static_cast<Word>(h.raw[5]+r[0x0DF8]-1);
    r[0x0DF4]=map.pair[0];r[0x0DF5]=map.pair[1];
    r[0x22DB]=r[0x22DC]=h.raw[0x14];r[0x22DD]=r[0x22DE]=h.raw[0x1F];
    r[0x0DFC]=h.first.tile_width;r[0x0DFD]=h.first.tile_height;
    r[0x0DFE]=h.second.tile_width;r[0x0DFF]=h.second.tile_height;
    const auto position=position_camera_014568(r,h.raw[2],h.raw[3]);
    if(!position.ok)return false;
    r[0x22D4]=0;return position.value==1;
}

// 00C3C6..00C5B6: cold-entry resource-relative far pointers. Nonzero
// optional metadata counts and old-scene teardown are not admitted.
// Stack DMA reads are decoded without fabricating stack addresses.
struct SceneEntry {
    std::uint32_t first_record{};
    Word immediate_count{},selected{},streamed_count{};
};
inline std::optional<SceneEntry> scene_entry_00C3C6(std::span<Word> r,
        const menu_native::ResourceHeader& h,const MapScan& map) noexcept {
    using namespace menu_native;
    if(!near_room(r,0x2818)||h.address>=0x400000||r[0x201A])return {};
    auto resolve=[&](unsigned off,unsigned n)->std::optional<std::uint32_t>{
        const auto delta=std::uint32_t(h.raw[off])|(std::uint32_t(h.raw[off+1])<<16);
        if(delta>=0x400000-h.address)return {};
        const auto address=h.address+delta;
        if(!room(r,address,n))return {};
        return address;
    };
    const auto optional_a=resolve(0x28,6),optional_b=resolve(0x2A,1),objects=resolve(0x22,3);
    const auto map_a=resolve(0x24,1+4*map.count[0]),map_b=resolve(0x26,1+4*map.count[1]);
    if(!optional_a||!optional_b||!objects||!map_a||!map_b||r[*optional_a])return {};
    const Word streamed=r[*objects+2];
    const auto immediate=*objects+3+7u*streamed;
    if(!room(r,immediate,2))return {};
    const Word count=r[immediate],selected=r[immediate+1];
    if(!room(r,immediate+2,7u*count))return {};
    auto pair=[&](unsigned lo,unsigned hi,std::uint32_t value){r[lo]=static_cast<Word>(value);r[hi]=static_cast<Word>(value>>16);};
    pair(0x204F,0x2050,*optional_b);pair(0x203F,0x2040,*optional_a);r[0x2053]=0;
    for(unsigned i=0;i<2;++i){
        const auto address=i?*map_b:*map_a;
        pair(0x204B+i,0x204D+i,address+1);
        pair(0x2041+i,0x2043+i,address+1+4u*map.count[i]);
        if(map.count[i])r[0x2020+16*i]|=8;
    }
    r[0x2812]=r[0x201F];r[0x2818]=r[0x202F];
    return SceneEntry{immediate+2,count,selected,streamed};
}

struct RootPrefix {
    bool valid{};
    std::uint32_t parent{},target{};
    Word mode{};
    std::uint32_t resource{};
    unsigned spawns{};
    SceneEntry entry{};
};
// Hidden far call in 0212CC (21310..2131A) passes allocated payload and
// full creation key to 024D27, not zero context. This sequential prefix
// stops at the first scene child registration, before object creation or event posting.
inline RootPrefix root_constructor_prefix_024D27(std::span<Word> r,
        std::span<Word> object,Word key_low,Word key_high) noexcept {
    using namespace care::runtime::menu_native;
    RootPrefix out{false,0x024D27,0x0294D8};
    if(object.size()<10||!cold_settings_0294D8(r).ok)return out;
    out.target=0x024EBD;
    const auto first=root_after_settings_024D27(r,object,key_low,key_high);
    if(!first||first->index!=0||first->raw[0]!=0||first->raw[3]||first->raw[4]||first->raw[5]!=0x8003)return out;
    // 024EBD: record mode and music ID before 00C021. FFFF skips 01C7D1.
    r[0x21FE]=first->raw[0];object[9]=first->raw[5];object[8]=first->raw[0];
    out.parent=0x024EBD;out.target=0x00C021;
    const auto header=decode_resource_header(r,first->resource);
    if(!header||!header->width||!header->height||!near_room(r,0x2822))return out;
    std::array<Word,3> segments{};
    // 00C190..00C1E7 push low, high and shift count 6 to 02BA5D.
    for(unsigned i=0;i<3;++i){
        const auto& p=header->segment_inputs[i];
        const auto base=std::uint32_t(p[0])|(std::uint32_t(p[1])<<16);
        if(base>0x3FFFFFu)return out;
        segments[i]=static_cast<Word>(base>>6);
    }
    if(!apply_resource_geometry_00C021(r,first->raw[0],*header))return out;
    for(unsigned i=0;i<3;++i)r[0x2820+i]=segments[i];
    out.parent=0x00C021;out.target=0x00C1FD;
    const auto map=scan_maps_00C1FD(r,*header);if(!map)return out;
    out.parent=0x0141D4;out.target=0x014568;
    if(!camera_prefix_0141D4(r,*header,*map))return out;
    out.parent=0x00C021;out.target=0x00C3C6;
    const auto entry=scene_entry_00C3C6(r,*header,*map);if(!entry)return out;
    out.entry=*entry;
    out.valid=true;out.parent=0x00C021;out.target=0x0212CC;
    out.mode=first->raw[0];out.resource=first->resource;out.spawns=first->count;
    return out;
}
} // namespace care::runtime::startup
