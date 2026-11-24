#pragma once
#include <care/runtime/RetailAnimation.hpp>
#include <care/runtime/RetailCameraScene.hpp>

namespace care::runtime::menu_native {
// 0x18271's original switch at BD46. RGB555 values are independently
// present as triplets in the retail mode 13 palette. The three-color
// updates preserve the unused entries in each 16-word palette bank.
inline constexpr std::array<std::array<Word,3>,6> ColorTriplets{{
    {0x6042,0x7C86,0x7E31},{0x0915,0x15FF,0x3EFF},
    {0x72A6,0x7FE0,0x7FB2},{0x0E80,0x2F65,0x5FEA},
    {0x48B5,0x651D,0x6A7F},{0x7D80,0x7E62,0x7F30}
}};
inline constexpr unsigned color_palette_index(unsigned cell) noexcept {
    return 1+3*cell+4*(cell/4);
}
inline bool color_palette_018271(std::span<Word> ram,unsigned cell,Word color) noexcept {
    if(ram.size()<0x2C00||cell>=12||color>=6)return false;
    const auto p=0x2B00+color_palette_index(cell);
    std::copy(ColorTriplets[color].begin(),ColorTriplets[color].end(),ram.begin()+p);
    return true;
}
// 0x27453 uses the dark/light pair of the same original colors for
// the target sprite, except yellow uses RGB(255,255,55) (0x7FE6).
// 10 is the original blank/initial display state.
inline bool color_target_palette_027453(std::span<Word> ram,Word target) noexcept {
    if(ram.size()<0x2C00||(target>=6&&target!=10))return false;
    if(target==10)return true;
    for(unsigned p=0x2BE1;p<=0x2BEB;p+=2){
        ram[p]=ColorTriplets[target][0];ram[p+1]=target==2?Word{0x7FE6}:ColorTriplets[target][2];
    }
    return true;
}
// Original 0x271C0 LFSR step, independent of the remainder helper's
// original calling convention. Host preview uses it as a deterministic
// input to a permutation producer, not as proof of retail permutation order.
inline constexpr Word color_rng_step_0271C0(Word s) noexcept {
    return static_cast<Word>(2u*s+(((s>>15)+(s>>1)+(s>>2)+(s>>4)+1u)&1u));
}
// 0x181DE/0x1821B: the original random service emits unique cell indices.
// Supply that permutation and non-repeating target explicitly until its
// exact 0x27370/0x272F6 iterator is translated. Validate before mutation.
inline bool color_round_01821B(std::span<Word> ram,Word settings,Word target,
                                 std::span<const Word> permutation) noexcept {
    if(ram.size()<0x2C00||permutation.size()!=12||target>=((settings&1)?6:4)||target==ram[8])return false;
    unsigned seen=0;
    for(auto p:permutation){if(p>=12||(seen&(1u<<p)))return false;seen|=1u<<p;}
    ram[8]=target;ram[0x46]=0;std::fill_n(ram.begin()+0x27,12,Word{0});
    const unsigned repeats=(settings&1)?2:3;
    for(unsigned i=0;i<12;++i){
        const Word c=static_cast<Word>(i/repeats);const unsigned cell=permutation[i];
        ram[0x1B+cell]=c;
        if(!color_palette_018271(ram,cell,c))return false;
    }
    return color_target_palette_027453(ram,target);
}
struct ColorPosition {int row{-1};unsigned col{};};
struct ColorMove {bool valid{},moved{},wrapped{};int dx{},dy{};};
// 0x14FE7 destination and reservation prefix. Ballistic movement
// 0x28411 and animation/state dispatch remain the caller's responsibility.
inline ColorMove color_move_014FE7(std::span<Word> ram,ColorPosition& p,Word direction) noexcept {
    if(ram.size()<0x35||p.row< -1||p.row>2||p.col>3)return {};
    auto n=p;bool wrap=false;int dx=0,dy=0;
    switch(direction){
    case 1:if(p.row<0)return {true};wrap=p.col==0;n.col=wrap?3:p.col-1;dx=-64;break;
    case 2:if(p.row<0)return {true};wrap=p.col==3;n.col=wrap?0:p.col+1;dx=64;break;
    case 0x10:wrap=p.row<=0;n.row=wrap?2:p.row-1;dy=-40;break;
    case 0x20:wrap=p.row==2;n.row=wrap?0:p.row+1;dy=40;break;
    default:return {true};
    }
    if(ram[0x27+4*n.row+n.col]==0xF)return {true};
    if(p.row>=0)ram[0x27+4*p.row+p.col]=0;
    ram[0x27+4*n.row+n.col]=0xF;p=n;
    if(dx)dy=-6;
    return {true,true,wrap,dx,dy};
}
// Instruction branch 0x1541F..0x154AF, missing from Ghidra's initial
// pseudocode: compare current cell color to RAM[8], then credit only
// the scoring players (slots 0 and 3). The wrapper below prevents repeated
// awards for a single round; original event/timer dispatch is still absent.
inline bool color_score_01541F(std::span<Word> ram,Word settings,unsigned player,
                              ColorPosition p) noexcept {
    if(ram.size()<=0x46||p.row<0||p.row>2||p.col>3||(player!=0&&player!=3))return false;
    if(player==3&&!(settings&2))return false;
    if(ram[0x1B+4*p.row+p.col]!=ram[8])return false;
    ++ram[player==0?0x43:0x44];
    if(settings&2)ram[0x46]|=player==0?1:0x10;
    return true;
}
// 0x18469 selects a shared feedback category, 0x295B9 maps to mode.
inline constexpr unsigned color_rating_018469(Word settings,Word p1,Word p2) noexcept {
    if(!(settings&2))return (settings&1)?(p1<5?0:p1>7?2:1):(p1<3?0:p1>4?2:1);
    const unsigned threshold=(settings&1)?4:3;
    if(p1<threshold&&p2<threshold)return 3;
    return p1<p2?0:p1==p2?1:2;
}
inline constexpr Word color_feedback_mode(unsigned category) noexcept {
    constexpr std::array<Word,4> modes{0x22,0x23,0x21,0x26};
    return category<4?modes[category]:Word{0xFFFF};
}
// Independent page-two origin from 0x1441F: during reveal, the timer
// branch 0x17F5A adds 9 to its y position on each of 16 events.
inline bool color_board_scroll(std::span<Word> ram,std::span<const Word> rom,unsigned reveal) noexcept {
    if(reveal>16||ram.size()<0x3000)return false;
    const auto bg=plan_background(rom,0x13);if(!bg)return false;
    const auto& p=bg->pages[1];if(!p.enabled||p.width!=32||p.height!=24||p.visible_height!=16)return false;
    const unsigned y=reveal*9,origin=y/16*16;
    if(!copy_ring_00C982(ram,rom,{p.source,p.destination,p.width,p.height,p.visible_width,p.visible_height,
                            0,origin/16,0,0,p.visible_width,p.visible_height}))return false;
    ram[0x2817]=static_cast<Word>(y-origin);return true;
}
} // namespace care::runtime::menu_native
