#pragma once
#include <care/runtime/RetailCameraScene.hpp>
#include <care/runtime/RetailRandomPermutation.hpp>
#include <care/runtime/RetailOpeningEvents.hpp>

namespace care::runtime::startup {
// 014C58: five serialized player records. The inactive player branch
// posts a targeted destructor event before allocating a sprite.
template<class RouterLike>
inline bool color_player_014C58(RouterLike& router,std::span<Word> r,std::span<Word> o,
        Word low,Word high,std::uint32_t arg) noexcept {
    if(o.size()!=26||arg<0x4A434||arg>0x4A450||(arg-0x4A434)%7||
       !menu_native::room(r,arg,6)||r[arg]!=0x4643||r[arg+1]<0x431||r[arg+1]>0x435)return false;
    const Word type=r[arg+1];o[12]=low;o[13]=high;o[11]=o[9]=o[10]=o[5]=0xFFFF;
    o[2]=o[8]=o[3]=o[7]=o[14]=0;o[0]=0x17;
    if((type==0x434&&(r[0x21FD]&2)!=0)||(type==0x435&&(r[0x21FD]&2)==0)){
        const std::array<Word,7> gone{0x101,low,high,1,0,0,0};return router.invoke({0x01C278,gone});
    }
    const Word player=type<0x434?type-0x431:3;
    r[0xF+2*player]=low;r[0x10+2*player]=high;o[4]=o[6]=player;o[2]=(type==0x431||type==0x435)?1:0;
    const auto slot=allocate_sprite_00F062(r,0x34,low,high,r[arg+2],r[arg+3]);if(!slot)return false;
    o[11]=*slot;o[1]=1;r[0x659+16u*(*slot)]|=0x2000;
    return sprite_animation_00EF45(r,*slot,r[arg+4],0)&&transfer_sprite_00DE9C(r,*slot);
}
// 028D44: mode 13's explicit 0101/0000 top-level spawn.
inline bool color_scroll_028D44(std::span<Word> o,Word low,Word high) noexcept {
    if(o.size()!=15)return false;
    const std::array<Word,15> initial{low,high,0xFFFF,1,1,0,40,64,64,0,0,0,40,64,64};
    std::copy(initial.begin(),initial.end(),o.begin());return true;
}
// 02B123 and 0273E7: score and initially blank target sprites.
// Raw 2B145/2B14B/274401 establish the original coordinates.
inline bool color_display_construct(std::span<Word> r,std::span<Word> o,
        Word descriptor,Word low,Word high,Word argument) noexcept {
    if(o.size()!=4||(descriptor!=0xBC2F&&descriptor!=0xBE15))return false;
    const bool score=descriptor==0xBC2F;
    if(argument!=(score?0:10))return false;
    o[0]=argument;o[2]=low;o[3]=high;
    const unsigned base=score?0xB:9;r[base]=low;r[base+1]=high;
    const bool hard=r[0x21FD]&1;
    const auto slot=allocate_sprite_00F062(r,score?0x36:0x35,low,high,
        score?(hard?88:126):192,score?58:34);if(!slot)return false;
    o[1]=*slot;r[0x659+16u*(*slot)]|=0x2000;
    return sprite_animation_00EF45(r,*slot,score?Word(hard):Word{1},0)&&transfer_sprite_00DE9C(r,*slot);
}
// 01441F, admitted positive coordinates of mode 13. Keep existing
// page window until its viewport crosses the aligned ring boundary.
inline bool color_page_position_01441F(std::span<Word> r,unsigned page,Word x,Word y) noexcept {
    if(page>=2||!near_room(r,0x22D5)||(r[0x21FE]!=0x13&&!shape_sorter_mode(r[0x21FE])&&!number_matching_mode(r[0x21FE])&&!alphabet_mode(r[0x21FE])))return false;
    const unsigned p=0xDDE + 8*page;
    if(x>=0x7E00||y>=0x7F00||r[0xDFC+2*page]!=16||r[0xDFD+2*page]!=16)return false;
    auto origin=[](unsigned pos,unsigned old,unsigned view,unsigned window,unsigned unit){
        if(pos<old)return pos/unit*unit;
        if(pos+view>=old+window)return (pos+view)/unit*unit+unit-window;
        return old;
    };
    const unsigned ox=origin(x,r[p],320,512,32),oy=origin(y,r[p+1],240,256,16);
    if(ox>0xFFFF||oy>0xFFFF)return false;
    r[p]=ox;r[p+1]=oy;r[p+2]=static_cast<Word>(ox+511);r[p+3]=static_cast<Word>(oy+255);
    r[p+4]=x;r[p+5]=y;r[p+6]=static_cast<Word>(x+319);r[p+7]=static_cast<Word>(y+239);
    r[0x22D5]|=1;return true;
}
// Logical host ring normalization at the video service boundary. Copy
// the complete 32x16 window only when its aligned origin changes;
// hardware's incremental DMA scheduling is not asserted here.
inline bool sync_color_pages(std::span<Word> r) noexcept {
    if((r[0x21FE]!=0x13&&!shape_sorter_mode(r[0x21FE])&&!number_matching_mode(r[0x21FE])&&!alphabet_mode(r[0x21FE])))return false;
    for(unsigned i=0;i<2;++i){
        const unsigned p=0x201D+16*i,cam=0xDDE + 8*i;
        if(r[cam+4]==r[p+12]&&r[cam+5]==r[p+13]&&r[cam]==r[p+14]&&r[cam+1]==r[p+15])continue;
        if(r[p+6]!=16||r[p+7]!=16||r[p+8]<16||r[p+9]!=32)return false;
        if(r[cam]!=r[p+14]||r[cam+1]!=r[p+15]){
            const auto src=menu_native::far(r[0x2043+i],r[0x2041+i]);if(!src)return false;
            if(!menu_native::copy_ring_00C982(r,r,{*src,r[p],r[p+9],r[p+8],32,16,
                   unsigned(r[cam]/16)%r[p+9],unsigned(r[cam+1]/16)%r[p+8],0,0,32,16}))return false;
        }
        r[p+10]=static_cast<Word>(r[cam+4]-r[cam]);r[p+11]=static_cast<Word>(r[cam+5]-r[cam+1]);
        r[p+12]=r[cam+4];r[p+13]=r[cam+5];r[p+14]=r[cam];r[p+15]=r[cam+1];r[0x22D5]|=1;
    }
    return true;
}
// 0181DE/01821B: choose a distinct target, shuffle all twelve cells
// using the existing retail permutation transcription, update board
// palettes only (the target display remains blank until event 200F).
inline bool color_round_begin_0181DE(std::span<Word> r) noexcept {
    if(!near_room(r,0x2BFF))return false;
    menu_native::RandomPermutation rng{};rng.seed=r[0x2308];
    const unsigned n=(r[0x21FD]&1)?6:4;if(!rng.init(n))return false;
    std::optional<Word> target;
    for(unsigned i=0;i<n;++i){target=rng.next();if(!target)return false;if(*target!=r[8])break;}
    if(!target||*target==r[8]||!rng.init(12))return false;
    std::array<Word,12> cells{};unsigned seen=0;
    for(auto& c:cells){const auto next=rng.next();if(!next||*next>=12||(seen&(1u<<*next)))return false;c=*next;seen|=1u<<c;}
    r[8]=*target;r[0x46]=0;r[0x2308]=rng.seed;std::fill_n(r.begin()+0x27,12,Word{0});
    for(unsigned i=0;i<12;++i){const Word color=static_cast<Word>(i/(12/n));r[0x1B+cells[i]]=color;
        if(!menu_native::color_palette_018271(r,cells[i],color))return false;}
    return true;
}
} // namespace care::runtime::startup
