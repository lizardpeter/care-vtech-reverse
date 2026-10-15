#include <care/runtime/RetailResourceDecode.hpp>
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
namespace care::runtime::resources {
namespace {
[[nodiscard]] bool room(std::span<const Word> r,std::uint32_t pos,std::uint32_t n=1) noexcept {
 return pos<=r.size() && n<=r.size()-pos;
}
[[nodiscard]] Result done(Word w=0) noexcept {return {true,w};}

// LOW-ROM 0x00A5A2: stop one SPG2xx channel by clearing its mask.
// The original uses a 16-bit wrapped word-addressed mask lookup.
Result fn_00A5A2(State& s,Args a) noexcept {
    auto& r=s.ram;
    const Word table=static_cast<Word>(a[0]-0x5DD7u);
    if(!room(r,0x3D2F)||!room(r,0x3400)||!room(r,table))return {};
    const Word mask=r[table];
    r[0x3D2F]=0;
    r[0x3400]=static_cast<Word>(r[0x3400]&~mask);
    return done();
}

// LOW-ROM 0x00A7CC: copy twenty command words into staging RAM.
Result fn_00A7CC(State& s,Args) noexcept {
    auto& r=s.ram;
    if(!room(r,0x2257)||!room(r,0x2242,20))return {};
    const std::uint32_t start=r[0x2257];
    if(!room(r,start,20))return {};
    // The retail body uses forward copying, not memmove semantics.
    for(std::size_t i=0;i<20;++i)r[0x2242+i]=r[start+i];
    return done();
}

// LOW-ROM 0x02697D: first-level sample bank pair lookup. FUN_026A70(4)
// reads the base at (4*2-0x40) in wrapped word-addressed memory.
Result fn_02697D(State& s,Args a) noexcept {
    auto& r=s.ram;
    constexpr Word base_pointer=static_cast<Word>(8u-0x40u);
    if(!room(r,base_pointer,2)||!room(r,a[1])||!room(r,a[2]))return {};
    const std::uint32_t src=std::uint32_t(r[base_pointer])+2u*a[0];
    if(!room(r,src,2))return {};
    const Word low=r[src],high=r[src+1];
    r[a[2]]=low;
    r[a[1]]=high;
    return done();
}

// LOW-ROM 0x0269DF: second-level sample bank pair lookup. Its nested
// FUN_02697D(2) resolves the first pair before the masked sample index.
Result fn_0269DF(State& s,Args a) noexcept {
    auto& r=s.ram;
    constexpr Word base_pointer=static_cast<Word>(8u-0x40u);
    if(!room(r,base_pointer,2)||!room(r,a[1])||!room(r,a[2]))return {};
    const std::uint32_t first=std::uint32_t(r[base_pointer])+4u;
    if(!room(r,first,2))return {};
    const std::uint32_t second=std::uint32_t(r[first])+2u*(a[0]&0x3fffu);
    if(!room(r,second,2))return {};
    const Word low=r[second],high=r[second+1];
    r[a[2]]=low;
    r[a[1]]=high;
    return done();
}

// LOW-ROM 0x01C4A5: primary resource-bank pair decoding. DAT_002178
// chooses dynamic bank pointer versus the original fixed 0x0BE5 table.
Result fn_01C4A5(State& s,Args a) noexcept {
    auto& r=s.ram;
    if(!room(r,0x2178)||!room(r,a[2])||!room(r,a[3]))return {};
    constexpr Word base_pointer=static_cast<Word>(8u-0x40u);
    const bool dynamic=(r[0x2178]==0);
    if(dynamic&&!room(r,base_pointer,2))return {};
    const std::uint32_t base=dynamic?r[base_pointer]:0x0BE5u;
    const std::uint32_t first=base+2u*a[0];
    if(!room(r,first,2))return {};
    const std::uint32_t second=std::uint32_t(r[first])+2u*(a[1]&0x3fffu);
    if(!room(r,second,2))return {};
    const Word low=r[second],high=r[second+1];
    r[a[3]]=low;
    r[a[2]]=high;
    return done();
}
} // namespace
std::span<const Entry> functions() noexcept {
 static constexpr std::array<Entry,5> table{{
 {0x00A5A2,1,&fn_00A5A2},
 {0x00A7CC,0,&fn_00A7CC},
 {0x01C4A5,4,&fn_01C4A5},
 {0x02697D,3,&fn_02697D},
 {0x0269DF,3,&fn_0269DF}
 }};
 return table;
}
Result invoke(std::uint32_t addr,State& s,Args a) noexcept {
 const auto es=functions();
 const auto it=std::lower_bound(es.begin(),es.end(),addr,
  [](const Entry& e,std::uint32_t t){return e.original_word<t;});
 return it!=es.end() && it->original_word==addr?it->implementation(s,a):Result{};
}
} // namespace care::runtime::resources
