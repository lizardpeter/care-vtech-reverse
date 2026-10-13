#include <care/runtime/RetailEventIteration.hpp>
#include <array>
#include <stdexcept>
using namespace care::runtime;
#define REQUIRE(x) do {if(!(x))throw std::runtime_error("event iterator " #x);}while(false)
int main(){
    RetailObjectRegistry r;
    REQUIRE(r.insert({0xB102,0,0x1000,0,14}));
    REQUIRE(r.insert({0xB101,0,0x3000,0,12}));
    REQUIRE(r.insert({0xB101,0,0x2000,0,13}));
    REQUIRE(r.insert({0xB103,0,0x4000,0,15}));
    ClassDescriptor a{}; a.descriptor_word=0xB101;a.handler_count=3;
    a.handlers={{0x2003,0xC001,0x28001,false},{0x2010,0xC003,0x28003,false},{0,0,{},true}};
    ClassDescriptor b{};b.descriptor_word=0xB102;b.handler_count=1;
    b.handlers={{0x2010,0xC005,0x28005,false}};
    ClassDescriptor c{};c.descriptor_word=0xB103;c.handler_count=1;
    c.handlers={{0x2004,0xC007,0x28007,false}};
    std::array classes{a,b,c};
    RetailEventIteration it(r,classes);
    const auto frame=retail_event_frame(0x2010,{0,0},{0xAAAA,2,3,4});
    auto m=retail_02111E_first(it,frame);
    REQUIRE(m && m->object_handle==14 && m->registry_index==0);
    REQUIRE(m->handler_slot_word==0xC005 && m->payload==frame.payload);
    m=retail_0211FF_next(it);REQUIRE(m && m->object_handle==13);
    m=retail_0211FF_next(it);REQUIRE(m && m->object_handle==12);
    REQUIRE(!retail_0211FF_next(it) && it.pending_event()==0);
    m=it.first(retail_event_frame(0x2010,{0x3000,0},{7,6,5,4}));
    REQUIRE(m && m->object_handle==12 && m->payload[0]==7 && !it.next());
    REQUIRE(!it.first(retail_event_frame(0x2010,{0x4000,0})));
    REQUIRE(!it.first(retail_event_frame(0x2010,{0x9999,0})));
    REQUIRE(!it.first(retail_event_frame(0)));
    REQUIRE(r.insert({0xB101,0,0x0123,0x7777,16}));
    m=it.first(retail_event_frame(0x2003,{0x0123,0x7777}));
    REQUIRE(m && m->object_handle==16 && m->object_key==0x77770123 && !it.next());
    m=it.first(retail_event_frame(0x2003));REQUIRE(m && m->object_handle==13);
    m=it.next();REQUIRE(m && m->object_handle==12);
    m=it.next();REQUIRE(m && m->object_handle==16 && !it.next());
    r.clear();
    REQUIRE(!it.first(retail_event_frame(0x2010)) && !it.next());
}
