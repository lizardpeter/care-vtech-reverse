#pragma once
#include <care/runtime/RetailSceneChildStartup.hpp>
#include <care/runtime/RetailRootStartup.hpp>

namespace care::runtime::startup {
// 026EE0: one original scheduler quantum. Normal timers decrement on
// each quantum, animation timers only when video counter 1408 changes.
// IRQ queues use the original seven-word ring layout and drop on full.
inline bool opening_scheduler_026EE0(std::span<Word> r) noexcept {
    if(!near_room(r,0x3D21)||!near_room(r,0x200D))return false;
    for(unsigned q:{0x1A43u,0x1BA4u})if(r[q]>50||r[q+1]>=50||r[q+2]>=50||
       (r[q+1]+r[q])%50!=r[q+2])return false;
    r[0x1F11]=static_cast<Word>(r[0x1F11]+4);
    const bool video=r[0x200D]!=r[0x1408];
    if(video)r[0x200D]=r[0x1408];
    for(unsigned i=0;i<50;++i){
        const unsigned p=0x1F13+5*i;
        if(!(r[p]||r[p+1]))continue;
        const bool normal=r[p+4]==0xFFFF;
        if(!normal&&!video)continue;
        if(--r[p+3])continue;
        const unsigned q=normal?0x1A43:0x1BA4;
        const std::array<Word,7> f{Word(normal?1:0x103),r[p],r[p+1],Word(normal?i:r[p+4]),0,0,0};
        if(r[q]<50){
            r[0x3D21]&=0xFFFD;
            std::copy(f.begin(),f.end(),r.begin()+q+3+7u*r[q+2]);
            r[q+2]=static_cast<Word>((r[q+2]+1)%50);++r[q];r[0x3D21]|=2;
        }
        if(normal&&r[p+2])r[p+3]=r[p+2];
        else r[p]=r[p+1]=0;
    }
    return true;
}
// 00F23F: raw F302..F30D schedules the first animation update with delay 1,
// not the initial frame duration. The original caller then sets its active bit.
template<class RouterLike>
inline bool start_opening_animation_00F23F(RouterLike& router,std::span<Word> r,
        Word index,Word animation) noexcept {
    if(index>=100||!near_room(r,0x3D21)||r[0x1F12]>=50)return false;
    const unsigned p=0x655+16u*index,q=0x1F13+5u*r[0x1F12];
    if(r[p+7]!=animation||r[q]||r[q+1])return false;
    const std::array<Word,4> args{r[p+2],r[p+3],1,animation};
    const auto slot=router.invoke_value({0x026E69,args});
    if(!slot||*slot>=50)return false;
    r[p+11]=static_cast<Word>(*slot);r[p+9]=animation;r[p+10]=0;r[p+4]|=0x400;
    return true;
}
// 00F330 and 00F525: opening group's same-sequence, silent frames only.
// Other sound/event/position-mode branches stop before mutation.
template<class RouterLike>
inline bool advance_opening_animation_00F330(RouterLike& router,std::span<Word> r,
        Word index,Word& active) noexcept {
    using namespace menu_native;
    if(index>=100||!near_room(r,0x3D21)||r[0x1F12]>=50)return false;
    const unsigned p=0x655+16u*index;
    if(!active)return true;
    if(r[p+9]==0xFFFF||r[p+10]==0xFFFF){r[p+11]=0xFFFF;active=0;return true;}
    const auto seq=far(r[p+12],r[p+13]);
    const Word frame=r[p+10],animation=r[p+9];
    if(!seq||!room(r,*seq,2)||animation!=r[p+7]||frame>=r[*seq+1]||!room(r,*seq+2u+frame))return false;
    const auto h=*seq+r[*seq+2u+frame];
    if(!room(r,h,11)||!r[h]||r[h+3]!=0xFFFF||r[h+6]!=0xFFFF||(r[p+4]&0x8000)||
       (r[h+5]!=0xFFFF&&r[h+5]>=r[*seq+1]))return false;
    const unsigned q=0x1F13+5u*r[0x1F12];if(r[q]||r[q+1])return false;
    r[p+8]=frame;r[p+14]=r[0xD9B]=static_cast<Word>(h>>16);r[p+15]=r[0xD9C]=static_cast<Word>(h);
    if(r[p+4]&0x400)r[p+4]&=0xFBFF;
    else {r[p+5]=static_cast<Word>(r[p+5]+r[h+1]);r[p+6]=static_cast<Word>(r[p+6]+r[h+2]);}
    if(!transfer_sprite_00DE9C(r,index))return false;
    const std::array<Word,4> args{r[p+2],r[p+3],r[h],animation};
    const auto slot=router.invoke_value({0x026E69,args});
    if(!slot||*slot>=50)return false;
    r[p+11]=static_cast<Word>(*slot);
    if(r[h+5]!=0xFFFF){r[p+10]=r[h+5];return true;}
    // 02979A calls 00F525 after a terminal frame. No additional matching
    // 0103 event may be pending in this admitted one-timer-per-owner path.
    const unsigned main=0x1BA4;
    if(r[main]>50||r[main+1]>=50)return false;
    for(unsigned i=0;i<r[main];++i){const unsigned at=main+3+7u*((r[main+1]+i)%50);
        if(r[at]==0x103&&r[at+1]==r[p+2]&&r[at+2]==r[p+3])return false;}
    const std::array<Word,3> cancel{r[p+2],r[p+3],static_cast<Word>(*slot)};
    if(!router.invoke({0x026E30,cancel}))return false;
    r[p+9]=r[p+10]=r[p+11]=0xFFFF;active=0;return true;
}
// 01494E: the opening scene has a fixed camera and no scroll animation.
// Only this fixed-camera path is admitted; other modes require 021550.
inline bool opening_idle_video_01494E(std::span<Word> r) noexcept {
    if(!near_room(r,0x2FFF)||(r[0x21FE]&&!generic_menu_mode(r[0x21FE]))||r[0x201B]!=0xFFFF||
       (r[0x22D4]!=0&&r[0x22D4]!=0xF0))return false;
    if(!r[0x22D4]&&(r[0xDE2]!=r[0x2029]||r[0xDE3]!=r[0x202A]||
       r[0xDEA]!=r[0x2039]||r[0xDEB]!=r[0x203A]))return false;
    if(r[0x22D3]==15||!(r[0x22D5]&1))return true;
    r[0x651]=r[0x21CE]>1&&r[0x21CF]>19?0x815:0;
    if(r[0x651]){r[0x652]=100;r[0x653]=0x6E;r[0x654]=0x3061;}
    r[0x140C]=r[0x1408];
    if(!r[0x2205]){
        r[0x2FFC]=r[0x651];if(r[0x651])std::copy_n(r.begin()+0x652,3,r.begin()+0x2FFD);
        return true;
    }
    if(!r[0x2204])r[0x2205]=6;
    std::copy_n(r.begin()+0x255,0x400,r.begin()+0x2C00);
    if(!r[0x22D4]&&r[0x2049]){r[0x2810]=r[0x2027];r[0x2811]=r[0x2028];}
    if(!r[0x22D4]&&r[0x204A]){r[0x2816]=r[0x2037];r[0x2817]=r[0x2038];}
    r[0x22D5]&=0xFFEE;return true;
}
} // namespace care::runtime::startup
