#pragma once
#include <care/activities/ShapeSorterRandom.hpp>
#include <algorithm>

namespace care::activities::alphabet_native {
using shape_native::Word;
using shape_native::Empty;
namespace rng=shape_native;
inline bool initialize_02AD74(std::span<Word> r) noexcept {
    if(r.size()<=0x3d2d)return false;
    const bool hard=r[0x21fd]&1,two=r[0x21fd]&2;
    r[0x90]=0;r[0x86]=hard?Word(rng::counter_parity(r)<<8):0;
    r[0x88]=hard?15:10;r[0x89]=two?r[0x88]:0;r[0x8a]=r[0x8b]=0;
    return true;
}
inline Word progress(std::span<const Word> r) noexcept {
    return r[0x21fd]&2?std::min(r[0x8a],r[0x8b]):r[0x8a];
}
// 02AE0C immediate 7; 02AE1D and 02AE2F immediate 10.
// 025E2B reads the GPIO low nibble. The caller commits the returned run.
inline std::optional<Word> choose_run_02ADAC(std::span<Word> r) noexcept {
    if(r.size()<=0x3d2d)return {};
    const bool hard=r[0x21fd]&1;
    if(r[0x90]&&(!hard||progress(r)<8||r[0x90]>1))return r[0x86];
    const Word bank=hard?Word(r[0x86]&0xff00):Word((r[0x3d0b]&15)==14?0x100:0);
    const Word offset=hard&&r[0x90]==1?13:0;
    const auto index=rng::counter_modulo(r,hard?10:7);
    if(!index)return {};
    ++r[0x90];return Word(bank+offset+*index);
}
// 02AE41 excludes the base letter, NOT each individual lane's letter.
// Raw routine has no read of the caller's lane argument.
inline std::optional<Word> distractor_02AE41(std::span<Word> r) noexcept {
    if(r.size()<=0x3d2d||(r[0x86]&255)>=26||(r[0x86]>>8)>1)return {};
    const auto n=rng::counter_modulo(r,25);if(!n)return {};
    return Word((r[0x86]&0xff00)+*n+(*n>=(r[0x86]&255)));
}
inline constexpr unsigned lane_slot(unsigned lane,unsigned slot) noexcept {return 0x26+24*(lane-1)+4*slot;}
struct Population {unsigned free_slot{6},correct{},obstacles{},wrong{};};
inline Population population(std::span<const Word> r,unsigned lane) noexcept {
    Population out{};
    for(unsigned i=0;i<6;++i){const Word v=r[lane_slot(lane,i)+3];
        if(v==Empty)out.free_slot=i;
        else if(v==0xfffe)++out.obstacles;
        else if(v==0xfffd||v==Word(r[0x86]+lane-1))++out.correct;
        else ++out.wrong;
    }
    return out;
}
struct Spawn {unsigned slot{};Word letter{},animation{};};
// 01AC15 candidate ordering matters: the original modulo chooses by index.
// Returns empty instead of indexing slot 6 or dividing by zero if corrupt.
inline std::optional<Spawn> select_01AC15(std::span<Word> r,std::span<const Word> o) noexcept {
    if(r.size()<=0xb447||o.size()!=9||o[3]<1||o[3]>4||o[6]>>8>1||
       (o[6]&255)>=26||(r[0x86]&255)>=26||(r[0x86]>>8)>1)return {};
    const unsigned lane=o[3],p=progress(r);const bool hard=r[0x21fd]&1;
    const auto n=population(r,lane);if(n.free_slot>=6)return {};
    Word letter=o[6];
    if(lane!=1&&!(p<3&&!hard&&lane==2)){
        std::array<Word,3> c{};unsigned count=0;
        unsigned limit=5;int obs=-1,wrong=-1;bool wrong_first=false;
        if(p<3){obs=0;}
        else if(p<7){
            if(hard){limit=4;obs=lane==4?1:0;if(lane!=4)wrong=0;}
            else if(lane==4)wrong=0;
            else obs=0;
        }else if(p<11){
            if(hard&&lane!=4){limit=4;wrong=1;}
            else if(hard){limit=4;wrong=0;obs=0;wrong_first=true;}
            else if(lane==2)wrong=0;
            else {limit=4;obs=1;}
        }else {limit=4;wrong=lane==3?1:0;if(lane!=3){obs=0;wrong_first=true;}}
        if(n.correct<limit)c[count++]=o[6];
        const auto obstacle=[&]{if(obs>=0&&n.obstacles<=unsigned(obs))c[count++]=0xfffe;};
        const auto distract=[&]()->bool{if(wrong>=0&&n.wrong<=unsigned(wrong)){auto w=distractor_02AE41(r);if(!w)return false;c[count++]=*w;}return true;};
        if(wrong_first){if(!distract())return {};obstacle();}
        else {obstacle();if(!distract())return {};}
        if(!count)return {};
        const auto i=rng::counter_modulo(r,Word(count));if(!i)return {};letter=c[*i];
    }
    const Word anim=letter==0xfffe?0x29:r[0xb414+(letter&255)+26*(o[6]>>8)];
    return Spawn{n.free_slot,letter,anim};
}
inline constexpr Word rating_01942B(bool hard,bool two,Word a,Word b) noexcept {
    const Word low=hard?6:4,mid=hard?11:7;
    if(two)return a<=low&&b<=low?3:a>b?2:a==b?1:0;
    return a<=low?0:a<=mid?1:2;
}
} // namespace care::activities::alphabet_native
