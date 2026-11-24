#include <care/runtime/RetailMassBatch.hpp>
#include <array>
#include <algorithm>
#include <cstdint>
#include <limits>

namespace care::runtime::mass {
namespace {
[[nodiscard]] bool room(const State& s, std::uint32_t start, std::size_t count = 1) noexcept {
    return start <= s.ram.size() && count <= s.ram.size() - start;
}
[[nodiscard]] Result done(std::uint32_t result = 0) noexcept { return {true, result}; }
[[nodiscard]] Word u16(std::uint32_t v) noexcept {return static_cast<Word>(v);}
}
// Every symbol implements the identified Ghidra body, not an unimplemented
// delegate. Inputs are interpreted as µ'nSP 16-bit values; host RAM emulates
// word-addressed memory. Bounds and nontermination guards are deliberate.

// 0x00A17B: expose caller r1, shift four places into global 0x00F0.
static Result fn_00A17B(State& s,Args a) noexcept {
    if(!room(s,0xF0))return {};
    s.ram[0xF0]=u16(a[0]<<4);return done();
}
// 0x00FA12: drop state if input comparison differs from saved field.
static Result fn_00FA12(State& s,Args a) noexcept {
    if(!room(s,a[0],9))return {};
    if(a[2] || a[1]!=s.ram[a[0]+8])s.ram[a[0]+3]=0;
    return done();
}
// 0x012E6B: activity controller state transition.
static Result fn_012E6B(State& s,Args a) noexcept {
    if(!room(s,a[0],13))return {};
    auto p=a[0];s.ram[p+4]=0;
    if(s.ram[p]==5)s.ram[p]=s.ram[p+1];
    else if(s.ram[p]==6)s.ram[p]=(s.ram[p+11]||s.ram[p+12])?1:3;
    return done();
}
// 0x016AA3: conditional write through the second pointer argument.
static Result fn_016AA3(State& s,Args a) noexcept {
    if(a[0]==0){if(!room(s,a[1]))return {};s.ram[a[1]]=a[2];}
    return done();
}
// 0x0174AB / 0x0174B9: original forward and backward 16-bit copies.
static Result fn_0174AB(State& s,Args a) noexcept {
    if(!room(s,a[0],a[2])||!room(s,a[1],a[2]))return {};
    for(std::uint32_t i=0;i<a[2];++i)s.ram[a[0]+i]=s.ram[a[1]+i];
    return done();
}
static Result fn_0174B9(State& s,Args a) noexcept {
    if(a[2] && (a[0]<a[2]-1 || a[1]<a[2]-1))return {};
    if(!room(s,a[0])||!room(s,a[1]))return {};
    for(std::uint32_t i=0;i<a[2];++i)s.ram[a[0]-i]=s.ram[a[1]-i];
    return done();
}
// 0x01750B: word fill.
static Result fn_01750B(State& s,Args a) noexcept {
    if(!room(s,a[0],a[2]))return {};
    std::fill_n(s.ram.begin()+a[0],a[2],a[1]);return done();
}
// 0x017518 / 0x017526: 32-bit low/high word addition with explicit carry.
static Result fn_017518(State& s,Args a) noexcept {
    if(!room(s,a[0])||!room(s,a[1]))return {};
    const std::uint32_t sum=static_cast<std::uint32_t>(s.ram[a[1]])+a[2];
    s.ram[a[1]]=u16(sum);
    s.ram[a[0]]=u16(s.ram[a[0]]+(sum>>16));return done();
}
static Result fn_017526(State& s,Args a) noexcept {
    if(!room(s,a[0])||!room(s,a[1]))return {};
    const std::uint32_t sum=static_cast<std::uint32_t>(s.ram[a[1]])+a[2];
    s.ram[a[1]]=u16(sum);
    s.ram[a[0]]=u16(s.ram[a[0]]+a[3]+(sum>>16));return done();
}
// 0x0160B7: same 16-bit carry semantics as the game's global counter helper.
static Result fn_0160B7(State& s,Args a) noexcept {return fn_017518(s,a);}
// 0x01A30B: RGB555 channel interpolation with fifth-bit fixed-point weight.
static Result fn_01A30B(State&, Args a) noexcept {
    auto channel=[&](int shift) noexcept {
        const int x=(a[0]>>shift)&31,y=(a[1]>>shift)&31;
        return static_cast<std::uint32_t>(((y-x)*static_cast<int>(a[2])+(x<<5))>>5)&31U;
    };
    return done(channel(0)|(channel(5)<<5)|(channel(10)<<10));
}
// 0x01FF22: bank selector + sentinel initialization.
static Result fn_01FF22(State& s,Args a) noexcept {
    if(!room(s,8,2)||!room(s,a[2]))return {};
    s.ram[8]=a[0];s.ram[9]=a[1];s.ram[a[2]]=0xFFFF;return done();
}
// 0x0238F6: reset 6 pairs of activity object data and 0x10/0x11 flags.
static Result fn_0238F6(State& s,Args a) noexcept {
    if(!room(s,12,2)||!room(s,a[2],0x12))return {};
    s.ram[12]=a[0];s.ram[13]=a[1];
    for(std::uint32_t i=0;i<12;++i)s.ram[a[2]+i]=0;
    s.ram[a[2]+0x10]=0;s.ram[a[2]+0x11]=0;
    return done();
}
// 0x0242AE / 0x0242F1: paired retail channel tracking state.
static Result set_channel(State& s,Args a, bool secondary) noexcept {
    const Word base=secondary?0x22CB:0x22C9;
    const Word channel_field=secondary?0x22CE:0x22CD;
    const Word scale_field=secondary?0x22D0:0x22CF;
    if(!room(s,0x21D7)||!room(s,base,2)||!room(s,channel_field)||!room(s,scale_field)||!room(s,secondary?0x21D6:0x21D5))return {};
    s.ram[0x21D7]=s.ram[channel_field];
    const bool active=(a[0]||a[1])&&a[2];
    s.ram[scale_field]=active?u16(a[3]<<2):0;
    s.ram[secondary?0x21D6:0x21D5]=0;
    s.ram[base]=active?a[0]:0;
    s.ram[base+1]=active?a[1]:0;
    s.ram[channel_field]=active?a[2]:0;
    return done();
}
static Result fn_0242AE(State& s,Args a) noexcept {return set_channel(s,a,false);}
static Result fn_0242F1(State& s,Args a) noexcept {return set_channel(s,a,true);}
// 0x0255B0: packed 32-bit launch position for activity grids.
static Result fn_0255B0(State& s,Args a) noexcept {
    if(!room(s,0x21FD))return {};
    const bool alternate=(s.ram[0x21FD]&2)!=0;
    const Word x=u16(alternate?(a[2]*0x48U+(a[0]==0?0x30:200)):(a[2]*0x4FU+0x4C));
    const Word y=u16(alternate?(a[1]*0x40U+0x48):(a[1]*0x46U+100));
    return done(static_cast<std::uint32_t>(y)<<16|x);
}
// 0x025699: append an activity key pair, wrap terminal count at five.
static Result fn_025699(State& s,Args a) noexcept {
    const std::uint32_t base=a[0]+a[3]*2U;
    if(!room(s,a[0]+0xD)||!room(s,base+1,2))return {};
    Word& count=s.ram[a[0]+0xD];count=u16(count+1);
    s.ram[base+1]=a[1];s.ram[base+2]=a[2];
    if(count==5)count=0x14;
    return done();
}
// 0x0258C6: clear four voice-playback slots.
static Result fn_0258C6(State& s,Args) noexcept {
    if(!room(s,0x21A2+3*7)||!room(s,0x2195+3)||!room(s,0x218D+3))return {};
    for(int i=0;i<4;++i){
        s.ram[0x219E + i*7]=0xFFFF;s.ram[0x21A2+i*7]=0;
        s.ram[0x218D+i]=0;s.ram[0x2191+i]=0;s.ram[0x2195+i]=0xFFFF;
    }return done();
}
// 0x026D30: prepare retail 50-slot scheduler.
static Result fn_026D30(State& s,Args) noexcept {
    if(!room(s,0x1F13,50*5)||!room(s,0x200E)||!room(s,0x200D)||!room(s,0x1F12)||!room(s,0x1408))return {};
    for(std::uint32_t i=0;i<50;++i){s.ram[0x1F13+i*5]=0;s.ram[0x1F14+i*5]=0;}
    s.ram[0x200E]=50;s.ram[0x1F12]=0;s.ram[0x200D]=s.ram[0x1408];return done();
}
// 0x026D55: allocate a scheduler slot and update the circular insertion head.
static Result fn_026D55(State& s,Args a) noexcept {
    if(!room(s,0x1F13,50*5)||!room(s,0x1F12)||!room(s,0x200E)||!room(s,0x200F)||!room(s,0x3D21))return {};
    const Word head=s.ram[0x1F12];if(head>=50)return {};
    const Word base=static_cast<Word>(0x1F13+head*5);
    if(a[2]==0||s.ram[base]||s.ram[base+1])return done(0xFFFF);
    const Word quarter=std::max<Word>(1,a[2]>>2);
    s.ram[base+3]=quarter;
    s.ram[0x200F]=a[3]==0?0:quarter;
    s.ram[base+2]=s.ram[0x200F];
    s.ram[base+4]=0xFFFF;
    s.ram[0x200F]=head;
    // The original for-loop exposes its induction variable in RAM.
    // Advance the head before testing the slot and do not increment the
    // counter on a break. The starting slot remains free until the writes below.
    for(s.ram[0x200E]=0;s.ram[0x200E]<50;++s.ram[0x200E]){
        const Word candidate=static_cast<Word>((s.ram[0x1F12]+1U)%50U);
        s.ram[0x1F12]=candidate;
        if(!s.ram[0x1F13+candidate*5]&&!s.ram[0x1F14+candidate*5])break;
    }
    s.ram[0x3D21]=u16(s.ram[0x3D21]&~2U);
    s.ram[base]=a[0];s.ram[base+1]=a[1];
    s.ram[0x3D21]=u16(s.ram[0x3D21]|2U);
    return done(head);
}
// 0x026DF6: check the identity of a scheduler slot and query its duration.
static Result fn_026DF6(State& s,Args a) noexcept {
    if(!room(s,0x1F13,50*5)||!room(s,0x3D21))return {};
    Word value=0;
    if(a[2]<50){const auto base=0x1F13+a[2]*5;
        if(s.ram[base]==a[0]&&s.ram[base+1]==a[1])value=u16(s.ram[base+3]<<2);
        s.ram[0x3D21]=u16((s.ram[0x3D21]&~2U)|2U);
    }return done(value);
}
// 0x026E30: remove matching voice/scheduler identity.
static Result fn_026E30(State& s,Args a) noexcept {
    if(!room(s,0x1F13,50*5)||!room(s,0x3D21))return {};
    if(a[2]<50){const auto base=0x1F13+a[2]*5;
        s.ram[0x3D21]=u16(s.ram[0x3D21]&~2U);
        if(s.ram[base]==a[0]&&s.ram[base+1]==a[1]){
            s.ram[base]=0;s.ram[base+1]=0;
        }
        s.ram[0x3D21]=u16(s.ram[0x3D21]|2U);
    }return done();
}
// 0x028362: integer square-root threshold loop (signed result).
static Result fn_028362(State&,Args a) noexcept {
    const std::uint64_t target=static_cast<std::uint64_t>(a[0])*2U*a[1];
    std::uint32_t i=0;
    do{++i;}while(static_cast<std::uint64_t>(i)*i<target && i<65535U);
    return done(u16(0U-i));
}
// 0x02B2B4: SPG2xx register transitions, including source-word selection.
static Result fn_02B2B4(State& s,Args) noexcept {
    if(!room(s,0x3D25)||!room(s,0x22FC)||!room(s,0x3D0A))return {};
    s.ram[0x3D09]|=0x20;s.ram[0x3D08]&=0xFFDF;
    s.ram[0x3D06]=u16(s.ram[0x3D07]|0x20);s.ram[0x3D0A]&=0xFFDF;
    s.ram[0x22FC]=0;s.ram[0x3D25]=0x2251;return done();
}
// 0x02BACF / 0x02BAE4: 16-bit ROM shifts with saturation for count >16.
static Result fn_02BACF(State&,Args a) noexcept {return done(a[1]>=16?0:u16(static_cast<std::uint32_t>(a[0])<<a[1]));}
static Result fn_02BAE4(State&,Args a) noexcept {return done(a[1]>=16?0:u16(a[0]>>a[1]));}
struct Pair {std::uint32_t addr;Fn implementation;};
static constexpr std::array<Entry,26> kFunctions = {{{0x00A17B,&fn_00A17B},{0x00FA12,&fn_00FA12},{0x012E6B,&fn_012E6B},
 {0x0160B7,&fn_0160B7},{0x016AA3,&fn_016AA3},{0x0174AB,&fn_0174AB},{0x0174B9,&fn_0174B9},
 {0x01750B,&fn_01750B},{0x017518,&fn_017518},{0x017526,&fn_017526},{0x01A30B,&fn_01A30B},
 {0x01FF22,&fn_01FF22},{0x0238F6,&fn_0238F6},{0x0242AE,&fn_0242AE},{0x0242F1,&fn_0242F1},
 {0x0255B0,&fn_0255B0},{0x025699,&fn_025699},{0x0258C6,&fn_0258C6},{0x026D30,&fn_026D30},
 {0x026D55,&fn_026D55},{0x026DF6,&fn_026DF6},{0x026E30,&fn_026E30},{0x028362,&fn_028362},
 {0x02B2B4,&fn_02B2B4},{0x02BACF,&fn_02BACF},{0x02BAE4,&fn_02BAE4}}};
std::span<const Entry> functions() noexcept {return kFunctions;}
Result dispatch(std::uint32_t word,State& s,Args a) noexcept {
    auto it=std::lower_bound(kFunctions.begin(),kFunctions.end(),word,
        [](const Entry& entry,std::uint32_t addr){return entry.original_word<addr;});
    return it!=kFunctions.end() && it->original_word==word?it->implementation(s,a):Result{};
}
}
