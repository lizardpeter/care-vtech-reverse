#pragma once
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
inline CoreResult fill_01750B(std::span<Word> r,Word start,Word value,Word count) noexcept {
    if(!near_room(r,start,count))return {};
    std::fill_n(r.begin()+start,count,value);return {true,0};
}
// 0x01BD3D: the argument is a near pointer, not the active object span.
inline CoreResult clear_queue_01BD3D(std::span<Word> r,Word q) noexcept {
    if(!near_room(r,q,3)||!near_room(r,0x3D21))return {};
    r[0x3D21]&=0xFFFD;r[q]=0;r[q+1]=0;r[q+2]=0;r[0x3D21]|=2;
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
inline CoreResult dequeue_01C1FE(std::span<Word> r,Word q,Word out) noexcept {
    if(!near_room(r,q,3))return {};
    const Word count=r[q];
    if(!count)return {true,0};
    if(count>50||r[q+1]>=50||r[q+2]>=50||!near_room(r,q,353)||
       !near_room(r,out,7)||!near_room(r,0x3D21))return {};
    const std::uint32_t first=q, end=first+353, dest=out;
    if(dest<end&&first<dest+7)return {};
    if((first<=0x3D21&&0x3D21<end)||(dest<=0x3D21&&0x3D21<dest+7))return {};
    const Word head=r[q+1];const auto src=first+3+7u*head;
    r[0x3D21]&=0xFFFD;
    r[dest+1]=r[src+1];r[dest+2]=r[src+2];r[dest]=r[src];
    r[dest+3]=r[src+3];r[dest+4]=r[src+4];
    r[dest+5]=r[src+5];r[dest+6]=r[src+6];
    r[q+1]=static_cast<Word>((head+1u)%50u);
    r[q]=static_cast<Word>(count-1);
    if(r[q]==0){r[q+1]=0;r[q+2]=0;}
    r[0x3D21]|=2;return {true,1};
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
