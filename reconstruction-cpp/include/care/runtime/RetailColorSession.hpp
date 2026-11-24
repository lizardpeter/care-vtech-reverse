#pragma once
#include <care/runtime/RetailRandomPermutation.hpp>

namespace care::runtime::menu_native {
// Explicitly host-stepped round harness. The actual B9D8 timers, music,
// NPC scheduling and ballistic animation are not yet connected. The host
// delivers reveal, direction and settle events rather than inventing a
// native retail clock. Game rules and artwork use the original data/code.
struct ColorSession {
    std::array<Word,0x2C00> words{};
    RandomPermutation rng{};
    std::array<ColorPosition,4> players{};
    Word settings{};
    unsigned rounds{},reveal{};
    enum class Phase {Idle,Reveal,Move,Settled,Finished} phase{Phase::Idle};
    bool start(Word flags,Word seed) noexcept {
        *this=ColorSession{};settings=flags;rng.seed=seed;words[8]=0xFFFF;
        words[0x33]=(flags&1)?10:6;words[0x45]=(flags&1)?1:4;
        return next_round();
    }
    bool next_round() noexcept {
        if((phase!=Phase::Idle&&phase!=Phase::Settled)||rounds>=words[0x33])return false;
        if(!generate_color_round(words,settings,rng))return false;
        for(unsigned i=0;i<players.size();++i)players[i]={-1,i};
        reveal=0;words[0x35]=1;phase=Phase::Reveal;return true;
    }
    bool reveal_step() noexcept {
        if(phase!=Phase::Reveal||reveal>=16)return false;
        if(++reveal==16){words[0x35]=0;phase=Phase::Move;}
        return true;
    }
    bool move(unsigned player,Word direction) noexcept {
        if(phase!=Phase::Move||player>=4)return false;
        return color_move_014FE7(words,players[player],direction).valid;
    }
    bool settle() noexcept {
        if(phase!=Phase::Move)return false;
        words[0x35]=1;
        color_score_01541F(words,settings,0,players[0]);
        if(settings&2)color_score_01541F(words,settings,3,players[3]);
        ++rounds;words[0x34]=static_cast<Word>(rounds);
        phase=rounds==words[0x33]?Phase::Finished:Phase::Settled;
        return true;
    }
    Word feedback() const noexcept {
        return phase==Phase::Finished?color_feedback_mode(color_rating_018469(settings,words[0x43],words[0x44])):Word{0xFFFF};
    }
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
