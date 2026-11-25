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
} // namespace care::runtime::startup
