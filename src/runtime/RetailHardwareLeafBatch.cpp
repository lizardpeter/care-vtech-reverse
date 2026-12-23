#include <care/runtime/RetailHardwareLeafBatch.hpp>
#include <array>
#include <cstdint>

namespace care::runtime::leaf {
namespace {
[[nodiscard]] bool range(State& s,std::uint32_t start,std::uint32_t count=1) noexcept {
    return start<=s.ram.size() && count<=s.ram.size()-start;
}
[[nodiscard]] Result done(Word value=0) noexcept {return {true,value};}
}
// Each function below corresponds to an original Ghidra leaf function in
// the verified LOW ROM. State::ram is indexed in original 16-bit word units;
// a[0..3] are caller-provided registers. Unresolved pointer registers and
// true retail overflow behavior require emulator-assisted checking.
Result fn_00A3CD(State& s,Args) noexcept {
    if(!range(s,0x2232)||!range(s,0x3405))return {};
    if((s.ram[0x2232]&0x401)==0x401){s.ram[0x3405]=0xc000;s.ram[0x2232]&=0xfbff;}
    return done();
}
Result fn_00A3E4(State& s,Args) noexcept {
    if(!range(s,0x2232)||!range(s,0x3405)||!range(s,0x3400)||!range(s,0x340f)||!range(s,0x220d))return {};
    if(s.ram[0x2232]&1){
        s.ram[0x3405]=s.ram[0x2232]&0x4000;
        s.ram[0x2232]&=0xfdfe;
        s.ram[0x3400]=s.ram[0x340f]&static_cast<Word>(~s.ram[0x220d]);
    }
    return done();
}
Result object_body_00A792(State& s,Args) noexcept {
    if(s.object.size()<2||!range(s,0x2237,2)||!range(s,0x2232))return {};
    s.ram[0x2237]=s.object[0];s.ram[0x2238]=s.object[1];s.ram[0x2232]|=0x100;
    return done();
}
Result fn_00A792(State& s,Args a) noexcept {return direct::call_with_object(s,a,0,false,&object_body_00A792);}
Result fn_00A7B1(State& s,Args) noexcept {
    if(!range(s,0x223b)||!range(s,0x223d,2))return {};
    // The original casts the product to a 16-bit uint BEFORE shifting.
    const Word product=static_cast<Word>(
        static_cast<std::uint32_t>(s.ram[0x223d])*2u*s.ram[0x223e]*2u);
    return done(static_cast<Word>((product>>9)|(static_cast<std::uint32_t>(s.ram[0x223b])<<8)));
}
Result fn_00AC0E(State& s,Args) noexcept {
    if(!range(s,0x3d21)||!range(s,0x3d0b,5))return {};
    s.ram[0x3d21]&=0xedff;s.ram[0x3d0e]|=0xf700;s.ram[0x3d0d]|=0xf700;
    s.ram[0x3d0b]=s.ram[0x3d0c]&0x68ff;s.ram[0x3d0f]&=0x08ff;
    return done();
}
Result fn_00D9E4(State& s,Args a) noexcept {
    if(!range(s,0x201b)||!range(s,0x2813)||!range(s,0x2819))return {};
    if(static_cast<Word>(a[0]-1)<2){s.ram[0x201b]=0;s.ram[a[0]==1?0x2813:0x2819]|=0x10;}
    return done();
}
Result fn_01670C(State& s,Args) noexcept {
    if(!range(s,0x2306))return {};
    // Signed compare (JG): 0x8000.. counts as negative and yields 1. For
    // x > 14 the original loop returns 2 + (x-15)/23 (x=15 -> 2, x=38 -> 3).
    const auto x=static_cast<std::int16_t>(s.ram[0x2306]);
    return done(x<=14?1:static_cast<Word>(2+(x-15)/23));
}
Result fn_017566(State& s,Args a) noexcept {
    if(!range(s,0x3d02,5))return {};
    if(s.ram[0x3d06]&0x80)s.ram[0x3d02]|=0x8000;
    else s.ram[0x3d02]&=0x7fff;
    s.ram[0x3d03]|=0x8000;s.ram[0x3d04]|=0x8000;
    return done(a[0]);
}
Result object_body_01BD3D(State& s,Args) noexcept {
    if(s.object.size()<3||!range(s,0x3d21))return {};
    s.ram[0x3d21]&=0xfffd;
    s.object[0]=0;s.object[1]=0;s.object[2]=0;
    s.ram[0x3d21]|=2;
    return done();
}
Result fn_01BD3D(State& s,Args a) noexcept {return direct::call_with_object(s,a,0,false,&object_body_01BD3D);}
Result fn_01FEC0(State& s,Args) noexcept {
    if(!range(s,0x27f0,10))return {};
    constexpr std::array<Word,10> v{0x38,0x30,0x39,0x32,0x31,0x38,0x30,0x30,0x30,0x30};
    for(unsigned i=0;i<v.size();++i)s.ram[0x27f0+i]=v[i];
    return done();
}
Result fn_01FED6(State& s,Args) noexcept {
    if(!range(s,0x27e0,10))return {};
    constexpr std::array<Word,10> v{0x38,0x30,0x39,0x32,0x31,0x38,0x30,0x30,0x30,0x30};
    for(unsigned i=0;i<v.size();++i)s.ram[0x27e0+i]=v[i];
    return done();
}
Result fn_02181C(State& s,Args a) noexcept {
    if(!range(s,0x3e00,4))return {};
    s.ram[0x3e01]=a[1];s.ram[0x3e00]=a[2];s.ram[0x3e03]=a[0];s.ram[0x3e02]=a[3];
    return done();
}
Result fn_02436B(State& s,Args) noexcept {
    if(!range(s,0x21ce,2)||!range(s,0x651,4))return {};
    if(s.ram[0x21ce]>1&&s.ram[0x21cf]>0x13){
        s.ram[0x651]=0x815;s.ram[0x652]=100;s.ram[0x653]=0x6e;s.ram[0x654]=0x3061;
    }else s.ram[0x651]=0;
    return done();
}
Result fn_024393(State& s,Args) noexcept {
    if(!range(s,0x21ce,2)||!range(s,0x2ffc,4))return {};
    if(s.ram[0x21ce]>1&&s.ram[0x21cf]>0x13){
        s.ram[0x2ffc]=0x815;s.ram[0x2ffd]=100;s.ram[0x2ffe]=0x6e;s.ram[0x2fff]=0x3061;
    }else s.ram[0x2ffc]=0;
    return done();
}
Result fn_025B92(State& s,Args a) noexcept {
    if(!range(s,0x3d00,0x10))return {};
    s.ram[0x3d00]=8;s.ram[0x3d04]=0x3000;s.ram[0x3d03]=0x3000;
    s.ram[0x3d01]=0xcfff;s.ram[0x3d05]=0;s.ram[0x3d0a]=7;
    s.ram[0x3d08]=0x17;s.ram[0x3d09]=0x17;s.ram[0x3d06]=0xff;
    s.ram[0x3d0e]=0x88c0;s.ram[0x3d0d]=0x88c0;
    s.ram[0x3d0b]=0xf77f;s.ram[0x3d0f]=0;
    return done(a[0]);
}
Result fn_025BD6(State& s,Args a) noexcept {
    if(!range(s,0x3d01,0xf))return {};
    s.ram[0x3d0c]&=0xf7ff;s.ram[0x3d03]=0xffff;s.ram[0x3d04]=0xffff;
    s.ram[0x3d01]=0;s.ram[0x3d05]=0;s.ram[0x3d09]=0xbf;
    s.ram[0x3d08]=0x3f;s.ram[0x3d06]=0xe7;s.ram[0x3d0d]=0xdfff;
    s.ram[0x3d0e]=0xffff;s.ram[0x3d0b]=0xf700;
    return done(a[0]);
}
Result fn_025E17(State& s,Args a) noexcept {
    if(!range(s,0x3d20))return {};
    s.ram[0x3d20]&=0x7fff;return done(a[0]);
}
Result fn_025E20(State& s,Args a) noexcept {
    if(!range(s,0x3d24))return {};
    s.ram[0x3d24]=0x55aa;return done(a[0]);
}
Result fn_02B2D8(State& s,Args) noexcept {
    if(!range(s,0x3d27)||!range(s,0x22fc)||!range(s,0x22f4,8)||!range(s,0x3d25))return {};
    if(s.ram[0x3d27]&0x8000){
        if(s.ram[0x22fc]>=8)return {};
        s.ram[0x22f4+s.ram[0x22fc]]=s.ram[0x3d27]&0x3ff;
        s.ram[0x22fc]=static_cast<Word>((s.ram[0x22fc]+1)&7);
    }
    s.ram[0x3d25]|=0x2000;
    return done();
}
Result fn_02B878(State& s,Args a) noexcept {
    if(!range(s,0x3d10)||!range(s,0x3d21))return {};
    s.ram[0x3d10]=static_cast<Word>((s.ram[0x3d10]&0xfff3)|4);
    s.ram[0x3d21]|=2;
    return done(a[0]);
}
Result fn_02B209(State& s,Args a) noexcept {
    if(!range(s,0x2176,2)||!range(s,0x2144,50))return {};
    const Word h=s.ram[0x2176],t=s.ram[0x2177];
    if(h==t)return done(a[0]);
    if(h>=50)return {};
    s.ram[0x2176]=static_cast<Word>((h+1)%50);
    return done(s.ram[0x2144+h]);
}
Result fn_02B224(State& s,Args a) noexcept {
    if(!range(s,0x2177)||!range(s,0x2144,50))return {};
    const Word t=s.ram[0x2177];if(t>=50)return {};
    s.ram[0x2144+t]=a[0];s.ram[0x2177]=static_cast<Word>((t+1)%50);
    return done();
}
Result fn_02AD74(State& s,Args) noexcept {
    if(!range(s,0x86)||!range(s,0x88,4)||!range(s,0x90)||!range(s,0x21fd)||!range(s,0x3d2c,2))return {};
    s.ram[0x90]=0;
    s.ram[0x86]=(s.ram[0x21fd]&1)?static_cast<Word>(((s.ram[0x3d2c]+s.ram[0x3d2d])&1)<<8):0;
    s.ram[0x89]=(s.ram[0x21fd]&1)?0xf:10;
    s.ram[0x88]=s.ram[0x89];
    if((s.ram[0x21fd]&2)==0)s.ram[0x89]=0;
    s.ram[0x8b]=0;s.ram[0x8a]=0;
    return done();
}
Result fn_02BAB9(State& s,Args a) noexcept {
    if(!range(s,0x2201))return {};
    s.ram[0x2201]=a[1];return done();
}
namespace {
const Entry entries[] = {
  {0x00A3CD,&fn_00A3CD},
  {0x00A3E4,&fn_00A3E4},
  {0x00A792,&fn_00A792},
  {0x00A7B1,&fn_00A7B1},
  {0x00AC0E,&fn_00AC0E},
  {0x00D9E4,&fn_00D9E4},
  {0x01670C,&fn_01670C},
  {0x017566,&fn_017566},
  {0x01BD3D,&fn_01BD3D},
  {0x01FEC0,&fn_01FEC0},
  {0x01FED6,&fn_01FED6},
  {0x02181C,&fn_02181C},
  {0x02436B,&fn_02436B},
  {0x024393,&fn_024393},
  {0x025B92,&fn_025B92},
  {0x025BD6,&fn_025BD6},
  {0x025E17,&fn_025E17},
  {0x025E20,&fn_025E20},
  {0x02AD74,&fn_02AD74},
  {0x02B209,&fn_02B209},
  {0x02B224,&fn_02B224},
  {0x02B2D8,&fn_02B2D8},
  {0x02B878,&fn_02B878},
  {0x02BAB9,&fn_02BAB9},
};}
std::span<const Entry> functions() noexcept {return entries;}
}
