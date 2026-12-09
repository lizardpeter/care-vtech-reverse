#include <care/runtime/RetailResourceDecode.hpp>
#include <care/runtime/NearMemory.hpp>
#include <care/platform/RetailWordOperations.hpp>
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
namespace care::runtime::resources {
using care::runtime::NearMemory;
namespace {
[[nodiscard]] bool room(std::span<const Word> r,std::uint32_t pos,std::uint32_t n=1) noexcept {
 return pos<=r.size() && n<=r.size()-pos;
}
[[nodiscard]] Result done(Word w=0) noexcept {return {true,w};}
constexpr std::uint32_t linear(Word segment,Word offset) noexcept {
 return (std::uint32_t(segment&0x3Fu)<<16)|offset;
}
struct Pair {Word low{},high{};};
// A two-word far entry ds:[offset], ds:[offset+1] as the original reads it:
// the second offset is a plain 16-bit increment (no carry into DS). Reads
// beyond the memory provided are open bus (0).
Word far_word(std::span<const Word> ram,Word segment,Word offset) noexcept {
 const auto p=linear(segment,offset);
 return p<ram.size()?ram[p]:Word{0};
}
bool pair_at(std::span<const Word> ram,Word segment,Word offset,Pair& out) noexcept {
 out={far_word(ram,segment,offset),far_word(ram,segment,static_cast<Word>(offset+1))};
 return true;
}
// Entry `index` of a far table {low = offset, high = segment}.
bool indexed_pair(std::span<const Word> ram,Pair base,Word index,Pair& out) noexcept {
 return pair_at(ram,base.high,static_cast<Word>(std::uint32_t(base.low)+2u*index),out);
}
// 0x026A70: entry `index` of the system-ROM table at 3F:(2*index - 0x40).
Pair system_table_026A70(std::span<const Word> ram,Word index) noexcept {
 Pair out{};
 (void)pair_at(ram,0x3F,static_cast<Word>(2u*index-0x40u),out);
 return out;
}
// Stores entry `index` to two near pointers in the original order: read the
// low word, store it to *low_out, then read the high word (which may have
// just been overwritten) and store it to *high_out. Writes above RAM are
// ignored, as on the cartridge.
bool store_pair(std::span<Word> ram,Pair base,Word index,Word high_out,Word low_out) noexcept {
 NearMemory m(ram);if(!m.valid())return false;
 const Word offset=static_cast<Word>(std::uint32_t(base.low)+2u*index);
 m.write(low_out,far_word(ram,base.high,offset));
 m.write(high_out,far_word(ram,base.high,static_cast<Word>(offset+1)));
 return true;
}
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

// LOW-ROM 0x00A7CC: forward copy 20 words from the selected far
// source (0x2256:0x2257) into staging RAM. Original advances the bank
// when the source offset crosses FFFF.
Result fn_00A7CC(State& s,Args) noexcept {
    auto& r=s.ram;
    if(!room(r,0x2256,2))return {};
    return {care::platform::copy_far_source_0174c7(
        r,0x2242,{r[0x2256],r[0x2257]},20),0};
}

// LOW-ROM 0x01A60E: DS = a1 (written through 0x3D2F), return ds:[a0].
Result fn_01A60E(State& s,Args a) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    m.write(0x3D2F,a[1]);
    return done(m.read_far((std::uint32_t(a[1]&0x3Fu)<<16)|a[0]));
}

// 0x025D29 and 0x01A618 are the same code: DS = a1 through 0x3D2F, then
// copy a3 words from ds:[a0++] to [a2++]. The loop is `cmp i,count; JB`,
// i.e. while i < count (Ghidra's carry drops the +1 and shows i <= count).
Result far_to_near(State& s,Args a) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    m.write(0x3D2F,a[1]);
    return {care::platform::copy_far_to_near_025d29(s.ram,{a[1],a[0]},a[2],a[3]),0};
}
Result fn_01A618(State& s,Args a) noexcept {return far_to_near(s,a);}
Result fn_025D29(State& s,Args a) noexcept {return far_to_near(s,a);}

