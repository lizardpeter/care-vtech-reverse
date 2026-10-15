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
 CHECK(e.size()==13);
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
 CHECK(!dispatch(0x0174C7,s,{0xFFFF,0,0x100,3}).ok);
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
 ram[0x1D06]=0xFFFF;CHECK(!dispatch(0x0212AC,s,{}).ok);
 CHECK(dispatch(0x0232BD,s,{0,2}).ok&&object[0x1C]==1);
 CHECK(!dispatch(0x0232BD,s,{0,0xFFFF}).ok);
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
 ram[0x20]=0xCAFE;ram[0x21]=0xBEEF;
 CHECK(dispatch(0x026A70,s,{0x30,0x201,0x202}).ok);
 CHECK(ram[0x202]==0xCAFE&&ram[0x201]==0xBEEF);
 CHECK(!dispatch(0x026A70,s,{0,0x201,0x202}).ok);
 object[0]=0xFEDC;
 CHECK(dispatch(0x02B24A,s,{}).value==0xFEDC);
 State empty{std::span<Word>{},ram};
 CHECK(!dispatch(0x02B24A,empty,{}).ok);
 State tiny{object,std::span<Word>(ram).first(4)};
 CHECK(!dispatch(0x00C007,tiny,{}).ok);
 CHECK(!dispatch(0x0174FE,tiny,{}).ok);
 CHECK(!dispatch(0x023D42,tiny,{}).ok);
}
