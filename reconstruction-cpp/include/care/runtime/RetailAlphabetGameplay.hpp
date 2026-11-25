#pragma once
#include <care/runtime/RetailAlphabetScene.hpp>
#include <care/runtime/RetailColorMovement.hpp>

namespace care::runtime::startup {
// 0191DE..01921B and 0192xx: choose first 03F8/03F9 contact from
// the original F559/F596 enumeration. Group 31 has duplicate rectangles
// with tag zero; those are legitimate non-target sprites in this scene.
struct AlphabetContact {bool ok{};Word type{};std::array<Word,2> key{};bool any{};};
inline AlphabetContact alphabet_contact(std::span<Word> r,Word sprite) noexcept {
    shape::PairedSpriteKernels k(r,true,true);
    const auto begin=shape::collision_begin_00F559(r,sprite,k);if(!begin)return {};
    if(!*begin)return {true};
    for(unsigned i=0;i<101;++i){const auto next=shape::collision_next_00F596(r,k);if(!next)return {};
        if(!*next)return {true,0,{},true};const auto p=*next;
        if(r[p+3]==0x3f8||r[p+3]==0x3f9)return {true,r[p+3],{r[p+1],r[p+2]},true};
    }
    return {};
}
// 019202: original 2004 directed at the touched sprite's owner;
// payload identifies the active player receiver, not a synthetic score.
template<class Services>
std::optional<bool> alphabet_post_contact(std::span<Word> r,std::span<Word> o,Services& svc) noexcept {
    if(!near_room(r,0x21fd)||o.size()!=16||o[0]>1||(o[0]&&!(r[0x21fd]&2)))return {};
    const unsigned a=0x1c+5*o[0];const auto c=alphabet_contact(r,r[a+2]);if(!c.ok)return {};
    if(!c.type)return false;
    if(!svc.post({0x2004,c.key[0],c.key[1],r[a],r[a+1],0,0}))return {};
    r[a+4]=8;return true;
}
// 0290DC: matching letter accepts the first lane's letter (including
// distractors), then subsequent lanes must continue that exact sequence.
// Both outcomes start the cartridge's actual contact animation and post
// the original 2029 event; the receiver's own handler changes its score.
template<class Services>
bool alphabet_child_contact(std::span<Word> r,std::span<const Word> o,
 Word player_lo,Word player_hi,Services& svc) noexcept {
    if(!near_room(r,0x3d2d)||o.size()!=2||o[0]>=6||o[1]<1||o[1]>4||!(player_lo||player_hi))return false;
    const unsigned lane=o[1]-1,a=alphabet::lane_slot(o[1],o[0]);const Word letter=r[a+3];
    const bool valid=shape::signed_word(letter)>=0&&(letter&255)<26&&(letter>>8)<=1;
    const bool correct=valid&&(lane==0||letter==Word(r[0x87]+lane));
    if(correct){if(!lane)r[0x87]=letter;
        Word cue{};
        if(r[0x21fd]&2){constexpr Word cues[]{0x2133,0x2132,0x2131,0x2134};cue=cues[lane];}
        else {const unsigned value=(r[0x87]&255)+lane;const bool parity=shape::counter_parity(r);
            if(value==25){const bool region=(r[0x3d0b]&15)==14;cue=Word((parity?0x20a9:0x20df)+region);}
            else cue=Word((parity?0x2090:0x20c6)+value);
        }
        if(!svc.effect(cue,0x7f,0x2f,0x8002))return false;
    }
    if(!svc.post({0x2029,player_lo,player_hi,Word(correct?2:6),0,Word(correct?lane:0),0}))return false;
    if(!svc.stop(r[a+2])||!svc.start(r[a+2],correct?6:0x30,0))return false;
    r[a+3]=0xfffe;return true;
}
// 029310: the far-side goal object's handler owns completion voice and
// reports state 1 to the player; it does not increment the display itself.
template<class Services>
bool alphabet_goal_contact(std::span<const Word> r,Word player_lo,Word player_hi,Services& svc) noexcept {
    if(r.size()<=0x3d2d||!(player_lo||player_hi))return false;
    const Word cue=Word(((r[0x21fd]&2)?0x2137:0x212f)-shape::counter_parity(r));
    return svc.effect(cue,0x7f,0x2f,0x8002)&&svc.post({0x2029,player_lo,player_hi,1,0,0,0});
}
// 019443: three original feedback paths. The return arc uses the same
// 028411 motion record as Color Champion; gravity is the explicit host
// compatibility input until the hardware setter is fully reconstructed.
template<class Services>
bool alphabet_player_contact(std::span<Word> r,std::span<Word> o,Word result,Word context,Word lane,Services& svc,Word gravity=2) noexcept {
    if(!near_room(r,0x3d2d)||o.size()!=16||o[0]>1||(o[0]&&!(r[0x21fd]&2))||context)return false;
    const unsigned p=o[0],a=0x1c+5*p;const Word sprite=r[a+2];Word animation{};
    if(result==1){if(!svc.post({0x200b,r[8],r[9],Word(p),0,0,0}))return false;r[a+4]=1;animation=p?5:0;}
    else if(result==2){if(lane>=4)return false;r[a+4]=2;r[a+3]=lane;animation=p?0x10:0x19;
        if(!svc.effect(shape::counter_parity(r)?0xc00c:0xc00d,0x46,0x3f,1))return false;}
    else if(result==6){
        if(!shape::owned_sprite(r,sprite))return false;
        const unsigned z=shape::sprite_record(sprite);const int home=!(r[0x21fd]&2)?156:p?180:102;
        // Raw 019506..019511 passes (-16, home, 0) after current x/y.
        if(!color_jump_begin_028411(o.subspan(3,11),shape::signed_word(r[z+5]),shape::signed_word(r[z+6]),-16,home,gravity))return false;
        r[a+4]=6;animation=p?6:1;
        if(!svc.post({0x2029,r[8],r[9],7,0,0,0})||
           !svc.effect((r[0x21fd]&2)?0x2140:0x2130,0x7f,0x2f,0x8002)||
           !svc.effect(shape::counter_parity(r)?0xc012:0xc000,0x46,0x3f,1))return false;
    }else return false;
    if((o[2]&&!svc.stop(sprite))||!svc.start(sprite,animation,0))return false;
    o[2]=1;return true;
}
// 019194: advance the current animation, route original contact events,
// handle missed launches and return arc, then evaluate rating only when
// both players have consumed their launch quotas and are idle.
template<class Services>
bool alphabet_player_tick(std::span<Word> r,std::span<Word> o,Services& svc) noexcept {
    if(!near_room(r,0x21fd)||o.size()!=16||o[0]>1||(o[0]&&!(r[0x21fd]&2)))return false;
    const unsigned p=o[0],a=0x1c+5*p;const Word sprite=r[a+2];auto& state=r[a+4];
    if(!o[2]||state==8)return true;if(o[15]){++o[15];return true;}
    if(!shape::owned_sprite(r,sprite))return false;
    std::copy_n(r.begin()+0xdd6,4,r.begin()+0x140e);
    const unsigned z=shape::sprite_record(sprite);const Word x=r[z+5],y=r[z+6];
    const auto touch=[&](const AlphabetContact& c){
        if(!svc.post({0x2004,c.key[0],c.key[1],r[a],r[a+1],0,0}))return false;
        state=8;return true;};
    bool reset=false;
    if(state==4){const auto c=alphabet_contact(r,sprite);if(!c.ok)return false;
        if(c.type){if(!touch(c))return false;}
        else if(!c.any&&y>r[0x1411]){
            if(!svc.post({0x2029,r[a],r[a+1],6,0,0,0}))return false;state=8;return true;}
    }else if(state==6){const auto delta=color_jump_step_0284BB(o.subspan(3,11));if(!delta.ok)return false;
        if(!delta.done&&x>r[0x140e]){if(!svc.position(sprite,Word(x+delta.x),Word(y+delta.y)))return false;}
        else reset=true;
    }
    if(!reset){const auto next=svc.advance(sprite,0xc01d);if(!next)return false;if(*next)return true;
        if(state==3){const auto c=alphabet_contact(r,sprite);if(!c.ok)return false;
            if(c.type){if(!touch(c)||!svc.stop(sprite))return false;o[2]=0;return true;}
            state=4;return svc.stop(sprite)&&svc.start(sprite,p?8:2,0);
        }
        if(state!=1){if(!svc.stop(sprite))return false;o[2]=0;return true;}
    }
    if(!svc.set_frame(sprite,0x1b,0)||!svc.transfer(sprite)||!svc.stop(sprite)||!svc.start(sprite,0x1b,0))return false;
    state=0;r[a+3]=0xffff;
    if(r[0x88+p]||r[0x89-p]||r[0x20+5*(1-p)])return true;
    return svc.rating(alphabet::rating_01942B(r[0x21fd]&1,r[0x21fd]&2,r[0x8a],r[0x8b]),1000);
}
// 0290AE: terminal letter animation returns to the original obstacle
// frame. The lane retains ownership and later recycles the slot.
template<class Services>
bool alphabet_child_tick(std::span<Word> r,std::span<const Word> o,Services& svc) noexcept {
    if(!near_room(r,0x21fd)||o.size()!=2||o[0]>=6||o[1]<1||o[1]>4)return false;
    const Word sprite=r[alphabet::lane_slot(o[1],o[0])+2];
    const auto next=svc.advance(sprite);if(!next)return false;
    return *next||(svc.stop(sprite)&&svc.set_frame(sprite,0x29,0)&&svc.transfer(sprite));
}
// 01A96E: move existing lane and attached players, recycle offscreen
// children, propagate the letter-run change, then advance the parent frame.
// The camera rectangle and all sprite positions come from the live bus.
template<class Services>
bool alphabet_lane_tick(std::span<Word> r,std::span<Word> o,Services& svc) noexcept {
    if(!near_room(r,0x3d2d)||o.size()!=9||o[3]<1||o[3]>4||(o[4]!=1&&o[4]!=0xffff)||!shape::owned_sprite(r,o[0]))return false;
    if(o[8]){++o[8];return true;}
    const unsigned lane=o[3]-1;const bool down=o[4]==1;const Word d=o[4];
    std::copy_n(r.begin()+0xdd6,4,r.begin()+0x140e);
    const Word top=r[0x140f],bottom=r[0x1411];
    if(top<16||bottom<top||bottom>0xff00)return false;
    const auto xy=[&](Word sprite){const unsigned z=shape::sprite_record(sprite);return std::array<Word,2>{r[z+5],r[z+6]};};
    const auto move=[&](Word sprite){if(!shape::owned_sprite(r,sprite))return false;const auto a=xy(sprite);return svc.position(sprite,a[0],Word(a[1]+d))&&svc.transfer(sprite);};
    const auto parent=xy(o[0]);const Word candidate=Word(parent[1]+d);
    for(unsigned p=0;p<2;++p)if(r[0x1f+5*p]==lane&&!move(r[0x1e + 5*p]))return false;
    const Word b=down?(shape::signed_word(Word(candidate-o[2]))>47?o[2]:candidate):
        (shape::signed_word(Word(o[2]-candidate))<48?candidate:o[2]);
    for(unsigned i=0;i<6;++i){const unsigned q=alphabet::lane_slot(o[3],i);if(r[q+3]==0xffff)continue;
        const Word sprite=r[q+2];if(!shape::owned_sprite(r,sprite))return false;const Word y=xy(sprite)[1];
        if(down&&y>Word(bottom+16)){if(!svc.position(sprite,0,0xff80)||!svc.transfer(sprite))return false;r[q+3]=0xffff;}
        else if(!down&&y<=Word(top-16))r[q+3]=0xffff;
        else if(!move(sprite))return false;
    }
    if(o[7]==2){const Word old=o[5];o[5]=Word(old+d);
        if((down&&o[5]>120&&old<=120)||(!down&&o[5]<=221&&old>221)){
            const unsigned next=(lane+1)&3;
            if(!svc.post({0x2032,r[0xa+2*next],r[0xb+2*next],0,0,0,0}))return false;
            o[7]=0;if(lane==0)r[0x86]=o[6];
        }
    }
    if(down){if(Word(b-1)<=top&&b>top&&!alphabet_spawn(r,o,parent[0],Word(b-16),svc))return false;}
    else if(Word(b+256)<bottom&&Word(b+257)>=bottom&&!alphabet_spawn(r,o,parent[0],Word(b+272),svc))return false;
    if(!svc.position(o[0],parent[0],b))return false;
    const auto active=svc.advance(o[0]);if(!active||(!*active&&!svc.stop(o[0])))return false;
    for(unsigned p=0;p<2;++p){const unsigned a=0x1c+5*p;
        if(r[a+3]!=lane||r[a+4]!=2)continue;
        const Word y=xy(r[a+2])[1]; // raw 01ABBF JAE: equality stays attached
        if(y<Word(top+16)||y>bottom){if(!svc.post({0x2029,r[a],r[a+1],6,0,0,0}))return false;r[a+4]=8;}
    }
    return true;
}
} // namespace care::runtime::startup
