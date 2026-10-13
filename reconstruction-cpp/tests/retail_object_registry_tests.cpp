#include <care/runtime/RetailObjectRegistry.hpp>
#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <random>
#include <stdexcept>
using care::runtime::RetailObjectRegistry;
#define CHECK(e) do{if(!(e))throw std::runtime_error("retail registry failed: " #e);}while(false)
int main(){
    using Registry=RetailObjectRegistry;
    Registry r;
    CHECK(r.empty()&&r.valid()&&!r.selected_key());
    CHECK(r.find_index(0x12345678)==Registry::InvalidIndex);
    CHECK(care::runtime::retail_020F58_insert(r,{0xB111,0xA001,0xABCD,0x1234,5}));
    CHECK(r.insert({0xB112,0xA002,0x0000,0x0000,6}));
    CHECK(r.insert({0xB113,0xA003,0xAAAA,0x1234,7}));
    CHECK(r.insert({0xB114,0xA004,0x0000,0xFFFF,8}));
    CHECK(r.valid()&&r.size()==4);
    CHECK(r.lookup(0x1234ABCD)->handle==5);
    CHECK(r.lookup(0x1234AAAA)->handle==7);
    CHECK(care::runtime::retail_02103D_find(r,0x1234AAAA)==1);
    CHECK(r.find_index(0x1234ABCD)==2);
    CHECK(r.find_index(0xFFFFFFFF)==Registry::InvalidIndex);
    CHECK(!r.insert({0,0,0xABCD,0x1234,9}));
    CHECK(!r.insert({0,0,0xABCE,0x1234,5}));
    CHECK(!r.insert({0,0,0xABCE,0x1234,0}));
    CHECK(r.select_index(2)&&care::runtime::retail_0212AC_selected_handle(r)==5);
    auto raw=r.raw_record(2);
    CHECK((raw&&*raw==std::array<std::uint16_t,5>{0xB111,0xA001,0xABCD,0x1234,5}));
    CHECK(r.insert({0xB115,0,0x1111,0x0100,10}));
    CHECK(r.selected_handle()==5);
    CHECK(r.remove_handle(6)&&care::runtime::retail_0212BB_selected_key(r)==0x1234ABCD);
    CHECK(care::runtime::retail_02109D_remove(r,0x1234ABCD));
    CHECK(r.valid()&&r.size()==3&&!r.lookup_handle(5));
    r.clear();
    CHECK(r.empty()&&!r.selected_handle()&&r.valid());
    std::mt19937 rng(0xC4B34);
    std::map<std::uint32_t,std::uint16_t> expected;
    std::array<bool,256> in_use{};
    for(int step=0;step<10000;++step) {
        auto key=static_cast<std::uint32_t>(rng());
        auto handle=static_cast<std::uint16_t>(1+(rng()%255));
        if((rng()%4)!=0) {
            bool can=expected.size()<Registry::MaxRecords&&!in_use[handle];
            bool inserted=r.insert({0xB000,0,static_cast<std::uint16_t>(key&0xffffU),
                static_cast<std::uint16_t>((key>>16)&0xffffU),handle});
            CHECK(inserted==can);
            if(inserted){expected.emplace(key,handle);in_use[handle]=true;}
        } else if(!expected.empty()) {
            auto it=expected.begin();
            std::advance(it,rng()%expected.size());
            const auto target=it->first;
            const auto h=it->second;
            CHECK(r.remove_key(target));expected.erase(it);in_use[h]=false;
        }
        CHECK(r.valid()&&r.size()==expected.size());
        std::size_t idx=0;
        for(const auto& [k,v]:expected) {
            auto rec=r.at(idx);
            CHECK(rec&&rec->key()==k&&rec->handle==v);
            CHECK(r.find_index(k)==idx&&r.lookup_handle(v)==rec);
            ++idx;
        }
    }
}
