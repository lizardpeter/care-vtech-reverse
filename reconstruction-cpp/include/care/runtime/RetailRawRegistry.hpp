#pragma once
#include <care/runtime/RetailStartupCore.hpp>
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
    if(!near_room(r,0x1412)||!near_room(r,0x1A23,32))return {};
    for(unsigned pass=0;pass<2;++pass){
        for(unsigned i=1;i<512;++i){
            if(i<=r[0x1412])continue;
            auto& row=r[0x1A23+i/16];
            const Word mask=static_cast<Word>(0x8000u>>(i%16));
            if(row&mask)continue;
            row=static_cast<Word>(row|mask);r[0x1412]=static_cast<Word>(i);
            return {true,static_cast<Word>(i+1)};
        }
        r[0x1412]=0;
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
inline CoreResult find_registry_key_02103D(std::span<Word> r,Word low,Word high) noexcept {
    if(!valid_registry(r))return {};
    const auto key=std::uint32_t(low)|(std::uint32_t(high)<<16);
    unsigned first=0,last=r[RegistryCount];
    while(first<last){
        const unsigned mid=first+(last-first)/2;
        if(key_at(r,mid)<key)first=mid+1;else last=mid;
    }
    return {true,first<r[RegistryCount]&&key_at(r,first)==key?static_cast<Word>(first):Word{0xFFFF}};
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
inline CoreResult first_event_02111E(std::span<Word> r,Word frame) noexcept {
    if(!valid_registry(r)||!near_room(r,frame,7))return {};
    std::array<Word,7> f{};std::copy_n(r.begin()+frame,7,f.begin());
    if(f[0]==0){reset_event_cursor(r);return {true,0};}
    const bool broadcast=f[1]==0&&f[2]==0;
    unsigned first=0,last=r[RegistryCount];
    if(!broadcast){
        const auto key=find_registry_key_02103D(r,f[1],f[2]);
        if(!key.ok)return {};
        if(key.value==0xFFFF){reset_event_cursor(r);return {true,0};}
        first=key.value;last=first+1;
    }
    for(unsigned i=first;i<last;++i){
        const auto h=handler_for(r,i,f[0]);
        if(!h.ok)return {};
        if(!h.slot)continue;
        reset_event_cursor(r);select_handler(r,i,h);
        if(broadcast){
            r[0x1D07]=f[0];r[0x1D08]=r[record_at(i)+2];r[0x1D09]=r[record_at(i)+3];
            std::copy_n(f.begin()+3,4,r.begin()+0x1D0A);
        }
        return {true,h.slot};
    }
    reset_event_cursor(r);return {true,0};
}
// 0x0211FF: continuation of an active broadcast; the original restart
// flag resumes at index zero only when the selected index is zero.
inline CoreResult next_event_0211FF(std::span<Word> r) noexcept {
    if(!valid_registry(r))return {};
    const unsigned first=(r[0x1F10]==0||r[0x1D06]!=0)?unsigned(r[0x1D06])+1:0;
    r[0x1F07]=static_cast<Word>(first);
    if(r[0x1D07]!=0){
        for(unsigned i=first;i<r[RegistryCount];++i){
            const auto h=handler_for(r,i,r[0x1D07]);
            if(!h.ok)return {};
            if(!h.slot)continue;
            select_handler(r,i,h);r[0x1D08]=r[record_at(i)+2];r[0x1D09]=r[record_at(i)+3];
            return {true,h.slot};
        }
    }
    reset_event_cursor(r);return {true,0};
}
} // namespace care::runtime::startup
