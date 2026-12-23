#include <care/runtime/RetailMassBatch.hpp>
#include <array>
#include <cstdint>
#include <stdexcept>
#include <vector>
#define CHECK(c) do {if(!(c))throw std::runtime_error("Mass batch failed: " #c);}while(false)
using namespace care::runtime::mass;
int main(){
 std::vector<Word> ram(65536,0);State state{ram};
 const auto functions_list=functions();CHECK(functions_list.size()==65);
 for(std::size_t i=1;i<functions_list.size();++i)
  CHECK(functions_list[i-1].original_word<functions_list[i].original_word);
 for(auto entry:functions_list)CHECK(entry.implementation!=nullptr);
 CHECK(!dispatch(0xBABABA,state,{}).ok);
 // 00A17B switches on R1 bits 13..12 (values checked against the cartridge).
 CHECK(dispatch(0x00A17B,state,{0x0234}).ok && ram[0xF0]==0x2340);
 CHECK(!dispatch(0x00A17B,state,{0x1234}).ok); // arm 1 calls 02B1F1/02B1F3/008009
 ram[0x253]=0x8123;CHECK(dispatch(0x00A17B,state,{0x2000}).ok && ram[0x253]==0x8000);
 ram[0x253]=0x1111;CHECK(dispatch(0x00A17B,state,{0x3000}).ok && ram[0x253]==0 && ram[0xF8]==0x8000);
 ram[0x2010+8]=0x11;ram[0x2010+3]=99;
 CHECK(dispatch(0x00FA12,state,{0x2010,0x11,0}).ok && ram[0x2013]==99);
 CHECK(dispatch(0x00FA12,state,{0x2010,0x12,0}).ok && ram[0x2013]==0);
 ram[0x700]=5;ram[0x701]=42;ram[0x704]=8;
 CHECK(dispatch(0x012E6B,state,{0x700}).ok && ram[0x700]==42 && !ram[0x704]);
 ram[0x700]=6;ram[0x70b]=1;
 CHECK(dispatch(0x012E6B,state,{0x700}).ok && ram[0x700]==1);
 ram[0x700]=6;ram[0x70b]=0;ram[0x70c]=0;
 CHECK(dispatch(0x012E6B,state,{0x700}).ok && ram[0x700]==3);
 CHECK(dispatch(0x016AA3,state,{0,0x900,0xABCD}).ok && ram[0x900]==0xABCD);
 CHECK(dispatch(0x016AA3,state,{1,0x900,0}).ok && ram[0x900]==0xABCD);
 CHECK(dispatch(0x01750B,state,{0x1000,0xFFAA,15}).ok);
 for(int i=0;i<15;++i)CHECK(ram[0x1000+i]==0xFFAA);
 for(int i=0;i<15;++i)ram[0x1100+i]=i+10;
 CHECK(dispatch(0x0174AB,state,{0x1101,0x1100,14}).ok);
 CHECK(ram[0x1101]==10 && ram[0x110e]==10);
 for(int i=0;i<15;++i)ram[0x1200+i]=i+10;
 CHECK(dispatch(0x0174B9,state,{0x1300,0x120e,10}).ok);
 CHECK(ram[0x12f7]==15 && ram[0x1300]==24);
 ram[0x2000]=5;ram[0x2001]=0xFFFF;
 CHECK(dispatch(0x017518,state,{0x2000,0x2001,1}).ok);
 CHECK(ram[0x2000]==6 && ram[0x2001]==0);
 CHECK(dispatch(0x017526,state,{0x2000,0x2001,0xFFFF,3}).ok);
 CHECK(ram[0x2000]==9 && ram[0x2001]==0xFFFF);
 CHECK(dispatch(0x0160B7,state,{0x2000,0x2001,1}).ok);
 CHECK(ram[0x2000]==10 && ram[0x2001]==0);
 CHECK(dispatch(0x01A30B,state,{0x001F,0x7C00,0}).value==0x001F);
 CHECK(dispatch(0x01A30B,state,{0x001F,0x7C00,32}).value==0x7C00);
 CHECK(dispatch(0x01FF22,state,{1,2,0x400}).ok);
 CHECK(ram[8]==1 && ram[9]==2 && ram[0x400]==0xFFFF);
 for(int i=0;i<18;++i)ram[0x500+i]=123;
 CHECK(dispatch(0x0238F6,state,{10,20,0x500}).ok);
 CHECK(ram[12]==10 && ram[13]==20 && ram[0x510]==0 && ram[0x511]==0);
 ram[0x22CD]=77;ram[0x22CE]=88;
 CHECK(dispatch(0x0242AE,state,{11,12,14,3}).ok);
 CHECK(ram[0x21D7]==77 && ram[0x22C9]==11 && ram[0x22CD]==14 && ram[0x22CF]==12);
 CHECK(dispatch(0x0242F1,state,{21,22,24,4}).ok);
 CHECK(ram[0x21D7]==88 && ram[0x22CB]==21 && ram[0x22CE]==24 && ram[0x22D0]==16);
 CHECK(dispatch(0x0242AE,state,{0,0,0,1}).ok && ram[0x22C9]==0 && ram[0x22CF]==0);
 ram[0x21FD]=0;
 CHECK(dispatch(0x0255B0,state,{1,2,3}).value==((2*0x46+100U)<<16 | (3*0x4F+0x4C)));
 ram[0x21FD]=2;
 CHECK(dispatch(0x0255B0,state,{0,2,3}).value==((2*0x40+0x48U)<<16 | (3*0x48+0x30)));
 ram[0x620+0xD]=4;
 CHECK(dispatch(0x025699,state,{0x620,0x44,0x55,3}).ok);
 CHECK(ram[0x620+0xD]==0x14 && ram[0x627]==0x44 && ram[0x628]==0x55);
 CHECK(dispatch(0x0258C6,state,{}).ok);
 for(int i=0;i<4;++i)CHECK(ram[0x219E + i*7]==0xFFFF && ram[0x2195+i]==0xFFFF && ram[0x218D+i]==0);
 CHECK(dispatch(0x026D30,state,{}).ok);
 CHECK(ram[0x1F12]==0 && ram[0x200E]==50);
 auto slot=dispatch(0x026D55,state,{0x100,0x200,40,1});
 CHECK(slot.ok && slot.value==0 && ram[0x1F12]==1 && ram[0x200E]==0);
 CHECK(ram[0x1F13]==0x100 && ram[0x1F14]==0x200 && ram[0x1F16]==10);
 CHECK(dispatch(0x026DF6,state,{0x100,0x200,0}).value==40);
 CHECK(dispatch(0x026DF6,state,{0x999,0x200,0}).value==0);
 CHECK(dispatch(0x026E30,state,{0x100,0x200,0}).ok);
 CHECK(ram[0x1F13]==0 && ram[0x1F14]==0);
 CHECK(dispatch(0x026D55,state,{0x333,0x444,0,0}).value==0xFFFF);
 // A skipped occupied slot increments the original RAM loop counter.
 CHECK(dispatch(0x026D30,state,{}).ok);
 ram[0x1F13+5]=1;
 ram[0x1F14+10]=2;
 slot=dispatch(0x026D55,state,{0x111,0x222,4,0});
 CHECK(slot.ok && slot.value==0 && ram[0x1F12]==3 && ram[0x200E]==2);
 // When every other slot is occupied, the search wraps to the initial
 // still-free slot on iteration 49, then commits the identity.
 CHECK(dispatch(0x026D30,state,{}).ok);
 ram[0x1F12]=49;
 for(Word i=0;i<49;++i)ram[0x1F13+i*5]=1;
 slot=dispatch(0x026D55,state,{0x333,0x444,4,0});
 CHECK(slot.ok && slot.value==49 && ram[0x1F12]==49 && ram[0x200E]==49);
 CHECK(ram[0x1F13+49*5]==0x333 && ram[0x1F14+49*5]==0x444);
 // Exhaust all 50 starting heads and all 50 possible break counts.
 for(Word head=0;head<50;++head){
  for(Word skip=0;skip<50;++skip){
   CHECK(dispatch(0x026D30,state,{}).ok);
   ram[0x1F12]=head;
   for(Word i=0;i<skip;++i)ram[0x1F13+((head+1+i)%50)*5]=1;
   slot=dispatch(0x026D55,state,{0x333,0x444,4,0});
   CHECK(slot.ok && slot.value==head);
   CHECK(ram[0x1F12]==(head+1+skip)%50 && ram[0x200E]==skip);
   CHECK(ram[0x1F13+head*5]==0x333 && ram[0x1F14+head*5]==0x444);
  }
 }
 CHECK(dispatch(0x028362,state,{1,1}).value==static_cast<Word>(-2));
 CHECK(dispatch(0x02B2B4,state,{}).ok && ram[0x3D25]==0x2251);
 CHECK(dispatch(0x02BACF,state,{1,15}).value==0x8000);
 CHECK(dispatch(0x02BACF,state,{0xFFFF,16}).value==0);
 CHECK(dispatch(0x02BAE4,state,{0x8000,15}).value==1);
 CHECK(dispatch(0x02BAE4,state,{0x8000,16}).value==0);
 // Reject all truncated RAM accesses without writing past the end.
 std::array<Word,5> tiny{};State small{tiny};
 CHECK(!dispatch(0x026D55,small,{0,0,40,0}).ok);
 CHECK(!dispatch(0x0242AE,small,{1,2,3,4}).ok);
}
