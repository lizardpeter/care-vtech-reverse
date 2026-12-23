#pragma once
#include <care/activities/NumberMatchingRuntime.hpp>
#include <care/runtime/RetailShapeSorterScene.hpp>

namespace care::runtime::startup {
namespace number=care::activities::number_native;
// 02992C, 02AC75, 02AA6E, 0136C4: original serialized scene construction.
// Uses the live sprite allocator, ROM frame decoding, transfer and timer
// services already shared with Shape Sorter. No activity entry admission yet.
template<class Services>
bool number_construct_record(std::span<Word> r,std::span<Word> o,
    Word descriptor,Word lo,Word hi,std::uint32_t record,Services& svc) noexcept {
    using namespace menu_native;
    if(!near_room(r,0x21fd)||!room(r,record,7)||r[record]!=descriptor||r[record+1]!=0x4643||
       !room(r,descriptor)||o.size()!=r[descriptor]||!(lo||hi))return false;
    const bool two=r[0x21fd]&2,hard=r[0x21fd]&1;
    const Word type=r[record+2];Word x=r[record+3],y=r[record+4];
    auto create=[&](Word group,Word a,Word f){
        const auto i=svc.create(group,lo,hi,x,y);if(!i)return false;
        o[2]=*i;return svc.set_frame(*i,a,f)&&svc.transfer(*i);
    };
    if(descriptor==0xbea2||descriptor==0xbeae){
        if(o.size()!=3)return false;
        const auto c=number::cell_from_record(type,x,y,two);if(!c)return false;
        const unsigned p=number::cell_word(*c);const Word packed=r[p];
        if(packed==0xffff)return false;
        o[0]=lo;o[1]=hi;o[2]=0xffff;
        if(descriptor==0xbea2){const auto f=number::background_frame(r,packed);if(!f||!create(0x41,0,*f))return false;r[p+2]=o[2];}
        else {if(!create(0x42,Word(packed>>8),Word(packed&255)))return false;r[p+3]=o[2];}
        return true;
    }
    if(descriptor==0xbeba){
        if(o.size()!=3||(two?(type!=0x452&&type!=0x455):type!=0x44d))return false;
        const unsigned p=type==0x455?1:0;const Word animation=Word(2*p+hard);
        if(hard)x=Word(x-(type==0x452?10:type==0x455?8:24));
        o[0]=lo;o[1]=hi;o[2]=0xffff;
        if(!create(0x45,animation,0)||!svc.start(o[2],animation,1))return false;
        r[0x6a+p]=o[2];return true;
    }
    if(descriptor==0xb1c1){
        if(o.size()!=22||(type!=0x44b&&(type!=0x457||!two)))return false;
        const unsigned p=type==0x457?1:0;const auto xy=number::position({p,0,0},two);
        if(x!=xy[0]||y!=xy[1])return false;
        std::fill(o.begin(),o.end(),Word{0});o[2]=o[11]=o[12]=o[19]=0xffff;o[4]=Word(p);o[6]=1;
        r[10+2*p]=lo;r[11+2*p]=hi;
        if(!create(0x43,r[0x68+p],0)||!svc.start(o[2],r[0x68+p],0))return false;
        o[3]=1;return true;
    }
    return false;
}
// 0254DE updates the existing twelve sprite records without allocating
// replacements or forcing an early transfer. The slide routine transfers.
template<class Services>
bool number_refresh_0254DE(std::span<Word> r,unsigned p,Services& svc) noexcept {
    if(!near_room(r,0x21fd)||p>1||(p&&!(r[0x21fd]&2)))return false;
    const bool two=r[0x21fd]&2;
    if(r[8]!=(two?3:2)||r[9]!=(two?2:3))return false;
    for(unsigned row=0;row<r[8];++row)for(unsigned col=0;col<r[9];++col){
        const auto a=number::cell_word({p,row,col});const Word packed=r[a];
        const auto f=number::background_frame(r,packed);
        if(!f||!svc.set_frame(r[a+2],0,*f)||!svc.set_frame(r[a+3],Word(packed>>8),Word(packed&255)))return false;
    }
    return true;
}
// Original 0138F7/013A33 redeal slide. Signed 16-bit positions/velocities
// use the game's grid origin, not an invented easing curve.
template<class Services>
bool number_slide_position(std::span<Word> r,unsigned p,Word x,Word y,Services& svc) noexcept {
    if(!near_room(r,0x21fd)||p>1||(p&&!(r[0x21fd]&2)))return false;
    const bool two=r[0x21fd]&2;
    if(r[8]!=(two?3:2)||r[9]!=(two?2:3))return false;
    for(unsigned row=0;row<r[8];++row)for(unsigned col=0;col<r[9];++col){
        const auto a=number::cell_word({p,row,col});
        const Word sx=Word(x+col*(two?72:79)),sy=Word(y+row*(two?64:70));
        for(unsigned k:{2u,3u})if(!svc.position(r[a+k],sx,sy)||!svc.transfer(r[a+k]))return false;
    }
    return true;
}
template<class Services>
bool number_slide_begin_0138F7(std::span<Word> r,std::span<Word> o,Services& svc) noexcept {
    if(!near_room(r,0x3d2d)||o.size()!=22||o[4]>1||o[19]!=0xffff)return false;
    const bool two=r[0x21fd]&2;const unsigned p=o[4];
    if((p&&!two)||r[8]!=(two?3:2)||r[9]!=(two?2:3))return false;
    const auto xy=number::position({p,0,0},two);
    o[13]=xy[0];o[14]=xy[1];o[17]=o[15]=0;o[18]=o[16]=0xffff;
    o[11]=xy[0];o[12]=240;
    if(!number_slide_position(r,p,o[11],o[12],svc))return false;
    if(!svc.effect(shape::counter_parity(r)?0xc008:0xc018,0x46,0x3f,1))return false;
    auto t=svc.timer(r[10+2*p],r[11+2*p],100,1);if(!t)return false;
    o[19]=*t;return true;
}
template<class Services>
std::optional<bool> number_slide_tick_013A33(std::span<Word> r,std::span<Word> o,Word slot,Word context,Services& svc) noexcept {
    if(!near_room(r,0x3d2d)||o.size()!=22||o[4]>1)return {};
    if(context||o[19]==0xffff||slot!=o[19])return false;
    const bool two=r[0x21fd]&2;const unsigned p=o[4];
    if((p&&!two)||r[8]!=(two?3:2)||r[9]!=(two?2:3))return {};
    o[11]=Word(o[11]+o[15]);o[12]=Word(o[12]+o[16]);
    const bool moving=shape::signed_word(o[11])>shape::signed_word(o[13])||shape::signed_word(o[12])>shape::signed_word(o[14]);
    if(moving){if(!number_slide_position(r,p,o[11],o[12],svc))return {};}
    else{
        if(!svc.cancel_timer(r[10+2*p],r[11+2*p],o[19]))return {};
        o[19]=0xffff;o[9]=o[10]=0;o[11]=o[12]=0xffff;
        const Word cue=p?(r[0x1b]==3?0x2146:0x2147):(r[0x1a]==3?0x2143:0x2144);
        if(!svc.effect(cue,0x7f,0x2f,0x8002)||!number_slide_position(r,p,o[13],o[14],svc)||
           !svc.position(o[2],o[13],o[14])||!svc.transfer(o[2]))return {};
    }
    o[15]=Word(o[15]+o[17]);o[16]=Word(o[16]+o[18]);return moving;
}
} // namespace care::runtime::startup
