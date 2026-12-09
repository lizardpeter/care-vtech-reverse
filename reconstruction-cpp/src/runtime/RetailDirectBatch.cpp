#include <care/runtime/RetailDirectBatch.hpp>
#include <algorithm>
namespace care::runtime::direct {
namespace {
[[nodiscard]] bool object_range(State& s,std::size_t start,std::size_t count)noexcept{return start<=s.object.size()&&count<=s.object.size()-start;}
[[nodiscard]] bool ram_range(State& s,std::size_t start,std::size_t count)noexcept{return start<=s.ram.size()&&count<=s.ram.size()-start;}
[[nodiscard]] Result object_write(State& s,std::size_t o,Word v)noexcept{if(!object_range(s,o,1))return {};s.object[o]=v;return {true,0};}
[[nodiscard]] Result ram_write(State& s,std::size_t o,Word v,Word r=0)noexcept{if(!ram_range(s,o,1))return {};s.ram[o]=v;return {true,r};}
[[nodiscard]] Word ram_read(State& s,std::size_t o)noexcept{return ram_range(s,o,1)?s.ram[o]:0;}
[[nodiscard]] Result ram_result(State& s,std::size_t o)noexcept{if(!ram_range(s,o,1))return {};return {true,s.ram[o]};}
[[nodiscard]] Result ram_result_mask(State& s,std::size_t o,Word mask)noexcept{auto r=ram_result(s,o);if(r.ok)r.value&=mask;return r;}
[[nodiscard]] Result ram_result_mask_xor(State& s,std::size_t o,Word mask)noexcept{auto r=ram_result_mask(s,o,mask);if(r.ok)r.value^=mask;return r;}
[[nodiscard]] Result ram_result_bool(State& s,std::size_t o,Word mask)noexcept{auto r=ram_result_mask(s,o,mask);if(r.ok)r.value=r.value!=0;return r;}
}
Result call_with_object(State& s,Args a,unsigned pointer_arg,bool keep_pointer,Fn body)noexcept{
    // Objects live in RAM (below 0x8000). The view stops at the end of RAM, so
    // a pointer outside it, or a field past it (where the original's 16-bit
    // address arithmetic would wrap or reach the cartridge), is refused
    // instead of touching unrelated memory.
    const std::size_t at=a[pointer_arg];
    if(at>=RamWords||s.ram.size()<RamWords)return {};
    State object{s.ram.subspan(at,std::min(ObjectWindowWords,RamWords-at)),s.ram};
    if(keep_pointer)return body(object,a);
    Args rest{};unsigned j=0;
    for(unsigned i=0;i<a.size();++i)if(i!=pointer_arg)rest[j++]=a[i];
    return body(object,rest);
}
// Original ROM µ'nSP function 0x00A382 (multi-statement).
Result fn_00A382(State& s,Args a)noexcept{if(!ram_range(s,0x2232,5)||!ram_range(s,0x3404,2))return {};s.ram[0x2232]=static_cast<Word>(s.ram[0x2232]|((a[2]&1)?0x201:1));s.ram[0x2235]=a[0];s.ram[0x2233]=a[0];s.ram[0x2236]=a[1];s.ram[0x2234]=a[1];s.ram[0x3404]=0x160;s.ram[0x3405]=0xc000;return {true,0};}
// Original ROM µ'nSP function 0x00A655 (global-get).
Result fn_00A655(State& s,Args a)noexcept{return ram_result(s,0x2232);}
// Original ROM µ'nSP function 0x00A772 (global-store).
Result fn_00A772(State& s,Args a)noexcept{return ram_write(s,0x220D,a[0]);}
// Original ROM µ'nSP function 0x00A7C2 (multi-statement).
Result fn_00A7C2(State& s,Args a)noexcept{return ram_write(s,0x225E,static_cast<Word>(a[0]&0x7f));}
// Original ROM µ'nSP function 0x00ACB3 (global-get).
Result fn_00ACB3(State& s,Args a)noexcept{return ram_result(s,0x225E);}
// Original ROM µ'nSP function 0x00CB29 (global-store).
Result fn_00CB29(State& s,Args a)noexcept{return ram_write(s,0x2099,a[0]);}
// Original ROM µ'nSP function 0x00D9D4 (global-store).
Result fn_00D9D4(State& s,Args a)noexcept{return ram_write(s,0x201A,static_cast<Word>(1));}
// Original ROM µ'nSP function 0x00D9DC (global-store).
Result fn_00D9DC(State& s,Args a)noexcept{return ram_write(s,0x201A,static_cast<Word>(0));}
// Original ROM µ'nSP function 0x00DA01 (multi-statement).
Result fn_00DA01(State& s,Args a)noexcept{if(!ram_range(s,0x201b,1)||!ram_range(s,0x2813,1)||!ram_range(s,0x2819,1))return {};s.ram[0x201b]=0xffff;s.ram[0x2813]&=0xffef;s.ram[0x2819]&=0xffef;return {true,0};}
// Original ROM µ'nSP function 0x00DCF2 (multi-statement).
Result fn_00DCF2(State& s,Args a)noexcept{if (static_cast<Word>(a[0]-1U)>=2U) return {true,0}; return ram_write(s,0x2019,a[0],1);}
// Original ROM µ'nSP function 0x011005 (object-field).
Result object_body_011005(State& s,Args a)noexcept{return object_write(s,14,static_cast<Word>(a[0]));}
Result fn_011005(State& s,Args a)noexcept{return call_with_object(s,a,0,false,&object_body_011005);}
// Original ROM µ'nSP function 0x013FF4 (multi-statement).
Result object_body_013FF4(State& s,Args a)noexcept{if(!object_range(s,6,2))return {};s.object[6]=1;s.object[7]=0xffff;return {true,0};}
Result fn_013FF4(State& s,Args a)noexcept{return call_with_object(s,a,0,false,&object_body_013FF4);}
// Original ROM µ'nSP function 0x0149BD (multi-statement).
Result fn_0149BD(State& s,Args a)noexcept{if(!ram_range(s,0xdd6,4)||!ram_range(s,0x140e,4))return {};for(int i=0;i<4;i++)s.ram[0x140e + i]=s.ram[0xdd6 + i];return {true,0};}
// Original ROM µ'nSP function 0x014A46 (global-store).
Result fn_014A46(State& s,Args a)noexcept{return ram_write(s,0x22D6,static_cast<Word>(0));}
// Original ROM µ'nSP function 0x014A4E (multi-statement).
Result fn_014A4E(State& s,Args a)noexcept{if (static_cast<Word>(a[0]-1U)>=2U) return {true,0}; return ram_write(s,static_cast<Word>(0x1409+a[0]),1);}
// Original ROM µ'nSP function 0x014A5E (multi-statement).
Result fn_014A5E(State& s,Args a)noexcept{if (static_cast<Word>(a[0]-1U)>=2U) return {true,0}; return ram_write(s,static_cast<Word>(0x1409+a[0]),0);}
// Original ROM µ'nSP function 0x014C09 (multi-statement).
Result fn_014C09(State& s,Args a)noexcept{return ram_write(s,(a[1]==1 ? (a[2]==0?0x22db:0x22dc) : (a[2]==0?0x22dd:0x22de)),a[0]);}
// Original ROM µ'nSP function 0x014C30 (multi-statement).
Result fn_014C30(State& s,Args a)noexcept{if(!ram_range(s,0xdf6,4))return {};s.ram[0xdf6]=static_cast<Word>(a[0]-0xa0);s.ram[0xdf7]=static_cast<Word>(a[2]-0xa0);s.ram[0xdf8]=static_cast<Word>(a[1]-0x77);s.ram[0xdf9]=static_cast<Word>(a[3]-0x77);return {true,0};}
// Original ROM µ'nSP function 0x014F43 (multi-statement).
Result object_body_014F43(State& s,Args a)noexcept{if(!object_range(s,0,1))return {};if(s.object[0]==0x1d)s.object[0]=0x17;return {true,0};}
Result fn_014F43(State& s,Args a)noexcept{return call_with_object(s,a,0,false,&object_body_014F43);}
// Original ROM µ'nSP function 0x0156B4 (global-store).
Result fn_0156B4(State& s,Args a)noexcept{return ram_write(s,0x0012,a[0]);}
// Original ROM µ'nSP function 0x015797 (global-or).
Result fn_015797(State& s,Args a)noexcept{return ram_write(s,0x0008,static_cast<Word>(ram_read(s,0x0008) | 0x1));}
// Original ROM µ'nSP function 0x0157A1 (global-and).
Result fn_0157A1(State& s,Args a)noexcept{return ram_write(s,0x0008,static_cast<Word>(ram_read(s,0x0008) & 0xfffe));}
// Original ROM µ'nSP function 0x016D2A (multi-statement).
// ROM: cmp 2 / JAE, cmp 3 / JA, cmp 15 / JNE -> 2, 3 and 15 become 1. The
// Ghidra corpus shows `2 < x` because its unSP module drops the +1 from the
// subtract carry (see docs/VERIFICATION.md); the differential test proves 2.
Result object_body_016D2A(State& s,Args a)noexcept{if(!object_range(s,0,1))return {};const Word x=s.object[0];if(x==2||x==3||x==0xf)s.object[0]=1;return {true,0};}
Result fn_016D2A(State& s,Args a)noexcept{return call_with_object(s,a,0,false,&object_body_016D2A);}
// Original ROM µ'nSP function 0x016E61 (multi-statement).
Result object_body_016E61(State& s,Args a)noexcept{if(!object_range(s,9,2))return {};s.object[9]=0;s.object[10]=0;return {true,0};}
Result fn_016E61(State& s,Args a)noexcept{return call_with_object(s,a,0,false,&object_body_016E61);}
// Original ROM µ'nSP function 0x0174DC (multi-statement).
Result fn_0174DC(State& s,Args a)noexcept{if(!ram_range(s,0x3e00,4))return {};s.ram[0x3e01]=a[1];s.ram[0x3e00]=a[2];s.ram[0x3e03]=a[0];s.ram[0x3e02]=a[3];return {true,0};}
// Original ROM µ'nSP function 0x0174ED (multi-statement).
Result fn_0174ED(State& s,Args a)noexcept{if(!ram_range(s,0x3e00,4))return {};s.ram[0x3e01]=a[2];s.ram[0x3e00]=a[1];s.ram[0x3e03]=a[0];s.ram[0x3e02]=a[3];return {true,0};}
// Original ROM µ'nSP function 0x018B53 (object-field).
Result object_body_018B53(State& s,Args a)noexcept{return object_write(s,2,static_cast<Word>(1));}
Result fn_018B53(State& s,Args a)noexcept{return call_with_object(s,a,0,false,&object_body_018B53);}
// Original ROM µ'nSP function 0x01A94B (object-field).
Result object_body_01A94B(State& s,Args a)noexcept{return object_write(s,8,static_cast<Word>(1));}
Result fn_01A94B(State& s,Args a)noexcept{return call_with_object(s,a,0,false,&object_body_01A94B);}
// Original ROM µ'nSP function 0x01B6A8 (object-field).
Result object_body_01B6A8(State& s,Args a)noexcept{return object_write(s,2,static_cast<Word>(0xffff));}
Result fn_01B6A8(State& s,Args a)noexcept{return call_with_object(s,a,0,false,&object_body_01B6A8);}
// Original ROM µ'nSP function 0x01B6E2 (object-field).
Result object_body_01B6E2(State& s,Args a)noexcept{return object_write(s,21,static_cast<Word>(1));}
Result fn_01B6E2(State& s,Args a)noexcept{return call_with_object(s,a,0,false,&object_body_01B6E2);}
// Original ROM µ'nSP function 0x01C709 (global-get).
Result fn_01C709(State& s,Args a)noexcept{return ram_result(s,0x219B);}
// Original ROM µ'nSP function 0x01C904 (multi-statement).
Result fn_01C904(State& s,Args a)noexcept{auto v=static_cast<std::int16_t>(a[1]);auto x=static_cast<std::int16_t>(a[0]);auto y=static_cast<std::int16_t>(a[2]);if(x<=v)v=x;if(y<=v)y=v;return {true,static_cast<Word>(y)};}
// Original ROM µ'nSP function 0x01C98E (global-getmask).
Result fn_01C98E(State& s,Args a)noexcept{return ram_result_mask(s,0x3401,0x7f);}
// Original ROM µ'nSP function 0x01D238 (object-field).
Result object_body_01D238(State& s,Args a)noexcept{return object_write(s,5,static_cast<Word>(1));}
Result fn_01D238(State& s,Args a)noexcept{return call_with_object(s,a,0,false,&object_body_01D238);}
// Original ROM µ'nSP function 0x01D77D (global-store).
Result fn_01D77D(State& s,Args a)noexcept{return ram_write(s,0x2302,a[0]);}
// Original ROM µ'nSP function 0x01E9BE (multi-statement).
Result fn_01E9BE(State& s,Args a)noexcept{if(!ram_range(s,0x66,2))return {};s.ram[0x66]=a[1];s.ram[0x67]=a[2];return {true,0};}
// Original ROM µ'nSP function 0x01ED63 (multi-statement).
Result object_body_01ED63(State& s,Args a)noexcept{if(!object_range(s,5,3))return {};s.object[6]=a[0];s.object[7]=a[1];s.object[5]=a[2];return {true,0};}
Result fn_01ED63(State& s,Args a)noexcept{return call_with_object(s,a,0,false,&object_body_01ED63);}
// Original ROM µ'nSP function 0x01F9CA (object-field).
Result object_body_01F9CA(State& s,Args a)noexcept{return object_write(s,15,static_cast<Word>(1));}
Result fn_01F9CA(State& s,Args a)noexcept{return call_with_object(s,a,0,false,&object_body_01F9CA);}
// Original ROM µ'nSP function 0x01FBEE (multi-statement).
Result object_body_01FBEE(State& s,Args a)noexcept{if(!object_range(s,0,1))return {};if(s.object[0]==4)s.object[0]=1;return {true,0};}
Result fn_01FBEE(State& s,Args a)noexcept{return call_with_object(s,a,0,false,&object_body_01FBEE);}
// Original ROM µ'nSP function 0x020D74 (object-field).
Result object_body_020D74(State& s,Args a)noexcept{return object_write(s,8,static_cast<Word>(1));}
Result fn_020D74(State& s,Args a)noexcept{return call_with_object(s,a,0,false,&object_body_020D74);}
// Original ROM µ'nSP function 0x021EB3 (object-field).
Result object_body_021EB3(State& s,Args a)noexcept{return object_write(s,11,static_cast<Word>(1));}
Result fn_021EB3(State& s,Args a)noexcept{return call_with_object(s,a,0,false,&object_body_021EB3);}
// Original ROM µ'nSP function 0x0225DC (object-field).
Result object_body_0225DC(State& s,Args a)noexcept{return object_write(s,7,static_cast<Word>(1));}
Result fn_0225DC(State& s,Args a)noexcept{return call_with_object(s,a,0,false,&object_body_0225DC);}
// Original ROM µ'nSP function 0x022A55 (object-field).
Result object_body_022A55(State& s,Args a)noexcept{return object_write(s,19,static_cast<Word>(1));}
Result fn_022A55(State& s,Args a)noexcept{return call_with_object(s,a,0,false,&object_body_022A55);}
// Original ROM µ'nSP function 0x022A5E (object-field).
Result object_body_022A5E(State& s,Args a)noexcept{return object_write(s,19,static_cast<Word>(0));}
Result fn_022A5E(State& s,Args a)noexcept{return call_with_object(s,a,0,false,&object_body_022A5E);}
// Original ROM µ'nSP function 0x022EF1 (object-field).
Result object_body_022EF1(State& s,Args a)noexcept{return object_write(s,9,static_cast<Word>(1));}
Result fn_022EF1(State& s,Args a)noexcept{return call_with_object(s,a,0,false,&object_body_022EF1);}
// Original ROM µ'nSP function 0x023238 (object-field).
Result object_body_023238(State& s,Args a)noexcept{return object_write(s,34,static_cast<Word>(1));}
Result fn_023238(State& s,Args a)noexcept{return call_with_object(s,a,0,false,&object_body_023238);}
// Original ROM µ'nSP function 0x023241 (object-field).
Result object_body_023241(State& s,Args a)noexcept{return object_write(s,34,static_cast<Word>(0));}
Result fn_023241(State& s,Args a)noexcept{return call_with_object(s,a,0,false,&object_body_023241);}
// Original ROM µ'nSP function 0x023601 (object-field).
Result object_body_023601(State& s,Args a)noexcept{return object_write(s,5,static_cast<Word>(1));}
Result fn_023601(State& s,Args a)noexcept{return call_with_object(s,a,0,false,&object_body_023601);}
// Original ROM µ'nSP function 0x023988 (object-field).
Result object_body_023988(State& s,Args a)noexcept{return object_write(s,16,static_cast<Word>(1));}
Result fn_023988(State& s,Args a)noexcept{return call_with_object(s,a,0,false,&object_body_023988);}
// Original ROM µ'nSP function 0x02469C (object-field).
Result object_body_02469C(State& s,Args a)noexcept{return object_write(s,5,static_cast<Word>(1));}
Result fn_02469C(State& s,Args a)noexcept{return call_with_object(s,a,0,false,&object_body_02469C);}
// Original ROM µ'nSP function 0x0252C4 (object-field).
Result object_body_0252C4(State& s,Args a)noexcept{return object_write(s,9,static_cast<Word>(1));}
Result fn_0252C4(State& s,Args a)noexcept{return call_with_object(s,a,0,false,&object_body_0252C4);}
// Original ROM µ'nSP function 0x0256C7 (multi-statement).
Result object_body_0256C7(State& s,Args a)noexcept{if(!object_range(s,0xd,1))return {};auto v=s.object[0xd];if(v>3&&v!=0x14)s.object[0xd]=0x14;return {true,0};}
Result fn_0256C7(State& s,Args a)noexcept{return call_with_object(s,a,0,false,&object_body_0256C7);}
// Original ROM µ'nSP function 0x025C9F (multi-statement).
Result fn_025C9F(State& s,Args a)noexcept{if(!ram_range(s,0x3d21,2)||!ram_range(s,0x2862,2)||!ram_range(s,0x220b,1))return {};s.ram[0x3d21]&=0x8000;s.ram[0x3d22]=0x7fff;s.ram[0x2862]&=0xfff8;s.ram[0x2863]=7;s.ram[0x220b]=0;return {true,0};}
// Original ROM µ'nSP function 0x025CB9 (multi-statement).
Result fn_025CB9(State& s,Args a)noexcept{if(!ram_range(s,0x3d23,1)||!ram_range(s,0x3d2e,1)||!ram_range(s,0xbc19,1)||!ram_range(s,0xbc08,1))return {};s.ram[0x3d23]=static_cast<Word>((s.ram[0x3d23]&0xf000)|s.ram[0xbc19]|0x28|((s.ram[0xbc08]&3)<<1));s.ram[0x3d2e]=static_cast<Word>((s.ram[0x3d2e]&0xfff8)|7);return {true,0};}
// Original ROM µ'nSP function 0x025CD2 (multi-statement).
Result fn_025CD2(State& s,Args a)noexcept{return ram_result_mask_xor(s,0x3d06,0x80);}
// Original ROM µ'nSP function 0x025CD9 (multi-statement).
Result fn_025CD9(State& s,Args a)noexcept{return ram_result_mask_xor(s,0x3d06,0x8);}
// Original ROM µ'nSP function 0x025E2B (global-getmask).
Result fn_025E2B(State& s,Args a)noexcept{return ram_result_mask(s,0x3D0B,0xf);}
// Original ROM µ'nSP function 0x0265AF (object-field).
Result object_body_0265AF(State& s,Args a)noexcept{return object_write(s,4,static_cast<Word>(1));}
Result fn_0265AF(State& s,Args a)noexcept{return call_with_object(s,a,0,false,&object_body_0265AF);}
// Original ROM µ'nSP function 0x026E62 (global-get).
Result fn_026E62(State& s,Args a)noexcept{return ram_result(s,0x1F11);}
// Original ROM µ'nSP function 0x027C51 (object-field).
Result object_body_027C51(State& s,Args a)noexcept{return object_write(s,10,static_cast<Word>(1));}
Result fn_027C51(State& s,Args a)noexcept{return call_with_object(s,a,0,false,&object_body_027C51);}
// Original ROM µ'nSP function 0x027E63 (object-field).
Result object_body_027E63(State& s,Args a)noexcept{return object_write(s,7,static_cast<Word>(1));}
Result fn_027E63(State& s,Args a)noexcept{return call_with_object(s,a,0,false,&object_body_027E63);}
// Original ROM µ'nSP function 0x0280F2 (object-field).
Result object_body_0280F2(State& s,Args a)noexcept{return object_write(s,7,static_cast<Word>(1));}
Result fn_0280F2(State& s,Args a)noexcept{return call_with_object(s,a,0,false,&object_body_0280F2);}
// Original ROM µ'nSP function 0x02818B (object-field).
Result object_body_02818B(State& s,Args a)noexcept{return object_write(s,4,static_cast<Word>(0));}
Result fn_02818B(State& s,Args a)noexcept{return call_with_object(s,a,0,false,&object_body_02818B);}
// Original ROM µ'nSP function 0x0282AE (object-field).
Result object_body_0282AE(State& s,Args a)noexcept{return object_write(s,9,static_cast<Word>(1));}
Result fn_0282AE(State& s,Args a)noexcept{return call_with_object(s,a,0,false,&object_body_0282AE);}
// Original ROM µ'nSP function 0x02835B (multi-statement).
Result fn_02835B(State& s,Args a)noexcept{auto v=static_cast<std::int16_t>(a[0]);return {true,static_cast<Word>(v<0?static_cast<Word>(-static_cast<std::int32_t>(v)):v)};}
// Original ROM µ'nSP function 0x028A27 (multi-statement).
Result object_body_028A27(State& s,Args a)noexcept{if(!object_range(s,0,5))return {};s.object[0]=a[0];s.object[1]=a[1];s.object[2]=a[3];s.object[3]=0xffff;s.object[4]=0;return {true,0};}
Result fn_028A27(State& s,Args a)noexcept{return call_with_object(s,a,2,true,&object_body_028A27);}
// Original ROM µ'nSP function 0x028CD2 (object-field).
Result object_body_028CD2(State& s,Args a)noexcept{return object_write(s,5,static_cast<Word>(1));}
Result fn_028CD2(State& s,Args a)noexcept{return call_with_object(s,a,0,false,&object_body_028CD2);}
// Original ROM µ'nSP function 0x029469 (object-field).
Result object_body_029469(State& s,Args a)noexcept{return object_write(s,2,static_cast<Word>(1));}
Result fn_029469(State& s,Args a)noexcept{return call_with_object(s,a,0,false,&object_body_029469);}
// Original ROM µ'nSP function 0x029D32 (object-field).
Result object_body_029D32(State& s,Args a)noexcept{return object_write(s,6,static_cast<Word>(1));}
Result fn_029D32(State& s,Args a)noexcept{return call_with_object(s,a,0,false,&object_body_029D32);}
// Original ROM µ'nSP function 0x02A4EB (global-getmask).
Result fn_02A4EB(State& s,Args a)noexcept{return ram_result_mask(s,0x3D0B,0x10);}
// Original ROM µ'nSP function 0x02A5E2 (global-getmask).
Result fn_02A5E2(State& s,Args a)noexcept{return ram_result_mask(s,0x3D0B,0xf);}
// Original ROM µ'nSP function 0x02AA42 (object-field).
Result object_body_02AA42(State& s,Args a)noexcept{return object_write(s,5,static_cast<Word>(1));}
Result fn_02AA42(State& s,Args a)noexcept{return call_with_object(s,a,0,false,&object_body_02AA42);}
// Original ROM µ'nSP function 0x02AFA2 (object-field).
Result object_body_02AFA2(State& s,Args a)noexcept{return object_write(s,4,static_cast<Word>(1));}
Result fn_02AFA2(State& s,Args a)noexcept{return call_with_object(s,a,0,false,&object_body_02AFA2);}
// Original ROM µ'nSP function 0x02B2AD (multi-statement).
Result fn_02B2AD(State& s,Args a)noexcept{if(!ram_range(s,0x3403,1)||!ram_range(s,0x22ff,1))return {};s.ram[0x3403]=s.ram[0x22ff];return {true,a[0]};}
// Original ROM µ'nSP function 0x02B85E (multi-statement).
Result fn_02B85E(State& s,Args a)noexcept{return ram_result_bool(s,0x22b8,1);}
// Original ROM µ'nSP function 0x02B86B (multi-statement).
Result fn_02B86B(State& s,Args a)noexcept{return ram_result_bool(s,0x22b8,2);}
// Original ROM µ'nSP function 0x02B88B (global-or).
Result fn_02B88B(State& s,Args a)noexcept{return ram_write(s,0x3D01,static_cast<Word>(ram_read(s,0x3D01) | 0x2000));}
// Original ROM µ'nSP function 0x02B897 (global-and).
Result fn_02B897(State& s,Args a)noexcept{return ram_write(s,0x3D01,static_cast<Word>(ram_read(s,0x3D01) & 0xdfff));}
// Original ROM µ'nSP function 0x02B8A3 (global-getmask).
Result fn_02B8A3(State& s,Args a)noexcept{return ram_result_mask(s,0x3D0B,0x20);}
namespace {const Entry entries[] = {
{0x00A382,"multi-statement",&fn_00A382},
{0x00A655,"global-get",&fn_00A655},
{0x00A772,"global-store",&fn_00A772},
{0x00A7C2,"multi-statement",&fn_00A7C2},
{0x00ACB3,"global-get",&fn_00ACB3},
{0x00CB29,"global-store",&fn_00CB29},
{0x00D9D4,"global-store",&fn_00D9D4},
{0x00D9DC,"global-store",&fn_00D9DC},
{0x00DA01,"multi-statement",&fn_00DA01},
{0x00DCF2,"multi-statement",&fn_00DCF2},
{0x011005,"object-field",&fn_011005},
{0x013FF4,"multi-statement",&fn_013FF4},
{0x0149BD,"multi-statement",&fn_0149BD},
{0x014A46,"global-store",&fn_014A46},
{0x014A4E,"multi-statement",&fn_014A4E},
{0x014A5E,"multi-statement",&fn_014A5E},
{0x014C09,"multi-statement",&fn_014C09},
{0x014C30,"multi-statement",&fn_014C30},
{0x014F43,"multi-statement",&fn_014F43},
{0x0156B4,"global-store",&fn_0156B4},
{0x015797,"global-or",&fn_015797},
{0x0157A1,"global-and",&fn_0157A1},
{0x016D2A,"multi-statement",&fn_016D2A},
{0x016E61,"multi-statement",&fn_016E61},
{0x0174DC,"multi-statement",&fn_0174DC},
{0x0174ED,"multi-statement",&fn_0174ED},
{0x018B53,"object-field",&fn_018B53},
{0x01A94B,"object-field",&fn_01A94B},
{0x01B6A8,"object-field",&fn_01B6A8},
{0x01B6E2,"object-field",&fn_01B6E2},
{0x01C709,"global-get",&fn_01C709},
{0x01C904,"multi-statement",&fn_01C904},
{0x01C98E,"global-getmask",&fn_01C98E},
{0x01D238,"object-field",&fn_01D238},
{0x01D77D,"global-store",&fn_01D77D},
{0x01E9BE,"multi-statement",&fn_01E9BE},
{0x01ED63,"multi-statement",&fn_01ED63},
{0x01F9CA,"object-field",&fn_01F9CA},
{0x01FBEE,"multi-statement",&fn_01FBEE},
{0x020D74,"object-field",&fn_020D74},
{0x021EB3,"object-field",&fn_021EB3},
{0x0225DC,"object-field",&fn_0225DC},
{0x022A55,"object-field",&fn_022A55},
{0x022A5E,"object-field",&fn_022A5E},
{0x022EF1,"object-field",&fn_022EF1},
{0x023238,"object-field",&fn_023238},
{0x023241,"object-field",&fn_023241},
{0x023601,"object-field",&fn_023601},
{0x023988,"object-field",&fn_023988},
{0x02469C,"object-field",&fn_02469C},
{0x0252C4,"object-field",&fn_0252C4},
{0x0256C7,"multi-statement",&fn_0256C7},
{0x025C9F,"multi-statement",&fn_025C9F},
{0x025CB9,"multi-statement",&fn_025CB9},
{0x025CD2,"multi-statement",&fn_025CD2},
{0x025CD9,"multi-statement",&fn_025CD9},
{0x025E2B,"global-getmask",&fn_025E2B},
{0x0265AF,"object-field",&fn_0265AF},
{0x026E62,"global-get",&fn_026E62},
{0x027C51,"object-field",&fn_027C51},
{0x027E63,"object-field",&fn_027E63},
{0x0280F2,"object-field",&fn_0280F2},
{0x02818B,"object-field",&fn_02818B},
{0x0282AE,"object-field",&fn_0282AE},
{0x02835B,"multi-statement",&fn_02835B},
{0x028A27,"multi-statement",&fn_028A27},
{0x028CD2,"object-field",&fn_028CD2},
{0x029469,"object-field",&fn_029469},
{0x029D32,"object-field",&fn_029D32},
{0x02A4EB,"global-getmask",&fn_02A4EB},
{0x02A5E2,"global-getmask",&fn_02A5E2},
{0x02AA42,"object-field",&fn_02AA42},
{0x02AFA2,"object-field",&fn_02AFA2},
{0x02B2AD,"multi-statement",&fn_02B2AD},
{0x02B85E,"multi-statement",&fn_02B85E},
{0x02B86B,"multi-statement",&fn_02B86B},
{0x02B88B,"global-or",&fn_02B88B},
{0x02B897,"global-and",&fn_02B897},
{0x02B8A3,"global-getmask",&fn_02B8A3},
};}
std::span<const Entry> functions() noexcept{return entries;}
std::optional<Result> invoke_original(std::uint32_t word,State& s,Args args) noexcept {
  // The registry is ordered by its original ROM function word address.
  std::size_t lo=0,hi=std::size(entries);
  while(lo<hi){auto mid=lo+(hi-lo)/2;if(entries[mid].original_word_address<word)lo=mid+1;else hi=mid;}
  if(lo>=std::size(entries)||entries[lo].original_word_address!=word)return std::nullopt;
  return entries[lo].implementation(s,args);
}
}
