#pragma once
#include <care/runtime/RetailNumberMatchingScene.hpp>

namespace care::runtime::startup {
// BA2C and BBC2 are spawned by the original mode table, not serialized
// scene records. Their sprite owners and shared keys survive redeals.
template<class Services>
bool number_construct_effect(std::span<Word> r,std::span<Word> o,Word descriptor,
                             Word lo,Word hi,Word index,Services& svc) noexcept {
    if(!near_room(r,0x21fd)||!(lo||hi))return false;
    const bool highlight=descriptor==0xba2c;
    if(highlight?(o.size()!=5||index>=2):(descriptor!=0xbbc2||o.size()!=11||index>=4))return false;
    auto sprite=svc.create(highlight?0x44:0x40,lo,hi,0xff80,0xff80);if(!sprite)return false;
    const unsigned key=(highlight?0x64:0xe)+2*index;
    r[key]=lo;r[key+1]=hi;o[2]=*sprite;o[3]=0;
    if(highlight)o[4]=0;
    else{o[4]=1;o[6]=Word(index>>1);o[7]=Word(index&1);o[10]=0;}
    return true;
}
// 02AFCE/02AFEE/02B022/02AFA2/02AFAB: selection highlight.
template<class Services>
bool number_highlight_event(std::span<Word> r,std::span<Word> o,std::uint32_t target,
                            const shape::Event& e,Services& svc) noexcept {
    if(!near_room(r,0x21fd)||o.size()!=5||!shape::owned_sprite(r,o[2]))return false;
    switch(target){
    case 0x02afce:
        if(o[3]){if(o[4])++o[4];else if(!svc.advance(o[2]).has_value())return false;}
        return true;
    case 0x02afee:
        if(e[3]>1||r[0x68+e[3]]>=10)return false;
        if(!svc.start(o[2],r[0x68+e[3]],0)||!svc.position(o[2],e[5],e[6])||!svc.transfer(o[2]))return false;
        o[3]=1;return true;
    case 0x02b022:
        if(!svc.stop(o[2])||!svc.position(o[2],0xff80,0xff80)||!svc.transfer(o[2]))return false;
        o[3]=0;return true;
    case 0x02afa2:o[4]=1;return true;
    case 0x02afab:
        if(o[3]&&o[4]>1&&!svc.advance(o[2]).has_value())return false;
        o[4]=0;return true;
    default:return false;
    }
}
// 027CC6: only the second match effect posts the original 2034 ACK.
// It is emitted after the terminal animation timer, not on selection.
template<class Services>
bool number_match_cleanup(std::span<Word> r,std::span<Word> o,Services& svc) noexcept {
    if(o[7]&&!svc.post({0x2034,r[10+2*o[6]],r[11+2*o[6]],0,0,0,0}))return false;
    if(!svc.stop(o[2])||!svc.position(o[2],0xff80,0xff80)||!svc.transfer(o[2]))return false;
    o[3]=0;o[4]=1;return true;
}
// 027D0A: the even animation removes the two card sprites and begins the
// adjacent odd animation. Its terminal frame leaves cleanup to 027CC6.
template<class Services>
bool number_match_terminal(std::span<Word> r,std::span<Word> o,Services& svc) noexcept {
    if(o[5]&1){o[3]=o[4]=0;return true;}
    const number::Cell c{o[6],o[9],o[8]};
    if(!number::valid_cell(c,bool(r[0x21fd]&2))||o[5]>=8)return false;
    const unsigned p=number::cell_word(c);
    for(unsigned k:{3u,2u})if(!svc.position(r[p+k],0xff80,0xff80)||!svc.transfer(r[p+k]))return false;
    if(!svc.stop(o[2]))return false;
    ++o[5];return svc.start(o[2],o[5],0);
}
template<class Services>
bool number_match_event(std::span<Word> r,std::span<Word> o,std::uint32_t target,
                        const shape::Event& e,Services& svc) noexcept {
    if(!near_room(r,0x21fd)||o.size()!=11||o[6]>1||o[7]>1||!shape::owned_sprite(r,o[2]))return false;
    auto advance=[&](){const auto a=svc.advance(o[2]);return a.has_value()&&(*a||number_match_terminal(r,o,svc));};
    switch(target){
    case 0x027d99:{
        const number::Cell c{o[6],e[6],e[5]};const bool two=r[0x21fd]&2;
        if(!number::valid_cell(c,two)||e[3]>=8||(e[3]&1))return false;
        const auto xy=number::position(c,two);o[8]=e[5];o[9]=e[6];o[5]=e[3];
        if(!svc.start(o[2],o[5],0))return false;
        o[3]=1;o[4]=0;return svc.position(o[2],xy[0],xy[1]);}
    case 0x027c51:o[10]=1;return true;
    case 0x027c5a:
        if(!o[3]||o[10]<2){if(!o[4]&&!number_match_cleanup(r,o,svc))return false;}
        else if(!advance())return false;
        o[10]=0;return true;
    case 0x027c93:
        if(!o[3])return number_match_cleanup(r,o,svc);
        if(o[10]){++o[10];return true;}
        return advance();
    default:return false;
    }
}
// 0265E9: serialized BC1B from the new-game scene. The descriptor's
// far argument points at the six-word envelope, not the stack-local
// Number Matching celebration record.
template<class Services>
bool adventure_new_game_child_0265E9(std::span<Word> r,std::span<Word> o,
    Word lo,Word hi,std::uint32_t arg,Services& svc) noexcept {
    if(o.size()!=9||arg<0x40000||arg>=0x50000||
       !menu_native::room(r,arg,6)||r[arg]!=0x4643||!(lo||hi))return false;
    o[0]=lo;o[1]=hi;o[2]=o[3]=0xffff;
    o[5]=r[arg+1];o[4]=r[arg+4];o[7]=r[arg+5];o[6]=0;
    auto sprite=svc.create(0x49,lo,hi,r[arg+2],r[arg+3]);
    if(!sprite)return false;o[2]=*sprite;
    if(o[5]==0x8002){o[8]=1;return svc.start(*sprite,o[4],o[7]);}
    o[8]=0;
    return svc.set_frame(*sprite,o[4],o[7])&&svc.transfer(*sprite);
}
// BC1B: the cursor's first-finishing-player celebration is constructed from
// the five words on the original stack, type 8002, coordinates and frame.
template<class Services>
bool number_finish_construct(std::span<Word> o,Word lo,Word hi,std::span<const Word> data,Services& svc) noexcept {
    if(o.size()!=9||data.size()!=5||data[0]!=0x8002||data[2]!=0x88||data[3]<2||data[3]>5||data[4])return false;
    o[0]=lo;o[1]=hi;o[2]=o[3]=0xffff;o[4]=data[3];o[5]=data[0];o[6]=o[7]=0;o[8]=1;
    auto i=svc.create(0x49,lo,hi,data[1],data[2]);if(!i)return false;o[2]=*i;
    return svc.start(*i,o[4],0);
}
// B1C1, 013C04: the original first-selection, cancellation and match
// branches post to the actual BA2C/BBC2 keys. No ACK is synthesized here.
template<class Services>
bool number_select(std::span<Word> r,std::span<Word> o,Services& svc) noexcept {
    const auto c=number::apply_selection_state_013C04(r,o);const unsigned p=o[4];
    const bool two=r[0x21fd]&2;
    auto sound=[&](Word id){return svc.effect(id,0x46,0x3f,1);};
    auto highlight=[&](Word e,Word x=0,Word y=0){return svc.post({e,r[0x64+2*p],r[0x65+2*p],Word(e==0x2036?p:0),0,x,y});};
    switch(c.result){
    case number::Selection::Invalid:return false;
    case number::Selection::Busy:case number::Selection::NoCursor:return true;
    case number::Selection::Removed:return sound(0xc004);
    case number::Selection::First:{const auto xy=number::position(c.current,two);
        return (two?sound(0xc01c):svc.effect(r[0xbd0b+c.identity],0x7f,0x2f,0x8002))&&highlight(0x2036,xy[0],xy[1]);}
    case number::Selection::Cancel:return sound(0xc002)&&highlight(0x2035);
    case number::Selection::Mismatch:return sound(0xc011)&&svc.effect(two?(shape::counter_parity(r)?0x2140:0x2139):r[0xbd15+c.identity],0x7f,0x2f,0x8002);
    case number::Selection::Match:{
        const unsigned n=(r[0x3d2c]+r[0x3d2d])&3;const Word a=Word(2*n);
        constexpr std::array<Word,4> sounds{0xc01d,0xc010,0xc00e,0xc017};
        const Word cue=two?std::array<Word,3>{0x2136,0x2137,0x2132}[*shape::counter_modulo(r,3)]:r[0xbd0b+c.identity];
        const unsigned key=0xe +4*p;
        return sound(sounds[n])&&svc.effect(cue,0x7f,0x3f,0x8001)&&
            svc.post({0x2036,r[key],r[key+1],a,0,Word(c.first.column),Word(c.first.row)})&&
            svc.post({0x2036,r[key+2],r[key+3],a,0,Word(c.current.column),Word(c.current.row)})&&
            svc.stop(o[2])&&highlight(0x2035)&&svc.advance(r[0x6a+p]).has_value();}
    }
    return false;
}
template<class RouterLike>
bool number_ack(RouterLike& router,std::span<Word> r,std::span<Word> o) noexcept {
    ShapeSorterServices svc{router,r};const unsigned p=o[4];
    const auto result=number::acknowledge_013EA5(r,o);
    if(result==number::Ack::Invalid)return false;
    if(result==number::Ack::Deferred)return true;
    if(result==number::Ack::ContinueBoard)return svc.start(o[2],r[0x68+p],0);
    if(!svc.position(o[2],0xff80,0xff80)||!svc.transfer(o[2]))return false;
    if(result==number::Ack::Redeal)return number::deal_02536E(r,p)&&number_refresh_0254DE(r,p,svc)&&number_slide_begin_0138F7(r,o,svc);
    if(result==number::Ack::GameFinished)return svc.rating(number::rating_013EA5(r[0x21fd]&2,r[0x16],r[0x17]),500);
    if(!svc.effect(0xc019,0x46,0x3f,1))return false;
    const std::array<Word,5> data{0x8002,Word(p?0xe8:0x58),0x88,Word((p?2:4)+(shape::counter_parity(r)?0:1)),0};
    const std::array<Word,3> args{0xbc1b,0,0};
    router.menu_stack_record=data;const auto key=router.invoke_value({0x0212CC,args});router.menu_stack_record={};
    if(!key||!*key)return false;o[0]=Word(*key);o[1]=Word(*key>>16);return true;
}
// 014001 dispatches through B671. Single direction arms 1,2,10h,20h
// clamp at the grid edge. The combined direction arms are not admitted by
// the existing normalized host-input boundary.
template<class RouterLike>
bool number_cursor_event(RouterLike& router,std::span<Word> r,std::span<Word> o,std::uint32_t target,const shape::Event& e) noexcept {
    if(o.size()!=22||o[4]>1||!shape::owned_sprite(r,o[2]))return false;
    ShapeSorterServices svc{router,r};const unsigned p=o[4];const bool two=r[0x21fd]&2;
    if(p&&!two)return false;
    auto input=[&](){const std::array<Word,4> args{r[10+2*p],r[11+2*p],Word(p?0xb693:0xb695),0x3c};return router.invoke({p?0x0242F1u:0x0242AEu,args});};
    auto sound=[&](Word id){return svc.effect(id,0x46,0x3f,1);};
    switch(target){
    case 0x013787:
        r[0xd98]=0;while(r[0xd98]<100&&!(r[shape::sprite_record(r[0xd98])+4]&0x8000))++r[0xd98];
        if(r[0xd98]<100)r[shape::sprite_record(r[0xd98])+4]&=0x7fff;
        if(!p&&!svc.effect(two?0x2142:0x2141,0x7f,0x2f,0x8002))return false;
        o[6]=1;o[7]=0xffff;o[8]=r[0x1f11];return input();
    case 0x013836:{const std::array<Word,4> zero{};if(!router.invoke({0x0242AE,zero})||!router.invoke({0x0242F1,zero}))return false;o[20]=1;o[21]=0;return true;}
    case 0x01385a:
        if(!input())return false;o[6]=1;o[7]=0xffff;
        if(o[3]&&o[20]>1&&!svc.advance(o[2]).has_value())return false;
        o[20]=0;if(o[21]){o[21]=0;return number_ack(router,r,o);}return true;
    case 0x0138c4:
        if(o[3]){if(o[20])++o[20];else {auto a=svc.advance(o[2]);if(!a)return false;if(!*a){o[3]=0;return svc.stop(o[2]);}}}return true;
    case 0x013a33:return number_slide_tick_013A33(r,o,e[3],e[4],svc).has_value();
    case 0x013a06:return o[20]||o[5]||svc.effect(shape::counter_parity(r)?0x2135:0x2139,0x7f,0x1f,0x8001);
    case 0x013ea5:return number_ack(router,r,o);
    case 0x013ff4:o[6]=1;o[7]=0xffff;return true;
    case 0x0141b8:return svc.effect(two?0x2168:0x2167,0x7f,0x2f,0x8002);
    case 0x013c04:return number_select(r,o,svc);
    case 0x02950a:case 0x029580:return shape_open_modal(router,r,target==0x02950a?0x1b:0x1a);
    case 0x014001:{
        if(o[5]||(o[9]==0xffff&&o[10]==0xffff))return true;
        if(!number::valid_cell({p,o[10],o[9]},two))return false;
        int delta=shape::signed_word(Word(r[0x1f11]-o[8]));if(delta<0)delta=-delta;
        if(!o[6]&&delta<=499)return true;o[8]=r[0x1f11];
        Word x=o[9],y=o[10];const Word bits=e[3]&255;
        switch(bits){case 1:if(x)--x;break;case 2:if(x+1<r[9])++x;break;case 0x10:if(y)--y;break;case 0x20:if(y+1<r[8])++y;break;default:return false;}
        o[6]=0;o[7]=bits;if(x==o[9]&&y==o[10])return sound(0xc004);
        o[9]=x;o[10]=y;const auto xy=number::position({p,y,x},two);
        return sound(0xc01b)&&svc.position(o[2],xy[0],xy[1])&&svc.transfer(o[2]);}
    default:return false;
    }
}
} // namespace care::runtime::startup
