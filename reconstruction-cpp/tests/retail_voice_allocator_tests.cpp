#include <care/audio/RetailEffectScheduler.hpp>
#include <array>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <vector>
using namespace care::audio::retail;
#define CHECK(e) do{if(!(e))throw std::runtime_error(#e);}while(false)
struct Fake {
 bool active{true},can_stop{true},known{true};
 std::vector<Word> stops;
 static bool stop(void* p,Word channel)noexcept {
   auto& x=*static_cast<Fake*>(p);x.stops.push_back(channel);return x.can_stop;
 }
 static std::optional<bool> status(void* p,Word)noexcept {
   auto& x=*static_cast<Fake*>(p);
   return x.known?std::optional<bool>{x.active}:std::nullopt;
 }
};
int main(){
 std::vector<Word> ram(0x10000,0xffff);Fake f;
 State s{ram,Backend{&f,nullptr,&Fake::stop,&Fake::status,nullptr}};
 for(Word i=1;i<4;i++){
   ram[0x2181+i]=i;ram[0x217d+i]=static_cast<Word>(5+i);
   ram[0x2189+i]=0;ram[0x2185+i]=0x70+i;ram[0x2179+i]=0x4000;
 }
 CHECK(select_slot_01C578(s,10,1).ok&&select_slot_01C578(s,10,1).slot==1);
 CHECK(select_slot_01C578(s,5,1).slot==InvalidVoice);
 CHECK(select_slot_01C578(s,6,1).slot==InvalidVoice);
 CHECK(select_slot_01C578(s,6,2).slot==1);
 CHECK(select_slot_01C578(s,0,3).slot==1);
 CHECK(select_slot_01C578(s,10,0).slot==InvalidVoice);
 f.active=false;
 CHECK(select_slot_01C578(s,10,0).slot==1);
 f.active=true;
 ram[0x2181+2]=0xffff;
 auto choice=select_slot_01C578(s,7,0);
 CHECK(choice.ok&&choice.slot==2&&!choice.replace);
 ram[0x2181+2]=2;
 f.known=false;
 CHECK(!select_slot_01C578(s,10,1).ok);
 f.known=true;
 auto replaced=replace_physical_01C4FD(s,0x4002,12,1,0);
 CHECK(replaced.ok&&ram[0x219b]==0x71);
 CHECK(!f.stops.empty()&&f.stops.back()==1);
 CHECK(ram[0x2179+1]==0x4002&&ram[0x217d+1]==12);
 CHECK(ram[0x2181+1]==1&&ram[0x2185+1]==0x21&&ram[0x2189+1]==0);
 f.can_stop=false;const auto old=ram[0x2185+1];
 CHECK(!replace_physical_01C4FD(s,0x4003,17,1,1).ok);
 CHECK(ram[0x2185+1]==old&&ram[0x2179+1]==0x4002);
 f.can_stop=true;
 CHECK(replace_physical_01C4FD(s,0x4444,17,1,1).ok);
 CHECK(ram[0x2189+1]==1);
 // The cartridge takes any slot: the record addresses are 16-bit sums,
 // so slot 4's descriptor lands on slot 0's priority word.
 CHECK(replace_physical_01C4FD(s,1,2,0,0).ok&&ram[0x2179]==1&&ram[0x217d]==2);
 CHECK(replace_physical_01C4FD(s,5,1,4,0).ok&&ram[0x217d]==5&&ram[0x2181]==1);
 ram[0x340f]=0b1010;
 const Word addr=static_cast<Word>(2u-0x5dd7u);
 ram[addr]=0b1000;ram[0x3d2f]=17;
 auto idle=hardware_idle_00A77F(s,2);
 CHECK(idle.ok&&idle.value==0&&ram[0x3d2f]==0);
 ram[addr]=0b0100;
 CHECK(hardware_idle_00A77F(s,2).value==1);
 CHECK(dispatch(0x00A77F,s,std::array<Word,1>{2}).value==1);
 CHECK(dispatch(0x01C4FD,s,std::array<Word,4>{0x3333,20,2,1}).ok);
 CHECK(!dispatch(0x01C4FD,s,std::array<Word,3>{0x3333,20,2}).ok);
 State tiny{std::span<Word>(ram).first(32),s.backend};
 CHECK(!select_slot_01C578(tiny,1,1).ok);
 CHECK(!replace_physical_01C4FD(tiny,1,1,1,1).ok);
 CHECK(!hardware_idle_00A77F(tiny,1).ok);
}
