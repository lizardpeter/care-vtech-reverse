#include <care/runtime/RetailLinkedPrimitives.hpp>
#include <array>
#include <stdexcept>
#include <vector>
using namespace care::runtime::linked;
#define CHECK(x) do{if(!(x))throw std::runtime_error(#x);}while(false)
int main(){
 std::vector<Word> memory(0x10000);State s{memory};
 CHECK(functions().size()==10);
 for(std::size_t i=1;i<functions().size();++i) CHECK(functions()[i-1].word<functions()[i].word);
 memory[0x10]=3;memory[0x11]=0xffff;
 CHECK(invoke(0x0160B7,s,{0x10,0x11,1,0}).ok);
 CHECK(memory[0x10]==4&&memory[0x11]==0);
 memory[0x10]=7;memory[0x11]=0xffff;
 CHECK(invoke(0x017518,s,{0x10,0x11,2,0}).ok&&memory[0x10]==8&&memory[0x11]==1);
 memory[0x10]=9;memory[0x11]=0xffff;
 CHECK(invoke(0x017526,s,{0x10,0x11,1,3}).ok&&memory[0x10]==13&&memory[0x11]==0);
 CHECK(invoke(0x01A396,s,{0x137,0x1234,0,0}).ok&&memory[0x2b37]==0x1234);
 CHECK(invoke(0x01A388,s,{0x37,0,0,0}).ok&&memory[0x2b37]==0x9234);
 memory[0x2812]=0xabcd;memory[0x2818]=0x1234;
 CHECK(invoke(0x01A3C6,s,{2,1,0,0}).ok&&memory[0x2812]==0xabcd);
 CHECK(invoke(0x01A3C6,s,{3,2,0,0}).ok&&memory[0x2818]==0x3234);
 CHECK(invoke(0x01A3C6,s,{0,7,0,0}).ok&&memory[0x2818]==0x3234);
 memory[0x17]=0x100;CHECK(invoke(0x01A67B,s,{0x23,0,0,0}).ok);
 CHECK(memory[0x323]==0x8000);
 CHECK(invoke(0x01C546,s,{0x12,0x44,2,1}).ok);
 CHECK(memory[0x217b]==0x12&&memory[0x217f]==0x44&&memory[0x2183]==2);
 CHECK(memory[0x2187]==0x122&&memory[0x218b]==1);
 CHECK(invoke(0x01C42B,s,{2,0,0,0}).ok);
 CHECK(memory[0x217b]==0xffff&&memory[0x217f]==0&&memory[0x218b]==0xffff);
 CHECK(invoke(0x01FF22,s,{0x1234,0x9876,0x400,0}).ok);
 CHECK(memory[8]==0x1234&&memory[9]==0x9876&&memory[0x400]==0xffff);
 CHECK(!invoke(0x012345,s,{}).ok);
 std::array<Word,30> shortmem{};State small{shortmem};
 CHECK(!invoke(0x01A388,small,{0x33,0,0,0}).ok);
 CHECK(!invoke(0x01FF22,small,{1,2,0x300,0}).ok);
}
