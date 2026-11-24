#pragma once
#include <care/runtime/RetailSceneTransfer.hpp>
#include <care/runtime/RetailStartupCore.hpp>

namespace care::runtime::startup {
// 00EF45: resolve animation and frame offsets in the allocated sprite group.
// The record stores segment before offset, unlike the resource header pairs.
inline bool sprite_animation_00EF45(std::span<Word> r,Word index,Word animation,Word frame) noexcept {
    using namespace menu_native;
    if(index>=100||!near_room(r,0x0D9C))return false;
    const unsigned record=0x655+16u*index;
    if(!near_room(r,record,16))return false;
    if(r[record+7]==animation&&r[record+8]==frame)return true;
    const auto group=far(r[record],r[record+1]);
    if(!group||*group<0x8000||!room(r,*group,3)||animation>=r[*group+2]||!room(r,*group+4+2u*animation))return false;
    const auto sequence=*group+r[*group+4+2u*animation];
    if(!room(r,sequence,2)||frame>=r[sequence+1]||!room(r,sequence+2u+frame))return false;
    const Word relative=r[sequence+2u+frame];
    const auto header=sequence+relative;
    if(header>=0x400000||!room(r,header,11))return false;
    r[record+12]=static_cast<Word>(sequence>>16);r[record+13]=static_cast<Word>(sequence);
    r[record+14]=r[0x0D9B]=static_cast<Word>(header>>16);
    r[record+15]=r[0x0D9C]=static_cast<Word>(header);
    r[0x0D98]=relative;
    r[record+7]=r[record+9]=animation;r[record+8]=r[record+10]=frame;
    return true;
}
// 00F062/00DD7A: the initial allocation with no existing sprite owners.
// The nonempty priority-list insertion branch is explicitly not admitted.
inline std::optional<Word> first_sprite_00F062(std::span<Word> r,Word group_id,
        Word key_low,Word key_high,Word x,Word y) noexcept {
    using namespace menu_native;
    if(!near_room(r,0x3E03)||r[0x0D96]||r[0x0D97]||r[0x657]||r[0x658]||!(key_low||key_high))return {};
    const unsigned table=0xADF5+2u*group_id;
    if(!room(r,table,2))return {};
    const auto group=far(r[table],r[table+1]);
    if(!group||*group<0x8000||!room(r,*group,5))return {};
    const Word count=r[*group],flags=r[*group+1];
    if(!count||count>255||!r[*group+2])return {};
    const auto sequence=*group+r[*group+4];
    if(!room(r,sequence,3)||!r[sequence+1]||!room(r,sequence+r[sequence+2],11))return {};
    // The actual two-word DMA destinations are near-RAM, not stack locals.
    r[0x0D99]=static_cast<Word>(table);r[0x0D9B]=r[table];r[0x0D9C]=r[table+1];
    r[0x655]=r[0x0D9B];r[0x656]=r[0x0D9C];r[0x657]=key_low;r[0x658]=key_high;
    r[0x3E01]=r[0x0D9B];r[0x3E00]=static_cast<Word>(r[0x0D9C]+2u);
    r[0x3E01]=static_cast<Word>((*group+2u)>>16);r[0x3E02]=0;r[0x3E03]=0x0DB7;
    r[0x0D96]=count;
    r[0x659]=static_cast<Word>((r[0x659]&0xEFFF)|(flags&0x8000?0x1000:0)|(flags&0xFF));
    r[0x65A]=x;r[0x65B]=y;
    r[0x0DB5]=0;r[0x0DB6]=count;r[0x0DB7]=r[0x659]&0xFF;r[0x0DB8]=0;
    r[0x0D9A]=0;r[0x0D98]=0;r[0x0D99]=count;
    for(unsigned i=0;i<count;++i){r[0x0C95+i]=1;std::fill_n(r.begin()+0x255+4u*i,4,Word{0});}
    r[0x65C]=r[0x65D]=0xFFFF;
    if(!sprite_animation_00EF45(r,0,0,0))return {};
    // 00ECC4 clears all matching sprite entries and returns the guard bit.
    r[0x22D5]&=0xFFFE;
    for(unsigned i=0;i<256;++i)if(r[0x0C95+i]==1)r[0x255+4u*i]=0;
    r[0x0D98]=256;r[0x22D5]|=1;r[0x22D3]=0;r[0x659]&=0xDFFF;
    r[0x0D97]=1;return Word{0};
}
// 02964C reads five words AFTER the 4643 marker. Its special sound-ID
// jump-table branches are not part of the first scene child's FFFF path.
inline bool first_scene_child_02964C(std::span<Word> r,std::span<Word> object,
        Word key_low,Word key_high,std::uint32_t argument) noexcept {
    using namespace menu_native;
    if(object.size()!=5||argument!=0x48132||!room(r,argument,6)||
       r[argument]!=0x4643||r[argument+1]!=0xFFFF)return false;
    const Word x=r[argument+2],y=r[argument+3],animation=r[argument+4],frame=r[argument+5];
    object[0]=key_low;object[1]=key_high;object[2]=0xFFFF;
    const auto slot=first_sprite_00F062(r,0x4B,key_low,key_high,x,y);
    if(!slot)return false;
    object[2]=*slot;
    r[0x659+16u*(*slot)]|=0x2000; // 00ECB1
    // Stop before 00DFF9/00DE9C: no PPU sprite upload or constructor return.
    return sprite_animation_00EF45(r,*slot,animation,frame);
}
} // namespace care::runtime::startup
