#pragma once
#include <care/runtime/NearMemory.hpp>
#include <care/runtime/RetailSceneTransfer.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace care::runtime::startup {
using Word=std::uint16_t;
struct CoreResult {bool ok{};Word value{};};
constexpr bool near_room(std::span<const Word> ram,std::uint32_t p,
                         std::uint32_t n=1) noexcept {
    return p<=0x10000u&&n<=0x10000u-p&&p<=ram.size()&&n<=ram.size()-p;
}
// 0x01750B: the original decrement-to-zero counter is a word.
// Reject host spans crossing the near-bank boundary; no implicit far write.
// 0x01750B(start, value, count): fill count words from start; 16-bit
// addresses, cartridge writes ignored (NearMemory), as on the hardware.
inline CoreResult fill_01750B(std::span<Word> r,Word start,Word value,Word count) noexcept {
    NearMemory m(r);if(!m.valid())return {};
    for(;count!=0;--count)m.write(start++,value);
    return {true,0};
}
// 0x01BD3D(q): clear the three header words of queue q with the queue
// service bit (bit 1 of 0x3D21) held off.
inline CoreResult clear_queue_01BD3D(std::span<Word> r,Word q) noexcept {
    NearMemory m(r);if(!m.valid())return {};
    m.write(0x3D21,m.read(0x3D21)&0xFFFD);
    m.write(q,0);m.write(static_cast<Word>(q+1),0);m.write(static_cast<Word>(q+2),0);
    m.write(0x3D21,m.read(0x3D21)|2);
    return {true,0};
}
// 0x023CAD: the decompiler flags overlapping symbols. Word locations
// are explicit; keep the logical model opt-in until width trace proof.
inline CoreResult clear_aux_023CAD(std::span<Word> r) noexcept {
    if(!near_room(r,0x1A23,32)||!near_room(r,0x1412))return {};
    std::fill_n(r.begin()+0x1A23,32,Word{0});r[0x1412]=0;return {true,0};
}
// 0x020F26: original five-word registry, 100 records, and iterator state.
inline CoreResult reset_registry_020F26(std::span<Word> r) noexcept {
    if(!near_room(r,0x1F10))return {};
    if(!clear_aux_023CAD(r).ok)return {};
    std::fill_n(r.begin()+0x1D05,12,Word{0});
    if(!fill_01750B(r,0x1D11,0,500).ok)return {};
    r[0x1F10]=0;return {true,0};
}
// 0x00DD30: exactly 100 sixteen-word records, then two separate buffers.
inline CoreResult reset_records_00DD30(std::span<Word> r) noexcept {
    if(!near_room(r,0x0D98))return {};
    if(!fill_01750B(r,0x0655,0,0x640).ok)return {};
    r[0x0D98]=0;
    for(Word i=0;i<100;++i){
        const auto p=0x065Eu+16u*i;
        r[p]=0xFFFF;r[p+1]=0xFFFF;r[p+2]=0xFFFF;
        r[0x0D98]=static_cast<Word>(i+1);
    }
    if(!fill_01750B(r,0x0C95,0,0x100).ok||!fill_01750B(r,0x0255,0,0x400).ok)return {};
    r[0x0D96]=0;r[0x0D97]=0;return {true,0};
}
// 0x01C1FE: dequeue the seven original words and advance the read cursor.
// The original indirect arithmetic helper is modeled as remainder mod 50,
// as in the existing enqueue implementation. Disallow queue/output overlap
// (not used by the original main loop) rather than guessing alias behavior.
// 0x01C1FE(q, out): take the head record of the 50-entry queue at q
// (header: count, head, tail; 7-word records from q + 3) into out, with the
// queue service bit (bit 1 of 0x3D21) held off. The words are copied in the
// original's order (1, 2, 0, 3..6), the head advances mod 50 through
// 0x02BB0B and the count drops; at zero head and tail are reset. Returns 1,
// or 0 for an empty queue.
inline CoreResult dequeue_01C1FE(std::span<Word> r,Word q,Word out) noexcept {
    NearMemory m(r);if(!m.valid())return {};
    auto at=[](Word base,unsigned k) noexcept {return static_cast<Word>(base+k);};
    if(m.read(q)==0)return {true,0};
    m.write(0x3D21,m.read(0x3D21)&0xFFFD);
    // Each pair is read whole before either word is stored (out may overlap q).
    auto pair=[&](unsigned from,unsigned to) noexcept {
        const Word src=at(q,from+m.read(at(q,1))*7u);
        const Word lo=m.read(src),hi=m.read(at(src,1));
        m.write(at(out,to),lo);m.write(at(out,to+1),hi);
    };
    pair(4,1);
    m.write(out,m.read(at(q,3+m.read(at(q,1))*7u)));
    pair(6,3);
    pair(8,5);
    const auto next=menu_native::remainder_02BB0B(r,static_cast<Word>(m.read(at(q,1))+1),50);
    if(!next)return {};
    m.write(at(q,1),*next);
    const Word count=static_cast<Word>(m.read(q)-1);
    m.write(q,count);
    if(count==0){m.write(at(q,1),0);m.write(at(q,2),0);}
    m.write(0x3D21,m.read(0x3D21)|2);
    return {true,1};
}
// 0x00AB7D: literal word-register state and controller defaults.
// Overlapping-symbol warning and physical peripheral timing are unresolved.
inline CoreResult controller_defaults_00AB7D(std::span<Word> r) noexcept {
    if(!near_room(r,0x3D34))return {};
    r[0x3D21]|=0x3300;r[0x3D22]=0x3300;
    r[0x3D30]=0xC3;r[0x3D34]=0xFE;r[0x3D33]=0xA0;r[0x3D31]=3;
    r[0x22AB]=0xFFFF;r[0x22AC]=0xFFFF;
    r[0x22BB]=0x60;r[0x22BE]=0x60;r[0x22BC]=0xE6;r[0x22BF]=0xE6;
    r[0x22BD]=0xD6;r[0x22C0]=0xD6;
    r[0x22A9]=0;r[0x22AA]=0;r[0x22AD]=0;r[0x22AE]=0;r[0x22AF]=0;
    r[0x22B0]=0;r[0x22B8]=0;r[0x22B7]=0;r[0x22B1]=0xFFFF;r[0x22B2]=0xFFFF;
    r[0x22B3]=r[0x1408];r[0x22B4]=r[0x1408];r[0x22B5]=r[0x1F11];
    r[0x3D0E]=static_cast<Word>((r[0x3D0E]&0xCBFF)|0xC300);
    r[0x3D0D]=static_cast<Word>((r[0x3D0D]&0xCBFF)|0xC300);
    r[0x3D0B]=static_cast<Word>((r[0x3D0C]&0xFCFF)|0x9400);
    r[0x3D0F]=static_cast<Word>((r[0x3D0F]&0x68FF)|0x6000);
    return {true,0};
}
} // namespace care::runtime::startup
