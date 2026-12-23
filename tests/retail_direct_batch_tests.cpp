#include <care/runtime/RetailDirectBatch.hpp>
#include <algorithm>
#include <span>
#include <array>
#include <cstdint>
#include <stdexcept>
#include <vector>
#define REQUIRE(expr) do{if(!(expr))throw std::runtime_error("Retail function regression failed: " #expr);}while(false)
using namespace care::runtime::direct;
int main(){
std::vector<Word> ram(0x10000,0xA55A);
// Objects are RAM pointers in the original; the tests keep one at ObjectAt.
constexpr Word ObjectAt=0x1000;
const std::span<Word> object=std::span<Word>(ram).subspan(ObjectAt,0x100);
State s{{},ram};
auto registry=functions();
REQUIRE(registry.size()==79);
for(std::size_t i=1;i<registry.size();++i) REQUIRE(registry[i-1].original_word_address<registry[i].original_word_address);
for(const auto& f:registry) REQUIRE(f.implementation!=nullptr);
{std::fill(object.begin(),object.end(),0xA55A);REQUIRE(fn_011005(s,{ObjectAt,0xBEEF,0,0}).ok);REQUIRE(object[14]==static_cast<Word>(0xBEEF));for(std::size_t i=0;i<object.size();++i)if(i!=14)REQUIRE(object[i]==0xA55A);}
{std::fill(object.begin(),object.end(),0xA55A);REQUIRE(fn_018B53(s,{ObjectAt,0xBEEF,0,0}).ok);REQUIRE(object[2]==static_cast<Word>(1));for(std::size_t i=0;i<object.size();++i)if(i!=2)REQUIRE(object[i]==0xA55A);}
{std::fill(object.begin(),object.end(),0xA55A);REQUIRE(fn_01A94B(s,{ObjectAt,0xBEEF,0,0}).ok);REQUIRE(object[8]==static_cast<Word>(1));for(std::size_t i=0;i<object.size();++i)if(i!=8)REQUIRE(object[i]==0xA55A);}
{std::fill(object.begin(),object.end(),0xA55A);REQUIRE(fn_01B6A8(s,{ObjectAt,0xBEEF,0,0}).ok);REQUIRE(object[2]==static_cast<Word>(0xffff));for(std::size_t i=0;i<object.size();++i)if(i!=2)REQUIRE(object[i]==0xA55A);}
{std::fill(object.begin(),object.end(),0xA55A);REQUIRE(fn_01B6E2(s,{ObjectAt,0xBEEF,0,0}).ok);REQUIRE(object[21]==static_cast<Word>(1));for(std::size_t i=0;i<object.size();++i)if(i!=21)REQUIRE(object[i]==0xA55A);}
{std::fill(object.begin(),object.end(),0xA55A);REQUIRE(fn_01D238(s,{ObjectAt,0xBEEF,0,0}).ok);REQUIRE(object[5]==static_cast<Word>(1));for(std::size_t i=0;i<object.size();++i)if(i!=5)REQUIRE(object[i]==0xA55A);}
{std::fill(object.begin(),object.end(),0xA55A);REQUIRE(fn_01F9CA(s,{ObjectAt,0xBEEF,0,0}).ok);REQUIRE(object[15]==static_cast<Word>(1));for(std::size_t i=0;i<object.size();++i)if(i!=15)REQUIRE(object[i]==0xA55A);}
{std::fill(object.begin(),object.end(),0xA55A);REQUIRE(fn_020D74(s,{ObjectAt,0xBEEF,0,0}).ok);REQUIRE(object[8]==static_cast<Word>(1));for(std::size_t i=0;i<object.size();++i)if(i!=8)REQUIRE(object[i]==0xA55A);}
{std::fill(object.begin(),object.end(),0xA55A);REQUIRE(fn_021EB3(s,{ObjectAt,0xBEEF,0,0}).ok);REQUIRE(object[11]==static_cast<Word>(1));for(std::size_t i=0;i<object.size();++i)if(i!=11)REQUIRE(object[i]==0xA55A);}
{std::fill(object.begin(),object.end(),0xA55A);REQUIRE(fn_0225DC(s,{ObjectAt,0xBEEF,0,0}).ok);REQUIRE(object[7]==static_cast<Word>(1));for(std::size_t i=0;i<object.size();++i)if(i!=7)REQUIRE(object[i]==0xA55A);}
{std::fill(object.begin(),object.end(),0xA55A);REQUIRE(fn_022A55(s,{ObjectAt,0xBEEF,0,0}).ok);REQUIRE(object[19]==static_cast<Word>(1));for(std::size_t i=0;i<object.size();++i)if(i!=19)REQUIRE(object[i]==0xA55A);}
{std::fill(object.begin(),object.end(),0xA55A);REQUIRE(fn_022A5E(s,{ObjectAt,0xBEEF,0,0}).ok);REQUIRE(object[19]==static_cast<Word>(0));for(std::size_t i=0;i<object.size();++i)if(i!=19)REQUIRE(object[i]==0xA55A);}
{std::fill(object.begin(),object.end(),0xA55A);REQUIRE(fn_022EF1(s,{ObjectAt,0xBEEF,0,0}).ok);REQUIRE(object[9]==static_cast<Word>(1));for(std::size_t i=0;i<object.size();++i)if(i!=9)REQUIRE(object[i]==0xA55A);}
{std::fill(object.begin(),object.end(),0xA55A);REQUIRE(fn_023238(s,{ObjectAt,0xBEEF,0,0}).ok);REQUIRE(object[34]==static_cast<Word>(1));for(std::size_t i=0;i<object.size();++i)if(i!=34)REQUIRE(object[i]==0xA55A);}
{std::fill(object.begin(),object.end(),0xA55A);REQUIRE(fn_023241(s,{ObjectAt,0xBEEF,0,0}).ok);REQUIRE(object[34]==static_cast<Word>(0));for(std::size_t i=0;i<object.size();++i)if(i!=34)REQUIRE(object[i]==0xA55A);}
{std::fill(object.begin(),object.end(),0xA55A);REQUIRE(fn_023601(s,{ObjectAt,0xBEEF,0,0}).ok);REQUIRE(object[5]==static_cast<Word>(1));for(std::size_t i=0;i<object.size();++i)if(i!=5)REQUIRE(object[i]==0xA55A);}
{std::fill(object.begin(),object.end(),0xA55A);REQUIRE(fn_023988(s,{ObjectAt,0xBEEF,0,0}).ok);REQUIRE(object[16]==static_cast<Word>(1));for(std::size_t i=0;i<object.size();++i)if(i!=16)REQUIRE(object[i]==0xA55A);}
{std::fill(object.begin(),object.end(),0xA55A);REQUIRE(fn_02469C(s,{ObjectAt,0xBEEF,0,0}).ok);REQUIRE(object[5]==static_cast<Word>(1));for(std::size_t i=0;i<object.size();++i)if(i!=5)REQUIRE(object[i]==0xA55A);}
{std::fill(object.begin(),object.end(),0xA55A);REQUIRE(fn_0252C4(s,{ObjectAt,0xBEEF,0,0}).ok);REQUIRE(object[9]==static_cast<Word>(1));for(std::size_t i=0;i<object.size();++i)if(i!=9)REQUIRE(object[i]==0xA55A);}
{std::fill(object.begin(),object.end(),0xA55A);REQUIRE(fn_0265AF(s,{ObjectAt,0xBEEF,0,0}).ok);REQUIRE(object[4]==static_cast<Word>(1));for(std::size_t i=0;i<object.size();++i)if(i!=4)REQUIRE(object[i]==0xA55A);}
{std::fill(object.begin(),object.end(),0xA55A);REQUIRE(fn_027C51(s,{ObjectAt,0xBEEF,0,0}).ok);REQUIRE(object[10]==static_cast<Word>(1));for(std::size_t i=0;i<object.size();++i)if(i!=10)REQUIRE(object[i]==0xA55A);}
{std::fill(object.begin(),object.end(),0xA55A);REQUIRE(fn_027E63(s,{ObjectAt,0xBEEF,0,0}).ok);REQUIRE(object[7]==static_cast<Word>(1));for(std::size_t i=0;i<object.size();++i)if(i!=7)REQUIRE(object[i]==0xA55A);}
{std::fill(object.begin(),object.end(),0xA55A);REQUIRE(fn_0280F2(s,{ObjectAt,0xBEEF,0,0}).ok);REQUIRE(object[7]==static_cast<Word>(1));for(std::size_t i=0;i<object.size();++i)if(i!=7)REQUIRE(object[i]==0xA55A);}
{std::fill(object.begin(),object.end(),0xA55A);REQUIRE(fn_02818B(s,{ObjectAt,0xBEEF,0,0}).ok);REQUIRE(object[4]==static_cast<Word>(0));for(std::size_t i=0;i<object.size();++i)if(i!=4)REQUIRE(object[i]==0xA55A);}
{std::fill(object.begin(),object.end(),0xA55A);REQUIRE(fn_0282AE(s,{ObjectAt,0xBEEF,0,0}).ok);REQUIRE(object[9]==static_cast<Word>(1));for(std::size_t i=0;i<object.size();++i)if(i!=9)REQUIRE(object[i]==0xA55A);}
{std::fill(object.begin(),object.end(),0xA55A);REQUIRE(fn_028CD2(s,{ObjectAt,0xBEEF,0,0}).ok);REQUIRE(object[5]==static_cast<Word>(1));for(std::size_t i=0;i<object.size();++i)if(i!=5)REQUIRE(object[i]==0xA55A);}
{std::fill(object.begin(),object.end(),0xA55A);REQUIRE(fn_029469(s,{ObjectAt,0xBEEF,0,0}).ok);REQUIRE(object[2]==static_cast<Word>(1));for(std::size_t i=0;i<object.size();++i)if(i!=2)REQUIRE(object[i]==0xA55A);}
{std::fill(object.begin(),object.end(),0xA55A);REQUIRE(fn_029D32(s,{ObjectAt,0xBEEF,0,0}).ok);REQUIRE(object[6]==static_cast<Word>(1));for(std::size_t i=0;i<object.size();++i)if(i!=6)REQUIRE(object[i]==0xA55A);}
{std::fill(object.begin(),object.end(),0xA55A);REQUIRE(fn_02AA42(s,{ObjectAt,0xBEEF,0,0}).ok);REQUIRE(object[5]==static_cast<Word>(1));for(std::size_t i=0;i<object.size();++i)if(i!=5)REQUIRE(object[i]==0xA55A);}
{std::fill(object.begin(),object.end(),0xA55A);REQUIRE(fn_02AFA2(s,{ObjectAt,0xBEEF,0,0}).ok);REQUIRE(object[4]==static_cast<Word>(1));for(std::size_t i=0;i<object.size();++i)if(i!=4)REQUIRE(object[i]==0xA55A);}
{REQUIRE(!fn_023238(s,{0x7FFF}).ok);} // field 0x22 would lie past the end of RAM
{REQUIRE(fn_00A7C2(s,{0xffff,0,0,0}).ok);REQUIRE(ram[0x225e]==0x7f);}
{ram[0x2232]=0;auto r=fn_00A382(s,{12,34,1,0});REQUIRE(r.ok&&ram[0x2232]==0x201&&ram[0x2233]==12&&ram[0x2234]==34&&ram[0x2235]==12&&ram[0x2236]==34&&ram[0x3404]==0x160&&ram[0x3405]==0xc000);}
{auto r=fn_014C30(s,{0,2,3,4});REQUIRE(r.ok&&ram[0xdf6]==static_cast<Word>(0-0xa0)&&ram[0xdf7]==static_cast<Word>(3-0xa0)&&ram[0xdf8]==static_cast<Word>(2-0x77)&&ram[0xdf9]==static_cast<Word>(4-0x77));}
{std::fill(object.begin(),object.end(),0);object[0]=0x1d;REQUIRE(fn_014F43(s,{ObjectAt}).ok);REQUIRE(object[0]==0x17);object[0]=0xf;REQUIRE(fn_016D2A(s,{ObjectAt}).ok);REQUIRE(object[0]==1);object[0]=2;REQUIRE(fn_016D2A(s,{ObjectAt}).ok);REQUIRE(object[0]==1);object[0]=4;REQUIRE(fn_016D2A(s,{ObjectAt}).ok);REQUIRE(object[0]==4);object[0]=4;REQUIRE(fn_01FBEE(s,{ObjectAt}).ok);REQUIRE(object[0]==1);}
{object[0xd]=9;REQUIRE(fn_0256C7(s,{ObjectAt}).ok);REQUIRE(object[0xd]==0x14);object[0xd]=2;REQUIRE(fn_0256C7(s,{ObjectAt}).ok);REQUIRE(object[0xd]==2);}
{auto x=fn_01C904(s,{8,10,9,0});REQUIRE(x.ok&&x.value==9);auto y=fn_02835B(s,{0xfffe,0,0,0});REQUIRE(y.ok&&y.value==2);}
{ram[0x3d06]=0xff;REQUIRE(fn_025CD2(s,{}).value==0);REQUIRE(fn_025CD9(s,{}).value==0);ram[0x3d06]=0;REQUIRE(fn_025CD2(s,{}).value==0x80);REQUIRE(fn_025CD9(s,{}).value==8);}
{ram[0x22b8]=1;REQUIRE(fn_02B85E(s,{}).value==1);REQUIRE(fn_02B86B(s,{}).value==0);ram[0x22b8]=2;REQUIRE(fn_02B85E(s,{}).value==0);REQUIRE(fn_02B86B(s,{}).value==1);}
{ram[0x2813]=0xffff;ram[0x2819]=0xffff;REQUIRE(fn_00DA01(s,{}).ok);REQUIRE(ram[0x201b]==0xffff&&ram[0x2813]==0xffef&&ram[0x2819]==0xffef);}
{ram[0x140a]=42;REQUIRE(fn_014A4E(s,{1,0,0,0}).ok);REQUIRE(ram[0x140a]==1);REQUIRE(fn_014A5E(s,{1,0,0,0}).ok);REQUIRE(ram[0x140a]==0);}
{auto r=fn_00DCF2(s,{2,0,0,0});REQUIRE(r.ok&&r.value==1&&ram[0x2019]==2);auto v=ram[0x2019];REQUIRE(fn_00DCF2(s,{3,0,0,0}).ok);REQUIRE(ram[0x2019]==v);}
{std::fill(object.begin(),object.end(),0);auto a=invoke_original(0x023238,s,{ObjectAt});REQUIRE(a.has_value()&&a->ok&&object[0x22]==1);auto b=invoke_original(0x023241,s,{ObjectAt});REQUIRE(b.has_value()&&b->ok&&object[0x22]==0);REQUIRE(!invoke_original(0xDEAD00,s,{}).has_value());}
return 0;}
