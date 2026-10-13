#include <care/runtime/RetailLinkedPrimitives.hpp>
#include <algorithm>
#include <cstddef>
namespace care::runtime::linked {
namespace {
[[nodiscard]] bool range(const State& s,std::uint32_t start,std::size_t count=1) noexcept {
    return start<=s.ram.size() && count<=s.ram.size()-start;
}
[[nodiscard]] Result update_add(State& s,Args a,bool include_high) noexcept {
    if(!range(s,a[0])||!range(s,a[1]))return {};
    const std::uint32_t total=std::uint32_t(s.ram[a[1]])+a[2];
    const auto carry=static_cast<Word>(total>>16);
    s.ram[a[1]]=static_cast<Word>(total);
    s.ram[a[0]]=static_cast<Word>(s.ram[a[0]]+(include_high?a[3]:0)+carry);
    return {true,s.ram[a[1]]};
}
}
Result fn_0160B7(State& s,Args a) noexcept {return update_add(s,a,false);}
Result fn_017518(State& s,Args a) noexcept {return update_add(s,a,false);}
Result fn_017526(State& s,Args a) noexcept {return update_add(s,a,true);}
Result fn_01A388(State& s,Args a) noexcept {
    auto at=0x2b00u+(a[0]&0xffu);if(!range(s,at))return {};
    s.ram[at]|=0x8000;return {true,s.ram[at]};
}
Result fn_01A396(State& s,Args a) noexcept {
    auto at=0x2b00u+(a[0]&0xffu);if(!range(s,at))return {};
    s.ram[at]=a[1];return {true,s.ram[at]};
}
Result fn_01A3C6(State& s,Args a) noexcept {
    auto at=a[1]==1?0x2812u:a[1]==2?0x2818u:0u;
    if(!at)return {true,0};
    if(!range(s,at))return {};
    s.ram[at]=static_cast<Word>((s.ram[at]&0xcfff)|((a[0]&3u)<<12));
    return {true,s.ram[at]};
}
Result fn_01A67B(State& s,Args a) noexcept {
    if(!range(s,0x17))return {};
    std::uint32_t at=0x200u+s.ram[0x17]+(a[0]&0xffu);
    if(!range(s,at))return {};
    s.ram[at]|=0x8000;return {true,s.ram[at]};
}
Result fn_01C42B(State& s,Args a) noexcept {
    std::uint32_t x=a[0];
    for(auto base:{0x2179u,0x217du,0x2181u,0x2185u,0x2189u})if(!range(s,base+x))return {};
    s.ram[0x2179u+x]=0xffff;s.ram[0x217du+x]=0;
    s.ram[0x2181u+x]=0xffff;s.ram[0x2185u+x]=0xffff;
    s.ram[0x2189u+x]=0xffff;return {true,0};
}
Result fn_01C546(State& s,Args a) noexcept {
    const auto x=std::uint32_t(a[2]);
    for(auto base:{0x2179u,0x217du,0x2181u,0x2185u,0x2189u})if(!range(s,base+x))return {};
    s.ram[0x2179u+x]=a[0];s.ram[0x217du+x]=a[1];
    s.ram[0x2181u+x]=a[2];s.ram[0x2185u+x]=static_cast<Word>((a[0]<<4)|a[2]);
    s.ram[0x2189u+x]=static_cast<Word>(a[3]!=0);return {true,0};
}
Result fn_01FF22(State& s,Args a) noexcept {
    if(!range(s,8,2)||!range(s,a[2]))return {};
    s.ram[8]=a[0];s.ram[9]=a[1];s.ram[a[2]]=0xffff;return {true,0};
}
std::span<const Entry> functions() noexcept {
    static constexpr Entry entries[]={
      {0x0160B7,fn_0160B7},{0x017518,fn_017518},{0x017526,fn_017526},
      {0x01A388,fn_01A388},{0x01A396,fn_01A396},{0x01A3C6,fn_01A3C6},
      {0x01A67B,fn_01A67B},{0x01C42B,fn_01C42B},{0x01C546,fn_01C546},
      {0x01FF22,fn_01FF22},
    };return entries;
}
Result invoke(std::uint32_t word,State& s,Args a) noexcept {
    auto e=functions();auto it=std::lower_bound(e.begin(),e.end(),word,
        [](const Entry& entry,std::uint32_t target){return entry.word<target;});
    if(it==e.end()||it->word!=word)return {};
    return it->function(s,a);
}
}
