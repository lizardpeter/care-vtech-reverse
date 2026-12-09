#include <care/runtime/RetailEvidenceBatch.hpp>
#include <care/runtime/NearMemory.hpp>
#include <care/platform/RetailWordOperations.hpp>
#include <care/runtime/RetailDirectBatch.hpp>
#include <care/runtime/RetailHardwareLeafBatch.hpp>
#include <algorithm>
#include <array>
#include <cstddef>
namespace care::runtime::evidence {
using care::runtime::NearMemory;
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
 NearMemory m(s.ram);if(!m.valid())return {};
 const Word src=a[0]==1?0x0DE2:0x0DEA;
 m.write(a[1],m.read(src));m.write(a[2],m.read(static_cast<Word>(src+1)));return done(1);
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
// [0x1D15 + [0x1D06]*5], a 16-bit address.
Result fn_0212AC(State& s,Args) noexcept {
 NearMemory m(s.ram);if(!m.valid())return {};
 return done(m.read(static_cast<Word>(0x1D15u+std::uint32_t(m.read(0x1D06))*5u)));
}
// [object + 26 + index] = 1; the object is the first argument (a near pointer).
Result fn_0232BD(State& s,Args a) noexcept {
 NearMemory m(s.ram);if(!m.valid())return {};
 m.write(static_cast<Word>(a[0]+0x1Au+a[1]),1);return done();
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
// Walks the list at 0x1423 (key in bits 13..0, next pointer in word 1); the
// first node is checked without a null test. Marks the match with bit 15 and
// returns its address + 2, or 0 at the end of the list. A cyclic list never
// ends in the original; the reconstruction refuses it instead.
Result fn_023E46(State& s,Args a) noexcept {
 NearMemory m(s.ram);if(!m.valid())return {};
 Word p=0x1423;
 for(std::uint32_t steps=0;steps<0x10000;++steps){
  if((m.read(p)&0x3FFF)==a[0]){m.write(p,static_cast<Word>(m.read(p)|0x8000));return done(static_cast<Word>(p+2));}
  p=m.read(static_cast<Word>(p+1));
  if(p==0)return done(0);
 }
 return {};
}
Result fn_023E9B(State& s,Args a) noexcept {return lookup_023E(s,a[0],false);}
// Reads the two-word entry for index a0 from the system ROM table at
// 3F:(2*a0 - 0x40) (DS = 0x3F) and stores it to *a2, then *a1.
Result fn_026A70(State& s,Args a) noexcept {
 NearMemory m(s.ram);if(!m.valid())return {};
 const Word base=static_cast<Word>(2u*a[0]-0x40u);
 m.write(a[2],m.read_far(0x3F0000u|base));
 m.write(a[1],m.read_far(0x3F0000u|static_cast<Word>(base+1)));
 return done();
}
// Far read: ds:[a0] with DS = a1 & 0x3F.
Result fn_02B24A(State& s,Args a) noexcept {
 NearMemory m(s.ram);if(!m.valid())return {};
 return done(m.read_far((static_cast<std::uint32_t>(a[1]&0x3Fu)<<16)|a[0]));
}
// 0x01C1A6: copy the seven-word frame p = h + 3 + [h+1]*7 to out without
// dequeuing; returns 0 when [h] is 0. The original re-reads [h+1] before each
// part and copies words 1-2, then 0, then 3-4, then 5-6 (all 16-bit
// addresses), which matters when out overlaps the queue.
Result fn_01C1A6(State& s,Args a) noexcept {
 NearMemory m(s.ram);if(!m.valid())return {};
 const Word h=a[0],out=a[1];
 if(m.read(h)==0)return done(0);
 const auto frame=[&]{return static_cast<Word>(h+3u+std::uint32_t(m.read(static_cast<Word>(h+1)))*7u);};
 const auto pair=[&](unsigned from,unsigned to){
  const Word p=frame();
  const Word lo=m.read(static_cast<Word>(p+from)),hi=m.read(static_cast<Word>(p+from+1));
  m.write(static_cast<Word>(out+to),lo);m.write(static_cast<Word>(out+to+1),hi);
 };
 pair(1,1);
 m.write(out,m.read(frame()));
 pair(3,3);
 pair(5,5);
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
// Clears *a1 and *a2, then walks the list from a0 (next pointer in word 1):
// the first node whose word 0 is 0 goes to *a1, the second to *a2. Returns 1.
// A cyclic list never ends in the original; the reconstruction refuses it.
Result fn_023F88(State& s,Args a) noexcept {
 NearMemory m(s.ram);if(!m.valid())return {};
 m.write(a[1],0);m.write(a[2],0);
 Word p=a[0],found=0;
 for(std::uint32_t steps=0;p!=0;++steps){
  if(steps>=0x10000)return {};
  if(m.read(p)==0){
   if(found==0){m.write(a[1],p);++found;}
   else if(found==1){m.write(a[2],p);break;}
  }
  p=m.read(static_cast<Word>(p+1));
 }
 return done(1);
}
// Stores (a0, a1) to 0x000D/0x000E, [0x2308] = [0x3D2C] + [0x3D2D], then
// initializes the object at a2 (fields re-read from 0x000D/0x000E). Returns
// a2 + 11, the last address it wrote through.
Result fn_0255F4(State& s,Args a) noexcept {
 NearMemory m(s.ram);if(!m.valid())return {};
 const Word p=a[2];
 m.write(0x000D,a[0]);m.write(0x000E,a[1]);
 m.write(0x2308,static_cast<Word>(m.read(0x3D2C)+m.read(0x3D2D)));
 const Word lo=m.read(0x000D),hi=m.read(0x000E);
 m.write(static_cast<Word>(p+0x10),lo);m.write(static_cast<Word>(p+0x11),hi);
 m.write(static_cast<Word>(p+0x0D),0);m.write(static_cast<Word>(p+0x0E),0xFFFF);m.write(p,0xFFFF);
 for(Word i=0;i<6;++i){m.write(static_cast<Word>(p+2*i+1),0);m.write(static_cast<Word>(p+2*i+2),0);}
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
