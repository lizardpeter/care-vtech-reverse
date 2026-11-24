#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <span>

namespace care::runtime::menu_native {
inline constexpr bool color_feedback_screen(std::uint16_t mode) noexcept {
    return mode==0x21||mode==0x22||mode==0x23||mode==0x26;
}
struct FeedbackRecord {
    std::uint16_t type{},x{},y{},animation{},extra{};
    bool conditional{};
};
struct FeedbackRecords {
    std::array<FeedbackRecord,100> entries{};
    unsigned count{};
    std::uint32_t resource{};
};
// BC6B constructor 0x2964C, group 0x4B (call at 0x29729).
// Both 4443 and 4643 serialized sections are retained. Whether the
// conditional objects should currently be visible is a separate event
// dispatch question; this parser does not assert visibility parity.
inline std::optional<FeedbackRecords> read_feedback_records(
        std::span<const std::uint16_t> rom,std::uint16_t mode) noexcept {
    if(!color_feedback_screen(mode))return std::nullopt;
    auto room=[&](std::size_t p,std::size_t n){return p<=rom.size()&&n<=rom.size()-p;};
    const auto entry=0xADA7u+2u*mode;
    if(!room(entry,2)||rom[entry]>=64)return std::nullopt;
    const auto base=(std::uint32_t(rom[entry])<<16)|rom[entry+1];
    if(base<0x8000||!room(base,0x12F))return std::nullopt;
    FeedbackRecords result{};result.resource=base;
    auto p=base+0x12C;
    auto read=[&](unsigned count,std::uint16_t tag,bool conditional){
        if(count>result.entries.size()-result.count||!room(p,7u*count))return false;
        for(unsigned i=0;i<count;++i,p+=7){
            if(rom[p]!=0xBC6B||rom[p+1]!=tag)return false;
            result.entries[result.count++]={rom[p+2],rom[p+3],rom[p+4],rom[p+5],rom[p+6],conditional};
        }
        return true;
    };
    const unsigned first=rom[p+2];p+=3;
    if(!read(first,0x4443,true)||!room(p,2)||rom[p+1]!=0xFFFF)return std::nullopt;
    const unsigned second=rom[p];p+=2;
    if(!second||!read(second,0x4643,false)||!room(p,2)||rom[p]||rom[p+1])return std::nullopt;
    return result;
}
} // namespace care::runtime::menu_native
