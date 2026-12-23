#pragma once
#include <care/activities/ShapeSorterCollision.hpp>
#include <algorithm>

namespace care::activities::shape_native {
// Bounded zero-displacement slice of E227/E5AD. In the retail groups 37
// (targets) and 3A (falling shapes), the first collision record is a
// broad rectangle (type 0), and the second repeats its four coordinates
// with a typed tag. Empty animation frames have no collision records.
// No swept, wrapped-overlap, general multi-box or scene-geometry claim.
struct SpriteRect {
    Word type{},left{},top{},right{},bottom{};
};
struct SpriteGeometry { bool ok{},has_box{}; SpriteRect box{}; };
inline constexpr std::uint32_t far_words(Word segment,Word offset) noexcept {
    return (std::uint32_t(segment)<<16)|offset;
}
inline constexpr unsigned sprite_record(unsigned i) noexcept {return 0x655+16*i;}
inline bool owned_sprite(std::span<const Word> r,unsigned i) noexcept {
    return i<100&&(r[sprite_record(i)+2]||r[sprite_record(i)+3]);
}
inline SpriteGeometry sprite_geometry(std::span<const Word> r,unsigned i,bool allow_zero_tag=false,bool allow_wrapped_endpoints=false) noexcept {
    if(i>=100||r.size()<=0xd94)return {};
    if(!owned_sprite(r,i))return {true,false,{}};
    const auto p=sprite_record(i);
    const auto h=far_words(r[p+14],r[p+15]);
    if(h<0x8000||h>=r.size()||r.size()-h<11)return {};
    if(!r[h+8])return {true,false,{}};
    if(r[h+8]!=2)return {};
    const auto source=far_words(r[h+10],r[h+9]);
    const auto off=4u*unsigned(r[h+7]);
    if(source<0x8000||source>=r.size()||off>r.size()-source||
       r.size()-source-off<10)return {};
    const auto a=source+off;
    if(r[a]||(!allow_zero_tag&&!r[a+5])||!std::equal(r.begin()+a+1,r.begin()+a+5,r.begin()+a+6))return {};
    const Word l=word(unsigned(r[p+5])+r[a+1]),t=word(unsigned(r[p+6])+r[a+2]);
    const Word u=word(unsigned(r[p+5])+r[a+3]),v=word(unsigned(r[p+6])+r[a+4]);
    // An interval crossing the 16-bit seam is outside this slice.
    // Alphabet additionally admits raw wrapped endpoints (E227/E5AD compare
    // these as words, without splitting a modular interval).
    if((l>u||t>v)&&!allow_wrapped_endpoints)return {};
    return {true,true,{r[a+5],l,t,u,v}};
}
// Raw E6D8/E6E5/E6F8/E704 compare unsigned word coordinates: source
// left/top <= target right/bottom, source right/bottom > target left/top.
inline constexpr bool sprite_overlap(const SpriteRect& a,const SpriteRect& b) noexcept {
    return a.left<=b.right&&a.right>b.left&&a.top<=b.bottom&&a.bottom>b.top;
}
inline constexpr std::array<Word,8> sprite_intersection(const SpriteRect& a,
    const SpriteRect& b,Word low,Word high) noexcept {
    return {a.type,low,high,b.type,std::max(a.left,b.left),std::max(a.top,b.top),
            std::min(a.right,b.right),std::min(a.bottom,b.bottom)};
}

// A bounded implementation of the spatial service consumed by F559/F596.
// Uses the actual sprite records and frame addresses on the live word bus.
// Scratch state used by unrelated swept collision callers is not reproduced.
class PairedSpriteKernels {
    std::span<Word> ram_;
    SpriteRect source_{};
    std::array<std::array<Word,8>,100> results_{};
    std::array<Word,100> indices_{};
    unsigned count_{},cursor_{};
    bool allow_zero_tag_{},allow_wrapped_endpoints_{};
public:
    explicit PairedSpriteKernels(std::span<Word> ram,bool allow_zero_tag=false,bool allow_wrapped_endpoints=false):ram_(ram),allow_zero_tag_(allow_zero_tag),allow_wrapped_endpoints_(allow_wrapped_endpoints){}
    std::optional<bool> begin_sprites(Word sprite,Word dx,Word dy) noexcept {
        if(ram_.size()<=0x2053||dx||dy)return {};
        ram_[0xd9f]=sprite;ram_[0xdd1]=ram_[0xdd2]=0;count_=cursor_=0;
        if(sprite>=100||!owned_sprite(ram_,sprite))return false;
        const auto source=sprite_geometry(ram_,sprite,allow_zero_tag_,allow_wrapped_endpoints_);
        if(!source.ok)return {};
        if(!source.has_box)return false;
        source_=source.box;
        // Validate before flag updates; malformed or unsupported candidates
        // are a host-side failure, never reported as "no collision".
        for(unsigned i=0;i<100;++i){
            const auto p=sprite_record(i);
            if(i==sprite||!owned_sprite(ram_,i)||!(ram_[p+4]&0x800))continue;
            const auto candidate=sprite_geometry(ram_,i,allow_zero_tag_,allow_wrapped_endpoints_);
            if(!candidate.ok)return {};
            if(!candidate.has_box||!sprite_overlap(source_,candidate.box))continue;
            indices_[count_]=word(i);
            results_[count_++]=sprite_intersection(source_,candidate.box,ram_[p+2],ram_[p+3]);
        }
        for(unsigned i=0;i<100;++i)if(owned_sprite(ram_,i))ram_[sprite_record(i)+4]&=0xfdff;
        for(unsigned i=0;i<count_;++i)ram_[sprite_record(indices_[i])+4]|=0x200;
        ram_[0xdd1]=word(count_);
        if(count_){ram_[0xdaa]=ram_[0xda4]=ram_[0xdaf]=0;}
        return count_!=0;
    }
    std::optional<bool> next_sprite(std::span<Word> out) noexcept {
        if(ram_.size()<=0xdd2||out.size()<8)return {};
        if(cursor_==count_)return false;
        const auto i=cursor_++;
        std::copy(results_[i].begin(),results_[i].end(),out.begin());
        ram_[0xdaa]=indices_[i];ram_[0xdd1]=word(count_-cursor_);ram_[0xdd2]=1;
        return true;
    }
    std::optional<bool> begin_scene(Word sprite,Word dx,Word dy) noexcept {
        if(ram_.size()<=0x2053||dx||dy)return {};
        ram_[0xd9f]=sprite;ram_[0xdae]=0;
        // D01F returns zero immediately when the scene geometry count
        // is zero. All four retail Shape Sorter headers have that count.
        if(ram_[0x2053])return {};
        return false;
    }
    std::optional<bool> next_scene(std::span<Word>) noexcept {
        if(ram_.size()<=0x2053||ram_[0x2053])return {};
        return false;
    }
};
inline Collision target_collision_live(std::span<Word> ram,Word sprite) noexcept {
    PairedSpriteKernels kernels(ram);
    return target_collision_027F16(ram,sprite,kernels);
}
} // namespace care::activities::shape_native
