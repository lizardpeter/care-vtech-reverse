#include <care/runtime/RetailResourceDecode.hpp>
#include <array>
#include <cstdint>
#include <stdexcept>
#include <vector>
using namespace care::runtime::resources;
#define REQUIRE(x) do { if(!(x)) throw std::runtime_error(#x); } while(false)
int main(){
 std::vector<Word> r(0x400000,0); std::array<Word,64> o{};State s{o,r};
 REQUIRE(functions().size()==10);
 for(std::size_t i=1;i<functions().size();++i)
   REQUIRE(functions()[i-1].original_word<functions()[i].original_word);
 // 0x00A5A2 clears only the source-defined mask.
 r[0x3400]=0xAAFF;r[0x3D2F]=11;
 const auto mask_addr=static_cast<Word>(2u-0x5DD7u);
 r[mask_addr]=0x00F0;
 REQUIRE(invoke(0x00A5A2,s,{2}).ok);
 REQUIRE(r[0x3400]==0xAA0F&&r[0x3D2F]==0);
 const auto at=[](Word segment,Word offset) {
  return (std::uint32_t(segment&0x3F)<<16)|offset;
 };
 // The twenty-word staging copy must actually select the source bank.
 r[0x2256]=4;r[0x2257]=0x1400;
 for(int i=0;i<20;i++)r[at(4,0x1400+i)]=static_cast<Word>(0xA000+i);
 REQUIRE(invoke(0x00A7CC,s,{}).ok);
 for(int i=0;i<20;i++)REQUIRE(r[0x2242+i]==0xA000+i);
 r[0x2257]=0xFFF8;
 for(unsigned i=0;i<20;i++)r[at(4,0xFFF8)+i]=static_cast<Word>(0xB000+i);
 REQUIRE(invoke(0x00A7CC,s,{}).ok);
 for(int i=0;i<20;i++)REQUIRE(r[0x2242+i]==0xB000+i);
 // 3F:FFFF is the last word; the offset then wraps and DS carries to 0.
 r[0x2256]=0x3F;r[0x2257]=0xFFFF;r[0x3FFFFF]=0xC0DE;r[0x0000]=0x0B0B;
 REQUIRE(invoke(0x00A7CC,s,{}).ok);
 REQUIRE(r[0x2242]==0xC0DE&&r[0x2243]==0x0B0B);
 // 0x01A60E selects the explicit segment and returns the far word.
 r[at(3,0x7000)]=0xF00D;r[0x7000]=0xBAD;
 REQUIRE(invoke(0x01A60E,s,{0x7000,0x43}).value==0xF00D);
 REQUIRE(r[0x3D2F]==0x43);
 // Verify both source-copy addresses and the destination-copy address.
 // The loop is `cmp i,count; JB`: exactly count words (checked against the cartridge).
 for(unsigned i=0;i<8;i++)r[at(5,0xFFFC)+i]=static_cast<Word>(0xC000+i);
 r[0x1907]=0x5A5A;
 REQUIRE(invoke(0x01A618,s,{0xFFFC,5,0x1900,7}).ok);
 for(unsigned i=0;i<7;i++)REQUIRE(r[0x1900+i]==0xC000+i);
 REQUIRE(r[0x1907]==0x5A5A);
 REQUIRE(r[0x3D2F]==5);
 r[0x1910]=0x7777; // a zero count copies nothing
 REQUIRE(invoke(0x025D29,s,{0xFFFC,5,0x1910,0}).ok);
 REQUIRE(r[0x1910]==0x7777);
 // Far writes outside bank-0 RAM have no effect on the cartridge.
 const Word bank7=r[at(7,0xFFFC)];
 REQUIRE(invoke(0x025D3B,s,{0x1900,0xFFFC,7,7}).ok);
 REQUIRE(r[at(7,0xFFFC)]==bank7);
 REQUIRE(r[0x3D2F]==7);
 REQUIRE(invoke(0x025D3B,s,{0x1900,0x2400,0,7}).ok); // bank 0 RAM is written
 for(unsigned i=0;i<7;i++)REQUIRE(r[0x2400+i]==0xC000+i);
 REQUIRE(invoke(0x025D3B,s,{0,0xFFFF,0x3F,1}).ok);
 REQUIRE(invoke(0x01A618,s,{0,1,0xFFFF,1}).ok); // a write at 0xFFFF is ignored cartridge space
 REQUIRE(r[0x3D2F]==1); // each call loads DS through 0x3D2F
 // Exercise the descriptor validation success, every individual mismatch,
 // both header checks and the last of twelve stride-two entries.
 r[at(0x3F,0xFFC1)]=0x30;r[at(0x3F,0xFFC3)]=0x3F;
 for(unsigned i=0;i<12;i++)r[at(0x3F,0xFFC7+2*i)]=0x35;
 REQUIRE(invoke(0x01A68C,s,{}).value==0&&r[0x3D2F]==0x3F);
 for(Word x:{Word(0xFFC1),Word(0xFFC3)}) {
  r[at(0x3F,x)]=0x40;
  REQUIRE(invoke(0x01A68C,s,{}).value==0xFFFF);
  r[at(0x3F,x)]=0x30;
 }
 for(unsigned i=0;i<12;i++) {
  const auto p=at(0x3F,0xFFC7+2*i);
  r[p]=0x20;REQUIRE(invoke(0x01A68C,s,{}).value==0xFFFF);r[p]=0x35;
 }
 // 0x026A70(4) returns a near pair; dereference the actual high-word bank.
 // System-ROM entry 4 lives at 3F:(2*4 - 0x40) = 3F:FFC8 (0x026A70).
 constexpr std::uint32_t bank_base=0x3F0000u+static_cast<Word>(8u-0x40u);
 r[bank_base]=0x1000;r[bank_base+1]=8;
 r[at(8,0x1008)]=0x2233;r[at(8,0x1009)]=0x3344;
 r[0x1008]=0xDEAD;r[0x1009]=0xBEEF;
 REQUIRE(invoke(0x02697D,s,{4,0x2100,0x2101}).ok);
 REQUIRE(r[0x2101]==0x2233&&r[0x2100]==0x3344);
 // Nested 0x02697D(2) supplies the next pointer's separate segment.
 r[at(8,0x1004)]=0x1800;r[at(8,0x1005)]=0x43;
 r[at(3,0x180E)]=0x5678;r[at(3,0x180F)]=0x9ABC;
 REQUIRE(invoke(0x0269DF,s,{0xC007,0x2100,0x2101}).ok);
 REQUIRE(r[0x2101]==0x5678&&r[0x2100]==0x9ABC);
 // Dynamic bank path and fixed DS=8:0BE5 path.
 r[0x2178]=0;
 r[at(8,0x1006)]=0x1A00;r[at(8,0x1007)]=0x3F;
 r[at(0x3F,0x1A0C)]=0xB00B;r[at(0x3F,0x1A0D)]=0xCAFE;
 REQUIRE(invoke(0x01C4A5,s,{3,6,0x2000,0x2001}).ok);
 REQUIRE(r[0x2001]==0xB00B&&r[0x2000]==0xCAFE);
 r[0x2178]=1;
 r[at(8,0x0BEB)]=0x1B00;r[at(8,0x0BEC)]=0x0A;
 r[at(0xA,0x1B0C)]=0xABCD;r[at(0xA,0x1B0D)]=0x1357;
 REQUIRE(invoke(0x01C4A5,s,{3,6,0x2000,0x2001}).ok);
 REQUIRE(r[0x2001]==0xABCD&&r[0x2000]==0x1357);
 // Word-offset wrapping stays within the explicitly selected bank.
 r[bank_base]=0xFFFE;r[bank_base+1]=8;
 r[at(8,0)]=0x1111;r[at(8,1)]=0x2222;
 REQUIRE(invoke(0x02697D,s,{1,0x2100,0x2101}).ok);
 REQUIRE(r[0x2101]==0x1111&&r[0x2100]==0x2222);
 // Offset 0xFFFF: the second word is ds:[0000] (a 16-bit increment, no
 // carry into DS), as the cartridge does.
 r[bank_base]=0xFFFF;r[at(8,0xFFFF)]=0x3333;
 REQUIRE(invoke(0x02697D,s,{0,0x2100,0x2101}).ok);
 REQUIRE(r[0x2101]==0x3333&&r[0x2100]==0x1111);
 // Without the system-ROM window the base entry reads as open bus (0), so the
 // table is 0:0000 and entry 4 comes from bank 0 words 8 and 9.
 r[bank_base]=0x1000;r[bank_base+1]=8;
 State flat{o,std::span<Word>(r).first(0x10000)};
 r[8]=0x4444;r[9]=0x5555;
 REQUIRE(invoke(0x02697D,flat,{4,0x2100,0x2101}).ok);
 REQUIRE(r[0x2101]==0x4444&&r[0x2100]==0x5555);
 REQUIRE(invoke(0x01A60E,flat,{0x7000,3}).value==0); // never bank 0's 0x7000 (0xBAD)
 REQUIRE(!invoke(0x01A68C,flat,{}).ok);
 // Original output store ordering when the near low output aliases source high.
 r[bank_base]=0x1000;r[bank_base+1]=0;
 r[0x1000]=0x1234;r[0x1001]=0x5678;
 REQUIRE(invoke(0x02697D,s,{0,0x2100,0x1001}).ok);
 REQUIRE(r[0x1001]==0x1234&&r[0x2100]==0x1234);
 State tiny{o,std::span<Word>(r).first(24)};
 REQUIRE(!invoke(0x00A5A2,tiny,{2}).ok);
 REQUIRE(!invoke(0x00A7CC,tiny,{}).ok);
 REQUIRE(!invoke(0x02697D,tiny,{4,5,6}).ok);
 REQUIRE(!invoke(0x0269DF,tiny,{4,5,6}).ok);
 REQUIRE(!invoke(0x01C4A5,tiny,{3,6,7,8}).ok);
}
