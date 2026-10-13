#include <care/runtime/RetailActivityHandlers.hpp>
#include <array>
#include <stdexcept>
#include <vector>
using namespace care::runtime::activity;
#define CHECK(x) do{if(!(x))throw std::runtime_error("activity handler " #x);}while(false)
struct Stub{
 std::vector<std::uint32_t> targets;
 Word answer{0xA005};std::uint32_t reject{};
 static bool call(void* p,std::uint32_t target,std::span<const Word> args,Word* out)noexcept{
   auto& s=*static_cast<Stub*>(p);s.targets.push_back(target);
   if(target==s.reject)return false;
   if(out)*out=s.answer;return true;
 }
};
int main(){
 Stub stub;std::array<Word,16> object{};State s{object,{&stub,&Stub::call}};
 auto a=Arguments{};CHECK(functions().size()==FunctionCount);
 for(std::size_t i=1;i<functions().size();++i)
   CHECK(functions()[i-1].original_word_address<functions()[i].original_word_address);
 a[1]=0x10;CHECK(fn_0217D5(s,a).completed_calls==0);
 a[1]=3;CHECK(fn_0217D5(s,a).completed_calls==1 && stub.targets.back()==0x02B930);
 a[1]=4;CHECK(fn_0217F2(s,a).completed_calls==0);
 a[1]=6;CHECK(fn_0217F2(s,a).completed_calls==1 && stub.targets.back()==0x02BB0B);
 object[1]=0xFFFF;object[2]=0xFFFF;CHECK(fn_021886(s,{}).completed_calls==0);
 object[1]=0x12;object[2]=0x34;CHECK(fn_021886(s,{}).completed_calls==2);
 object[2]=0xFFFF;CHECK(fn_021BF0(s,{}).completed_calls==1 && object[2]==0xA005);
 CHECK(fn_021BF0(s,{}).completed_calls==0);
 object[4]=3;object[3]=0;CHECK(fn_021C56(s,{}).completed_calls==0 && object[4]==0);
 object[3]=1;CHECK(fn_021C56(s,{}).completed_calls==1);
 CHECK(fn_021DDF(s,{}).completed_calls==1 && stub.targets.back()==0x00F23F);
 CHECK(fn_021DEF(s,{}).completed_calls==1 && object[2]==0xFFFF);
 CHECK(fn_021DEF(s,{}).completed_calls==0);
 object[0]=0x1234;object[1]=0x4321;a={0,0x1234,0x4321,0};
 CHECK(fn_021E06(s,a).completed_calls==2 && stub.targets.back()==0x021338);
 a[2]=0;CHECK(fn_021E06(s,a).completed_calls==1);
 object[2]=0x1000;object[3]=1;object[11]=4;stub.answer=0;
 CHECK(fn_021EBC(s,{}).completed_calls==2 && object[11]==0);
 CHECK(stub.targets.back()==0x021E27);
 object[11]=1;CHECK(fn_021EE8(s,{}).completed_calls==0 && object[11]==2);
 object[11]=0;stub.answer=3;
 CHECK(fn_021EE8(s,{}).completed_calls==1);
 stub.answer=0;CHECK(fn_021EE8(s,{}).completed_calls==2);
 object[2]=0xFFFF;
 CHECK(fn_021C11(s,{}).completed && object[3]==0 && object[4]==1);
 object[2]=0x55;stub.answer=99;
 CHECK(fn_021C11(s,{}).completed_calls==2 && object[2]==0xFFFF && object[3]==200);
 stub.reject=0x00F1EE;object[2]=2;
 auto failed=fn_021DEF(s,{});
 CHECK(!failed.completed && failed.unresolved_target==0x00F1EE && object[2]==2);
 State missing{object,{}};
 CHECK(!fn_021DDF(missing,{}).completed);
 State small{std::span<Word>(object).first(2),{&stub,&Stub::call}};
 CHECK(!fn_021EE8(small,{}).completed);
}
