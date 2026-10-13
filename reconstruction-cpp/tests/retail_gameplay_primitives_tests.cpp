#include <care/runtime/RetailGameplayPrimitives.hpp>

#include <array>
#include <cstdint>
#include <stdexcept>
#define REQUIRE(expr) do{if(!(expr))throw std::runtime_error("Gameplay primitive regression failed: " #expr);}while(false)
using namespace care::runtime::primitives;
int main(){
    REQUIRE(zero_0113a0()==0&&zero_027204()==0&&one_02b858()==1);
    std::array<Word,32> obj{};
    REQUIRE(!read_first_02b24a({}).has_value());
    obj[0]=0x1234;REQUIRE(read_first_02b24a(obj)==0x1234);
    REQUIRE(conditional_write_016aa3(1,{},77));
    REQUIRE(!conditional_write_016aa3(0,{},77));
    obj[0]=42;
    REQUIRE(conditional_write_016aa3(1,obj,9)&&obj[0]==42);
    REQUIRE(conditional_write_016aa3(0,obj,9)&&obj[0]==9);
    obj[3]=55;obj[8]=5;
    REQUIRE(clear_feedback_00fa12(obj,5,0)&&obj[3]==55);
    REQUIRE(clear_feedback_00fa12(obj,5,1)&&obj[3]==0);
    obj[3]=55;REQUIRE(clear_feedback_00fa12(obj,4,0)&&obj[3]==0);
    obj[0]=5;obj[1]=8;obj[4]=9;
    REQUIRE(advance_state_012e6b(obj)&&obj[0]==8&&obj[4]==0);
    obj[0]=6;obj[11]=0;obj[12]=0;
    REQUIRE(advance_state_012e6b(obj)&&obj[0]==3);
    obj[0]=6;obj[11]=9;
    REQUIRE(advance_state_012e6b(obj)&&obj[0]==1);
    obj[0]=9;obj[4]=9;
    REQUIRE(advance_state_012e6b(obj)&&obj[0]==9&&obj[4]==0);
    obj.fill(0);
    REQUIRE(push_pair_025699(obj,17,18,3));
    REQUIRE(obj[13]==1&&obj[7]==17&&obj[8]==18);
    for(int i=0;i<4;i++)REQUIRE(push_pair_025699(obj,17,18,3));
    REQUIRE(obj[13]==0x14);
    const auto old=obj;
    REQUIRE(!push_pair_025699(obj,17,18,65535));
    REQUIRE(obj==old);
    for(Word a:{Word{0},Word{0x7fff},Word{0x1234},Word{0x4210}})
      for(Word b:{Word{0},Word{0x7fff},Word{0x4321}}){
        REQUIRE(blend_rgb555_01a30b(a,b,0)==(a&0x7fff));
        REQUIRE(blend_rgb555_01a30b(a,b,32)==(b&0x7fff));
      }
    REQUIRE(blend_rgb555_01a30b(0,0x7fff,16)==0x3def);
    return 0;
}