// 0x025D3B: DS = a2 through 0x3D2F, then copy a3 words from [a0++] to
// ds:[a1++] (while i < count, as above).
Result fn_025D3B(State& s,Args a) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    m.write(0x3D2F,a[2]);
    return {care::platform::copy_near_to_far_025d3b(s.ram,a[0],{a[2],a[1]},a[3]),0};
}

// LOW-ROM 0x01A68C: test 14 descriptor words in the explicit DS=3F
// region. Two header checks, followed by exactly twelve stride-two words.
Result fn_01A68C(State& s,Args) noexcept {
    auto& r=s.ram;
    if(!room(r,0x3D2F)||!room(r,linear(0x3F,0xFFC1))||
       !room(r,linear(0x3F,0xFFC3)))return {};
    const auto valid=[&](Word offset) noexcept {
        return (r[linear(0x3F,offset)]&0xFFF0)==0x0030;
    };
    const bool headers=valid(0xFFC1)&&valid(0xFFC3);
    if(headers&&!room(r,linear(0x3F,0xFFDD)))return {};
    r[0x3D2F]=0x3F;
    if(!headers)return done(0xFFFF);
    for(Word i=0;i<12;++i)
        if(!valid(static_cast<Word>(0xFFC7+2*i)))return done(0xFFFF);
    return done(0);
}

// 0x026A70(4) returns a near-table pair at FFC8/FFC9. The next
// dereference explicitly selects the HIGH word's low six segment bits.
// 0x02697D(index, pHigh, pLow): the far table whose base is system-ROM entry
// 4 (0x026A70), entry `index` stored to *pLow then *pHigh.
Result fn_02697D(State& s,Args a) noexcept {
    const Pair base=system_table_026A70(s.ram,4);
    return {store_pair(s.ram,base,a[0],a[1],a[2]),0};
}
// 0x0269DF(index, pHigh, pLow): through 0x02697D(2): entry index & 0x3FFF of
// the table found at entry 2 of the system-ROM-based table.
Result fn_0269DF(State& s,Args a) noexcept {
    Pair next{};
    (void)indexed_pair(s.ram,system_table_026A70(s.ram,4),2,next);
    return {store_pair(s.ram,next,static_cast<Word>(a[0]&0x3FFF),a[1],a[2]),0};
}
// 0x01C4A5(i, j, pHigh, pLow): base is system-ROM entry 4 when [0x2178] is 0,
// else 0x0008:0x0BE5; entry i of that table, then entry j & 0x3FFF of the
// table it names, stored to *pLow then *pHigh.
Result fn_01C4A5(State& s,Args a) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    const Pair base=m.read(0x2178)==0?system_table_026A70(s.ram,4):Pair{0x0BE5,8};
    Pair next{};
    (void)indexed_pair(s.ram,base,a[0],next);
    return {store_pair(s.ram,next,static_cast<Word>(a[1]&0x3FFF),a[2],a[3]),0};
}
} // namespace

std::optional<SampleAddress> resolve_sample_address(
    std::span<const Word> ram,Word descriptor) noexcept {
    if(descriptor==0xFFFF||
       ((descriptor&0x4000u)==0))return std::nullopt;
    Pair next{},sample{};
    // The high-descriptor branch of 0x01C578 invokes 0x01C4A5(2,id), whose
    // base depends on [0x2178]; the other branch uses 0x0269DF's chain.
    if(descriptor>=0xC000&&!room(ram,0x2178))return std::nullopt;
    const Pair base=(descriptor>=0xC000&&ram[0x2178]!=0)?Pair{0x0BE5,8}:system_table_026A70(ram,4);
    (void)indexed_pair(ram,base,2,next);
    (void)indexed_pair(ram,next,static_cast<Word>(descriptor&0x3FFF),sample);
    return SampleAddress{sample.high,sample.low};
}

std::span<const Entry> functions() noexcept {
 static constexpr std::array<Entry,10> table{{
 {0x00A5A2,1,&fn_00A5A2},
 {0x00A7CC,0,&fn_00A7CC},
 {0x01A60E,2,&fn_01A60E},
 {0x01A618,4,&fn_01A618},
 {0x01A68C,0,&fn_01A68C},
 {0x01C4A5,4,&fn_01C4A5},
 {0x025D29,4,&fn_025D29},
 {0x025D3B,4,&fn_025D3B},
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
