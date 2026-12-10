#pragma once
#include <care/runtime/RetailStartupCore.hpp>
#include <care/runtime/NearMemory.hpp>
#include <array>
#include <cstdint>
#include <span>

namespace care::runtime::startup {
// 0x023CC1: 512-bit auxiliary identity bitmap, distinct from heap handles.
// For i in [0,511], CARRY2(i,~cursor) is exactly i>cursor; the
// secondary carry is false because the row*16+bit cannot overflow.
// The original resets cursor to 0 and retries once. Index 0 is skipped.
// The overlapping-symbol decompiler warning remains a trace caveat.
inline CoreResult reserve_identity_023CC1(std::span<Word> r) noexcept {
    // 0x023CC1: take the first free identity i >= [0x1412] in the 512-bit
    // map at 0x1A23 (bit 15 - i % 16 of word i / 16, tested and set through
    // 0x02BAE4 shifts), set it, and keep i in 0x1412 as the next search start;
    // returns i + 1. A second pass starts again from 0; 0 when the map is full.
    NearMemory m(r);if(!m.valid())return {};
    for(unsigned pass=0;pass<2;++pass){
        for(Word row=0;row<32;++row){
            for(Word bit=0;bit<16;++bit){
                const Word i=static_cast<Word>(row*16+bit);
                if(i<m.read(0x1412))continue;
                const Word at=static_cast<Word>(0x1A23+row);
                if((m.read(at)>>(15-bit))&1)continue;
                m.write(at,static_cast<Word>(m.read(at)|(0x8000u>>bit)));
                m.write(0x1412,i);
                return {true,static_cast<Word>(i+1)};
            }
        }
        m.write(0x1412,0);
    }
    return {true,0};
}

// The raw registry used by 0x02111E / 0x0211FF. This is deliberately
// a candidate for valid descriptor/registry records: Ghidra's handler
// iteration bound and scratch register effects need independent traces.
// We use the validated descriptor count, not an unchecked extra handler.
inline constexpr std::uint32_t RegistryBase=0x1D11, RegistryCount=0x1D05;
inline constexpr std::uint32_t RegistryCapacity=100;
inline constexpr std::uint32_t record_at(unsigned i) noexcept {return RegistryBase+5u*i;}
inline constexpr std::uint32_t key_at(std::span<const Word> r,unsigned i) noexcept {
    const auto p=record_at(i);return std::uint32_t(r[p+2])|(std::uint32_t(r[p+3])<<16);
}
inline bool valid_registry(std::span<const Word> r) noexcept {
    if(!near_room(r,0x1F10)||r[RegistryCount]>RegistryCapacity)return false;
    for(unsigned i=0;i<r[RegistryCount];++i){
        const auto p=record_at(i);
        if(r[p]<0xB000||r[p]>=0xC000||r[p+1]!=0||r[p+4]==0||r[p+4]>=256||
           (i&&key_at(r,i-1)>=key_at(r,i)))return false;
        const auto descriptor=std::uint32_t(r[p]);
        if(!near_room(r,descriptor,4)||r[descriptor]==0||r[descriptor]>256||
           r[descriptor+1]==0||r[descriptor+1]>32||
           !near_room(r,descriptor+4,2u*r[descriptor+1]))return false;
    }
    return true;
}
// 0x02103D: sorted full 32-bit key lookup; result is a record index.
// 0x02103D(low, high): binary search of the registry (5-word records from
// 0x1D13, 32-bit key at +0/+1, [0x1D05] records) with its state in RAM:
// 0x1F05 first, 0x1F06 last, 0x1F07 middle ((first + last) >> 1 through
// 0x02BAE4, 16-bit). Returns the index, or FFFF. With an empty registry
// last starts at FFFF, as in the original.
inline CoreResult find_registry_key_02103D(std::span<Word> r,Word low,Word high) noexcept {
    NearMemory m(r);if(!m.valid())return {};
    const std::uint32_t key=(std::uint32_t(high)<<16)|low;
    auto record_key=[&](Word index) noexcept {
        const Word at=static_cast<Word>(0x1D13+index*5u);
        return (std::uint32_t(m.read(static_cast<Word>(at+1)))<<16)|m.read(at);
    };
    m.write(0x1F05,0);
    m.write(0x1F06,static_cast<Word>(m.read(0x1D05)-1));
    for(unsigned step=0;;++step){
        if(step==0x10000u)return {};          // cannot happen: the range halves
        const Word middle=static_cast<Word>(static_cast<Word>(m.read(0x1F05)+m.read(0x1F06))>>1);
        m.write(0x1F07,middle);
        const auto here=record_key(middle);
        if(key<here){
            if(middle==0)return {true,0xFFFF};
            m.write(0x1F06,static_cast<Word>(middle-1));
        }else if(key>record_key(m.read(0x1F07))){
            m.write(0x1F05,static_cast<Word>(m.read(0x1F07)+1));
        }else{
            return {true,middle};
        }
        if(m.read(0x1F05)>m.read(0x1F06))return {true,0xFFFF};
    }
}
struct HandlerSlot {bool ok{};Word slot{};unsigned handler_index{};};
inline HandlerSlot handler_for(std::span<const Word> r,unsigned index,Word event) noexcept {
    const auto descriptor=std::uint32_t(r[record_at(index)]);
    const auto count=r[descriptor+1];
    for(unsigned j=0;j<count;++j){
        const auto p=descriptor+4+2u*j;
        const Word id=r[p],slot=r[p+1];
        if(id!=event)continue;
        if(slot==0)return {true,0,j};
        if(slot<0xB000||slot>=0xD000||!near_room(r,slot,2))return {};
        const auto target=(std::uint32_t(r[slot])<<16)|r[slot+1];
        if(target<0x8000||target>=0x2BC00)return {};
        return {true,slot,j};
    }
    return {true,0,count};
}
inline void reset_event_cursor(std::span<Word> r) noexcept {
    std::fill_n(r.begin()+0x1D06,8,Word{0});r[0x1F10]=0;
}
inline void select_handler(std::span<Word> r,unsigned i,HandlerSlot h) noexcept {
    r[0x1F05]=static_cast<Word>(i);r[0x1F06]=static_cast<Word>(h.handler_index);
    r[0x1F09]=r[record_at(i)];r[0x1F0A]=static_cast<Word>(r[0x1F09]+4);
    r[0x1D06]=static_cast<Word>(i);r[0x1F10]=0;
}
// 0x02111E: broadcast scans in registry order; targeted event uses the
// two context words as an exact 32-bit key. Preserve the original clearing
// of the event cursor after a targeted hit rather than treating it as broadcast.
// 0x02111E(p): start delivering event p (p[0] the event, p[1..2] the
// target key or 0:0 for all, p[3..6] the payload). Registry records are 5
// words from 0x1D11 (+0 descriptor, +2/+3 key); a descriptor holds a handler
// count at +1 and (event, slot) pairs from +4. The search state lives in
// 0x1F05 (record), 0x1F06 (pair), 0x1F08, 0x1F09/0x1F0A (descriptor, pairs).
// On the first record with a handler for the event: 0x1D06 = record and the
// handler's slot word is returned; for a broadcast the cursor 0x1D07..0x1D0D
// gets the event, the record's key and the payload, for a targeted event it
// is cleared. No handler, an unknown key or p[0] == 0: everything cleared,
// returns 0.
inline CoreResult first_event_02111E(std::span<Word> r,Word p) noexcept {
    NearMemory m(r);if(!m.valid())return {};
    auto w=[](Word base,unsigned k) noexcept {return static_cast<Word>(base+k);};
    auto clear=[&]() noexcept -> CoreResult {
        for(Word a=0x1D07;a<=0x1D0D;++a)m.write(a,0);
        m.write(0x1D06,0);m.write(0x1F10,0);
        return {true,0};
    };
    auto broadcast=[&]() noexcept {return m.read(w(p,2))==0&&m.read(w(p,1))==0;};
    if(m.read(p)==0)return clear();
    m.write(0x1F05,0);
    for(unsigned guard=0;guard<0x10000u;++guard){
        // CHECK
        if(m.read(0x1F05)>=m.read(0x1D05))return clear();
        if(!broadcast()){
            const auto found=find_registry_key_02103D(r,m.read(w(p,1)),m.read(w(p,2)));
            if(!found.ok)return {};
            m.write(0x1F08,found.value);
            if(static_cast<std::int16_t>(found.value)<0)return clear();
            m.write(0x1F05,found.value);
        }
        // BODY: the handlers of record [0x1F05]
        const Word i=m.read(0x1F05);
        const Word descriptor=m.read(static_cast<Word>(0x1D11+i*5u));
        m.write(0x1F09,descriptor);
        m.write(0x1F0A,w(descriptor,4));
        m.write(0x1F06,0);
        if(m.read(w(descriptor,1))>0){
            const Word pairs=m.read(0x1F0A);
            for(;;){
                const Word event=m.read(static_cast<Word>(pairs+m.read(0x1F06)*2u));
                if(event==m.read(p)){
                    Word tail_lo=0,tail_hi=0;
                    if(broadcast()){
                        m.write(0x1D07,event);
                        const Word key=static_cast<Word>(0x1D13+i*5u);
                        const Word lo=m.read(key),hi=m.read(w(key,1));
                        m.write(0x1D08,lo);m.write(0x1D09,hi);
                        const Word a=m.read(w(p,3)),b=m.read(w(p,4));
                        m.write(0x1D0A,a);m.write(0x1D0B,b);
                        tail_lo=m.read(w(p,5));tail_hi=m.read(w(p,6));
                    }else{
                        m.write(0x1D07,0);
                        m.write(0x1D08,0);m.write(0x1D09,0);
                        m.write(0x1D0A,0);m.write(0x1D0B,0);
                    }
                    m.write(0x1D0C,tail_lo);m.write(0x1D0D,tail_hi);
                    m.write(0x1D06,i);
                    m.write(0x1F10,0);
                    return {true,m.read(static_cast<Word>(pairs+m.read(0x1F06)*2u+1))};
                }
                m.write(0x1F06,static_cast<Word>(m.read(0x1F06)+1));
                if(m.read(0x1F06)>=m.read(w(m.read(0x1F09),1)))break;
            }
        }
        if(!broadcast())return clear();
        m.write(0x1F05,static_cast<Word>(m.read(0x1F05)+1));
    }
    return {};
}
// 0x0211FF: deliver the current event (0x1D07) to the next record with a
// handler for it, starting after record 0x1D06 (or at 0 when 0x1F10 is set
// and 0x1D06 is 0); same state words as 0x02111E. On a match the cursor key
// (0x1D08/0x1D09) and 0x1D06 are updated and the handler's slot word
// returned; otherwise the cursor is cleared and 0 returned.
inline CoreResult next_event_0211FF(std::span<Word> r) noexcept {
    NearMemory m(r);if(!m.valid())return {};
    auto w=[](Word base,unsigned k) noexcept {return static_cast<Word>(base+k);};
    auto clear=[&]() noexcept -> CoreResult {
        for(Word a=0x1D07;a<=0x1D0D;++a)m.write(a,0);
        m.write(0x1D06,0);m.write(0x1F10,0);
        return {true,0};
    };
    const Word first=(m.read(0x1F10)!=0&&m.read(0x1D06)==0)?Word{0}:w(m.read(0x1D06),1);
    m.write(0x1F07,first);
    if(m.read(0x1D07)==0)return clear();
    m.write(0x1F05,first);
    if(m.read(0x1F05)>=m.read(0x1D05))return clear();
    for(;;){
        const Word i=m.read(0x1F05);
        const Word descriptor=m.read(static_cast<Word>(0x1D11+i*5u));
        m.write(0x1F09,descriptor);
        m.write(0x1F0A,w(descriptor,4));
        m.write(0x1F06,0);
        if(m.read(w(descriptor,1))>0){
            const Word pairs=m.read(0x1F0A);
            const Word count_at=w(m.read(0x1F09),1);
            for(;;){
                const Word at=static_cast<Word>(pairs+m.read(0x1F06)*2u);
                if(m.read(at)==m.read(0x1D07)){
                    const Word key=static_cast<Word>(0x1D13+m.read(0x1F05)*5u);
                    const Word lo=m.read(key),hi=m.read(w(key,1));
                    m.write(0x1D08,lo);m.write(0x1D09,hi);
                    m.write(0x1D06,m.read(0x1F05));
                    m.write(0x1F10,0);
                    return {true,m.read(w(at,1))};
                }
                m.write(0x1F06,w(m.read(0x1F06),1));
                if(m.read(0x1F06)>=m.read(count_at))break;
            }
        }
        m.write(0x1F05,w(m.read(0x1F05),1));
        if(m.read(0x1F05)>=m.read(0x1D05))return clear();
    }
}
} // namespace care::runtime::startup
