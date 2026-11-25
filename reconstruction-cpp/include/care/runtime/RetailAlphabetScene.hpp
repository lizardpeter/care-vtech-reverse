#pragma once
#include <care/activities/AlphabetAdventureRuntime.hpp>
#include <care/runtime/RetailShapeSorterScene.hpp>

namespace care::runtime::startup {
namespace alphabet=care::activities::alphabet_native;
// 022D0F/0291D8/0297BD/018F3A: serialized sprites and original single-player
// conditional removals. The streamed records are used without reshaping.
template<class Services>
ShapeConstruct alphabet_construct_record(std::span<Word> r,std::span<Word> o,
 Word d,Word lo,Word hi,std::uint32_t record,Services& svc) noexcept {
    using C=ShapeConstruct;using namespace menu_native;
    if(!near_room(r,0x21fd)||!room(r,record,7)||r[record]!=d||
       (r[record+1]!=0x4443&&r[record+1]!=0x4643)||!room(r,d)||o.size()!=r[d]||!(lo||hi))return C::Failed;
    const bool two=r[0x21fd]&2;
    const Word t=r[record+2],x=r[record+3],a=r[record+5],f=r[record+6];Word y=r[record+4];
    auto remove=[&]{return svc.post(shape::Event{0x101,lo,hi,lo,hi,0,0})?C::QueuedRemoval:C::Failed;};
    auto create=[&](Word group)->std::optional<Word>{auto i=svc.create(group,lo,hi,x,y);if(!i||!svc.set_frame(*i,a,f)||!svc.transfer(*i))return {};return i;};
    if(d==0xb801){
        if(o.size()!=10)return C::Failed;
        constexpr std::array<Word,5> p0{0x425,0x428,0x426,0x429,0x42a},p1{0x419,0x41c,0x41a,0x41d,0x41e};
        const auto i=std::find(p0.begin(),p0.end(),t),j=std::find(p1.begin(),p1.end(),t);
        if(i==p0.end()&&j==p1.end())return C::Failed;
        o[0]=lo;o[1]=hi;o[2]=0xffff;
        if(i==p0.end()&&!two)return remove();
        o[5]=i==p0.end();o[6]=o[7]=Word(1+(o[5]?j-p1.begin():i-p0.begin()));
        if(!two)y=Word(y+54);
        auto s=create(0x31);if(!s)return C::Failed;o[2]=*s;o[3]=a;o[4]=o[8]=1;o[9]=0;
    }else if(d==0xbdd5){
        if(o.size()!=3||(t!=0x427&&t!=0x41b&&t!=0x41f&&t!=0x420))return C::Failed;
        o[0]=lo;o[1]=hi;o[2]=0xffff;
        if(t==0x427&&!two)y=Word(y+54);
        if((t==0x41f&&two)||((t==0x41b||t==0x420)&&!two))return remove();
        auto s=create(0x33);if(!s)return C::Failed;o[2]=*s;
    }else if(d==0xbec6){
        if(o.size()!=4||t<0x421||t>0x424)return C::Failed;
        o[0]=lo;o[1]=hi;o[2]=0xffff;
        constexpr Word slots[]{0,2,1,3};o[3]=slots[t-0x421];
        if(!two&&o[3]>=2)return remove();if(!two)y=Word(y+7);
        auto s=create(0x30);if(!s)return C::Failed;o[2]=r[0x8c+o[3]]=*s;
    }else if(d==0xb332){
        if(o.size()!=16||(t!=0x42b&&t!=0x42c))return C::Failed;
        o[0]=t==0x42c;const unsigned p=0x1c+5*o[0];r[p]=lo;r[p+1]=hi;r[p+2]=r[p+3]=0xffff;r[p+4]=0;
        if(o[0]&&!two)return remove();
        auto s=create(0x32);if(!s)return C::Failed;r[p+2]=*s;o[2]=o[15]=0;
    }else return C::Unhandled;
    return C::Created;
}
// 029057: lane child creation; its owner key is supplied by 0212CC.
template<class Services>
bool alphabet_construct_child(std::span<Word> r,std::span<Word> o,Word lo,Word hi,
 unsigned lane,unsigned slot,Word x,Services& svc) noexcept {
    if(!near_room(r,0x21fd)||o.size()!=2||lane<1||lane>4||slot>=6||!(lo||hi))return false;
    const auto s=svc.create(0x2f,lo,hi,x,0xff80);if(!s)return false;
    o[0]=Word(slot);o[1]=Word(lane);r[alphabet::lane_slot(lane,slot)+2]=*s;return true;
}
// 01AC15's state/position/frame/transfer sequence, on the real sprite bus.
template<class Services>
bool alphabet_spawn(std::span<Word> r,std::span<Word> o,Word x,Word y,Services& svc) noexcept {
    const auto s=alphabet::select_01AC15(r,o);if(!s)return false;
    const unsigned p=alphabet::lane_slot(o[3],s->slot);r[p+3]=s->letter;
    if(s->letter!=0xfffe&&o[7]==1){o[7]=2;o[5]=y;}
    return svc.position(r[p+2],x,y)&&svc.set_frame(r[p+2],s->animation,0)&&svc.transfer(r[p+2]);
}
// 01A6E9: the original lane owns six BE35 children. Factory receives
// the child payload arguments (slot, -128, x, one-based lane) and returns
// the registry key pair. No host-created registry identities are assumed.
template<class Services,class Factory>
bool alphabet_construct_lane(std::span<Word> r,std::span<Word> o,Word lo,Word hi,
 std::uint32_t record,Services& svc,Factory&& child) noexcept {
    using namespace menu_native;
    if(!near_room(r,0x3d2d)||o.size()!=9||!room(r,record,7)||r[record]!=0xb8a1||
       r[record+1]!=0x4643||r[record+2]<0x42d||r[record+2]>0x430||!(lo||hi))return false;
    const Word lane=Word(r[record+2]-0x42c),x=r[record+3],y=r[record+4];
    const auto parent=svc.create(0x2e,lo,hi,x,y);if(!parent)return false;
    o[0]=*parent;o[2]=y;o[3]=lane;o[4]=(lane&1)?1:0xffff;
    o[1]=Word((lane&1?0:2)+((r[0x21fd]&1)?0:1));o[7]=lane==4?2:0;
    if(lane==4)o[5]=300;
    r[8+2*lane]=lo;r[9+2*lane]=hi;
    if(!svc.set_frame(*parent,o[1],r[record+6])||!svc.transfer(*parent))return false;
    for(unsigned i=0;i<6;++i){const auto key=child(i,lane,x);if(!key)return false;
        const auto a=alphabet::lane_slot(lane,i);r[a]=(*key)[0];r[a+1]=(*key)[1];r[a+3]=0xffff;
    }
    if(lane==1){const auto run=alphabet::choose_run_02ADAC(r);if(!run)return false;r[0x86]=*run;}
    o[6]=Word(r[0x86]+lane-1);
    // 0149BD copies camera edges to the temporary rectangle. The raw
    // 01A8A1/01A8BF use unsigned JAE, 01A8A8/01A8D4 unsigned JBE.
    std::copy_n(r.begin()+0xdd6,4,r.begin()+0x140e);
    const Word top=r[0x140f],bottom=r[0x1411];
    for(unsigned i=0;i<6;++i){const Word py=Word(y-16+48*i);
        if((o[4]==1&&py>=Word(top-1)&&py<=bottom)||
           (o[4]==0xffff&&py>=Word(top+1)&&py<=Word(bottom-1)))
            if(!alphabet_spawn(r,o,x,py,svc))return false;
    }
    o[8]=0;return true;
}
// 01ABEE retargets only the local lane first; the shared run changes
// when the lane crosses the original transition threshold in 01A96E.
inline bool alphabet_retarget(std::span<Word> r,std::span<Word> o) noexcept {
    if(!near_room(r,0x3d2d)||o.size()!=9||o[3]<1||o[3]>4)return false;
    if(o[3]==1){const auto next=alphabet::choose_run_02ADAC(r);if(!next)return false;o[6]=*next;}
    else o[6]=Word(r[0x86]+o[3]-1);
    o[7]=1;return true;
}
// 019578, 01967A, 019633: original launch and attached-lane input.
// Collision/return handlers are separate; no forced score or lane attach.
template<class Services>
bool alphabet_launch(std::span<Word> r,std::span<Word> o,Services& svc) noexcept {
    if(!near_room(r,0x21fd)||o.size()!=16||o[0]>1||(o[0]&&!(r[0x21fd]&2)))return false;
    const unsigned p=o[0],a=0x1c+5*p;const Word state=r[a+4],sprite=r[a+2];
    if(state!=0&&state!=2&&state!=9)return true;
    if(!state&&!r[0x88+p])return true;
    if(!shape::owned_sprite(r,sprite))return false;
    Word x=r[shape::sprite_record(sprite)+5],y=r[shape::sprite_record(sprite)+6];
    if(!state){x=0x30;y=!(r[0x21fd]&2)?0x9c:p?0xb4:0x66;
        --r[0x88+p];if(!svc.post({0x2034,0,0,Word(p),0,0xffff,0xffff}))return false;}
    r[a+4]=3;r[a+3]=0xffff;
    if(!svc.position(sprite,x,y)||(o[2]&&!svc.stop(sprite))||!svc.start(sprite,p?0xb:0x13,0))return false;
    o[2]=1;return true;
}
template<class Services>
bool alphabet_direction(std::span<Word> r,std::span<Word> o,Word direction,Services& svc) noexcept {
    if(!near_room(r,0x21fd)||o.size()!=16||o[0]>1||(o[0]&&!(r[0x21fd]&2)))return false;
    const unsigned p=o[0],a=0x1c+5*p;const Word sprite=r[a+2];
    if(!o[14]||r[a+4]!=2)return true;
    Word anim{};switch(direction&255){case 1:anim=p?0xc:0x17;break;case 2:anim=p?0xf:0x18;break;
    case 0x10:anim=p?0x11:0x1a;break;case 0x20:anim=p?7:0x16;break;default:return true;}
    o[14]=0;r[a+4]=9;
    if((o[2]&&!svc.stop(sprite))||!svc.start(sprite,anim,0))return false;o[2]=1;return true;
}
template<class Services>
bool alphabet_release(std::span<Word> r,std::span<Word> o,Services& svc) noexcept {
    if(!near_room(r,0x21fd)||o.size()!=16||o[0]>1||(o[0]&&!(r[0x21fd]&2)))return false;
    const unsigned p=o[0],a=0x1c+5*p;const Word sprite=r[a+2];o[14]=1;
    if(r[a+4]!=9)return true;r[a+4]=2;
    if((o[2]&&!svc.stop(sprite))||!svc.start(sprite,p?0x10:0x19,0))return false;o[2]=1;return true;
}
// 01FF9F updates score and the real decimal display sprites.
template<class Services>
bool alphabet_score(std::span<Word> r,unsigned p,Services& svc) noexcept {
    if(!near_room(r,0x21fd)||p>1||(p&&!(r[0x21fd]&2))||r[0x8a+p]>=99)return false;
    const Word v=++r[0x8a+p];const unsigned digit=0x8c+2*p;
    const auto update=[&](unsigned i,Word a){return svc.set_frame(r[i],a,0)&&svc.transfer(r[i]);};
    const auto d=shape::divide_02B93D(v,10,r[0x2200]);
    return d.quotient?(update(digit,d.quotient)&&update(digit+1,d.remainder)):update(digit,d.remainder);
}
} // namespace care::runtime::startup
