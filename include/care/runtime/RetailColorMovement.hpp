#pragma once
#include <care/runtime/RetailColorStartup.hpp>
#include <care/runtime/RetailOpeningTransition.hpp>

namespace care::runtime::startup {
// 028411/028373: original eleven-word motion record. The gravity input
// is explicit until the original 02851A setter's caller is established.
inline bool color_jump_begin_028411(std::span<Word> j,int x,int y,int tx,int ty,Word gravity) noexcept {
    if(j.size()!=11||!gravity||gravity>64||x< -512||x>512||tx< -512||tx>512||y< -512||y>512||ty< -512||ty>512)return false;
    const int height=std::max(0,y-ty);int v=1;
    while(v*v<2*gravity*height)++v;
    int py=y,dy=-v;unsigned n=0;
    do{py+=dy;dy+=gravity;++n;}while((py<ty||dy<0)&&n<255);
    if(py<ty||dy<0)return false;
    j[0]=0x100;j[1]=static_cast<Word>(n<<8);j[2]=j[3]=0;j[4]=static_cast<Word>(-v);j[5]=gravity;
    j[6]=static_cast<Word>(tx);j[7]=static_cast<Word>(ty);j[8]=static_cast<Word>(x);j[9]=static_cast<Word>(y);j[10]=static_cast<Word>(tx-x);return true;
}
struct JumpDelta {bool ok{},done{};int x{},y{};};
inline JumpDelta color_jump_step_0284BB(std::span<Word> j) noexcept {
    if(j.size()!=11)return {};
    if(j[0]==0x101)return {true,true,0,0};
    const unsigned n=j[1]>>8,t=(j[1]&255)+1;
    if(j[0]!=0x100||!n||t>n||!j[5])return {};
    j[1]=static_cast<Word>((n<<8)|t);
    auto sw=[](Word w){return static_cast<int>(static_cast<std::int16_t>(w));};
    int dx,dy;
    if(t<n){const int fraction=sw(j[10])*int(t)/int(n);dx=fraction-sw(j[2]);j[2]=static_cast<Word>(fraction);dy=sw(j[4]);j[4]=static_cast<Word>(dy+j[5]);j[8]=static_cast<Word>(j[8]+dx);j[9]=static_cast<Word>(j[9]+dy);}
    else{dx=sw(static_cast<Word>(j[6]-j[8]));dy=sw(static_cast<Word>(j[7]-j[9]));j[8]=j[6];j[9]=j[7];j[2]=static_cast<Word>(dx);j[0]=0x101;}
    return {true,false,dx,dy};
}
// 014FE7: reserve the destination before taking off, including wraps.
inline std::optional<bool> color_try_move_014FE7(std::span<Word> r,std::span<Word> o,Word gravity) noexcept {
    if(r.size()<0x1000||o.size()!=26||o[11]>=100||o[7]>3||!gravity||gravity>64)return {};
    menu_native::ColorPosition p{static_cast<std::int16_t>(o[5]),o[6]};
    const int old_row=p.row;const Word dir=std::array<Word,4>{1,0x20,2,0x10}[o[7]];
    // Plan without mutating live occupancy until the motion record is valid.
    std::array<Word,0x35> board{};std::copy_n(r.begin(),board.size(),board.begin());
    const auto move=menu_native::color_move_014FE7(board,p,dir);if(!move.valid)return {};if(!move.moved)return false;
    const unsigned s=0x655+16u*o[11];int x=static_cast<std::int16_t>(r[s+5]),y=static_cast<std::int16_t>(r[s+6]);
    if(move.wrapped){if(dir==1)x+=256;else if(dir==2)x-=256;else if(dir==0x20)y-=120;else y+=old_row==-1?160:120;}
    if(!color_jump_begin_028411(o.subspan(15,11),x,y,x+move.dx,y+move.dy,gravity))return {};
    std::copy_n(board.begin()+0x27,12,r.begin()+0x27);
    o[5]=static_cast<Word>(p.row);o[6]=static_cast<Word>(p.col);r[s+5]=static_cast<Word>(x);r[s+6]=static_cast<Word>(y);return true;
}
// 015115: raw B964 jump table, including the states omitted by Ghidra.
template<class RouterLike>
inline bool color_player_animation_015115(RouterLike& router,std::span<Word> r,std::span<Word> o) noexcept {
    if(o.size()!=26||o[4]>3||o[11]>=100||o[0]<0x17||o[0]>0x1D||o[7]>3)return false;
    const unsigned player=o[4];const bool two=r[0x21FD]&2;
    Word animation=std::array<Word,4>{0x20,0xD,3,Word(two?0x14:8)}[player];
    const bool parity=(r[0x3D2C]+r[0x3D2D])&1;
    auto sound=[&](Word id,bool direct){const std::array<Word,4> args{id,Word(direct?0x46:0x7F),Word(direct?0x3F:0x4F),Word(direct?1:0x8001)};return router.invoke_value({0x0258EA,args}).has_value();};
    if(o[0]==0x18){if(player==0)animation=std::array<Word,4>{0x1B,0x1A,0x1C,0x22}[o[7]];else if(player==3)animation=std::array<Word,4>{0x10,0x16,0x17,0x18}[o[7]];}
    else if(o[0]==0x19){animation=std::array<Word,4>{0x1D,0xA,0,Word(two?0x11:5)}[player];if((player==0||(player==3&&two))&&!sound(parity?0xC00B:0xC001,true))return false;}
    else if(o[0]==0x1C){o[3]=0;animation=std::array<Word,4>{0x21,0xE,4,Word(two?0x15:9)}[player];if(player==0&&!two&&!sound(parity?0x212E:0x212F,false))return false;}
    else if(o[0]==0x1D){const bool right=o[7]==2;animation=std::array<Word,4>{Word(right?0x1F:0x1E),Word(right?0xC:0xB),Word(right?2:1),Word(two?(right?0x13:0x12):(right?7:6))}[player];if((player==0||(player==3&&two))&&!sound(0xC016,true))return false;}
    const unsigned s=0x655+16u*o[11];
    if(!o[1]){if(r[s+11]!=0xFFFF){const std::array<Word,3> cancel{o[12],o[13],r[s+11]};if(!router.invoke({0x026E30,cancel}))return false;}if(!remove_opening_events(r,0x1BA4,o[12],o[13],0x103))return false;}
    o[1]=0;r[s+9]=r[s+10]=r[s+11]=0xFFFF;
    if(!sprite_animation_00EF45(r,o[11],animation,0))return false;
    return start_opening_animation_00F23F(router,r,o[11],animation);
}
template<class RouterLike>
inline bool color_npc_01530E(RouterLike& router,std::span<Word> r,std::span<Word> o,Word gravity) noexcept {
    if(o[14]||o[0]==0x1D)return true;
    if(o[5]<3&&o[6]<4&&r[0x1B+4*o[5]+o[6]]==r[8]){
        const std::array<Word,3> cancel{o[12],o[13],o[9]};if(!router.invoke({0x026E30,cancel}))return false;o[9]=0xFFFF;return true;
    }
    ++o[8];const Word opposite=static_cast<Word>((o[7]+2)%4);
    menu_native::RandomPermutation rng{};rng.seed=r[0x2308];if(!rng.init(4))return false;
    for(unsigned i=0;i<4;++i){const auto direction=rng.next();if(!direction)return false;o[7]=*direction;if(*direction==opposite)continue;
        const auto moved=color_try_move_014FE7(r,o,gravity);if(!moved)return false;if(*moved){r[0x2308]=rng.seed;o[0]=0x1D;return color_player_animation_015115(router,r,o);}}
    r[0x2308]=rng.seed;return true;
}
// 015612: original multiplayer success/failure voice tables. The score
// mask belongs to the round, not the current animation state.
template<class RouterLike>
inline bool color_round_voice_015612(RouterLike& router,std::span<Word> r,unsigned player) noexcept {
    if(player>1)return false;
    const Word sum=static_cast<Word>(r[0x3D2C]+r[0x3D2D]);
    constexpr std::array<std::array<Word,5>,2> good{{{0x214B,0x214C,0x214D,0x2150,0x2151},{0x2153,0x2154,0x2155,0x2158,0x2159}}};
    constexpr std::array<std::array<Word,2>,2> bad{{{0x214F,0x2152},{0x2157,0x215A}}};
    const Word cue=(r[0x46]&(player?0x10:1))?good[player][sum%5]:bad[player][sum&1];
    const std::array<Word,4> args{cue,0x7F,0x3F,0x8002};
    return router.invoke_value({0x0258EA,args}).has_value();
}
// 0153B7 jump-table cases 3 (score), 5 (return slide), 6 (offboard
// reposition). These are event-driven, not host score-on-landing rules.
template<class RouterLike>
inline bool color_round_player_event(RouterLike& router,std::span<Word> r,std::span<Word> o,Word command,Word gravity) noexcept {
    if(o.size()!=26||o[4]>3||o[11]>=100)return false;
    const unsigned p=o[4],s=0x655+16u*o[11];
    const int home=p<2?(int(p)-1)*64:int(p)*64+256;
    if(command==5){o[8]=0;o[0]=0x1A;return color_player_animation_015115(router,r,o);}
    if(command==6){r[s+5]=static_cast<Word>(home);r[s+6]=80;o[0]=0x1B;return color_player_animation_015115(router,r,o);}
    if(command!=3)return false;
    const bool correct=o[5]<3&&o[6]<4&&r[0x1B+4*o[5]+o[6]]==r[8];
    const bool two=r[0x21FD]&2;
    if(correct){
        if(o[0]==0x1D)o[3]=1;
        else{o[0]=0x1C;if(!color_player_animation_015115(router,r,o))return false;}
        if(r[0x42]>=4)return false;const unsigned n=r[0x42]++;
        r[0x3E + n]=o[11];r[0x36+2*n]=o[12];r[0x37+2*n]=o[13];
        if(p==0){++r[0x43];if(two)r[0x46]|=1;}else if(p==3){++r[0x44];if(two)r[0x46]|=0x10;}
    }
    if(two&&p==0){
        if(!color_round_voice_015612(router,r,0))return false;
        const std::array<Word,4> timer{o[12],o[13],0xBB8,0};const auto slot=router.invoke_value({0x026D55,timer});
        if(!slot||*slot>=50)return false;o[10]=static_cast<Word>(*slot);
    }
    if(correct)return true;
    if(!two&&o[5]!=0xFFFF){const std::array<Word,4> cue{0x2130,0x7F,0x3F,0x8001};if(!router.invoke_value({0x0258EA,cue}))return false;}
    if(!color_jump_begin_028411(o.subspan(15,11),static_cast<std::int16_t>(r[s+5]),static_cast<std::int16_t>(r[s+6]),home,80,gravity))return false;
    o[0]=0x19;return color_player_animation_015115(router,r,o);
}
template<class RouterLike>
inline bool color_player_tick_014E43(RouterLike& router,std::span<Word> r,std::span<Word> o) noexcept {
    if(o[14]){++o[14];return true;}
    if(o[1]){if(o[0]==0x1D)o[0]=0x17;return color_player_animation_015115(router,r,o);}
    if(o[11]>=100)return false;const unsigned s=0x655+16u*o[11];
    if(o[0]==0x19||o[0]==0x1D){const auto delta=color_jump_step_0284BB(o.subspan(15,11));if(!delta.ok)return false;
        if(delta.done){if(o[0]==0x19)o[0]=0x1B;else {if(o[7]==0||o[7]==2)r[s+6]+=6;o[0]=o[3]?0x1C:0x17;}return color_player_animation_015115(router,r,o);}
        r[s+5]=static_cast<Word>(r[s+5]+delta.x);r[s+6]=static_cast<Word>(r[s+6]+delta.y);
    }else if(o[0]==0x1A){if(o[8]>19){o[5]=0xFFFF;o[6]=o[4];o[0]=0x17;return color_player_animation_015115(router,r,o);}++o[8];r[s+5]=static_cast<Word>(r[s+5]+(o[4]<2?8:-8));}
    Word active=1;if(!advance_opening_animation_00F330(router,r,o[11],active))return false;o[1]=!active;return true;
}
// 015557/015588: pause counts pending sprite ticks and restores only the
// two actual controller roles. The original resume advances a frame without
// taking another movement step, or restarts an already-terminal animation.
template<class RouterLike>
inline bool color_player_modal(RouterLike& router,std::span<Word> r,std::span<Word> o,bool resume) noexcept {
    if(o.size()!=26||o[4]>3||o[11]>=100)return false;
    const bool human=o[4]==0||(o[4]==3&&(r[0x21FD]&2));
    if(human){const std::array<Word,4> input{Word(resume?o[12]:0),Word(resume?o[13]:0),Word(resume?(o[4]?0xB97A:0xB97C):0),0};
        if(!router.invoke({o[4]?0x0242F1u:0x0242AEu,input}))return false;}
    if(!resume){o[14]=1;return true;}
    const Word pending=o[14];o[14]=0;
    if(pending==1)return true;
    if(!o[1]){Word active=1;if(!advance_opening_animation_00F330(router,r,o[11],active))return false;o[1]=!active;return true;}
    const unsigned p=0x655+16u*o[11];
    const std::array<Word,3> cancel{o[12],o[13],r[p+11]};
    if(!router.invoke({0x026E30,cancel})||!remove_opening_events(r,0x1BA4,o[12],o[13],0x103))return false;
    r[p+9]=r[p+10]=r[p+11]=0xFFFF;
    if(o[0]==0x1D)o[0]=0x17;
    return color_player_animation_015115(router,r,o);
}
// 0184E5/018643: the original stores remaining time for six one-shot
// round timers, clamping values <= 99 to 200. The recurring reveal timer
// (word 4) is deliberately left scheduled, with 017F5A ignoring paused ticks.
template<class RouterLike>
inline bool color_round_modal(RouterLike& router,std::span<Word> o,bool resume) noexcept {
    if(o.size()!=19)return false;
    constexpr std::array<unsigned,6> slots{0,1,2,3,5,6};
    o[18]=resume?0:1;
    for(unsigned i=0;i<slots.size();++i){auto& slot=o[slots[i]];auto& duration=o[7+i];
        if(resume){if(!duration)continue;const std::array<Word,4> args{o[16],o[17],duration,0};
            const auto result=router.invoke_value({0x026D55,args});if(!result||*result>=50)return false;slot=Word(*result);}
        else {if(slot==0xFFFF){duration=0;continue;}
            const std::array<Word,3> args{o[16],o[17],slot};const auto remaining=router.invoke_value({0x026DF6,args});
            if(!remaining||*remaining>0xFFFF)return false;duration=Word(*remaining<=99?200:*remaining);
            if(!router.invoke({0x026E30,args}))return false;slot=0xFFFF;}
    }
    return true;
}
} // namespace care::runtime::startup
