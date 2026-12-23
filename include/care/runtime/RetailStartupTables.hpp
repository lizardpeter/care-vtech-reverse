#pragma once
#include <cstdint>
#include <span>

namespace care::runtime::startup {
using Word=std::uint16_t;
struct TableResult {
    bool ok{};
    std::uint32_t records{};
    std::uint32_t writes{};
    std::uint32_t end_word{};
};
inline constexpr std::uint32_t PairTable=0x2880E;
inline constexpr std::uint32_t BlockTable=0x28875;
inline constexpr std::uint32_t BankEnd=0x30000;
inline constexpr std::uint32_t NearEnd=0x8000;

namespace detail {
// Source is explicitly DS=2 in both original bodies. Near destination
// interpretation is a candidate pending instruction/retail trace proof.
// The preflight pass cannot modify memory and the execution pass only
// writes below NearEnd, disjoint from either source table.
inline TableResult pairs(std::span<Word> ram,bool write) noexcept {
    if(ram.size()<=0x3D2F)return {};
    std::uint32_t p=PairTable,records=0,writes=0;
    while(p<BlockTable&&p<ram.size()){
        const auto dest=std::uint32_t(ram[p++]);
        if(!dest)return {true,records,writes,p};
        if(dest>=NearEnd||dest>=ram.size()||p>=BlockTable||p>=ram.size())return {};
        const Word value=ram[p++];
        // Changing DS would invalidate the fixed source-bank assumption.
        if(dest==0x3D2F&&value!=2)return {};
        if(write)ram[dest]=value;
        ++records;++writes;
    }
    return {};
}
inline TableResult blocks(std::span<Word> ram,bool write) noexcept {
    if(ram.size()<=0x3D2F)return {};
    const auto end=ram.size()<BankEnd?ram.size():BankEnd;
    std::uint32_t p=BlockTable,records=0,writes=0;
    while(p<end){
        const auto dest=std::uint32_t(ram[p++]);
        if(!dest)return {true,records,writes,p};
        if(p+2>end)return {};
        const auto repeats=std::uint32_t(ram[p++]);
        const auto length=std::uint32_t(ram[p++]);
        // Original do/while counters are 16-bit. Zero or negative
        // counts can wrap; reject them rather than silently treating
        // them as zero iterations or permitting unbounded work.
        if(!repeats||!length||repeats>0x7FFF||length>0x7FFF||
           length>end-p||dest>=NearEnd)return {};
        const auto total=repeats*length;
        if(total>NearEnd-dest||dest+total>ram.size())return {};
        // Bound cumulative work even for many overlapping records.
        // Validated cartridge table replay can relax this if needed.
        if(total>0x400000u-writes)return {};
        if(dest<=0x3D2F&&0x3D2F<dest+total&&ram[p+(0x3D2F-dest)%length]!=2)return {};
        if(write)
            for(std::uint32_t j=0;j<total;++j)ram[dest+j]=ram[p+j%length];
        p+=length;
        ++records;writes+=total;
    }
    return {};
}
} // namespace detail

// Original 0x0287E3: zero-terminated (destination,value) records.
[[nodiscard]] inline TableResult apply_startup_pairs_0287E3(
    std::span<Word> ram) noexcept {
    const auto plan=detail::pairs(ram,false);
    if(!plan.ok)return {};
    ram[0x3D2F]=2;
    return detail::pairs(ram,true);
}
// Original 0x0287F0: zero-terminated
// (destination,repeat count,block word count,block words...) records.
[[nodiscard]] inline TableResult apply_startup_blocks_0287F0(
    std::span<Word> ram) noexcept {
    const auto plan=detail::blocks(ram,false);
    if(!plan.ok)return {};
    ram[0x3D2F]=2;
    return detail::blocks(ram,true);
}
} // namespace care::runtime::startup
