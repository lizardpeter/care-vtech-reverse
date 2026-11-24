#pragma once
#include <care/runtime/RetailSceneTransfer.hpp>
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

struct RootPrefix {
    bool valid{};
    std::uint32_t parent{},target{};
    Word mode{};
    std::uint32_t resource{};
    unsigned spawns{};
};
// Hidden far call in 0212CC (21310..2131A) passes allocated payload and
// full creation key to 024D27, not zero context. This sequential prefix
// stops at 00C1FD, before map scanning, object creation or event posting.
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
    out.valid=true;out.parent=0x00C021;out.target=0x00C1FD;
    out.mode=first->raw[0];out.resource=first->resource;out.spawns=first->count;
    return out;
}
} // namespace care::runtime::startup
