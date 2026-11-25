#pragma once
#include <care/activities/ShapeSorterGameplay.hpp>

namespace care::activities::shape_native {
// Original collision enumeration driver. The two low-level spatial kernels
// remain service boundaries: E227/E5AD for sprites and E9A7/EC39 for scene
// geometry. They write the original RAM result record at DBE..DC5.
// nullopt is an unresolved/failed kernel, not an empty collision set.
template<class Kernels>
std::optional<bool> collision_begin_00F559(std::span<Word> ram,Word sprite,Kernels& k) {
    if(ram.size()<=0xdd1)return {};
    ram[0xdd1]=ram[0xd95]=0;ram[0xd9f]=sprite;
    if(sprite>99)return false;
    auto hit=k.begin_sprites(sprite,0,0);if(!hit)return {};
    if(*hit){ram[0xd95]|=2;return true;}
    hit=k.begin_scene(sprite,0,0);if(!hit)return {};
    if(*hit){ram[0xd95]|=1;return true;}
    return false;
}

template<class Kernels>
std::optional<Word> collision_next_00F596(std::span<Word> ram,Kernels& k) {
    if(ram.size()<=0xdc5)return {};
    if(ram[0xd9f]>99||!(ram[0xd95]&3))return Word(0);
    if(ram[0xd95]&2) {
        auto hit=k.next_sprite(ram.subspan(0xdbe,8));if(!hit)return {};
        if(*hit)return Word(0xdbe);
        ram[0xd95]&=0xfffd;
    }
    if(!(ram[0xd95]&1)) {
        auto hit=k.begin_scene(ram[0xd9f],0,0);if(!hit)return {};
        if(!*hit)return Word(0);
        ram[0xd95]|=1;
    }
    auto hit=k.next_scene(ram.subspan(0xdbe,8));if(!hit)return {};
    if(*hit)return Word(0xdbe);
    ram[0xd95]&=0xfffe;return Word(0);
}

// 027F16..027F4F: enumerate until type 03FA, then extract the two
// receiver words. A scenery contact or a non-target sprite is not a catch.
// Bound iteration defensively: a broken backend must not hang the host.
template<class Kernels>
Collision target_collision_027F16(std::span<Word> ram,Word sprite,Kernels& k) {
    auto began=collision_begin_00F559(ram,sprite,k);
    if(!began)return {};
    if(!*began)return {true,{}};
    for(unsigned i=0;i<0x10000;++i){
        auto p=collision_next_00F596(ram,k);if(!p)return {};
        if(!*p)return {true,{}};
        if(ram[*p+3]==0x03fa)return {true,std::array<Word,2>{ram[*p+1],ram[*p+2]}};
    }
    return {};
}
} // namespace care::activities::shape_native
