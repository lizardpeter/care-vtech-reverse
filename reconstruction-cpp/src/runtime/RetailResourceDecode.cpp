#include <care/runtime/RetailResourceDecode.hpp>
#include <care/platform/RetailWordOperations.hpp>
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
constexpr std::uint32_t linear(Word segment,Word offset) noexcept {
 return (std::uint32_t(segment&0x3Fu)<<16)|offset;
}
struct Pair {Word low{},high{};};
bool pair_at(std::span<const Word> ram,Word segment,Word offset,Pair& out) noexcept {
 // Ghidra resolves the DS bank before the 16-bit offset calculation.
 // The adjacent-word access at FFFF has unresolved boundary semantics.
 if(offset==0xFFFF)return false;
 const auto p=linear(segment,offset);
 if(!room(ram,p,2))return false;
 out={ram[p],ram[p+1]};return true;
}
bool indexed_pair(std::span<const Word> ram,Pair base,Word index,Pair& out) noexcept {
 const Word offset=static_cast<Word>(std::uint32_t(base.low)+2u*index);
 return pair_at(ram,base.high,offset,out);
}
bool store_pair(std::span<Word> ram,Pair base,Word index,Word high_out,Word low_out) noexcept {
 const Word offset=static_cast<Word>(std::uint32_t(base.low)+2u*index);
 if(offset==0xFFFF||!room(ram,high_out)||!room(ram,low_out))return false;
 const auto p=linear(base.high,offset);
 if(!room(ram,p,2))return false;
 // Preserve retail evaluation/write order even if outputs alias source.
 ram[low_out]=ram[p];ram[high_out]=ram[p+1];return true;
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

// LOW-ROM 0x01A60E: select explicit data segment and read one word.
Result fn_01A60E(State& s,Args a) noexcept {
    const auto address=linear(a[1],a[0]);
    if(!room(s.ram,0x3D2F)||!room(s.ram,address))return {};
    s.ram[0x3D2F]=a[1];
    return done(s.ram[address]);
}

// 0x025D29 and 0x01A618 have identical visible source order:
// select source segment and copy through an unsigned carry-tested loop.
// !CARRY2(i, ~last) means i <= last, not i < last. FFFF would wrap
// the original induction variable forever; reject it before any write.
Result far_to_near(State& s,Args a) noexcept {
    if(a[3]==0xFFFF||!room(s.ram,0x3D2F))return {};
    const auto count=std::uint32_t(a[3])+1;
    const auto source=linear(a[1],a[0]);
    if(!room(s.ram,source,count)||source+count>0x400000u||
       !room(s.ram,a[2],count)||std::uint32_t(a[2])+count>0x10000u)return {};
    s.ram[0x3D2F]=a[1];
    return {care::platform::copy_far_to_near_025d29(
        s.ram,{a[1],a[0]},a[2],static_cast<Word>(count)),0};
}
Result fn_01A618(State& s,Args a) noexcept {return far_to_near(s,a);}
Result fn_025D29(State& s,Args a) noexcept {return far_to_near(s,a);}

Result fn_025D3B(State& s,Args a) noexcept {
    if(a[3]==0xFFFF||!room(s.ram,0x3D2F))return {};
    const auto count=std::uint32_t(a[3])+1;
    const auto destination=linear(a[2],a[1]);
    if(!room(s.ram,destination,count)||destination+count>0x400000u||
       !room(s.ram,a[0],count)||std::uint32_t(a[0])+count>0x10000u)return {};
    s.ram[0x3D2F]=a[2];
    return {care::platform::copy_near_to_far_025d3b(
        s.ram,a[0],{a[2],a[1]},static_cast<Word>(count)),0};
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
Result fn_02697D(State& s,Args a) noexcept {
    Pair base{};
    if(!pair_at(s.ram,0,0xFFC8,base))return {};
    return {store_pair(s.ram,base,a[0],a[1],a[2]),0};
}
Result fn_0269DF(State& s,Args a) noexcept {
    Pair base{},next{};
    if(!pair_at(s.ram,0,0xFFC8,base)||!indexed_pair(s.ram,base,2,next))return {};
    return {store_pair(s.ram,next,static_cast<Word>(a[0]&0x3FFF),a[1],a[2]),0};
}
Result fn_01C4A5(State& s,Args a) noexcept {
    if(!room(s.ram,0x2178))return {};
    Pair base{0x0BE5,8},next{};
    if(s.ram[0x2178]==0&&!pair_at(s.ram,0,0xFFC8,base))return {};
    if(!indexed_pair(s.ram,base,a[0],next))return {};
    return {store_pair(s.ram,next,static_cast<Word>(a[1]&0x3FFF),a[2],a[3]),0};
}
} // namespace

std::optional<SampleAddress> resolve_sample_address(
    std::span<const Word> ram,Word descriptor) noexcept {
    if(descriptor==0xFFFF||
       ((descriptor&0x4000u)==0))return std::nullopt;
    Pair base{},next{},sample{};
    if(descriptor>=0xC000){
        // The high-descriptor branch of 0x01C578 invokes 0x01C4A5(2,id).
        if(!room(ram,0x2178))return std::nullopt;
        base={0x0BE5,8};
        if(ram[0x2178]==0&&!pair_at(ram,0,0xFFC8,base))
            return std::nullopt;
    }else if(!pair_at(ram,0,0xFFC8,base))return std::nullopt;
    if(!indexed_pair(ram,base,2,next)||
       !indexed_pair(ram,next,static_cast<Word>(descriptor&0x3FFF),sample))
        return std::nullopt;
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
