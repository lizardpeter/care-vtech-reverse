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
// 00DE9C: actual 11-word frame header, followed by four-word entries.
// Raw DFAB/DFB1/DFBA/DFC0 require strict interior activation bounds.
inline bool transfer_sprite_00DE9C(std::span<Word> r,Word index) noexcept {
    using namespace menu_native;
    if(index>=100||!near_room(r,0x3E03))return false;
    const unsigned record=0x655+16u*index;
    if(!(r[record+4]&0x2000))return true;
    const auto sequence=far(r[record+12],r[record+13]),header=far(r[record+14],r[record+15]);
    if(!sequence||!header||*sequence<0x8000||*header<0x8000||!room(r,*sequence,2)||!room(r,*header,11)||r[record+8]>=r[*sequence+1])return false;
    const unsigned count=r[*header+7];const auto source=far(r[*header+10],r[*header+9]);
    unsigned first=256,owned=0;
    for(unsigned i=0;i<256;++i)if(r[0xC95+i]==index+1){if(first==256)first=i;++owned;}
    if(first==256||count>owned||first+owned>256||!source||*source<0x8000||!room(r,*source,4u*count))return false;
    for(unsigned i=first;i<first+owned;++i)if(r[0xC95+i]!=index+1)return false;
    auto dma=[&](unsigned destination,std::uint32_t src,unsigned words){
        std::copy_n(r.begin()+src,words,r.begin()+destination);
        r[0x3E00]=static_cast<Word>(src+words);r[0x3E01]=static_cast<Word>((src+words)>>16);
        r[0x3E02]=0;r[0x3E03]=static_cast<Word>(destination+words);
    };
    dma(0xDC6,*sequence,2);dma(0xDC6,*header,11);
    r[0xD9A]=count;r[0xD9B]=static_cast<Word>(*source>>16);r[0xD9C]=static_cast<Word>(*source);
    r[record+4]&=0xF7FF;r[0x22D3]=15;r[0x22D5]&=0xFFFE;r[0xD99]=first;
    for(unsigned i=first;i<first+owned;++i)r[0x255+4u*i]=0;
    dma(0x255+4u*first,*source,4u*count);
    for(unsigned i=first;i<first+count;++i){
        const unsigned p=0x255+4u*i;
        r[0xDD3]=p;r[0xDD4]=p+1;r[0xDD5]=p+2;
        const Word x=static_cast<Word>(r[p+1]+r[record+5]),y=static_cast<Word>(r[p+2]+r[record+6]);
        if(r[record+4]&0x1000){r[p+1]=x;r[p+2]=static_cast<Word>(0u-y);}
        else{
            if(x<=r[0xE04]||x>=r[0xE06]||y<=r[0xE05]||y>=r[0xE07])r[p]=0;
            else r[record+4]|=0x800;
            r[p+1]=static_cast<Word>(x-r[0xDDA]);r[p+2]=static_cast<Word>(r[0xDDB]-y);
        }
    }
    r[0xD98]=static_cast<Word>(first+count);r[0x22D5]|=1;r[0x22D3]=0;return true;
}
// 00F062/00DD7A: first free owner, upper-bound priority insertion, backward
// copies of parallel owner and sprite tables (raw F15D/F15E/F187/F199).
inline std::optional<Word> allocate_sprite_00F062(std::span<Word> r,Word group_id,
        Word key_low,Word key_high,Word x,Word y) noexcept {
    using namespace menu_native;
    if(!near_room(r,0x3E03)||!(key_low||key_high))return {};
    const unsigned table=0xADF5+2u*group_id;
    if(!room(r,table,2))return {};
    const auto group=far(r[table],r[table+1]);
    if(!group||*group<0x8000||!room(r,*group,5))return {};
    const unsigned count=r[*group],old=r[0xD96];const Word flags=r[*group+1];
    if(!count||old>255||count>255-old||!r[*group+2])return {};
    const auto sequence=*group+r[*group+4];
    if(!room(r,sequence,3)||!r[sequence+1]||!room(r,sequence+r[sequence+2],11))return {};
    unsigned index=0;while(index<100&&(r[0x657+16u*index]||r[0x658+16u*index]))++index;
    if(index==100)return {};
    const unsigned record=0x655+16u*index;
    const Word priority=static_cast<Word>((r[record+4]|flags)&0xFF);
    unsigned at=0;Word prev=0;
    for(unsigned i=0;i<old;++i){
        const Word owner=r[0xC95+i];if(!owner||owner>100)return {};
        const Word p=r[0x649+16u*owner]&0xFF;
        if(i&&p<prev)return {};
        if(p<=priority)at=i+1;
        prev=p;
    }
    r[record]=r[table];r[record+1]=r[table+1];r[record+2]=key_low;r[record+3]=key_high;
    r[0x3E00]=static_cast<Word>(*group+2u);r[0x3E01]=static_cast<Word>((*group+2u)>>16);r[0x3E02]=0;r[0x3E03]=0x0DB7;
    r[0xD96]=static_cast<Word>(old+count);
    r[record+4]=static_cast<Word>((r[record+4]&0xEFFF)|(flags&0x8000?0x1000:0)|(flags&0xFF));
    r[record+5]=x;r[record+6]=y;
    r[0xDB5]=old;r[0xDB6]=count;r[0xDB7]=priority;r[0xDB8]=index;
    std::copy_backward(r.begin()+0xC95+at,r.begin()+0xC95+old,r.begin()+0xC95+old+count);
    std::copy_backward(r.begin()+0x255+4u*at,r.begin()+0x255+4u*old,r.begin()+0x255+4u*(old+count));
    for(unsigned i=at;i<at+count;++i){r[0xC95+i]=index+1;std::fill_n(r.begin()+0x255+4u*i,4,Word{0});}
    r[0xD9A]=index;r[0xD99]=at+count;
    r[record+7]=r[record+8]=0xFFFF;
    if(!sprite_animation_00EF45(r,index,0,0))return {};
    r[0x22D5]&=0xFFFE;
    for(unsigned i=0;i<256;++i)if(r[0xC95+i]==index+1)r[0x255+4u*i]=0;
    r[0xD98]=256;r[0x22D5]|=1;r[0x22D3]=0;r[record+4]&=0xDFFF;
    ++r[0xD97];return static_cast<Word>(index);
}
// 02964C: opening and rating scene sprite objects. Registration validates the record address.
inline bool scene_child_02964C(std::span<Word> r,std::span<Word> object,
        Word key_low,Word key_high,std::uint32_t argument) noexcept {
    using namespace menu_native;
    if(object.size()!=5||argument<0x40000||argument>=0x50000||!room(r,argument,6)||
       (r[argument]!=0x4643&&r[argument]!=0x4443)||
       (r[argument+1]!=0xFFFF&&(r[argument+1]<0x465||r[argument+1]>0x46C)))return false;
    const Word x=r[argument+2],y=r[argument+3],animation=r[argument+4],frame=r[argument+5];
    object[0]=key_low;object[1]=key_high;object[2]=0xFFFF;
    const auto slot=allocate_sprite_00F062(r,0x4B,key_low,key_high,x,y);
    if(!slot)return false;
    object[2]=*slot;
    r[0x659+16u*(*slot)]|=0x2000;
    if(!sprite_animation_00EF45(r,*slot,animation,frame)||!transfer_sprite_00DE9C(r,*slot))return false;
    object[3]=animation;object[4]=0;return true;
}
// 026AD5: the mode-1D serialized records use unclassified FFFF and
// 0462..0464 types. No dynamic highlight object/other type is admitted.
inline bool main_menu_child_026AD5(std::span<Word> r,std::span<Word> o,
        Word low,Word high,std::uint32_t argument) noexcept {
    if(o.size()!=6||argument<0x40000||argument>=0x50000||
       !menu_native::room(r,argument,6)||r[argument]!=0x4643)return false;
    const Word type=r[argument+1];
    if(type!=0xFFFF&&(type<0x45D||type>0x464))return false;
    o[0]=low;o[1]=high;o[2]=0xFFFF;
    const auto slot=allocate_sprite_00F062(r,0x46,low,high,r[argument+2],r[argument+3]);
    if(!slot)return false;
    o[2]=*slot;o[3]=0xFFFF;o[4]=r[argument+4];o[5]=0;
    Word animation=o[4];
    switch(type){
    case 0x45D:o[3]=0;break;case 0x45E:o[3]=1;break;case 0x460:o[3]=2;break;case 0x461:o[3]=3;break;
    case 0x45F:o[3]=6;animation=std::array<Word,4>{2,0x3B,0x4F,Word((r[0x3D0B]&15)==14?10:8)}[(r[0x21FF]>>7)&3];break;
    default:break;
    }
    r[0x659+16u*(*slot)]|=0x2000;
    return sprite_animation_00EF45(r,*slot,animation,0)&&transfer_sprite_00DE9C(r,*slot);
}
// 026AD5: stack-local marker records from 01877B, without an invented
// address in cartridge or near RAM. Four words: type, x, y, animation.
inline bool menu_marker_026AD5(std::span<Word> r,std::span<Word> o,
        Word low,Word high,std::span<const Word> record) noexcept {
    if(o.size()!=6||record.size()!=4||(record[0]!=0x8000&&record[0]!=0x8001))return false;
    const auto slot=allocate_sprite_00F062(r,0x46,low,high,record[1],record[2]);
    if(!slot)return false;
    o[0]=low;o[1]=high;o[2]=*slot;o[3]=static_cast<Word>(4+record[0]-0x8000);o[4]=record[3];o[5]=0;
    r[0x659+16u*(*slot)]|=0x2000;
    return sprite_animation_00EF45(r,*slot,o[4],0)&&transfer_sprite_00DE9C(r,*slot);
}
} // namespace care::runtime::startup
