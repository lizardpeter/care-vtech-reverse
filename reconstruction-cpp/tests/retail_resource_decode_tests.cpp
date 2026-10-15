#include <care/runtime/RetailResourceDecode.hpp>
#include <array>
#include <cstdint>
#include <stdexcept>
#include <vector>
using namespace care::runtime::resources;
#define REQUIRE(x) do { if(!(x)) throw std::runtime_error(#x); } while(false)
int main(){
 std::vector<Word> r(0x10000,0); std::array<Word,64> o{};State s{o,r};
 REQUIRE(functions().size()==5);
 for(std::size_t i=1;i<functions().size();++i)
   REQUIRE(functions()[i-1].original_word<functions()[i].original_word);
 // 0x00A5A2 clears only the source-defined mask.
 r[0x3400]=0xAAFF;r[0x3D2F]=11;
 const auto mask_addr=static_cast<Word>(2u-0x5DD7u);
 r[mask_addr]=0x00F0;
 REQUIRE(invoke(0x00A5A2,s,{2}).ok);
 REQUIRE(r[0x3400]==0xAA0F&&r[0x3D2F]==0);
 // 0x00A7CC: original forward twenty-word copy.
 r[0x2257]=0x1400;
 for(int i=0;i<20;i++)r[0x1400+i]=static_cast<Word>(0xA000+i);
 REQUIRE(invoke(0x00A7CC,s,{}).ok);
 for(int i=0;i<20;i++)REQUIRE(r[0x2242+i]==0xA000+i);
 r[0x2257]=0xFFFF;
 REQUIRE(!invoke(0x00A7CC,s,{}).ok);
 // Original 0x026A70(4) resolves the wrapped 0xFFC8 bank base.
 constexpr auto bank_base=static_cast<Word>(8u-0x40u);
 r[bank_base]=0x1000;r[bank_base+1]=8;
 r[0x1000+2*4]=0x2233;r[0x1000+2*4+1]=0x3344;
 REQUIRE(invoke(0x02697D,s,{4,0x2100,0x2101}).ok);
 REQUIRE(r[0x2101]==0x2233&&r[0x2100]==0x3344);
 // Nested 0x02697D(2) supplies the next lookup base.
 r[0x1004]=0x1800;r[0x1005]=3;
 r[0x1800+2*7]=0x5678;r[0x1800+2*7+1]=0x9abc;
 REQUIRE(invoke(0x0269DF,s,{0xC007,0x2100,0x2101}).ok);
 REQUIRE(r[0x2101]==0x5678&&r[0x2100]==0x9abc);
 // 0x01C4A5, dynamic bank path.
 r[0x2178]=0;
 r[0x1000+2*3]=0x1A00;r[0x1000+2*3+1]=0x00FF;
 r[0x1A00+2*6]=0xB00B;r[0x1A00+2*6+1]=0xCAFE;
 REQUIRE(invoke(0x01C4A5,s,{3,6,0x2000,0x2001}).ok);
 REQUIRE(r[0x2001]==0xB00B&&r[0x2000]==0xCAFE);
 // The fixed 0x0BE5 bank bypasses the dynamic base.
 r[0x2178]=1;r[0x0BE5+2*3]=0x1B00;
 r[0x1B00+2*6]=0xABCD;r[0x1B00+2*6+1]=0x1357;
 REQUIRE(invoke(0x01C4A5,s,{3,6,0x2000,0x2001}).ok);
 REQUIRE(r[0x2001]==0xABCD&&r[0x2000]==0x1357);
 // Invalid indirect tables or output pointers never modify outputs.
 r[0x2000]=0xAAAA;r[0x2001]=0xBBBB;r[0x0BE5+2*3]=0xFFFF;
 REQUIRE(!invoke(0x01C4A5,s,{3,6,0x2000,0x2001}).ok);
 REQUIRE(r[0x2000]==0xAAAA&&r[0x2001]==0xBBBB);
 r[0x1004]=0xFFFF;
 REQUIRE(!invoke(0x0269DF,s,{7,0x2100,0x100}).ok);
 State tiny{o,std::span<Word>(r).first(24)};
 REQUIRE(!invoke(0x00A5A2,tiny,{2}).ok);
 REQUIRE(!invoke(0x00A7CC,tiny,{}).ok);
 REQUIRE(!invoke(0x02697D,tiny,{4,5,6}).ok);
 REQUIRE(!invoke(0x0269DF,tiny,{4,5,6}).ok);
 REQUIRE(!invoke(0x01C4A5,tiny,{3,6,7,8}).ok);
}
