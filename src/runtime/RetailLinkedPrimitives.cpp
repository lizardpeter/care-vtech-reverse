#include <care/runtime/RetailLinkedPrimitives.hpp>
#include <care/runtime/NearMemory.hpp>
#include <algorithm>
#include <cstddef>
namespace care::runtime::linked {
using care::runtime::NearMemory;
namespace {
[[nodiscard]] bool range(const State& s,std::uint32_t start,std::size_t count=1) noexcept {
    return start<=s.ram.size() && count<=s.ram.size()-start;
}
}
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
// Sets bit 15 of word 0x200 + [0x0017] + (arg & 0xFF), a 16-bit address.
Result fn_01A67B(State& s,Args a) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    const auto at=static_cast<Word>((a[0]&0xffu)+m.read(0x17)+0x200u);
    m.write(at,static_cast<Word>(m.read(at)|0x8000));return {true,m.read(at)};
}
// Clears voice slot x of the five parallel tables (16-bit addresses).
Result fn_01C42B(State& s,Args a) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    const Word x=a[0];
    m.write(static_cast<Word>(x+0x2179),0xffff);m.write(static_cast<Word>(x+0x217d),0);
    m.write(static_cast<Word>(x+0x2181),0xffff);m.write(static_cast<Word>(x+0x2185),0xffff);
    m.write(static_cast<Word>(x+0x2189),0xffff);return {true,0};
}
// Fills voice slot x = arg2 of the five parallel tables (16-bit addresses).
Result fn_01C546(State& s,Args a) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    const Word x=a[2];
    m.write(static_cast<Word>(x+0x2179),a[0]);m.write(static_cast<Word>(x+0x217d),a[1]);
    m.write(static_cast<Word>(x+0x2181),x);m.write(static_cast<Word>(x+0x2185),static_cast<Word>((a[0]<<4)|x));
    m.write(static_cast<Word>(x+0x2189),static_cast<Word>(a[3]!=0));return {true,0};
}
std::span<const Entry> functions() noexcept {
    static constexpr Entry entries[]={
      {0x01A388,fn_01A388},{0x01A396,fn_01A396},{0x01A3C6,fn_01A3C6},
      {0x01A67B,fn_01A67B},{0x01C42B,fn_01C42B},{0x01C546,fn_01C546},
    };return entries;
}
Result invoke(std::uint32_t word,State& s,Args a) noexcept {
    auto e=functions();auto it=std::lower_bound(e.begin(),e.end(),word,
        [](const Entry& entry,std::uint32_t target){return entry.word<target;});
    if(it==e.end()||it->word!=word)return {};
    return it->function(s,a);
}
}
