#pragma once
#include <care/runtime/RetailOpeningEvents.hpp>
#include <care/runtime/RetailRootStartup.hpp>
#include <care/runtime/RetailRawRegistry.hpp>
#include <care/runtime/RetailObjectHeap.hpp>

namespace care::runtime::startup {
// 01BD5E / 01BF43: remove matching logical ring entries, moving the
// head for a leading match and shifting subsequent live entries otherwise.
inline bool remove_opening_events(std::span<Word> r,unsigned q,Word low,Word high,
                                  std::optional<Word> event={}) noexcept {
    if(!near_room(r,q,353)||!near_room(r,0x3D21)||r[q]>50||r[q+1]>=50||r[q+2]>=50||
       (r[q+1]+r[q])%50!=r[q+2])return false;
    if(!r[q])return true;
    r[0x3D21]&=0xFFFD;
    unsigned i=0;
    while(i<r[q]){
        const unsigned p=q+3+7u*((r[q+1]+i)%50);
        if(r[p+1]!=low||r[p+2]!=high||(event&&r[p]!=*event)){++i;continue;}
        if(!i)r[q+1]=static_cast<Word>((r[q+1]+1)%50);
        else{
            for(unsigned j=i;j+1<r[q];++j){
                const unsigned a=q+3+7u*((r[q+1]+j)%50),b=q+3+7u*((r[q+1]+j+1)%50);
                std::copy_n(r.begin()+b,7,r.begin()+a);
            }
            r[q+2]=static_cast<Word>((r[q+2]+49)%50);
        }
        --r[q];
    }
    if(!r[q])r[q+1]=r[q+2]=0;
    r[0x3D21]|=2;return true;
}
// 00F1EE -> 00DDD5: cancel the original owner timer, remove pending 103,
// compact both contiguous sprite tables and clear the 16-word owner record.
template<class RouterLike>
inline bool release_opening_sprite(RouterLike& router,std::span<Word> r,Word index) noexcept {
    if(!near_room(r,0x3D21)||index>=100||!r[0xD97]||r[0xD96]>255)return false;
    const unsigned p=0x655+16u*index;
    unsigned first=256,count=0,used=r[0xD96];
    for(unsigned i=0;i<256;++i)if(r[0xC95+i]==index+1){if(first==256)first=i;++count;}
    if(!count||first+count>used)return false;
    for(unsigned i=first;i<first+count;++i)if(r[0xC95+i]!=index+1)return false;
    if(r[p+11]!=0xFFFF&&(r[p+9]!=0xFFFF||r[p+10]!=0xFFFF)){
        const std::array<Word,3> cancel{r[p+2],r[p+3],r[p+11]};
        if(!router.invoke({0x026E30,cancel}))return false;
    }
    if(!remove_opening_events(r,0x1BA4,r[p+2],r[p+3],0x103))return false;
    r[0x22D3]=15;r[0x22D5]&=0xFFFE;
    const unsigned move=used-first-count;
    std::copy_n(r.begin()+0xC95+first+count,move,r.begin()+0xC95+first);
    std::copy_n(r.begin()+0x255+4u*(first+count),4u*move,r.begin()+0x255+4u*first);
    std::fill_n(r.begin()+0xC95+used-count,count,Word{0});
    std::fill_n(r.begin()+0x255+4u*(used-count),4u*count,Word{0});
    r[0xD98]=static_cast<Word>(move);r[0xD99]=static_cast<Word>(count);r[0xD9A]=static_cast<Word>(first);
    r[0xD96]=static_cast<Word>(used-count);--r[0xD97];r[0x22D5]|=1;r[0x22D3]=0;
    std::fill_n(r.begin()+p,16,Word{0});r[p+9]=r[p+10]=r[p+11]=0xFFFF;return true;
}
// Verified class descriptor constructor/destructor pairs from the cartridge.
inline constexpr std::uint32_t alphabet_scene_ctor(Word d) noexcept {
    switch(d){case 0xB801:return 0x022D0F;case 0xB332:return 0x018F3A;case 0xBDD5:return 0x0291D8;case 0xBEC6:return 0x0297BD;case 0xB8A1:return 0x01A6E9;case 0xBE35:return 0x029057;case 0xBD1F:return 0x01FF22;default:return 0;}
}
inline constexpr std::uint32_t alphabet_scene_dtor(Word d) noexcept {
    switch(d){case 0xB801:return 0x022EE0;case 0xB332:return 0x0190E6;case 0xBDD5:return 0x0292FF;case 0xBEC6:return 0x02991B;case 0xB8A1:return 0x01A912;case 0xBE35:return 0x029094;case 0xBD1F:return 0x01FF53;default:return 0;}
}
inline constexpr std::uint32_t number_scene_ctor(Word d) noexcept {
    switch(d){case 0xBEA2:return 0x02992C;case 0xBEAE:return 0x02AC75;case 0xBEBA:return 0x02AA6E;case 0xB1C1:return 0x0136C4;default:return 0;}
}
inline constexpr std::uint32_t number_scene_dtor(Word d) noexcept {
    switch(d){case 0xBEA2:return 0x029A87;case 0xBEAE:return 0x02AD63;case 0xBEBA:return 0x02AB61;case 0xB1C1:return 0x0137FD;case 0xBA2C:return 0x02AF91;case 0xBBC2:return 0x027C40;case 0xBC1B:return 0x02673B;default:return 0;}
}
inline constexpr std::uint32_t shape_scene_ctor(Word d) noexcept {
    switch(d){
    case 0xB97E:return 0x0224CC;case 0xB8E1:return 0x02311C;
    case 0xBEEA:return 0x02AE6F;case 0xBF02:return 0x02B046;
    case 0xB27E:return 0x02053C;case 0xBEF6:return 0x02A160;
    case 0xBDE5:return 0x02A01A;default:return 0;
    }
}
inline constexpr std::uint32_t shape_scene_dtor(Word d) noexcept {
    switch(d){
    case 0xB97E:return 0x0225CB;case 0xB8E1:return 0x023214;
    case 0xBEEA:return 0x02AF50;case 0xBF02:return 0x02B112;
    case 0xB27E:return 0x0206F3;case 0xBEF6:return 0x02A284;
    case 0xBDE5:return 0x02A143;case 0xBAB8:return 0x027E29;default:return 0;
    }
}
// 00CEA0: targeted self-removal permanently disables the matching streamed
// record. Immediate records have no slot; an absent match is valid.
inline bool shape_forget_stream_00CEA0(std::span<Word> r,Word lo,Word hi) noexcept {
    if(!r[0x2085])return true;
    RetailObjectHeap heap;if(!heap.bind_existing(r))return false;
    const Word handle=r[0x2085];const auto p=heap.lock(handle);
    if(!p||!near_room(r,*p,3)||r[*p]>(alphabet_mode(r[0x21FE])?12u:9u)||!near_room(r,*p,3+3u*r[*p]))return false;
    for(unsigned i=0;i<r[*p];++i){
        const unsigned q=*p+3+3*i;
        if(r[q+1]==lo&&r[q+2]==hi){r[q]=2;r[q+1]=r[q+2]=0;break;}
    }
    return heap.unlock(handle)!=RetailObjectHeap::ReleaseResult::Missing;
}
// 021338: raw 21386 invokes the destructor even if its object is already
// locked. In that case heap erase is deferred until the event-loop unlock.
template<class RouterLike>
inline bool release_opening_object(RouterLike& router,std::span<Word> r,Word low,Word high) noexcept {
    if(!valid_registry(r))return false;
    const auto found=find_registry_key_02103D(r,low,high);
    if(!found.ok||found.value==0xFFFF)return false;
    unsigned i=found.value,p=record_at(i);const Word descriptor=r[p],handle=r[p+4];
    const auto key=std::uint32_t(low)|(std::uint32_t(high)<<16);
    const unsigned identity=(low&0x3FFu);
    if((key>>10)!=descriptor||!identity||identity>512||(descriptor!=0xBC6B&&descriptor!=0xB99C&&descriptor!=0xBB92&&descriptor!=0xB4D4&&descriptor!=0xB3A8&&descriptor!=0xB9D8&&descriptor!=0xBC2F&&descriptor!=0xBE15&&descriptor!=0xBE45&&descriptor!=0xB7DD&&!shape_scene_dtor(descriptor)&&!number_scene_dtor(descriptor)&&!alphabet_scene_dtor(descriptor)))return false;
    const auto dtor=menu_native::target(r,r[descriptor+3]);
    if(!dtor||*dtor!=(alphabet_scene_dtor(descriptor)?alphabet_scene_dtor(descriptor):number_scene_dtor(descriptor)?number_scene_dtor(descriptor):shape_scene_dtor(descriptor)?shape_scene_dtor(descriptor):descriptor==0xBC6B?0x029789u:descriptor==0xB99C?0x028AE2u:descriptor==0xBB92?0x026CFCu:descriptor==0xB3A8?0x014DADu:descriptor==0xB9D8?0x017E7Fu:descriptor==0xBC2F?0x02B18Fu:descriptor==0xBE15?0x02741Eu:descriptor==0xBE45?0x028E1Bu:descriptor==0xB7DD?0x0281E1u:0x018744u))return false;
    RetailObjectHeap heap;if(!heap.bind_existing(r))return false;
    const auto existing=heap.locked_payload(handle);
    const auto payload=existing?existing:heap.lock(handle);if(!payload)return false;
    const auto o=heap.locked_words(handle,r[descriptor]);
    const unsigned key_offset=descriptor==0xB3A8?12:descriptor==0xB9D8?16:(descriptor==0xBC2F||descriptor==0xBE15)?2:0;
    if(!o)return false;
    if(descriptor==0xB8E1||descriptor==0xBEEA||descriptor==0xBAB8){
        if((descriptor==0xBEEA&&(*o)[1]>1)||(descriptor==0xBAB8&&(*o)[0]>=4))return false;
        const unsigned k=descriptor==0xB8E1?0x10:descriptor==0xBEEA?0xC+2*(*o)[1]:0x40+4*(*o)[0];
        if(r[k]!=low||r[k+1]!=high)return false;
    }else if(descriptor==0xB1C1||descriptor==0xBA2C||descriptor==0xBBC2){
        const unsigned sprite=(*o)[2];if(sprite>=100)return false;
        const unsigned q=0x655+16*sprite;if(r[q+2]!=low||r[q+3]!=high)return false;
    }else if(descriptor==0xB332||descriptor==0xB8A1||descriptor==0xBE35||descriptor==0xBD1F){
        unsigned k=0;
        if(descriptor==0xB332){if((*o)[0]>1)return false;k=0x1c+5*(*o)[0];}
        else if(descriptor==0xB8A1){if((*o)[3]<1||(*o)[3]>4)return false;k=8+2*(*o)[3];}
        else if(descriptor==0xBE35){if((*o)[0]>=6||(*o)[1]<1||(*o)[1]>4)return false;k=0x26+24*((*o)[1]-1)+4*(*o)[0];}
        else k=8;
        if(r[k]!=low||r[k+1]!=high)return false;
    }else if(o->size()<key_offset+2||(*o)[key_offset]!=low||(*o)[key_offset+1]!=high)return false;
    auto cancel_timer=[&](unsigned k){
        if((*o)[k]==0xFFFF)return true;
        const std::array<Word,3> args{low,high,(*o)[k]};if(!router.invoke({0x026E30,args}))return false;
        (*o)[k]=0xFFFF;return true;
    };
    if(alphabet_scene_dtor(descriptor)){
        Word sprite=0xffff;
        if(descriptor==0xBD1F){if(!cancel_timer(0))return false;}
        else if(descriptor==0xB332)sprite=r[0x1e + 5*(*o)[0]];
        else if(descriptor==0xBE35){const unsigned k=0x26+24*((*o)[1]-1)+4*(*o)[0];sprite=r[k+2];r[k]=r[k+1]=0;}
        else if(descriptor==0xB8A1){for(unsigned j=0;j<6;++j){const unsigned k=0x26+24*((*o)[3]-1)+4*j;if((r[k]||r[k+1])&&!release_opening_object(router,r,r[k],r[k+1]))return false;}sprite=(*o)[0];}
        else sprite=(*o)[2];
        if(sprite!=0xffff&&!release_opening_sprite(router,r,sprite))return false;
    }else if(number_scene_dtor(descriptor)){
        if(descriptor==0xB1C1&&!cancel_timer(19))return false;
        if(descriptor==0xBC1B&&!cancel_timer(3))return false;
        if((*o)[2]!=0xFFFF&&!release_opening_sprite(router,r,(*o)[2]))return false;
        if(descriptor==0xB1C1&&((*o)[0]||(*o)[1])){
            if(!release_opening_object(router,r,(*o)[0],(*o)[1]))return false;
        }
    }else if(descriptor==0xB7DD){
        if((*o)[6]!=0xFFFF&&!release_opening_sprite(router,r,(*o)[6]))return false;
    }else if(shape_scene_dtor(descriptor)){
        if(descriptor==0xB8E1&&!cancel_timer(1))return false;
        const unsigned k=descriptor==0xB8E1||descriptor==0xBEEA?0:descriptor==0xBAB8?1:2;
        if((*o)[k]!=0xFFFF&&!release_opening_sprite(router,r,(*o)[k]))return false;
    }else if(descriptor==0xB3A8){
        if(!cancel_timer(9)||!cancel_timer(10))return false;
        if((*o)[11]!=0xFFFF&&!release_opening_sprite(router,r,(*o)[11]))return false;
    }else if(descriptor==0xB9D8){
        for(unsigned k:{0u,1u,2u,4u,3u,6u,5u})if(!cancel_timer(k))return false;
    }else if(descriptor==0xBE45){if(!cancel_timer(2))return false;
    }else if(descriptor==0xBC2F||descriptor==0xBE15){if((*o)[1]!=0xFFFF&&!release_opening_sprite(router,r,(*o)[1]))return false;
    }else if(descriptor==0xB4D4){
        for(unsigned k=9;k<15;k+=2){const Word lo=(*o)[k],hi=(*o)[k+1];
            if(lo||hi){const auto child=find_registry_key_02103D(r,lo,hi);
                if(!child.ok||child.value==0xFFFF||r[record_at(child.value)]!=0xBB92||!release_opening_object(router,r,lo,hi))return false;}}
    }else if(descriptor==0xBC6B||descriptor==0xBB92){if((*o)[2]!=0xFFFF&&!release_opening_sprite(router,r,(*o)[2]))return false;}
    else if((*o)[3]!=0xFFFF){const std::array<Word,3> cancel{low,high,(*o)[3]};if(!router.invoke({0x026E30,cancel}))return false;}
    if(!existing&&heap.unlock(handle)==RetailObjectHeap::ReleaseResult::Missing)return false;
    if(heap.erase(handle)==RetailObjectHeap::ReleaseResult::Missing)return false;
    const auto current=find_registry_key_02103D(r,low,high);
    if(!current.ok||current.value==0xFFFF)return false;
    i=current.value;p=record_at(i);
    if(r[0x1D06]>=i){if(!r[0x1D06]&&!i){r[0x1F10]=1;r[0x1D08]=r[0x1D09]=0;}else --r[0x1D06];}
    --r[RegistryCount];
    std::copy_n(r.begin()+p+5,5u*(r[RegistryCount]-i),r.begin()+p);
    std::fill_n(r.begin()+record_at(r[RegistryCount]),5,Word{0});
    r[0x1F05]=static_cast<Word>(i);r[0x1F08]=static_cast<Word>(i);r[0x1F06]=static_cast<Word>(identity);
    r[0x1A23+(identity-1)/16]&=static_cast<Word>(~(0x8000u>>((identity-1)%16)));
    return remove_opening_events(r,0x1BA4,low,high)&&remove_opening_events(r,0x1A43,low,high)&&valid_registry(r);
}
// 024E10, opening and admitted menu modes. Original 00C926 posts broadcast 101 and
// a root-targeted 102 before the fade; destruction runs on the event loop.
template<class RouterLike>
inline bool leave_opening_024E10(RouterLike& router,std::span<Word> r,std::span<Word> root) noexcept {
    if(root.size()!=10||r[0x21FE]!=root[8]||!admitted_scene_mode(root[8])||root[0]!=(number_matching_mode(root[8])?7:shape_sorter_mode(root[8])?5:(root[8]==0x13||alphabet_mode(root[8]))?2:1)||(r[0x2085]&&!rating_mode(root[8])&&!shape_sorter_mode(root[8])&&!alphabet_mode(root[8]))||!root[6]||root[6]>32)return false;
    const auto mode=menu_native::read_mode(r,root[3]);if(!mode)return false;
    root[4]=static_cast<Word>(mode->index);
    RetailObjectHeap heap;if(!heap.bind_existing(r))return false;
    const Word list=root[1],count=root[0];const auto ptr=heap.lock(list);if(!ptr||!near_room(r,*ptr,2u*count))return false;
    root[0]=0;
    for(unsigned i=0;i<count;++i)if(!release_opening_object(router,r,r[*ptr+2*i],r[*ptr+2*i+1]))return false;
    if(heap.unlock(list)==RetailObjectHeap::ReleaseResult::Missing||heap.erase(list)==RetailObjectHeap::ReleaseResult::Missing)return false;
    // 00C926 discards the streamed-record heap before broadcasting teardown.
    if(r[0x2085]&&heap.erase(r[0x2085])==RetailObjectHeap::ReleaseResult::Missing)return false;
    std::fill_n(r.begin()+0x201D,0x20,Word{0});std::fill_n(r.begin()+0x203D,0x14,Word{0});
    r[0x2051]=r[0x2085]=r[0x201A]=r[0x2053]=0;r[0x2086]=r[0x2087]=0xFFFF;
    const std::array<Word,7> leaving{0x101,0,0,0,0,0,0};
    const std::array<Word,7> next{0x102,r[0x2209],r[0x220A],0,0,0,0};
    if(!router.invoke({0x01C278,leaving})||!router.invoke({0x01C278,next}))return false;
    r[0x22D4]=0xF0;
    // 00D88A/00D8E5, direction 1, ending with 00D9A4(7FFF).
    const auto palette=menu_native::far(r[0xADA7+2u*root[8]],r[0xADA8+2u*root[8]]);
    if(!palette||!menu_native::room(r,*palette+0x2C,256))return false;
    const unsigned step=32u/root[6];
    auto fade=[&](unsigned f){++r[0x1408];for(unsigned i=0;i<256;++i){
        const Word c=r[*palette+0x2C+i];Word out=c&0x8000;
        for(unsigned shift:{0u,5u,10u}){const unsigned v=(c>>shift)&31u;out|=static_cast<Word>((v+((31u-v)*f>>5))<<shift);}r[0x2B00+i]=out;}};
    for(unsigned f=0;f<31;f+=step)fade(f);
    fade(31);++r[0x1408];std::fill_n(r.begin()+0x2B00,256,Word{0x7FFF});
    const std::array<Word,1> stop{15};
    if(!router.invoke({0x025B3F,stop}))return false;
    return !root[8]||root[8]==0x1A||router.invoke({0x01C954,{}});
}
} // namespace care::runtime::startup
