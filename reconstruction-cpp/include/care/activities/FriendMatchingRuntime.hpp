#pragma once
#include <care/activities/ShapeSorterRandom.hpp>

namespace care::activities::friend_native {
using shape_native::Word;
using shape_native::Empty;
namespace rng=shape_native;
// 0219AF: the extra value is NOT included in the final permutation.
// It is a lookahead for the last pair in 021A90's distractor rejection.
inline bool deal_0219AF(std::span<Word> r) noexcept {
    if(r.size()<=0x3d0b)return false;
    const bool hard=r[0x21fd]&1;
    const Word n=hard?15:9;
    std::array<Word,16> a{};
    unsigned count=0;
    auto draw=[&](Word size,Word base,unsigned draws){
        if(!rng::init_permutation_027370(r,size))return false;
        for(unsigned i=0;i<draws;++i){auto v=rng::next_permutation_0272F6(r);
            if(!v||*v>=size)return false;a[count++]=Word(base+*v);}
        return true;
    };
    if(!draw(9,1,hard?5:3))return false;
    if(hard){if(!draw(26,10,5)||!draw(26,36,6))return false;}
    else if(!draw(26,(r[0x3d0b]&15)==15?36:10,7))return false;
    if(count!=n+1||!rng::init_permutation_027370(r,n))return false;
    r[0x2a]=n;
    for(unsigned i=0;i<n;++i){auto v=rng::next_permutation_0272F6(r);if(!v||*v>=n)return false;r[8+i]=a[*v];}
    r[8+n]=a[n];return true;
}
// 021825 scalar initialization, before initial spawns and display creation.
inline bool initialize_021825(std::span<Word> r,std::span<Word> o,Word lo,Word hi) noexcept {
    if(r.size()<=0x3d0b||o.size()!=7||!(lo||hi))return false;
    r[0x30]=o[5]=lo;r[0x31]=o[6]=hi;
    for(unsigned p:{0x28,0x32,0x29,0x44,0x45,0x46,0x2b})r[p]=0;
    r[0x43]=o[2]=Empty;o[4]=0;
    for(unsigned i=0;i<4;++i){r[0x24+i]=Empty;r[0x37+i]=0;}
    return deal_0219AF(r);
}
struct Icon {Word id{},arg{},x{},y{};};
// 021B9E: groups of three pairs; 01F783 requests a bank refresh at
// completed multiples of three. The refresh destroys the six old owners.
inline std::optional<std::array<Icon,6>> bank_021B9E(std::span<const Word> r) noexcept {
    if(r.size()<=0x2a||(r[0x2a]!=9&&r[0x2a]!=15)||r[0x28]>=r[0x2a]||r[0x28]%3||r[0x29])return {};
    std::array<Icon,6> a{};
    for(unsigned i=0;i<6;++i){const Word id=r[8+r[0x28]+i/2];if(id<1||id>61)return {};
        a[i]={id,Word(i*256+1),Word(80+(i/2)*96+(i&1)*32),330};}
    return a;
}
// 01F783's matching counter and notification code; no sprite destruction,
// animation, sound, or queued event is implied by this scalar helper.
struct Match {bool correct{};Word slot{},notification{};};
inline std::optional<Match> match_progress_01F783(std::span<Word> r,Word id) noexcept {
    if(r.size()<=0x2200||(r[0x2a]!=9&&r[0x2a]!=15)||r[0x28]>=r[0x2a]||r[0x29]>1||id>61)return {};
    if(id!=r[8+r[0x28]])return Match{};
    const Word slot=Word(2*rng::remainder_02BB0B(r[0x28],3,r[0x2200])+r[0x29]);
    if(++r[0x29]==2){++r[0x28];r[0x29]=0;}
    const Word notification=r[0x28]==r[0x2a]?2:Word(rng::remainder_02BB0B(r[0x28],3,r[0x2200])==0&&r[0x29]==0);
    return Match{true,slot,notification};
}
} // namespace care::activities::friend_native
