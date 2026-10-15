#include <care/runtime/RetailEvidenceBatch.hpp>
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
 if(!range(s.ram,a[0],a[3])||!range(s.ram,a[2],a[3]))return {};
 for(std::uint32_t i=0;i<a[3];++i)s.ram[a[0]+i]=s.ram[a[2]+i];
 return done();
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
