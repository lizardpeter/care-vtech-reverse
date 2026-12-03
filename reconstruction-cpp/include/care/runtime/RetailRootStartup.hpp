#pragma once
#include <care/runtime/RetailSceneTransfer.hpp>
#include <care/runtime/RetailCameraPosition.hpp>
#include <care/runtime/RetailStartupCore.hpp>
#include <array>

namespace care::runtime::startup {
inline constexpr bool generic_menu_mode(Word mode) noexcept {
    return mode==0x1D||mode==0x1A||mode==0x1C||mode==0x1B||mode==0x0F||mode==0x10||mode==0x11||mode==0x20||mode==0x1E;
}
inline constexpr bool rating_mode(Word mode) noexcept {
    return mode==0x21||mode==0x22||mode==0x23||mode==0x26;
}
inline constexpr bool alphabet_mode(Word mode) noexcept {return mode==0x12;}
inline constexpr bool number_matching_mode(Word mode) noexcept {return mode==0x18||mode==0x19;}
inline constexpr bool shape_sorter_mode(Word mode) noexcept {return mode>=0x14&&mode<=0x17;}
inline constexpr bool admitted_scene_mode(Word mode) noexcept {
    return !mode||generic_menu_mode(mode)||mode==0x13||alphabet_mode(mode)||shape_sorter_mode(mode)||number_matching_mode(mode)||rating_mode(mode);
}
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

// 01610D/016895/0161F7: the existing single 14-bit record is rewritten
// in place. Other records or record sizes still require the general store.
inline bool update_single_settings_01610D(std::span<Word> r,Word settings) noexcept {
    if(!near_room(r,0x27B7)||r[0x2305]!=10||r[0x2306]!=14||settings>0x3FFF||
       (r[0x2720]&0xC000)!=0x8000||r[0x2721]!=2||r[0x27B6]!=settings_checksum_0161B5(r)||
       std::any_of(r.begin()+0x2722,r.begin()+0x27B6,[](Word w){return w!=0;})||r[0x27B7])return false;
    r[0x21FD]=settings;r[0x2720]=static_cast<Word>(0x8000|settings);
    r[0x27B6]=settings_checksum_0161B5(r);return true;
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

// 024F3F -> 01C7D1(8003,0028,7FF0,3). Cold, inactive music,
// bank 1: 01C87C resolves the negative ID through 8:0BE5, and 00AD8B
// selects the loaded resource tables. The verified sequence catalog has 27
// IDs; validate each actual far pointer instead of a per-mode whitelist.
// No sample playback is implied.
inline bool start_opening_music_01C7D1(std::span<Word> r,Word id,Word gain,Word priority=0x7FF0) noexcept {
    using namespace menu_native;
    if(!near_room(r,0x3405)||r[0x2178]!=1||(r[0x2232]&1)||r[0x2199]!=0xFFFF||(id<0x8000||id>0x801A)||!room(r,0x80BE5,2))return false;
    const auto table=far(r[0x80BE6],r[0x80BE5]);
    const unsigned slot=2u*(id&0x7FFF);
    if(!table||!room(r,*table+slot,2))return false;
    const Word offset=r[*table+slot],segment=r[*table+slot+1];
    const auto song=far(segment,offset);if(!song||*song<0x8000||!room(r,*song))return false;
    for(unsigned i=0;i<4;++i){r[0x22E2+2*i]=0;r[0x22E3+2*i]=std::array<Word,4>{0x20B4,0x20C4,0x20E4,0x2123}[i];}
    r[0x225E]=std::min<Word>(gain,127);r[0x2232]|=0x201;
    r[0x2235]=r[0x2233]=segment;r[0x2236]=r[0x2234]=offset;
    r[0x3404]=0x160;r[0x3405]=0xC000;r[0x2199]=id;r[0x219A]=priority;
    return true;
}
// Cold C809 branch for the opening scene. Both page RAM tables are
// copied even when the second PPU layer is disabled. The original
// C982 uses exclusive row/column bounds; only equal-size zero-origin
// rings are admitted by this path.
inline bool finish_opening_pages_00C809(std::span<Word> r) noexcept {
    using namespace menu_native;
    if(!near_room(r,0x3E03)||!admitted_scene_mode(r[0x2052])||r[0x201A]||(r[0x2085]&&!rating_mode(r[0x2052])&&!shape_sorter_mode(r[0x2052])&&!alphabet_mode(r[0x2052])))return false;
    std::array<std::uint32_t,2> source{};
    for(unsigned i=0;i<2;++i){
        const auto p=0x201D+16*i,cam=0xDDE + 8*i;
        const auto src=far(r[0x2043+i],r[0x2041+i]);
        if(!src||*src<0x8000||!room(r,*src,512)||r[p+6]!=16||r[p+7]!=16||(r[p+8]<16||r[p+9]!=32)||
           r[cam]||(!alphabet_mode(r[0x2052])&&r[cam+1])||(r[0x2052]!=0x13&&!alphabet_mode(r[0x2052])&&(r[cam+4]||r[cam+5]))||r[p]>=0x2800||512u>0x2800u-r[p])return false;
        source[i]=*src;
    }
    // Explicit logical video clock quantum, not an original ISR or timing claim.
    ++r[0x1408];
    r[0x2813]=r[0x2020];r[0x2819]=r[0x2030];r[0x2842]=1;r[0x2051]=1;
    if(!apply_scroll_prefix_00C809(r))return false;
    for(unsigned i=0;i<2;++i){
        const auto p=0x201D+16*i;const auto dest=r[p];
        r[0x208C]=static_cast<Word>(source[i]);r[0x208D]=static_cast<Word>(source[i]>>16);
        r[0x208E]=32;r[0x208F]=16;r[0x2090]=dest;r[0x2091]=32;r[0x2092]=16;
        r[0x2093]=32;r[0x2094]=16;r[0x2095]=r[0x2096]=r[0x2097]=r[0x2098]=0;
        if(alphabet_mode(r[0x2052])){const unsigned cam=0xDDE + 8*i;
            if(!copy_ring_00C982(r,r,{source[i],dest,r[p+9],r[p+8],32,16,unsigned(r[cam]/16)%r[p+9],unsigned(r[cam+1]/16)%r[p+8],0,0,32,16}))return false;
        }else for(unsigned y=0;y<16;++y)std::copy_n(r.begin()+source[i]+32*y,32,r.begin()+dest+32*y);
        r[0x3E00]=static_cast<Word>(source[i]+512);r[0x3E01]=static_cast<Word>((source[i]+512)>>16);
        r[0x3E02]=0;r[0x3E03]=static_cast<Word>(dest+512);r[p+4]=r[p+5]=0;
    }
    // Palette remains white until the original 0100 handler fades it in.
    r[0x22D4]=0;r[0x22D5]|=0x10;return true;
}
// 00D7BF/00D8E5: finite original fade sequence with explicit host video
// quanta. Each channel uses the original 5-bit formula and keeps bit 15.
inline bool fade_in_00D7BF(std::span<Word> r,Word mode,Word speed) noexcept {
    using namespace menu_native;
    if(!admitted_scene_mode(mode)||!near_room(r,0x2FFF)||!room(r,0xADA7+2u*mode,2))return false;
    const auto palette=far(r[0xADA7+2u*mode],r[0xADA8+2u*mode]);
    if(!palette||!room(r,*palette+0x2C,256))return false;
    const unsigned step=32u/std::max<unsigned>(speed,1);if(!step)return false;
    ++r[0x1408];std::copy_n(r.begin()+0x255,0x400,r.begin()+0x2C00);
    std::fill_n(r.begin()+0x2B00,256,Word{0x7FFF});
    auto level=[&](unsigned f){
        ++r[0x1408];
        for(unsigned i=0;i<256;++i){
            const Word c=r[*palette+0x2C+i];Word out=c&0x8000;
            for(unsigned shift:{0u,5u,10u})out|=static_cast<Word>((31u-((31u-((c>>shift)&31u))*f>>5))<<shift);
            r[0x2B00+i]=out;
        }
    };
    for(unsigned f=0;f<31;f+=step)level(f);
    level(31);r[0x201A]=0;return true;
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
    // 024EBD: initial previous mode FFFF does NOT skip the music call.
    if((r[0x21FD]&4)&&object[8]!=0&&object[8]!=0x1A&&first->raw[5]!=0xFFFF){
        out.target=0x01C7D1;
        if(!start_opening_music_01C7D1(r,first->raw[5],first->raw[6]))return out;
    }
    // Record the selected mode and music ID before scene loading.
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
