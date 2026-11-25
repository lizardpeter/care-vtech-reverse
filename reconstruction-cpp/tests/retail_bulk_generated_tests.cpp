#include <care/runtime/RetailBulkReconstruction.hpp>
#include <algorithm>
#include <array>
#include <cstdint>
#include <stdexcept>
#include <vector>
using namespace care::runtime::bulk;
#define CHECK(condition) do {if(!(condition))throw std::runtime_error("Ghidra source subset: " #condition);}while(false)

int main() {
    const auto table=functions();
    CHECK(table.size()==FunctionCount);
    CHECK(!table.empty());
    for(std::size_t i=0;i<table.size();++i){
        CHECK(table[i].implementation!=nullptr);
        CHECK(table[i].arity<=Args{}.size());
        CHECK(table[i].original_word<=0x3fffff);
        if(i)CHECK(table[i-1].original_word<table[i].original_word);
    }
    std::vector<Word> ram(0x10000,0);
    std::array<Word,0x100> object{};
    State state{object,ram};

    // Test representative genuine Ghidra-translated leaves *when* they
    // remain in the automatically generated table. An original address
    // promoted to a dedicated native module must never cause this test
    // to refer to a removed generated declaration.
    const auto check_leaf=[&](std::uint32_t address,Word expected){
        const auto found=std::lower_bound(table.begin(),table.end(),address,
            [](const Entry& e,std::uint32_t sought){return e.original_word<sought;});
        if(found==table.end()||found->original_word!=address)return false;
        CHECK(found->arity==0 && found->returns_value);
        const auto result=found->implementation(state,Args{});
        CHECK(result.ok&&result.value==expected);
        return true;
    };
    std::size_t leaf_checks=0;
    leaf_checks+=check_leaf(0x0113A0,0);
    leaf_checks+=check_leaf(0x027204,0);
    leaf_checks+=check_leaf(0x02B858,1);
    CHECK(leaf_checks>=1);
    // 0x01A3C6 lives in RetailLinkedPrimitives.cpp and is intentionally
    // excluded from generated source; its behavior is tested there.
}
