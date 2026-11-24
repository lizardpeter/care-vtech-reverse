#pragma once
#include <care/runtime/RetailColorState.hpp>
#include <care/runtime/RetailColorChampion.hpp>
#include <care/runtime/RetailColorJump.hpp>

namespace care::runtime::menu_native {
struct ColorSession : ColorRoundState {
    std::array<ColorJump,4> jumps{};
    std::array<unsigned,4> animation_ticks{};
    std::array<Word,4> last_direction{};
    bool animated{};
    unsigned motion_clock{},music_generation{},blocked_sound_serial{};
    Word music_id{0xFFFF};
    // Host configuration pending proof of RAM[2307] initialization and
    // the 0x14E43 event rate. The arithmetic itself follows the ROM.
    int gravity{2};
    static constexpr unsigned motion_period=4;
    bool start(Word flags,Word seed) noexcept {
        jumps={};animation_ticks={};last_direction={};motion_clock=0;music_generation=blocked_sound_serial=0;music_id=0xFFFF;
        return ColorRoundState::start(flags,seed);
    }
    bool next_round() noexcept {
        if(!ColorRoundState::next_round())return false;
        jumps={};animation_ticks={};last_direction={};return true;
    }
    // 0x018406 consumes seven unique indices then selects the last one.
    // The original seven music IDs at BD4C are passed by the session.
    bool select_music() noexcept {
        if(!animated)return true;
        if(!rng.init(7))return false;
        std::optional<Word> last;
        for(unsigned i=0;i<7;++i){last=rng.next();if(!last)return false;}
        constexpr std::array<Word,7> ids{0x8013,0x8014,0x8015,0x8016,0x8018,0x8019,0x801A};
        if(*last>=ids.size())return false;
        music_id=ids[*last];++music_generation;return true;
    }
    bool move(unsigned player,Word direction) noexcept {
        if(player>=players.size())return false;
        if(animated&&jumps[player].active)return true;
        const auto old=players[player];
        if(!ColorRoundState::move(player,direction))return false;
        const auto now=players[player];
        if(!animated||(old.row==now.row&&old.col==now.col))return true;
        const int end_x=0x60+0x40*static_cast<int>(now.col),end_y=0x50+0x28*(now.row+1);
        const int dx=direction==1?-64:direction==2?64:0;
        const int dy=direction==0x10?-40:direction==0x20?40:0;
        // The reservation routine has already wrapped the logical cell.
        // Rebase the off-edge origin before applying the retail trajectory.
        const int start_x=end_x-dx,start_y=end_y-dy;
        const auto j=ColorJump::begin(start_x,start_y,end_x,end_y-(dx?6:0),gravity);
        if(!j)return false;
        jumps[player]=*j;animation_ticks[player]=0;last_direction[player]=direction;
        return true;
    }
    void advance_motion(unsigned ticks) noexcept {
        if(!animated)return;
        for(unsigned i=0;i<ticks;++i)if(++motion_clock==motion_period){
            motion_clock=0;
            for(unsigned p=0;p<jumps.size();++p){
                ++animation_ticks[p];
                if(jumps[p].active){jumps[p].step();if(!jumps[p].active)animation_ticks[p]=0;}
            }
        }
    }

    // The original frame pointers for the two spawned children are read
    // from groups 0x35 (BE15 target) and 0x36 (BC2F round meter).
    // Frame index changes with target/round; no replacement artwork.
    bool compose(std::span<Word> ram,std::span<const Word> rom,SpriteScene scene,bool show_target=true) const noexcept {
        if(phase==Phase::Idle||scene.mode!=0x13||scene.serialized!=5||scene.count!=5||ram.size()<0x3000)return false;
        if(!color_board_scroll(ram,rom,reveal))return false;
        for(unsigned cell=0;cell<12;++cell)if(!color_palette_018271(ram,cell,words[0x1B+cell]))return false;
        if(show_target&&!color_target_palette_027453(ram,words[8]))return false;
        if(animated){
            // 0x14C58 switch B95F: resource 434/435 is selected by
            // the two-player flag, rather than rendering both variants.
            if(settings&2)scene.objects[3]=scene.objects[4];
            scene.count=4;
        }
        for(unsigned i=0;i<4;++i){
            const auto p=players[i];if(p.row< -1||p.row>2||p.col>3)return false;
            if(p.row>=0){scene.objects[i].x=static_cast<Word>(0x60+0x40*p.col);
                         scene.objects[i].y=static_cast<Word>(0x50+0x28*(p.row+1));}
            if(animated&&jumps[i].active){scene.objects[i].x=static_cast<Word>(jumps[i].x);scene.objects[i].y=static_cast<Word>(jumps[i].y);}
            if(animated){
                // State 0x1D switch at B964 -> 0x15207 selects these
                // original group 0x34 sequences. Right chooses the
                // alternate frame sequence for all four player slots.
                constexpr std::array<Word,4> idle{0x20,0x0D,3,8};
                constexpr std::array<Word,4> jump{0x1E,0x0B,1,0x12};
                Word a=idle[i];
                if(i==3&&(settings&2))a=0x14;
                if(jumps[i].active){a=(i==3&&(settings&2))?6:jump[i];if(last_direction[i]==2)++a;}
                const auto& base=scene.objects[i];
                auto cursor=start_animation(rom,base.group,a,base.x,base.y);
                if(!cursor)return false;
                if(!advance_animation(rom,*cursor,animation_ticks[i]%120))return false;
                scene.objects[i]=*cursor;
            }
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
