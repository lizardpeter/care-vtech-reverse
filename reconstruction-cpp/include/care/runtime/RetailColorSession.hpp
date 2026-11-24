#pragma once
#include <care/runtime/RetailColorState.hpp>
#include <care/runtime/RetailColorChampion.hpp>

namespace care::runtime::menu_native {
struct ColorSession : ColorRoundState {
    // The original frame pointers for the two spawned children are read
    // from groups 0x35 (BE15 target) and 0x36 (BC2F round meter).
    // Frame index changes with target/round; no replacement artwork.
    bool compose(std::span<Word> ram,std::span<const Word> rom,SpriteScene scene,bool show_target=true) const noexcept {
        if(phase==Phase::Idle||scene.mode!=0x13||scene.serialized!=5||scene.count!=5||ram.size()<0x3000)return false;
        if(!color_board_scroll(ram,rom,reveal))return false;
        for(unsigned cell=0;cell<12;++cell)if(!color_palette_018271(ram,cell,words[0x1B+cell]))return false;
        if(show_target&&!color_target_palette_027453(ram,words[8]))return false;
        for(unsigned i=0;i<4;++i){
            const auto p=players[i];if(p.row< -1||p.row>2||p.col>3)return false;
            if(p.row>=0){scene.objects[i].x=static_cast<Word>(0x60+0x40*p.col);
                         scene.objects[i].y=static_cast<Word>(0x50+0x28*(p.row+1));}
        }
        auto add=[&](Word group,Word animation,Word frame,Word x,Word y) noexcept {
            const auto step=read_animation_step(rom,group,animation,frame);
            if(!step||scene.count>=scene.objects.size())return false;
            scene.objects[scene.count++]={group,animation,frame,x,y,step->duration,true};return true;
        };
        if(!add(0x35,show_target?0:1,show_target?words[8]:0,0xC0,0x22)||
           !add(0x36,(settings&1)?1:0,static_cast<Word>(rounds),(settings&1)?0x7E:0x58,0x3A))return false;
        return compose_sprite_scene(ram,rom,scene);
    }
};
} // namespace care::runtime::menu_native
