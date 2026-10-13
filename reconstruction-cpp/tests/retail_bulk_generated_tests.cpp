#include <care/runtime/RetailBulkReconstruction.hpp>
#include <algorithm>
#include <array>
#include <cstdint>
#include <stdexcept>
#include <vector>
using namespace care::runtime::bulk;
#define CHECK(condition) do {if(!(condition))throw std::runtime_error("Ghidra source subset: " #condition);}while(false)
int main(){
    auto table=functions();
    CHECK(table.size()==FunctionCount && table.size()>=4);
    for(std::size_t i=1;i<table.size();++i)CHECK(table[i-1].original_word<table[i].original_word);
    std::vector<Word> ram(0x4000,0);
    std::array<Word,0x100> object{};
    State state{object,ram};
    CHECK(fn_0113A0(state,{}).ok && fn_0113A0(state,{}).value==0);
    CHECK(fn_027204(state,{}).ok && fn_027204(state,{}).value==0);
    CHECK(fn_02B858(state,{}).ok && fn_02B858(state,{}).value==1);
    ram[0x2812]=0xFFFF;ram[0x2818]=0xFFFF;
    CHECK(fn_01A3C6(state,{2,1,0,0}).ok);
    CHECK(ram[0x2812]==0xEFFF && ram[0x2818]==0xFFFF);
    CHECK(fn_01A3C6(state,{0,2,0,0}).ok);
    CHECK(ram[0x2818]==0xCFFF);
    CHECK(!fn_01A3C6(state,{1,5,0,0}).value);
    std::array<Word,2> short_ram{};State small{object,short_ram};
    CHECK(!fn_01A3C6(small,{1,1,0,0}).ok);
}
