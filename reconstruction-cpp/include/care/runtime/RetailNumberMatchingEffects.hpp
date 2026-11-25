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
} // namespace care::runtime::startup
