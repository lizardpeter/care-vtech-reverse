#include <care/runtime/RetailMassBatch.hpp>
#include <care/runtime/NearMemory.hpp>
#include <care/runtime/RetailSceneTransfer.hpp>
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
using care::runtime::NearMemory;
}
// Every symbol implements the identified Ghidra body, not an unimplemented
// delegate. Inputs are interpreted as µ'nSP 16-bit values; host RAM emulates
// word-addressed memory. Bounds and nontermination guards are deliberate.

// 0x00A17B: expose caller r1, shift four places into global 0x00F0.
// Command switch on R1 bits 13..12 through the table at 0xA177, with
// interrupts off (F140 .. F143). Arm 1 calls 02B1F1/02B1F3 and 008009, which
// this batch cannot do, so it is refused (the router stops there).
static Result fn_00A17B(State& s,Args a) noexcept {
    if(!room(s,0x254))return {};
    switch((a[0]>>12)&3){
    case 0:s.ram[0xF0]=u16(a[0]<<4);break;
    case 1:return {};
    case 2:s.ram[0x253]&=0x8000;break;
    default:s.ram[0x253]=0;s.ram[0xF8]=0x8000;break;
    }
    return done();
}
// 0x00FA12: drop state if input comparison differs from saved field.
static Result fn_00FA12(State& s,Args a) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    if(a[2] || a[1]!=m.read(u16(a[0]+8)))m.write(u16(a[0]+3),0);
    return done();
}
// 0x012E6B: activity controller state transition.
static Result fn_012E6B(State& s,Args a) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    const Word p=a[0];m.write(u16(p+4),0);
    if(m.read(p)==5)m.write(p,m.read(u16(p+1)));
    else if(m.read(p)==6)m.write(p,(m.read(u16(p+11))||m.read(u16(p+12)))?1:3);
    return done();
}
// 0x016AA3: conditional write through the second pointer argument.
static Result fn_016AA3(State& s,Args a) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    if(a[0]==0)m.write(a[1],a[2]);
    return done();
}
// 0x0174AB / 0x0174B9: original forward and backward 16-bit copies.
static Result fn_0174AB(State& s,Args a) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    Word dst=a[0],src=a[1];
    for(Word n=a[2];n!=0;--n)m.write(dst++,m.read(src++));
    return done();
}
static Result fn_0174B9(State& s,Args a) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    Word dst=a[0],src=a[1];
    for(Word n=a[2];n!=0;--n)m.write(dst--,m.read(src--));
    return done();
}
// 0x01750B: word fill.
static Result fn_01750B(State& s,Args a) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    Word dst=a[0];
    for(Word n=a[2];n!=0;--n)m.write(dst++,a[1]);
    return done();
}
// 0x017518 / 0x017526: 32-bit low/high word addition with explicit carry.
// args: high-word pointer, low-word pointer, addend (017526: low then high
// addend). The high word is updated before the low word is stored, which
// matters when the two pointers are the same.
static Result fn_017518(State& s,Args a) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    const std::uint32_t sum=std::uint32_t{a[2]}+m.read(a[1]);
    if(sum>>16)m.write(a[0],u16(m.read(a[0])+1));
    m.write(a[1],u16(sum));return done();
}
static Result fn_017526(State& s,Args a) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    m.write(a[0],u16(a[3]+m.read(a[0])));
    const std::uint32_t sum=std::uint32_t{a[2]}+m.read(a[1]);
    if(sum>>16)m.write(a[0],u16(m.read(a[0])+1));
    m.write(a[1],u16(sum));return done();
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
    NearMemory m(s.ram);if(!m.valid())return {};
    m.write(8,a[0]);m.write(9,a[1]);m.write(a[2],0xFFFF);return done();
}
// 0x01FEF2: [a0] = a1. It jumps into the tail of the routine before it
// (st [r1] = r2 at 0x01FEF0); Ghidra read that jump as a call.
static Result fn_01FEF2(State& s,Args a) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    m.write(a[0],a[1]);return done();
}
// 0x0238F6: reset 6 pairs of activity object data and 0x10/0x11 flags.
// Field 0x10 is cleared first, then six word pairs, then field 0x11.
static Result fn_0238F6(State& s,Args a) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    const Word p=a[2];
    m.write(12,a[0]);m.write(13,a[1]);
    m.write(u16(p+0x10),0);
    for(Word i=0;i<12;++i)m.write(u16(p+i),0);
    m.write(u16(p+0x11),0);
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
// Increments field 0xD, stores the pair at 1 + 2*index, then turns a count
// of 5 into 0x14 (re-reading field 0xD after the pair store).
static Result fn_025699(State& s,Args a) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    const Word p=a[0],count=u16(p+0xD),pair=u16(p+u16(a[3]<<1)+1);
    m.write(count,u16(m.read(count)+1));
    m.write(pair,a[1]);m.write(u16(pair+1),a[2]);
    if(m.read(count)==5)m.write(count,0x14);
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
// 0x02BB0B: a mod b through the game's divide 0x02B93D (0xFFFF for b == 0).
static Result fn_02BB0B(State& s,Args a) noexcept {
    const auto r=care::runtime::menu_native::remainder_02BB0B(s.ram,a[0],a[1]);
    if(!r)return {};
    return done(*r);
}
// 0x028362: integer square-root threshold loop (signed result).
// target = low 16 bits of (arg0<<1)*arg1; the smallest i >= 1 with
// (int16)(i*i) >= (int16)target, returned negated. Compares are signed (JL).
// For some targets no 16-bit square is large enough and the original never
// returns; the reconstruction refuses those instead of hanging.
static Result fn_028362(State&,Args a) noexcept {
    const auto target=static_cast<std::int16_t>(u16(u16(a[0]<<1)*a[1]));
    Word i=0;
    for(std::uint32_t tries=0;tries<0x10000;++tries){
        ++i;
        if(static_cast<std::int16_t>(u16(std::uint32_t{i}*i))>=target)return done(u16(0U-i));
    }
    return {};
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
static constexpr std::array<Entry,28> kFunctions = {{{0x00A17B,&fn_00A17B},{0x00FA12,&fn_00FA12},{0x012E6B,&fn_012E6B},
 {0x0160B7,&fn_0160B7},{0x016AA3,&fn_016AA3},{0x0174AB,&fn_0174AB},{0x0174B9,&fn_0174B9},
 {0x01750B,&fn_01750B},{0x017518,&fn_017518},{0x017526,&fn_017526},{0x01A30B,&fn_01A30B},
 {0x01FEF2,&fn_01FEF2},{0x01FF22,&fn_01FF22},{0x0238F6,&fn_0238F6},{0x0242AE,&fn_0242AE},{0x0242F1,&fn_0242F1},
 {0x0255B0,&fn_0255B0},{0x025699,&fn_025699},{0x0258C6,&fn_0258C6},{0x026D30,&fn_026D30},
 {0x026D55,&fn_026D55},{0x026DF6,&fn_026DF6},{0x026E30,&fn_026E30},{0x028362,&fn_028362},
 {0x02B2B4,&fn_02B2B4},{0x02BACF,&fn_02BACF},{0x02BAE4,&fn_02BAE4},{0x02BB0B,&fn_02BB0B}}};
std::span<const Entry> functions() noexcept {return kFunctions;}
Result dispatch(std::uint32_t word,State& s,Args a) noexcept {
    auto it=std::lower_bound(kFunctions.begin(),kFunctions.end(),word,
        [](const Entry& entry,std::uint32_t addr){return entry.original_word<addr;});
    return it!=kFunctions.end() && it->original_word==word?it->implementation(s,a):Result{};
}
}
