#include <care/runtime/RetailEvidenceBatch.hpp>
#include <array>
#include <stdexcept>
#include <vector>
using namespace care::runtime::evidence;
#define CHECK(x) do {if(!(x))throw std::runtime_error(#x);} while(false)
int main() {
 std::vector<Word> ram(0x10000,0);
 std::array<Word,128> object{};
 State s{object,ram};
 const auto e=functions();
 CHECK(e.size()==25);
 for(std::size_t i=1;i<e.size();++i)CHECK(e[i-1].original_word<e[i].original_word);
 CHECK(!dispatch(0xDEADBEEF,s,{}).ok);
 ram[0x2019]=9;ram[0x2085]=9;
 CHECK(dispatch(0x00C007,s,{}).ok);
 CHECK(ram[0x2017]==2&&ram[0x2018]==0xC795);
 CHECK(ram[0x2019]==0&&ram[0x201B]==0xFFFF&&ram[0x201C]==0xFFFF);
 CHECK(ram[0x2053]==0&&ram[0x2085]==0);
 ram[0x2232]=0;ram[0x340F]=0xF0FF;ram[0x220D]=0x00F0;ram[0x220F]=3;
 CHECK(dispatch(0x00A3A7,s,{}).ok&&ram[0x2210]==0);
 ram[0x2232]=1;
 CHECK(dispatch(0x00A3A7,s,{}).ok);
 for(int i=0;i<4;++i)CHECK(ram[0x2210+i]==0xF00F);
 CHECK(ram[0x3405]==0x4000&&ram[0x3400]==0xF00F);
 CHECK(ram[0x2232]==0x401&&ram[0x220E]==0);
 ram[0x220F]=0xFFFF;ram[0x2232]=1;
 CHECK(!dispatch(0x00A3A7,s,{}).ok&&ram[0x2232]==1);
 ram[0xDE2]=0x11;ram[0xDE3]=0x22;ram[0xDEA]=0x33;ram[0xDEB]=0x44;
 CHECK(dispatch(0x014543,s,{1,0x90,0x91,0}).value==1);
 CHECK(ram[0x90]==0x11&&ram[0x91]==0x22);
 CHECK(dispatch(0x014543,s,{2,0x90,0x91,0}).value==1);
 CHECK(ram[0x90]==0x33&&ram[0x91]==0x44);
 CHECK(dispatch(0x014543,s,{3,0x90,0x91,0}).value==0);
 ram[0x100]=1;ram[0x101]=2;ram[0x102]=3;ram[0x103]=4;
 CHECK(dispatch(0x0174C7,s,{0x101,0,0x100,3}).ok);
 CHECK(ram[0x101]==1&&ram[0x102]==1&&ram[0x103]==1);
 // Near destination wraps (checked against the cartridge): 0xFFFF is ignored
 // cartridge space, then 0x0000 and 0x0001 receive the next two words.
 ram[0xFFFF]=0x7777;
 CHECK(dispatch(0x0174C7,s,{0xFFFF,0,0x100,3}).ok);
 CHECK(ram[0xFFFF]==0x7777&&ram[0x0000]==ram[0x101]&&ram[0x0001]==ram[0x102]);
 for(std::uint32_t i=0;i<0x400;++i)ram[0x255+i]=static_cast<Word>(i*7);
 CHECK(dispatch(0x0174FE,s,{}).ok);
 for(std::uint32_t i=0;i<0x400;++i)CHECK(ram[0x2C00+i]==static_cast<Word>(i*7));
 CHECK(dispatch(0x01C6D1,s,{0xFFFF}).value==0xFFFF);
 CHECK(dispatch(0x01C6D1,s,{0xF}).value==0xFFFF);
 for(int i=0;i<4;++i){ram[0x2189+i]=0xFFFF;ram[0x2185+i]=0xFFFF;}
 CHECK(dispatch(0x01C6D1,s,{0x77}).value==0xFFFF);
 ram[0x2189+2]=0;ram[0x2185+2]=0x77;ram[0x2181+2]=5;
 ram[0x3003+5*16]=0xE2;
 CHECK(dispatch(0x01C6D1,s,{0x77}).value==0x62);
 ram[0x2181+2]=0xFFFF;CHECK(!dispatch(0x01C6D1,s,{0x77}).ok);
 ram[0x1D06]=3;ram[0x1D15+15]=0xABCD;
 CHECK(dispatch(0x0212AC,s,{}).value==0xABCD);
 ram[0x1D06]=0xFFFF;ram[0x1D10]=0x5151; // 0x1D15 + 0xFFFF*5 wraps to 0x1D10
 CHECK(dispatch(0x0212AC,s,{}).value==0x5151);
 // The object is the first argument, a near pointer: [object + 26 + index] = 1.
 CHECK(dispatch(0x0232BD,s,{0,2}).ok&&ram[0x1C]==1);
 CHECK(dispatch(0x0232BD,s,{0,0xFFFF}).ok&&ram[0x19]==1);
 for(int i=0;i<0x12;++i)ram[0x1413+i]=0xFFFF;
 CHECK(dispatch(0x023D42,s,{}).ok);
 CHECK(ram[0x1413]==0x8000&&ram[0x1423]==0&&ram[0x1424]==0);
 for(int i=0;i<15;++i)CHECK(ram[0x1414+i]==0);
 ram[0x1423]=0x0013;ram[0x1424]=0x1500;
 ram[0x1500]=0x0025;ram[0x1501]=0;
 CHECK(dispatch(0x023E9B,s,{0x13}).value==0);
 CHECK(dispatch(0x023E46,s,{0x13}).value==0x1425);
 CHECK(ram[0x1423]==0x8013);
 CHECK(dispatch(0x023E9B,s,{0x13}).value==0x1425);
 CHECK(dispatch(0x023E46,s,{0x25}).value==0x1502);
 CHECK(dispatch(0x023E46,s,{0x55}).value==0);
 ram[0x1501]=0x1423;
 CHECK(!dispatch(0x023E46,s,{0x55}).ok);
 {
 // 026A70 reads the system ROM table at 3F:(2*a0 - 0x40) (DS = 0x3F), and
 // 02B24A reads ds:[a0] with DS = a1 & 0x3F: they need the whole space.
 std::vector<Word> big(0x400000,0);State b{object,big};
 big[0x3F0020]=0xCAFE;big[0x3F0021]=0xBEEF;
 CHECK(dispatch(0x026A70,b,{0x30,0x201,0x202}).ok);
 CHECK(big[0x202]==0xCAFE&&big[0x201]==0xBEEF);
 big[0x3FFFC0]=0x1234;big[0x3FFFC1]=0x5678; // 2*0 - 0x40 wraps to 0xFFC0
 CHECK(dispatch(0x026A70,b,{0,0x201,0x202}).ok);
 CHECK(big[0x202]==0x1234 && big[0x201]==0x5678);
 big[0x51234]=0xFEDC;
 CHECK(dispatch(0x02B24A,b,{0x1234,5}).value==0xFEDC);
 CHECK(dispatch(0x02B24A,b,{0x1234,0x45}).value==0xFEDC); // DS keeps six bits
 }
 // Original 0x01C1A6 seven-word queue frame extraction.
 ram[0x1700]=2;ram[0x1701]=1;
 for(int i=0;i<7;++i)ram[0x1700+7+3+i]=static_cast<Word>(i+0x60);
 CHECK(dispatch(0x01C1A6,s,{0x1700,0x1800}).value==1);
 for(int i=0;i<7;++i)CHECK(ram[0x1800+i]==i+0x60);
 CHECK(ram[0x1700]==2);
 ram[0x1700]=0;CHECK(dispatch(0x01C1A6,s,{0x1700,0x1800}).value==0);
 // Linked list flag tests, two free slots and cycle rejection.
 ram[0x1600]=0;ram[0x1601]=0x1602;
 ram[0x1602]=0x8001;ram[0x1603]=0;
 CHECK(dispatch(0x023F69,s,{0x1600,0}).value==1);
 CHECK(dispatch(0x023F69,s,{0x1600,0x1600}).value==0);
 ram[0x1602]=0;
 CHECK(dispatch(0x023F88,s,{0x1600,0x200,0x201}).value==1);
 CHECK(ram[0x200]==0x1600&&ram[0x201]==0x1602);
 ram[0x1603]=0x1600;
 CHECK(!dispatch(0x023F69,s,{0x1600,0}).ok);
 ram[0x1603]=0;
 // Exact 0x0255F4 six-pair initializer and return pointer.
 ram[0x3D2C]=4;ram[0x3D2D]=8;
 CHECK(dispatch(0x0255F4,s,{0x123,0x456,0x1900}).value==0x190B);
 CHECK(ram[0xD]==0x123&&ram[0xE]==0x456&&ram[0x2308]==12);
 CHECK(ram[0x1900]==0xFFFF&&ram[0x190D]==0&&ram[0x190E]==0xFFFF);
 CHECK(ram[0x1910]==0x123&&ram[0x1911]==0x456);
 for(int i=1;i<=12;++i)CHECK(ram[0x1900+i]==0);
 // A near pointer at 0xFFFF: its fields wrap to 0x0000.. (0xFFFF itself is
 // ignored cartridge space), and the return value wraps too.
 ram[0x000A]=0xAAAA;ram[0xFFFF]=0x7777;
 CHECK(dispatch(0x0255F4,s,{0x123,0x456,0xFFFF}).value==0x000A);
 CHECK(ram[0x000A]==0&&ram[0x000F]==0x123&&ram[0x0010]==0x456&&ram[0xFFFF]==0x7777);
 // Selected audio handle: reject invalid/mismatched handles without touching state.
 ram[0x2199]=0xFFFF;ram[0x219A]=0xCAFE;ram[0x225E]=42;
 CHECK(dispatch(0x01C8E0,s,{0xFFFF}).value==0xFFFF);
 CHECK(dispatch(0x01C93E,s,{0xFFFF}).value==0xFFFF);
 CHECK(dispatch(0x01C954,s,{}).ok&&ram[0x219A]==0xCAFE);
 ram[0x2199]=0x8001;ram[0x2232]=1;
 CHECK(dispatch(0x01C8E0,s,{0x8001}).value==1);
 CHECK(dispatch(0x01C93E,s,{0x8001}).value==42);
 CHECK(dispatch(0x01C93E,s,{1}).value==0xFFFF);
 CHECK(dispatch(0x01C91C,s,{1,99}).ok&&ram[0x225E]==42);
 // All 65,536 signed input words exercise the two original clamps.
 for(std::uint32_t i=0;i<=0xFFFF;++i){
  const Word x=static_cast<Word>(i);
  const int signed_x=i>=0x8000?static_cast<int>(i)-0x10000:static_cast<int>(i);
  const Word clamped=signed_x<0?0:signed_x>127?127:static_cast<Word>(signed_x);
  CHECK(dispatch(0x01C91C,s,{0x8001,x}).ok&&ram[0x225E]==clamped);
  ram[0x3401]=0xAB80;
  CHECK(dispatch(0x01C997,s,{x}).ok);
  CHECK(ram[0x3401]==(0xAB80|(clamped==0?1:clamped)));
 }
 ram[0x2232]=0;CHECK(dispatch(0x01C8E0,s,{0x8001}).value==0);
 CHECK(ram[0x2199]==0xFFFF&&ram[0x219A]==0);
 // Conditional pause/resume and release use the actual native callees.
 ram[0x2199]=7;ram[0x219A]=9;ram[0x2232]=1;
 ram[0x220D]=0xF0;ram[0x220F]=3;ram[0x340F]=0xF0FF;
 ram[0x3405]=0;
 CHECK(dispatch(0x01C968,s,{8}).ok&&ram[0x3405]==0);
 CHECK(dispatch(0x01C968,s,{7}).ok&&ram[0x3405]==0x4000);
 CHECK(ram[0x2232]==0x401&&ram[0x2213]==0xF00F);
 CHECK(dispatch(0x01C97B,s,{8}).ok&&ram[0x2232]==0x401);
 CHECK(dispatch(0x01C97B,s,{7}).ok&&ram[0x3405]==0xC000);
 CHECK(ram[0x2232]==1);
 CHECK(dispatch(0x01C954,s,{}).ok);
 CHECK(ram[0x2199]==0xFFFF&&ram[0x219A]==0&&ram[0x2232]==0);
 CHECK(ram[0x3405]==0&&ram[0x3400]==0xF00F);
 // Ordered startup writes retain unrelated GPIO bits.
 ram[0x3D00]=0x20;ram[0x3D0B]=1;ram[0x3D0D]=2;ram[0x3D0E]=4;
 CHECK(dispatch(0x02B8AB,s,{}).ok);
 CHECK(ram[0x2854]==6&&ram[0x3D00]==0x21&&ram[0x3D01]==0x3000);
 CHECK(ram[0x3D03]==0xFFFF&&ram[0x3D04]==0xFFFF&&ram[0x3D05]==0xFFF);
 CHECK(ram[0x3D0B]==0x801&&ram[0x3D0D]==0x802&&ram[0x3D0E]==0x804);
 State truncated{object,std::span<Word>(ram).first(0x3D0E)};
 ram[0x2854]=0xCAFE;
 CHECK(!dispatch(0x02B8AB,truncated,{}).ok&&ram[0x2854]==0xCAFE);
 State short_audio{object,std::span<Word>(ram).first(0x219A)};
 ram[0x2199]=7;
 CHECK(!dispatch(0x01C954,short_audio,{}).ok&&ram[0x2199]==7);
 State tiny{object,std::span<Word>(ram).first(4)};
 CHECK(!dispatch(0x00C007,tiny,{}).ok);
 CHECK(!dispatch(0x0174FE,tiny,{}).ok);
 CHECK(!dispatch(0x023D42,tiny,{}).ok);
}
