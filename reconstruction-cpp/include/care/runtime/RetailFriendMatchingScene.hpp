#pragma once
#include <care/activities/FriendMatchingRuntime.hpp>
#include <care/runtime/RetailShapeSorterScene.hpp>

namespace care::runtime::startup {
namespace friend_matching=care::activities::friend_native;
// 026361: the stationary pair icons and the icon attached to a falling
// parent use different animations of the same original sprite group.
template<class Services>
bool friend_construct_icon(std::span<Word> r,std::span<Word> o,Word lo,Word hi,Word id,Word arg,Services& svc) noexcept {
    const Word type=arg&255,index=arg>>8;
    if(!near_room(r,0x49,2)||o.size()!=8||!(lo||hi)||id>61||
       (type==1?index>=6:type!=2||index!=0))return false;
    if(type==2&&!(r[0x49]||r[0x4a]))return false;
    o[6]=lo;o[7]=hi;o[4]=0;o[2]=id;o[1]=type;o[3]=0;
    auto s=svc.create(0x26,lo,hi,r[0x2e],r[0x2f]);if(!s)return false;o[5]=*s;
    if(type==1){r[0x18+2*index]=lo;r[0x19+2*index]=hi;}
    else if(!svc.post({0x200e,r[0x49],r[0x4a],lo,hi,*s,0}))return false;
    o[0]=1;
    return svc.set_frame(*s,type==1?0:3,id)&&svc.transfer(*s);
}
// 02B5FA: original shared pointer; this admission is Friend's mode only.
template<class Services>
bool friend_construct_pointer(std::span<Word> r,std::span<Word> o,Word lo,Word hi,Services& svc) noexcept {
    if(!near_room(r,0x21fe)||r[0x21fe]!=0xa||o.size()!=3||!(lo||hi))return false;
    o[1]=lo;o[2]=hi;auto s=svc.create(0x50,lo,hi,0,0x5d);if(!s)return false;o[0]=*s;
    return svc.set_frame(*s,1,0)&&svc.transfer(*s);
}
// 02A732: feedback actor created by 0218C2 at (-132,-78).
template<class Services>
bool friend_construct_actor(std::span<Word> r,std::span<Word> o,Word lo,Word hi,Services& svc) noexcept {
    if(!near_room(r,0x48)||o.size()!=5||!(lo||hi))return false;
    o[2]=0xffff;o[1]=1;o[3]=r[0x47]=lo;o[4]=r[0x48]=hi;
    auto s=svc.create(0xb,lo,hi,r[0x2e],r[0x2f]);if(!s)return false;o[2]=*s;o[0]=0;
    return svc.set_frame(*s,0xb,0)&&svc.start(*s,0xb,0)&&svc.transfer(*s);
}
// 01F738/025279: the same ROM velocity pair initializes both axes of
// stored state (current and original), chosen by hardware-counter parity.
inline bool friend_velocity(std::span<const Word> r,std::span<Word> o,unsigned p) noexcept {
    if(r.size()<=0x2d466||o.size()<p+4)return false;
    const unsigned t=0x2d463+2*shape::counter_parity(r);
    o[p]=o[p+2]=r[t];o[p+1]=o[p+3]=r[t+1];return true;
}
// 025020: bonus object.
template<class Services>
bool friend_construct_bonus(std::span<Word> r,std::span<Word> o,Word lo,Word hi,Services& svc) noexcept {
    if(o.size()!=10||!(lo||hi)||r.size()<=0x2d466)return false;
    o[7]=lo;o[8]=hi;o[1]=1;o[9]=0;
    auto s=svc.create(0x14,lo,hi,r[0x2e],r[0x2f]);if(!s)return false;o[6]=*s;o[0]=0;
    return friend_velocity(r,o,2)&&svc.start(*s,2,0)&&svc.transfer(*s);
}
// 01F896: exact non-type-1 animation selection and restart ordering.
// Type 1 uses an unresolved 017518 table-pointer ABI and is not admitted.
template<class Services>
bool friend_falling_animation_01F896(std::span<const Word> r,std::span<Word> o,Services& svc) noexcept {
    if(o.size()!=16||o[8]>=100)return false;
    Word animation{};
    switch(o[0]){
    case 2:
        if(!svc.effect(0xc00b,0x46,0x3f,1))return false;
        break;
    case 3:animation=2;break;
    case 4:
        if(!near_room(r,0x2a)||(r[0x2a]!=9&&r[0x2a]!=15)||r[0x28]>r[0x2a])return false;
        animation=o[11]==r[8+r[0x28]]?1:o[1]==1?0x13:0x14;
        break;
    default:return false;
    }
    if(o[3]==0){if(!svc.stop(o[8]))return false;}
    else o[3]=0;
    return svc.start(o[8],animation,0);
}
// 01F4CF: ordinary falling parent and the original non-falling type
// 2/3 constructor branches. Type 1 alone creates an attached child.
template<class Services,class Factory>
bool friend_construct_falling(std::span<Word> r,std::span<Word> o,Word lo,Word hi,Word id,Word arg,Services& svc,Factory&& child) noexcept {
    const Word type=arg&15;
    if(r.size()<=0x2d466||o.size()!=16||!(lo||hi)||
       (type!=1&&type!=2&&type!=3)||(type==1&&id>61))return false;
    o[9]=lo;o[10]=hi;o[0]=type;o[1]=Word((arg&0x60)>>5);o[15]=0;
    auto s=svc.create(0x28,lo,hi,r[0x2e],r[0x2f]);if(!s)return false;o[8]=*s;
    if(type!=1){
        for(unsigned i:{2u,11u,12u,13u,14u})o[i]=0xffff;
        if(!svc.set_frame(*s,3,0))return false;
        o[3]=1;
        return friend_falling_animation_01F896(r,o,svc)&&svc.transfer(*s);
    }
    ++r[0x2b];o[2]=Word((arg&0x300)>>8);r[0x24+o[2]]=*s;o[11]=id;
    if(arg&0x10)o[4]=0xffff;else if(!friend_velocity(r,o,4))return false;
    o[3]=1;if(!svc.set_frame(*s,3,0)||!svc.transfer(*s))return false;
    r[0x49]=lo;r[0x4a]=hi;
    return child(id,Word(2));
}
} // namespace care::runtime::startup
