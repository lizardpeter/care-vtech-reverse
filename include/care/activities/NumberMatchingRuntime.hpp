#pragma once
#include <care/activities/ShapeSorterRandom.hpp>
#include <care/runtime/RetailMenuNative.hpp>
#include <care/runtime/RetailModeResourcePrefix.hpp>

namespace care::activities::number_native {
using shape_native::Word;
using shape_native::Empty;
namespace rng=shape_native;
namespace mn=care::runtime::menu_native;
struct Cell {unsigned player{},row{},column{}; bool operator==(const Cell&)const=default;};
inline constexpr unsigned cell_word(Cell c) noexcept {return 0x1c+0x24*c.player+12*c.row+4*c.column;}
inline constexpr bool valid_cell(Cell c,bool two) noexcept {
    return c.player<(two?2u:1u)&&c.row<(two?3u:2u)&&c.column<(two?2u:3u);
}
// 0255B0: coordinates depend on controller count, not on difficulty.
inline constexpr std::array<Word,2> position(Cell c,bool two) noexcept {
    return {Word(two?(c.player?200:48)+72*c.column:76+79*c.column),Word(two?72+64*c.row:100+70*c.row)};
}
// Original type-code tables BD33/BD59, cross-checked against serialized
// coordinates. Six shared types occur in both modes with different grids.
inline std::optional<Cell> cell_from_record(Word type,Word x,Word y,bool two) noexcept {
    constexpr std::array<Word,6> single{0x44a,0x44e,0x450,0x44c,0x44f,0x451};
    constexpr std::array<Word,12> dual{0x44a,0x44e,0x44c,0x44f,0x453,0x454,0x456,0x45a,0x458,0x45b,0x459,0x45c};
    for(unsigned p=0;p<(two?2u:1u);++p)for(unsigned row=0;row<(two?3u:2u);++row)for(unsigned col=0;col<(two?2u:3u);++col){
        Cell c{p,row,col};const Word expected=two?dual[p*6+row*2+col]:single[row*3+col];
        if(type==expected&&position(c,two)==std::array<Word,2>{x,y})return c;
    }
    return {};
}
// 02536E: three unique number identities, two unique positions per
// identity. Cell layout is [packed animation/frame, identity, base sprite,
// face sprite]. Preserve the latter two on subsequent redeals.
inline bool deal_02536E(std::span<Word> r,unsigned player) noexcept {
    if(!mn::room(r,0x2d3ce,10)||!mn::room(r,0x3d2d)||player>1||
       (player&&!(r[0x21fd]&2)))return false;
    const bool two=r[0x21fd]&2,hard=r[0x21fd]&1;
    if(r[8]!=(two?3:2)||r[9]!=(two?2:3))return false;
    for(unsigned i=0;i<10;++i)if(r[0x2d3ce + i]<1||r[0x2d3ce + i]>10)return false;
    if(!rng::init_permutation_027370(r,hard?10:5))return false;
    std::array<Word,3> identities{};
    for(auto& v:identities){const auto n=rng::next_permutation_0272F6(r);if(!n)return false;v=*n;}
    if(!rng::init_permutation_027370(r,6))return false;
    unsigned seen=0;
    const auto next=[&]()->std::optional<unsigned>{
        const auto v=rng::next_permutation_0272F6(r);if(!v||*v>=6||(seen&(1u<<*v)))return {};
        seen|=1u<<*v;return cell_word({player,unsigned(*v/r[9]),unsigned(*v%r[9])});
    };
    const Word progress=r[0x1a+player];
    const Word sum=Word(r[0x3d2c]+r[0x3d2d]);
    for(unsigned i=0;i<3;++i){
        const Word id=identities[i],animation=r[0x2d3ce + id];
        const auto a=next();if(!a)return false;
        r[*a+1]=id;
        Word picture=id;
        if(progress>=6){
            const Word frame=i==2?Word((sum&3)+6):Word(*rng::counter_modulo(r,3)+3*i);
            picture=Word((animation<<8)|frame);
        }
        r[*a]=picture;
        const auto b=next();if(!b)return false;
        r[*b+1]=id;
        const Word frame=progress<3?Word((sum&1)+30):*rng::counter_modulo(r,30);
        r[*b]=Word((animation<<8)|frame);
    }
    return seen==63;
}
// 025316: raw 02531D..025327 reads the hardware counters and divides by 5.
inline bool initialize_025316(std::span<Word> r) noexcept {
    if(!mn::room(r,0x2d3ce,10)||!mn::room(r,0x3d2d))return false;
    const bool two=r[0x21fd]&2,hard=r[0x21fd]&1;
    r[0x68]=Word(2*(*rng::counter_modulo(r,5)));r[0x69]=Word(r[0x68]+1);
    r[0x1a]=r[0x1b]=r[0x16]=r[0x17]=0;
    r[0x18]=hard?9:6;r[0x19]=two?r[0x18]:0;
    r[8]=two?3:2;r[9]=two?2:3;
    return deal_02536E(r,0)&&(!two||deal_02536E(r,1));
}
// 02992C/0254DE: numeric card backs use 0..7; picture-card backs are
// chosen from the original count-prefixed table at 2:D3D8.
inline std::optional<Word> background_frame(std::span<Word> r,Word packed) noexcept {
    if(!mn::room(r,0x3d2d))return {};
    if(!(packed>>8))return Word((r[0x3d2c]+r[0x3d2d])&7);
    const unsigned index=packed&255;
    if(index>=32||!mn::room(r,0x2d3d8+2*index,2))return {};
    const auto p=mn::far(r[0x2d3d8+2*index],r[0x2d3d9+2*index]);
    if(!p||!mn::room(r,*p)||!r[*p]||r[*p]>8||!mn::room(r,*p+1,r[*p]))return {};
    const Word v=r[*p+1+*rng::counter_modulo(r,r[*p])];
    return v<8?std::optional<Word>{v}:std::nullopt;
}
// 013C04: bounded, side-effect-free selection classification. The full
// handler still needs original sound, 2035/2036 routing and animation ACKs.
enum class Selection {Invalid,Busy,NoCursor,Removed,First,Cancel,Match,Mismatch};
inline Selection classify_013C04(std::span<const Word> r,std::span<const Word> o) noexcept {
    if(r.size()<=0x21fd||o.size()!=22||o[4]>1)return Selection::Invalid;
    const bool two=r[0x21fd]&2;
    if(o[4]&&!two)return Selection::Invalid;
    if(o[5])return Selection::Busy;
    if(o[9]==Empty&&o[10]==Empty)return Selection::NoCursor;
    const Cell current{o[4],o[10],o[9]};if(!valid_cell(current,two))return Selection::Invalid;
    const unsigned a=cell_word(current);
    if(o[11]==Empty&&o[12]==Empty)return r[a]==Empty?Selection::Removed:Selection::First;
    const Cell first{o[4],o[12],o[11]};if(!valid_cell(first,two))return Selection::Invalid;
    if(first==current)return Selection::Cancel;
    const unsigned b=cell_word(first);
    if(r[a]==Empty)return Selection::Removed;
    if(r[b]==Empty)return Selection::Invalid;
    return r[a+1]==r[b+1]?Selection::Match:Selection::Mismatch;
}
// State writes in 013C04, split from the audio, sprite and queued-event
// operations. Match effects retain both cell indices for their later 2036
// animations; those operations are not performed by this state-only slice.
struct SelectionChange {
    Selection result{Selection::Invalid};
    Cell current{},first{};
    Word identity{Empty};
};
inline SelectionChange apply_selection_state_013C04(std::span<Word> r,std::span<Word> o) noexcept {
    const auto result=classify_013C04(r,o);
    if(result==Selection::Invalid||result==Selection::Busy||result==Selection::NoCursor||result==Selection::Removed)return {result};
    const unsigned player=o[4];
    const Cell current{player,o[10],o[9]},first{player,o[12],o[11]};
    const auto a=cell_word(current);const Word identity=r[a+1];
    if(identity>=((r[0x21fd]&1)?10:5))return {};
    switch(result){
    case Selection::First:o[11]=o[9];o[12]=o[10];break;
    case Selection::Cancel:o[11]=o[12]=Empty;break;
    case Selection::Mismatch:++r[0x16+player];break;
    case Selection::Match:
        if(!r[0x18+player])return {};
        r[a]=r[cell_word(first)]=Empty;
        o[11]=o[9];o[12]=o[10];o[9]=o[10]=Empty;o[3]=0;
        --r[0x18+player];++r[0x1a+player];break;
    default:return {};
    }
    return {result,current,first,identity};
}
// 013EA5: the animation acknowledgement decides whether to keep the
// board, redeal after three matches, or finish the player. A paused
// receiver defers the acknowledgement in object word 15h.
enum class Ack {Invalid,Deferred,ContinueBoard,Redeal,PlayerFinished,GameFinished};
inline Ack acknowledge_013EA5(std::span<Word> r,std::span<Word> o) noexcept {
    if(r.size()<=0x21fd||o.size()!=22||o[4]>1||(o[4]&&!(r[0x21fd]&2)))return Ack::Invalid;
    if(o[0x14]){o[0x15]=1;return Ack::Deferred;}
    const unsigned p=o[4];
    if(!r[0x18+p]||r[0x1a+p]%3==0){o[9]=o[10]=o[11]=o[12]=Empty;}
    if(!r[0x18+p]){o[5]=1;return r[0x19-p]?Ack::PlayerFinished:Ack::GameFinished;}
    if(r[0x1a+p]%3==0)return Ack::Redeal;
    const Cell previous{p,o[12],o[11]};
    if(!valid_cell(previous,bool(r[0x21fd]&2)))return Ack::Invalid;
    o[3]=1;o[9]=o[11];o[10]=o[12];o[11]=o[12]=Empty;
    return Ack::ContinueBoard;
}
inline constexpr Word rating_013EA5(bool two,Word errors0,Word errors1) noexcept {
    if(two)return errors0==errors1?1:errors0<errors1?2:0;
    return errors0<2?2:errors0<5?1:0;
}
} // namespace care::activities::number_native
