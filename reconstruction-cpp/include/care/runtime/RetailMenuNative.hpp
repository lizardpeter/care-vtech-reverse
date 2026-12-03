#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
#include <optional>

// Win32 headers define the obsolete segmented-pointer keyword `far` as
// a macro even on x64. The cartridge helper below is an ordinary function.
#ifdef far
#undef far
#endif

namespace care::runtime::menu_native {
using Word=std::uint16_t;
inline constexpr std::uint32_t ModeTable=0x2C9B4;
inline constexpr unsigned ModeCount=39, ModeWords=10, MaxSpawns=128;
inline constexpr Word MenuClass=0xB4D4, RootClass=0xBB62;
inline bool room(std::span<const Word> r,std::uint32_t p,unsigned n=1) noexcept {
    return p<=r.size()&&n<=r.size()-p;
}
inline std::optional<std::uint32_t> far(Word segment,Word offset) noexcept {
    if(segment>=64)return std::nullopt;
    return (std::uint32_t(segment)<<16)|offset;
}
struct Spawn {Word descriptor{},arg0{},arg1{};std::uint32_t constructor{};};
struct ModeRecord {
    std::array<Word,ModeWords> raw{};
    unsigned index{};
    std::uint32_t resource{};
    std::array<Spawn,MaxSpawns> spawns{};
    unsigned count{};
};
inline std::optional<std::uint32_t> target(std::span<const Word> r,Word slot) noexcept {
    if(slot<0xB000||slot>=0xD000||!room(r,slot,2))return std::nullopt;
    const auto t=far(r[slot],r[slot+1]);
    if(!t||*t<0x8000||*t>=0x2BC00)return std::nullopt;
    return t;
}
inline std::optional<ModeRecord> read_mode(std::span<const Word> r,Word mode) noexcept {
    if(mode>=ModeCount||!room(r,ModeTable,ModeCount*ModeWords))return std::nullopt;
    std::array<bool,ModeCount> seen{};
    unsigned index=0;
    for(unsigned i=0;i<ModeCount;++i){
        const Word id=r[ModeTable+i*ModeWords];
        if(id>=ModeCount||seen[id])return std::nullopt;
        seen[id]=true;if(id==mode)index=i;
    }
    ModeRecord m{};m.index=index;
    std::copy_n(r.begin()+ModeTable+index*ModeWords,ModeWords,m.raw.begin());
    const auto res=0xADA7u+2u*mode;
    if(!room(r,res,2))return std::nullopt;
    const auto block=far(r[res],r[res+1]);
    if(!block||!*block||!room(r,*block,0x2C))return std::nullopt;
    m.resource=*block;
    const auto start=far(m.raw[1],m.raw[2]);
    if(!start)return std::nullopt;
    if(!*start)return m;
    for(std::uint32_t p=*start; m.count<MaxSpawns; p+=3){
        if(!room(r,p))return std::nullopt;
        const Word d=r[p];
        if(!d)return m;
        if(!room(r,p,3)||d<0xB000||d>=0xC000||!room(r,d,4)||
           !r[d]||r[d]>256||!r[d+1]||r[d+1]>32||
           !room(r,d+4,2u*r[d+1]))return std::nullopt;
        const auto ctor=target(r,r[d+2]);
        if(!ctor||!target(r,r[d+3]))return std::nullopt;
        for(unsigned j=0;j<r[d+1];++j){
            const auto h=d+4u+2u*j;
            if(r[h]==0&&r[h+1]==0)continue;
            if(!target(r,r[h+1]))return std::nullopt;
        }
        m.spawns[m.count++]={d,r[p+1],r[p+2],*ctor};
    }
    return std::nullopt;
}
struct Choice {
    std::array<Word,4> display{};
    std::array<Word,32> targets{};
    unsigned count{};
};
struct Config {
    std::uint32_t address{};
    Word style{},help{},zone{},back{},count{};
    std::array<Choice,32> choices{};
};
inline std::optional<Config> read_config(std::span<const Word> r,Word segment,Word offset) noexcept {
    const auto p=far(segment,offset);
    if(!p||!room(r,*p,5))return std::nullopt;
    Config c{};c.address=*p;c.style=r[*p];c.help=r[*p+1];c.zone=r[*p+2];
    c.back=r[*p+3];c.count=r[*p+4];
    if(!c.count||c.count>32||(c.zone!=0xFFFF&&c.zone>=ModeCount)||
       (c.back!=0xFFFF&&c.back>=ModeCount)||!room(r,*p+5,6u*c.count))return std::nullopt;
    for(unsigned i=0;i<c.count;++i){
        const auto q=*p+5+6*i;auto& choice=c.choices[i];
        std::copy_n(r.begin()+q,4,choice.display.begin());
        const auto a=far(r[q+4],r[q+5]);
        if(!a||!room(r,*a)||r[*a]>32||!room(r,*a+1,r[*a]))return std::nullopt;
        choice.count=r[*a];
        for(unsigned j=0;j<choice.count;++j){
            if(r[*a+1+j]>=ModeCount)return std::nullopt;
            choice.targets[j]=r[*a+1+j];
        }
    }
    return c;
}
// Original B4D4 constructor 0x0186EE, with explicit normalized object span.
// Original param_1/2 are copied verbatim (creation context ABI unresolved).
inline bool construct_0186EE(std::span<Word> object,Word context0,Word context1,
                              Word segment,Word offset,const Config& c) noexcept {
    const auto a=far(segment,offset);
    if(object.size()<15||!a||*a!=c.address||!c.count||c.count>32)return false;
    object[0]=context0;object[1]=context1;
    std::fill_n(object.begin()+9,6,Word{0});
    object[7]=segment;object[8]=offset;object[5]=c.style;object[6]=c.count;
    return true;
}
// Entry state: only the original selection prefix of 0x01877B is
// reconstructed here. Highlight child creation and audio remain separate.
inline bool enter_selection_01877B(std::span<Word> o,Word mode,Word cursor_flags) noexcept {
    if(o.size()<15||!o[6]||o[6]>32)return false;
    Word selected=0;
    if(mode>=0x0F&&mode<0x21)selected=static_cast<Word>(((cursor_flags&0xC)>>2)%3);
    if(selected>=o[6])return false;
    o[4]=selected;return true;
}
inline bool release_018B53(std::span<Word> o) noexcept {
    if(o.size()<3)return false;
    o[2]=1;return true;
}
struct DirectionResult {bool ok{},accepted{},changed{};Word sound{},old_index{},new_index{};};
// Original 0x018B5C scalar state transition; external audio, visual and
// event effects are returned as evidence, not silently reported executed.
inline DirectionResult direction_018B5C(std::span<Word> o,Word bits) noexcept {
    if(o.size()<15||!o[6]||o[4]>=o[6])return {};
    DirectionResult result{true,false,false,0,o[4],o[4]};
    if(o[14]||o[13]||!o[2])return result;
    const Word dec=(o[5]&1)?0x10:1,inc=(o[5]&1)?0x20:2;
    if(bits&dec){if(o[4]>0)--o[4];}
    // Conservative host guard: the decompiled carry test's inclusive
    // upper bound must be reconciled with the validated choice count.
    else if(bits&inc){if(unsigned(o[4])+1<o[6])++o[4];}
    o[2]=0;result.accepted=true;result.new_index=o[4];
    result.changed=result.old_index!=result.new_index;
    result.sound=result.changed?0xC01B:0xC004;
    return result;
}
struct ConfirmResult {bool ok{},blocked{};Word target{0xFFFF},sound{},cursor_flags{};};
// Main-menu specific confirm prefix from 0x018973 / 0x018A19.
// N=0 on other rows is unresolved. Do not invent a transition.
inline ConfirmResult confirm_main(std::span<const Word> o,const Config& c,
                                  Word settings,Word flags,unsigned selector) noexcept {
    if(o.size()<15||c.count!=3||o[6]!=c.count||o[4]>=c.count)return {};
    if(o[13]||o[14])return {true,true,0xFFFF,0,flags};
    const Word index=o[4];
    const auto next_flags=static_cast<Word>((flags&0xFFF3)|((index&3)*4));
    if(index==0)return {true,false,static_cast<Word>((settings&0x100)?0x10:0x0F),0xC01C,next_flags};
    const auto& choice=c.choices[index];
    if(!choice.count||choice.count>choice.targets.size())return {true,true,0xFFFF,0xC01C,next_flags};
    if(choice.targets[selector%choice.count]>=ModeCount)return {};
    return {true,false,choice.targets[selector%choice.count],0xC01C,next_flags};
}
} // namespace care::runtime::menu_native
