#pragma once
#include <care/runtime/RetailSceneTransfer.hpp>
#include <care/runtime/RetailStartupCore.hpp>

namespace care::runtime::startup {
// 014568: native word arithmetic, with raw unsigned branch comparisons.
// Rejected positions return zero without modifying the camera state.
inline CoreResult position_camera_014568(std::span<Word> r,Word x,Word y) noexcept {
    using menu_native::divide_02B93D;
    if(!near_room(r,0x22DE)||!near_room(r,0x0DD6,0x32))return {};
    const Word right=static_cast<Word>(x+319u),bottom=static_cast<Word>(y+239u);
    const Word width=r[0x0DF2],height=r[0x0DF3];
    // 1457A/14581/14587/1458F and 14597/1459E/145A4/145AC.
    if(!r[0x22D6]){
        if(x>=width||right>=width||y>=height||bottom>=height)return {true,0};
    }else if(x<r[0x22D7]||right>r[0x22D9]||y<r[0x22D8]||bottom>r[0x22DA])return {true,0};
    // Zero divisors and impossible tile widths are outside the admitted retail domain.
    for(unsigned i=0;i<4;++i)if(!r[0x0DFC+i]||r[0x0DFC+i]>64||(!r[0x140A+i/2]&&!r[0x22DB+i]))return {};
    auto div=[&](Word a,Word b){return divide_02B93D(r,a,b)->quotient;};
    auto aligned=[&](Word pos,Word extent,Word unit,Word clamp_unit,Word size){
        Word origin=static_cast<Word>(div(pos,unit)*unsigned(unit));
        if(static_cast<Word>(origin+size)>extent){
            if(extent<size)origin=0;
            else {const Word excess=static_cast<Word>(extent-size);
                const auto q=divide_02B93D(r,excess,clamp_unit).value();
                origin=static_cast<Word>((unsigned(q.quotient)+(q.remainder!=0))*clamp_unit);}
        }
        return origin;
    };
    r[0x22D4]=0xF0;r[0x0DD6]=x;r[0x0DD7]=y;r[0x0DD8]=right;r[0x0DD9]=bottom;
    for(unsigned i=0;i<2;++i){
        const unsigned p=0x0DDE + 8*i;
        if(!r[0x140A+i]){
            r[p+4]=div(x,r[0x22DB+2*i]);r[p+6]=static_cast<Word>(r[p+4]+319u);
            r[p+5]=div(y,r[0x22DC+2*i]);r[p+7]=static_cast<Word>(r[p+5]+239u);
        }
    }
    const Word cx=static_cast<Word>(x+160u),cy=static_cast<Word>(y+129u);
    const bool first=!r[0x0DDA]&&!r[0x0DDB];
    r[0x0DDC]=first?cx:r[0x0DDA];r[0x0DDD]=first?cy:r[0x0DDB];
    r[0x0DDA]=cx;r[0x0DDB]=cy;
    for(unsigned i=0;i<2;++i){
        const unsigned p=0x0DDE + 8*i;
        const Word unit=static_cast<Word>(2u*r[0x0DFC+2*i]);
        r[p]=aligned(r[p+4],width,unit,unit,512);
        r[p+2]=static_cast<Word>(r[p]+511u);
        // 147B6..147D9: second-page edge correction uses FIRST page height.
        r[p+1]=aligned(r[p+5],height,r[0x0DFD+2*i],r[0x0DFD],256);
        r[p+3]=static_cast<Word>(r[p+1]+255u);
    }
    auto activation=[&](Word center,Word extent,Word size,unsigned lo,unsigned hi){
        const Word half=size>>1;
        if(center<half){r[lo]=0;r[hi]=static_cast<Word>(size-1);}
        else if(static_cast<Word>(extent-center)<half){r[lo]=static_cast<Word>(extent-size);r[hi]=static_cast<Word>(extent-1);}
        else {r[lo]=static_cast<Word>(center-half);r[hi]=static_cast<Word>(r[lo]+size-1);}
    };
    activation(cx,width,r[0x0DF4],0x0DEE,0x0DF0);
    activation(cy,height,r[0x0DF5],0x0DEF,0x0DF1);
    r[0x0E00]=static_cast<Word>(cx+r[0x0DF6]);r[0x0E02]=static_cast<Word>(cx+r[0x0DF7]);
    r[0x0E01]=static_cast<Word>(cy+r[0x0DF8]);r[0x0E03]=static_cast<Word>(cy+r[0x0DF9]);
    auto outer=[&](Word center,Word extent,unsigned lo,unsigned hi){
        if(center<256){r[lo]=0;r[hi]=511;}
        else if(static_cast<Word>(extent-center)<256){r[lo]=extent>512?static_cast<Word>(extent-512):0;r[hi]=static_cast<Word>(extent-1);}
        else {r[lo]=static_cast<Word>(center-256);r[hi]=static_cast<Word>(center+255);}
    };
    outer(cx,width,0x0E04,0x0E06);outer(cy,height,0x0E05,0x0E07);
    if(static_cast<Word>(x-r[0x0E04])>95)r[0x0E04]=static_cast<Word>(x-95);
    if(static_cast<Word>(r[0x0E06]-right)>95)r[0x0E06]=static_cast<Word>(right+95);
    if(static_cast<Word>(y-r[0x0E05])>136)r[0x0E05]=static_cast<Word>(y-136);
    if(static_cast<Word>(r[0x0E07]-bottom)>136)r[0x0E07]=static_cast<Word>(bottom+136);
    r[0x140C]=r[0x140D]=256;r[0x22D4]=0;return {true,1};
}
} // namespace care::runtime::startup
