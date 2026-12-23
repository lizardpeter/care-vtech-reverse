#include <care/runtime/RetailMassBatch.hpp>
#include <care/runtime/NearMemory.hpp>
#include <care/runtime/RetailSceneTransfer.hpp>
#include <care/runtime/RetailExtendedBatch.hpp>
#include <care/audio/RetailEffectScheduler.hpp>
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
// The entity table: 100 entries of 16 words from 0x0655. Fields used here:
// +0/+1 a far list base (segment, offset), +4 flags, +5/+6 a far pair
// returned by 0x00EEE8, +7/+8 and +9/+10 the selected (x, y), +12/+13 and
// +14/+15 the far cursors derived from that selection.
namespace {
constexpr Word kEntities=0x0655;
constexpr Word kEntityCount=100;
// ds:[offset] with DS = segment & 0x3F, as after `sr = (sr & 0x3FF) | segment << 10`.
// 0x3D2F reads back the DS just set.
[[nodiscard]] Word far_at(const NearMemory& m,Word segment,Word offset) noexcept {
    const std::uint32_t address=(std::uint32_t{segment&0x3Fu}<<16)|offset;
    if(address==NearMemory::DataSegmentRegister)return 0;
    return address<0x10000?m.read(offset):m.read_far(address);
}
}
// 0x00EC5C(i): take the first free entity (flags bit 15 set; the index goes
// through 0x0D98, 100 when none is free) and mark it in use; i is released
// (bit 15 set) unless it is the one taken or FFFF. Returns the entity taken,
// or FFFF when none is free or i is out of range.
static Result fn_00EC5C(State& s,Args a) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    const Word i=a[0];
    if(i!=0xFFFF&&i>=kEntityCount)return done(0xFFFF);
    auto flags=[&](Word n) noexcept {return u16(u16(n<<4)+kEntities+4);};
    m.write(0x0D98,0);
    if(static_cast<std::int16_t>(m.read(flags(0)))>=0){
        for(;;){
            const Word n=u16(m.read(0x0D98)+1);
            m.write(0x0D98,n);
            if(n>=kEntityCount||static_cast<std::int16_t>(m.read(flags(n)))<0)break;
        }
    }
    if(m.read(0x0D98)==i)return done(m.read(0x0D98));
    if(i!=0xFFFF)m.write(flags(i),m.read(flags(i))|0x8000);
    const Word n=m.read(0x0D98);
    if(n>=kEntityCount)return done(0xFFFF);
    m.write(flags(n),m.read(flags(n))&0x7FFF);
    return done(m.read(0x0D98));
}
// 0x00F025(lo, hi): the entity whose +2/+3 pair is (lo, hi), searched in
// order through 0x0D98; FFFF when none matches or the pair is (0, 0).
static Result fn_00F025(State& s,Args a) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    const Word lo=a[0],hi=a[1];
    if(lo==0&&hi==0)return done(0xFFFF);
    m.write(0x0D98,0);
    auto matches=[&](Word n) noexcept {
        const Word at=u16(u16(n<<4)+kEntities+2);
        return m.read(u16(at+1))==hi&&m.read(at)==lo;
    };
    if(!matches(0)){
        for(;;){
            const Word n=u16(m.read(0x0D98)+1);
            m.write(0x0D98,n);
            if(n>=kEntityCount)return done(0xFFFF);
            if(matches(n))break;
        }
    }
    const Word n=m.read(0x0D98);
    return done(n>=kEntityCount?0xFFFF:n);
}
// 0x01A107(R1 value, R2 at, R3 count): fill count words from at (16-bit
// addresses) with value. R1..R3 are preserved.
static Result fn_01A107(State& s,Args a) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    Word at=a[1];
    for(Word n=a[2];n!=0;--n)m.write(at++,a[0]);
    return done();
}
// 0x01A3A4 / 0x01A3B5: clear bit 3 of 0x2813 / 0x2819; R1 comes back as it went in.
static Result fn_01A3A4(State& s,Args a) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    m.write(0x2813,m.read(0x2813)&0xFFF7);return done(a[0]);
}
static Result fn_01A3B5(State& s,Args a) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    m.write(0x2819,m.read(0x2819)&0xFFF7);return done(a[0]);
}
// 0x00AFBE: a delay of jumps (registers preserved); 0x02B261: a bare RETF.
static Result fn_00AFBE(State&,Args) noexcept {return done();}
static Result fn_02B261(State&,Args) noexcept {return done();}
// 0x00EE9F(i, a, b): entity[i] +5/+6 = (a, b) for i <= 99.
static Result fn_00EE9F(State& s,Args a) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    if(a[0]<kEntityCount){
        const Word e=u16(u16(a[0]<<4)+kEntities);
        m.write(u16(e+5),a[1]);m.write(u16(e+6),a[2]);
    }
    return done();
}
// The call buffer: [0x0018] points at a buffer whose first word is the
// append cursor; entries are `call` instructions ending in a RETF that the
// next append overwrites. 0x019FEE resets it (cursor at +16, a bare RETF);
// 0x01A2CB / 0x01A62A append `call 0x01A2BD` / `call 0x01A659` while the
// cursor is at most +0x17A. All registers are preserved.
namespace {
[[nodiscard]] Result append_call(State& s,Word target) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    const Word buffer=m.read(0x0018);
    Word cursor=m.read(buffer);
    if(u16(buffer+0x0180-6)<cursor)return done();
    m.write(cursor++,0xF041);
    m.write(cursor++,target);
    m.write(cursor,0x9A90);
    m.write(buffer,cursor);
    return done();
}
}
static Result fn_019FEE(State& s,Args) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    const Word buffer=m.read(0x0018);
    m.write(buffer,u16(buffer+16));
    m.write(u16(buffer+16),0x9A90);
    return done();
}
static Result fn_01A2CB(State& s,Args) noexcept {return append_call(s,0xA2BD);}
static Result fn_01A62A(State& s,Args) noexcept {return append_call(s,0xA659);}
// 0x00ECB1: entity[i] flags |= 0x2000 (i <= 99).
static Result fn_00ECB1(State& s,Args a) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    if(a[0]<kEntityCount){
        const Word at=u16((a[0]<<4)+kEntities+4);
        m.write(at,m.read(at)|0x2000);
    }
    return done();
}
// 0x00EEE8: copy entity[i] +5/+6 to 0x0D9D/0x0D9E and return them as
// R2:R1; FFFF:FFFF for i > 99.
static Result fn_00EEE8(State& s,Args a) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    if(a[0]>=kEntityCount)return done(0xFFFFFFFFu);
    const Word e=u16(a[0]<<4);
    m.write(0x0D9D,m.read(u16(e+kEntities+5)));
    m.write(0x0D9E,m.read(u16(e+kEntities+6)));
    return done((std::uint32_t{m.read(0x0D9E)}<<16)|m.read(0x0D9D));
}
namespace {
// One step of the entity far cursor at 0x0D9B (segment) : 0x0D9C (offset):
// load it from `from`, advance it `skip` words through 0x017518, read the
// link stored there (ds:[offset]), reload it from `from` and advance it by
// that link. `scratch` (0x0D98 or 0x0D99) holds each distance in turn.
void advance_cursor(State& s,NearMemory& m,Word from,Word skip,Word scratch) noexcept {
    m.write(0x0D9B,m.read(from));
    m.write(0x0D9C,m.read(u16(from+1)));
    m.write(scratch,skip);
    (void)fn_017518(s,{0x0D9B,0x0D9C,skip,0});
    const Word link=far_at(m,m.read(0x0D9B),m.read(0x0D9C));
    m.write(scratch,link);
    m.write(0x0D9B,m.read(from));
    m.write(0x0D9C,m.read(u16(from+1)));
    (void)fn_017518(s,{0x0D9B,0x0D9C,link,0});
}
void store_cursor(NearMemory& m,Word to) noexcept {
    m.write(to,m.read(0x0D9B));
    m.write(u16(to+1),m.read(0x0D9C));
}
}
// 0x00EF45(i, x, y): select frame (x, y) for entity i: the cursor from the
// entity's base (+0/+1) skips 2x + 4 words and follows the link there into
// +12/+13; from that it skips y + 2 and follows again into +14/+15. Nothing
// happens when (x, y) is already selected (+7/+8).
static Result fn_00EF45(State& s,Args a) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    if(a[0]>=kEntityCount)return done();
    const Word e=u16(u16(a[0]<<4)+kEntities);
    const Word x=a[1],y=a[2];
    if(m.read(u16(e+7))==x&&m.read(u16(e+8))==y)return done();
    advance_cursor(s,m,e,u16((x<<1)+4),0x0D98);
    store_cursor(m,u16(e+12));
    advance_cursor(s,m,u16(e+12),u16(y+2),0x0D98);
    store_cursor(m,u16(e+14));
    m.write(u16(e+7),x);m.write(u16(e+8),y);
    m.write(u16(e+9),x);m.write(u16(e+10),y);
    return done();
}
// 0x00F23F(i, x, y): queue entity i's next frame. The cursors are rebuilt
// from the selected (x, y) in +7/+8 (the x step only when +7 differs from
// the requested x), then 0x026E69(+2, +3, 1, x) schedules it; its result goes
// to +11. On success the request is kept in +9/+10, flag 0x0400 is set and
// it returns 1; otherwise 0.
static Result fn_00F23F(State& s,Args a) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    if(a[0]>=kEntityCount)return done(0);
    const Word e=u16(u16(a[0]<<4)+kEntities);
    const Word x=a[1],y=a[2];
    if(m.read(u16(e+7))!=x){
        advance_cursor(s,m,e,u16((m.read(u16(e+7))<<1)+4),0x0D99);
        store_cursor(m,u16(e+12));
    }
    advance_cursor(s,m,u16(e+12),u16(m.read(u16(e+8))+2),0x0D99);
    store_cursor(m,u16(e+14));
    extended::State scheduler{{},s.ram};
    const auto slot=extended::dispatch(0x026E69,scheduler,{m.read(u16(e+2)),m.read(u16(e+3)),1,x});
    if(!slot.ok)return {};
    m.write(u16(e+11),slot.value);
    if(slot.value==0xFFFF)return done(0);
    m.write(u16(e+9),x);m.write(u16(e+10),y);
    m.write(u16(e+4),m.read(u16(e+4))|0x0400);
    return done(1);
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
// 0x01FEFD(n, r, g, b): palette entry n (0x2B00 + n) = RGB555 of an 8-bit
// colour, stored through 0x01FEF2.
static Result fn_01FEFD(State& s,Args a) noexcept {
    const Word colour=u16((((a[1]<<7)&0x7C00)+((a[2]<<2)&0x03E0)+((a[3]>>3)&31))&0x7FFF);
    return fn_01FEF2(s,{u16(a[0]+0x2B00),colour,0,0});
}
// 0x00BFDF(at, value, count): store value into count words from at, each
// through 0x01FEF2. 0x00BF69(at, from, count): the same, copying from from.
static Result fn_00BFDF(State& s,Args a) noexcept {
    Word at=a[0];
    for(Word n=a[2];n!=0;--n)if(!fn_01FEF2(s,{at++,a[1],0,0}).ok)return {};
    return done();
}
static Result fn_00BF69(State& s,Args a) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    Word at=a[0],from=a[1];
    for(Word n=a[2];n!=0;--n)if(!fn_01FEF2(s,{at++,m.read(from++),0,0}).ok)return {};
    return done();
}
// 0x0262D0(p, mode): sprite id p[3] from p[1] (0..4) and whether p[2] is
// set, through the jump tables at 0xB6B3 (mode 0) and 0xB6B8 (otherwise).
// Arm 3 of the second stores p[2] != 0. For p[1] > 4 the original stores
// whatever R2 held on entry (B0006); the caller's R2 is not known here, so
// that case is refused.
static Result fn_0262D0(State& s,Args a) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    static constexpr std::array<std::array<Word,2>,5> idle{{{14,15},{25,26},{30,31},{3,2},{20,21}}};
    static constexpr std::array<std::array<Word,2>,5> moving{{{16,17},{23,24},{28,29},{0,1},{18,19}}};
    const Word p=a[0];
    const Word k=m.read(u16(p+1));
    if(k>4)return {};
    const bool set=m.read(u16(p+2))!=0;
    m.write(u16(p+3),(a[1]==0?idle:moving)[k][set?1:0]);
    return done();
}
// 0x028C63(p): for p[3] = 0, 2, .., 10 copy one palette word from the group
// at 0x2B31 into the group at 0x2B37 (jump table at 0xBDA9), then p[4] = 1.
static Result fn_028C63(State& s,Args a) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    const Word p=a[0];
    const Word k=m.read(u16(p+3));
    static constexpr std::array<std::array<Word,2>,6> copies{{
        {0x2B3B,0x2B35},{0x2B3C,0x2B36},{0x2B38,0x2B32},{0x2B39,0x2B33},{0x2B3A,0x2B34},{0x2B37,0x2B31}}};
    if(k<=10&&(k&1)==0)
        if(!fn_01FEF2(s,{copies[k/2][0],m.read(copies[k/2][1]),0,0}).ok)return {};
    m.write(u16(p+4),1);
    return done();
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
// Re-arm a timer: if the event handle at `slot` is set, cancel it through
// 0x026E30(owner, handle) (and set it to FFFF where the original does), then
// schedule 0x026D55(owner, delay, 0) and keep the new handle at `slot`. The
// owner is a two-word pair read at `owner` each time.
namespace {
[[nodiscard]] Result rearm_timer(State& s,Word slot,Word owner,Word delay,bool clear) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    const Word handle=m.read(slot);
    if(handle!=0xFFFF){
        if(!fn_026E30(s,{m.read(owner),m.read(u16(owner+1)),handle,0}).ok)return {};
        if(clear)m.write(slot,0xFFFF);
    }
    const auto event=fn_026D55(s,{m.read(owner),m.read(u16(owner+1)),delay,0});
    if(!event.ok)return {};
    m.write(slot,u16(event.value));
    return done();
}
}
// 0x024949(p): p[1] for owner p[5..6], 0xD2F0, or 0x84D0 when bit 0 of 0x21FD is set.
static Result fn_024949(State& s,Args a) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    return rearm_timer(s,u16(a[0]+1),u16(a[0]+5),(m.read(0x21FD)&1)==0?0xD2F0:0x84D0,false);
}
// 0x010E16(p): p[7] for owner p[18..19], 2000 + 500 * (([0x3D2C] + [0x3D2D]) & 7).
static Result fn_010E16(State& s,Args a) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    const Word spread=u16((m.read(0x3D2C)+m.read(0x3D2D))&7);
    return rearm_timer(s,u16(a[0]+7),u16(a[0]+18),u16(spread*500+2000),false);
}
// 0x01274A(p): p[5] for owner p[14..15], 6000, cleared on cancel.
static Result fn_01274A(State& s,Args a) noexcept {return rearm_timer(s,u16(a[0]+5),u16(a[0]+14),6000,true);}
// 0x01329A(p): p[6] for the owner pair at 0x004C, 7000, cleared on cancel.
static Result fn_01329A(State& s,Args a) noexcept {return rearm_timer(s,u16(a[0]+6),0x004C,7000,true);}
// 0x01FD68(p): p[7] for owner p[10..11], 5000, cleared on cancel.
static Result fn_01FD68(State& s,Args a) noexcept {return rearm_timer(s,u16(a[0]+7),u16(a[0]+10),5000,true);}
// 0x025816(p, k): for k = 0..5 play sound 0x2031, 0x202E, 0x202D, 0x2030,
// 0x202F or 0x2032 through 0x0258EA(sound, 0x7F, 63, 0x8001) and keep its
// slot in p[14] (jump table at 0xBE9A).
static Result fn_025816(State& s,Args a) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    static constexpr std::array<Word,6> sounds{0x2031,0x202E,0x202D,0x2030,0x202F,0x2032};
    if(a[1]>5)return done();
    care::audio::retail::State audio{s.ram,{},true};
    const auto slot=care::audio::retail::play_0258EA(audio,sounds[a[1]],0x7F,63,0x8001);
    if(!slot.ok)return {};
    m.write(u16(a[0]+14),slot.value);
    return done();
}
// 0x018438: play sound 0x2042, 0x2041, 0x203E, 0x203F, 0x2040 or 0x203D
// for [0x0008] = 0..5 (jump table at 0xBD53) through 0x0258EA(sound, 0x7F,
// 0x4F, 0x8001). For [0x0008] > 5 the original passes whatever R2 held
// (B0007); that case is refused.
static Result fn_018438(State& s,Args) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    static constexpr std::array<Word,6> sounds{0x2042,0x2041,0x203E,0x203F,0x2040,0x203D};
    const Word k=m.read(0x0008);
    if(k>5)return {};
    care::audio::retail::State audio{s.ram,{},true};
    if(!care::audio::retail::play_0258EA(audio,sounds[k],0x7F,0x4F,0x8001).ok)return {};
    return done();
}
// 0x0152E8(p): p[9] = 0x026D55(owner p[12..13], 1300 + ([0x3D2C] + [0x3D2D])
// mod 600 (0x02BB0B), 1).
static Result fn_0152E8(State& s,Args a) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    const auto spread=fn_02BB0B(s,{u16(m.read(0x3D2C)+m.read(0x3D2D)),600,0,0});
    if(!spread.ok)return {};
    const Word p=a[0];
    const auto event=fn_026D55(s,{m.read(u16(p+12)),m.read(u16(p+13)),u16(spread.value+1300),1});
    if(!event.ok)return {};
    m.write(u16(p+9),u16(event.value));
    return done();
}
// 0x00A0D6: 0x00A17B(R1 = 0x3000), then clear bits 0 and 2 of 0x0254.
// All registers are preserved.
static Result fn_00A0D6(State& s,Args) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    if(!fn_00A17B(s,{0x3000,0,0,0}).ok)return {};
    m.write(0x0254,m.read(0x0254)&0xFFFA);
    return done();
}
// Entity frame requests through 0x00F23F(i, x, y) from an object's fields;
// the result is dropped.
// 0x00F8DB(p): (p[1], p[2], 0). 0x01A8EF(p): (p[0], p[1], 0). 0x021DDF(p): (p[2], 1, 0).
static Result fn_00F8DB(State& s,Args a) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    return fn_00F23F(s,{m.read(u16(a[0]+1)),m.read(u16(a[0]+2)),0,0}).ok?done():Result{};
}
static Result fn_01A8EF(State& s,Args a) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    return fn_00F23F(s,{m.read(a[0]),m.read(u16(a[0]+1)),0,0}).ok?done():Result{};
}
static Result fn_021DDF(State& s,Args a) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    return fn_00F23F(s,{m.read(u16(a[0]+2)),1,0,0}).ok?done():Result{};
}
// Empty handlers (push bp; bp = sp + 1; pop bp; retf).
static Result fn_01C9AF(State&,Args) noexcept {return done();}
static Result fn_01CCB6(State&,Args) noexcept {return done();}
static Result fn_01D216(State&,Args) noexcept {return done();}
// Timer cancels through 0x026E30(owner, handle).
// 0x01FF53(p): handle p[0], owner (0x0008, 0x0009).
static Result fn_01FF53(State& s,Args a) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    const Word handle=m.read(a[0]);
    if(handle!=0xFFFF&&!fn_026E30(s,{m.read(0x0008),m.read(0x0009),handle,0}).ok)return {};
    return done();
}
// 0x022CF3(p): handle p[17], owner (0x000A, 0x000B); p[17] = FFFF after.
static Result fn_022CF3(State& s,Args a) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    const Word slot=u16(a[0]+17);
    const Word handle=m.read(slot);
    if(handle!=0xFFFF){
        if(!fn_026E30(s,{m.read(0x000A),m.read(0x000B),handle,0}).ok)return {};
        m.write(slot,0xFFFF);
    }
    return done();
}
static constexpr std::array<Entry,65> kFunctions = {{{0x00A0D6,&fn_00A0D6},{0x00A17B,&fn_00A17B},{0x00AFBE,&fn_00AFBE},{0x00BF69,&fn_00BF69},
 {0x00BFDF,&fn_00BFDF},{0x00EC5C,&fn_00EC5C},{0x00ECB1,&fn_00ECB1},{0x00EE9F,&fn_00EE9F},
 {0x00EEE8,&fn_00EEE8},{0x00EF45,&fn_00EF45},{0x00F025,&fn_00F025},{0x00F23F,&fn_00F23F},
 {0x00F8DB,&fn_00F8DB},{0x00FA12,&fn_00FA12},{0x010E16,&fn_010E16},{0x01274A,&fn_01274A},
 {0x012E6B,&fn_012E6B},{0x01329A,&fn_01329A},{0x0152E8,&fn_0152E8},{0x0160B7,&fn_0160B7},
 {0x016AA3,&fn_016AA3},{0x0174AB,&fn_0174AB},{0x0174B9,&fn_0174B9},{0x01750B,&fn_01750B},
 {0x017518,&fn_017518},{0x017526,&fn_017526},{0x018438,&fn_018438},{0x019FEE,&fn_019FEE},
 {0x01A107,&fn_01A107},{0x01A2CB,&fn_01A2CB},{0x01A30B,&fn_01A30B},{0x01A3A4,&fn_01A3A4},
 {0x01A3B5,&fn_01A3B5},{0x01A62A,&fn_01A62A},{0x01A8EF,&fn_01A8EF},{0x01C9AF,&fn_01C9AF},
 {0x01CCB6,&fn_01CCB6},{0x01D216,&fn_01D216},{0x01FD68,&fn_01FD68},{0x01FEF2,&fn_01FEF2},
 {0x01FEFD,&fn_01FEFD},{0x01FF22,&fn_01FF22},{0x01FF53,&fn_01FF53},{0x021DDF,&fn_021DDF},
 {0x022CF3,&fn_022CF3},{0x0238F6,&fn_0238F6},{0x0242AE,&fn_0242AE},{0x0242F1,&fn_0242F1},
 {0x024949,&fn_024949},{0x0255B0,&fn_0255B0},{0x025699,&fn_025699},{0x025816,&fn_025816},
 {0x0258C6,&fn_0258C6},{0x0262D0,&fn_0262D0},{0x026D30,&fn_026D30},{0x026D55,&fn_026D55},
 {0x026DF6,&fn_026DF6},{0x026E30,&fn_026E30},{0x028362,&fn_028362},{0x028C63,&fn_028C63},
 {0x02B261,&fn_02B261},{0x02B2B4,&fn_02B2B4},{0x02BACF,&fn_02BACF},{0x02BAE4,&fn_02BAE4},
 {0x02BB0B,&fn_02BB0B}}};
std::span<const Entry> functions() noexcept {return kFunctions;}
Result dispatch(std::uint32_t word,State& s,Args a) noexcept {
    auto it=std::lower_bound(kFunctions.begin(),kFunctions.end(),word,
        [](const Entry& entry,std::uint32_t addr){return entry.original_word<addr;});
    return it!=kFunctions.end() && it->original_word==word?it->implementation(s,a):Result{};
}
}
