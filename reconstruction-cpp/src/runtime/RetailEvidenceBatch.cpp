#include <care/runtime/RetailEvidenceBatch.hpp>
#include <care/platform/RetailWordOperations.hpp>
#include <care/runtime/RetailDirectBatch.hpp>
#include <care/runtime/RetailHardwareLeafBatch.hpp>
#include <algorithm>
#include <array>
#include <cstddef>
namespace care::runtime::evidence {
namespace {
bool range(std::span<const Word> m,std::uint32_t i,std::uint32_t n=1) noexcept {
 return i<=m.size()&&n<=m.size()-i;
}
Result done(Word v=0) noexcept {return {true,v};}
Result fn_00A3A7(State& s,Args) noexcept {
 if(!range(s.ram,0x340F)||!range(s.ram,0x2232)||!range(s.ram,0x220D,3))return {};
 if(!(s.ram[0x2232]&1))return done();
 const auto n=static_cast<std::int16_t>(s.ram[0x220F]);
 if(n<0||!range(s.ram,0x2210,static_cast<std::uint32_t>(n)+1))return {};
 const Word v=static_cast<Word>(s.ram[0x340F]&static_cast<Word>(~s.ram[0x220D]));
 s.ram[0x3405]=0x4000;s.ram[0x220E]=0;s.ram[0x3400]=v;
 for(int i=n;i>=0;--i)s.ram[0x2210+i]=v;
 s.ram[0x2232]|=0x400;return done();
}
Result fn_00C007(State& s,Args) noexcept {
 if(!range(s.ram,0x2085)||!range(s.ram,0x2017,6))return {};
 s.ram[0x201A]=0;s.ram[0x201B]=0xFFFF;s.ram[0x201C]=0xFFFF;
 s.ram[0x2053]=0;s.ram[0x2085]=0;s.ram[0x2019]=0;
 s.ram[0x2017]=2;s.ram[0x2018]=0xC795;return done();
}
Result fn_014543(State& s,Args a) noexcept {
 if(a[0]!=1&&a[0]!=2)return done(0);
 const Word src=a[0]==1?0x0DE2:0x0DEA;
 if(!range(s.ram,src,2)||!range(s.ram,a[1])||!range(s.ram,a[2]))return {};
 s.ram[a[1]]=s.ram[src];s.ram[a[2]]=s.ram[src+1];return done(1);
}
Result fn_0174C7(State& s,Args a) noexcept {
 // The second argument is the original source segment, not padding.
 return {care::platform::copy_far_source_0174c7(s.ram,a[0],{a[1],a[2]},a[3]),0};
}
Result fn_0174FE(State& s,Args) noexcept {
 if(!range(s.ram,0x0255,0x400)||!range(s.ram,0x2C00,0x400))return {};
 std::copy_n(s.ram.begin()+0x0255,0x400,s.ram.begin()+0x2C00);
 return done();
}
Result fn_01C6D1(State& s,Args a) noexcept {
 if(a[0]==0xFFFF||a[0]==0x000F)return done(0xFFFF);
 if(!range(s.ram,0x2189,4)||!range(s.ram,0x2185,4)||!range(s.ram,0x2181,4))return {};
 Word found=0xFFFF;
 for(std::uint32_t i=0;i<4;++i){
  if(s.ram[0x2189+i]==0&&s.ram[0x2185+i]==a[0]){
   const std::uint32_t index=0x3003u+std::uint32_t(s.ram[0x2181+i])*16u;
   if(!range(s.ram,index))return {};
   found=static_cast<Word>(s.ram[index]&0x7F);
  }
 }
 return done(found);
}
Result fn_0212AC(State& s,Args) noexcept {
 if(!range(s.ram,0x1D06))return {};
 const std::uint32_t idx=0x1D15u+std::uint32_t(s.ram[0x1D06])*5u;
 if(!range(s.ram,idx))return {};
 return done(s.ram[idx]);
}
Result fn_0232BD(State& s,Args a) noexcept {
 const std::uint32_t idx=0x1Au+a[1];
 if(!range(s.object,idx))return {};
 s.object[idx]=1;return done();
}
Result fn_023D42(State& s,Args) noexcept {
 if(!range(s.ram,0x1413,0x12))return {};
 s.ram[0x1423]=0;s.ram[0x1424]=0;s.ram[0x1413]=0x8000;
 std::fill_n(s.ram.begin()+0x1414,15,Word{0});return done();
}
Result lookup_023E(State& s,Word key,bool mark) noexcept {
 std::uint32_t p=0x1423;
 for(std::size_t visited=0;visited<=s.ram.size();++visited){
  if(!range(s.ram,p,3))return {};
  const Word v=s.ram[p];
  if((v&0x3FFF)==key){
   if(mark){s.ram[p]=static_cast<Word>(v|0x8000);return done(static_cast<Word>(p+2));}
   return done((v&0x8000)?static_cast<Word>(p+2):Word{0});
  }
  const Word next=s.ram[p+1];
  if(next==0)return done(0);
  p=next;
 }
 return {};
}
Result fn_023E46(State& s,Args a) noexcept {return lookup_023E(s,a[0],true);}
Result fn_023E9B(State& s,Args a) noexcept {return lookup_023E(s,a[0],false);}
Result fn_026A70(State& s,Args a) noexcept {
 const Word base=static_cast<Word>(2u*std::uint32_t(a[0])-0x40u);
 if(!range(s.ram,base,2)||
    !range(s.ram,a[1])||!range(s.ram,a[2]))return {};
 const Word low=s.ram[base],high=s.ram[base+1];
 s.ram[a[2]]=low;s.ram[a[1]]=high;return done();
}
Result fn_02B24A(State& s,Args) noexcept {
 if(s.object.empty())return {};
 return done(s.object[0]);
}
// 0x01C1A6: copy indexed seven-word queue frame without dequeuing.
Result fn_01C1A6(State& s,Args a) noexcept {
 const std::uint32_t h=a[0],out=a[1];
 if(!range(s.ram,h,2)||!range(s.ram,out,7))return {};
 if(s.ram[h]==0)return done(0);
 const std::uint32_t p=h+std::uint32_t(s.ram[h+1])*7u+3u;
 if(!range(s.ram,p,7))return {};
 Word two=s.ram[p+2];
 s.ram[out+1]=s.ram[p+1];s.ram[out+2]=two;
 s.ram[out]=s.ram[p];
 Word four=s.ram[p+4];
 s.ram[out+3]=s.ram[p+3];s.ram[out+4]=four;
 Word six=s.ram[p+6];
 s.ram[out+5]=s.ram[p+5];s.ram[out+6]=six;
 return done(1);
}
// 0x023F69: linked-list negative-flag check until end pointer.
Result fn_023F69(State& s,Args a) noexcept {
 std::uint32_t p=a[0];
 if(p==a[1])return done(0);
 for(std::size_t steps=0;steps<=s.ram.size();++steps){
  if(p==0||!range(s.ram,p,2))return {};
  if(static_cast<std::int16_t>(s.ram[p])<0)return done(1);
  p=s.ram[p+1];
  if(p==a[1])return done(0);
 }
 return {};
}
// 0x023F88: find first two free linked slots; output RAM pointers.
Result fn_023F88(State& s,Args a) noexcept {
 if(!range(s.ram,a[1])||!range(s.ram,a[2]))return {};
 std::uint32_t p=a[0];
 Word first=0,second=0;
 for(std::size_t steps=0;p!=0&&steps<=s.ram.size();++steps){
  if(!range(s.ram,p,2))return {};
  if(s.ram[p]==0){
   if(first!=0){second=static_cast<Word>(p);break;}
   first=static_cast<Word>(p);
  }
  p=s.ram[p+1];
 }
 if(p!=0&&second==0)return {};
 s.ram[a[1]]=first;s.ram[a[2]]=second;
 return done(1);
}
// 0x0255F4: six-pair activity initializer and original address return.
Result fn_0255F4(State& s,Args a) noexcept {
 const std::uint32_t p=a[2];
 if(!range(s.ram,0x3D2C,2)||!range(s.ram,0x2308)||
    !range(s.ram,0x000D,2)||!range(s.ram,p,18))return {};
 s.ram[0x000D]=a[0];s.ram[0x000E]=a[1];
 s.ram[0x2308]=static_cast<Word>(s.ram[0x3D2C]+s.ram[0x3D2D]);
 s.ram[p+0x10]=a[0];s.ram[p+0x11]=a[1];
 s.ram[p+0x0D]=0;s.ram[p+0x0E]=0xFFFF;s.ram[p]=0xFFFF;
 for(std::uint32_t i=0;i<6;++i){s.ram[p+2*i+1]=0;s.ram[p+2*i+2]=0;}
 return done(static_cast<Word>(p+11));
}
// Original selected audio-handle controls. Reuse real linked callees;
// compare the signed -1 sentinel as its original 16-bit word.
bool selected(const State& s,Word handle) noexcept {
 return s.ram[0x2199]!=0xFFFF && s.ram[0x2199]==handle;
}
Result fn_01C8E0(State& s,Args a) noexcept {
 if(!range(s.ram,0x2199))return {};
 if(!selected(s,a[0]))return done(0xFFFF);
 direct::State d{s.object,s.ram};
 const auto status=direct::fn_00A655(d,{});
 if(!status.ok)return {};
 if(status.value&1)return done(1);
 if(!range(s.ram,0x219A))return {};
 s.ram[0x2199]=0xFFFF;s.ram[0x219A]=0;
 return done(0);
}
Result fn_01C91C(State& s,Args a) noexcept {
 if(!range(s.ram,0x2199))return {};
 if(!selected(s,a[0]))return done();
 direct::State d{s.object,s.ram};
 const auto level=direct::fn_01C904(d,{a[1],0x7F,0});
 if(!level.ok)return {};
 return {direct::fn_00A7C2(d,{level.value}).ok,0};
}
Result fn_01C93E(State& s,Args a) noexcept {
 if(!range(s.ram,0x2199))return {};
 if(!selected(s,a[0]))return done(0xFFFF);
 direct::State d{s.object,s.ram};
 const auto r=direct::fn_00ACB3(d,{});
 return {r.ok,r.value};
}
Result fn_01C954(State& s,Args) noexcept {
 if(!range(s.ram,0x2199))return {};
 if(s.ram[0x2199]==0xFFFF)return done();
 if(!range(s.ram,0x219A))return {};
 direct::State d{s.object,s.ram};
 if(!leaf::fn_00A3E4(d,{}).ok)return {};
 s.ram[0x2199]=0xFFFF;s.ram[0x219A]=0;
 return done();
}
Result fn_01C968(State& s,Args a) noexcept {
 if(!range(s.ram,0x2199))return {};
 if(!selected(s,a[0]))return done();
 return fn_00A3A7(s,{});
}
Result fn_01C97B(State& s,Args a) noexcept {
 if(!range(s.ram,0x2199))return {};
 if(!selected(s,a[0]))return done();
 direct::State d{s.object,s.ram};
 return {leaf::fn_00A3CD(d,{}).ok,0};
}
Result fn_01C997(State& s,Args a) noexcept {
 if(!range(s.ram,0x3401))return {};
 direct::State d{s.object,s.ram};
 const auto level=direct::fn_01C904(d,{a[0],0x7F,1});
 if(!level.ok)return {};
 s.ram[0x3401]=static_cast<Word>(level.value|(s.ram[0x3401]&0xFF80));
 return done();
}
// Original 0x02B8AB: ordered SPG2xx initialization followed by 0x02B88B.
// uRam002854 and uRam003d05 use logical word locations; physical register
// timing is outside this flat-memory model.
Result fn_02B8AB(State& s,Args) noexcept {
 if(!range(s.ram,0x3D0E))return {};
 s.ram[0x2854]=6;
 s.ram[0x3D04]=0xFFFF;s.ram[0x3D03]=0xFFFF;
 s.ram[0x3D00]|=1;s.ram[0x3D05]=0x0FFF;
 s.ram[0x3D0B]|=0x0800;s.ram[0x3D0E]|=0x0800;
 s.ram[0x3D0D]|=0x0800;s.ram[0x3D01]=0x1000;
 direct::State d{s.object,s.ram};
 return {direct::fn_02B88B(d,{}).ok,0};
}
} // namespace

std::span<const Entry> functions() noexcept {
 static constexpr std::array<Entry,25> entries{{
  {0x00A3A7,&fn_00A3A7,0},{0x00C007,&fn_00C007,0},
  {0x014543,&fn_014543,3},{0x0174C7,&fn_0174C7,4},
  {0x0174FE,&fn_0174FE,0},{0x01C1A6,&fn_01C1A6,2},
  {0x01C6D1,&fn_01C6D1,1},
  {0x01C8E0,&fn_01C8E0,1},{0x01C91C,&fn_01C91C,2},
  {0x01C93E,&fn_01C93E,1},{0x01C954,&fn_01C954,0},
  {0x01C968,&fn_01C968,1},{0x01C97B,&fn_01C97B,1},
  {0x01C997,&fn_01C997,1},
  {0x0212AC,&fn_0212AC,0},{0x0232BD,&fn_0232BD,2},
  {0x023D42,&fn_023D42,0},{0x023E46,&fn_023E46,1},
  {0x023E9B,&fn_023E9B,1},{0x023F69,&fn_023F69,2},
  {0x023F88,&fn_023F88,3},{0x0255F4,&fn_0255F4,3},
  {0x026A70,&fn_026A70,3},
  {0x02B24A,&fn_02B24A,2},{0x02B8AB,&fn_02B8AB,0}
 }};
 return entries;
}
Result dispatch(std::uint32_t word,State& s,Args a) noexcept {
 const auto table=functions();
 const auto it=std::lower_bound(table.begin(),table.end(),word,
  [](const Entry& e,std::uint32_t n) noexcept {return e.original_word<n;});
 return it!=table.end()&&it->original_word==word?it->implementation(s,a):Result{};
}
} // namespace care::runtime::evidence
