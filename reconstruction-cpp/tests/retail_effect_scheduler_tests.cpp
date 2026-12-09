#include <care/audio/RetailEffectScheduler.hpp>
#include <array>
#include <cstddef>
#include <cstdint>
#include <random>
#include <stdexcept>
#include <vector>

using namespace care::audio::retail;
#define CHECK_STR2(x) #x
#define CHECK_STR(x) CHECK_STR2(x)
#define CHECK(c) do { if(!(c)) throw std::runtime_error(#c " (line " CHECK_STR(__LINE__) ")"); } while(false)
struct Fake {
    Word next{2};
    bool allow_stop{true};
    bool allow_status{true};
    bool allow_resource{true};
    std::vector<Word> stopped{};
    std::vector<std::array<Word,4>> played{};
    static Word play(void* context,Word sample,Word options,std::int16_t priority,Word mode)noexcept {
        auto& fake=*static_cast<Fake*>(context);
        fake.played.push_back({sample,options,static_cast<Word>(priority),mode});
        return fake.next;
    }
    static bool stop(void* context,Word value)noexcept {
        auto& f=*static_cast<Fake*>(context);
        if(!f.allow_stop)return false;
        f.stopped.push_back(value);return true;
    }
    static std::optional<bool> active(void* context,Word value)noexcept {
        auto& f=*static_cast<Fake*>(context);
        if(!f.allow_status)return std::nullopt;
        return value!=0xDD;
    }
    static std::optional<Resource> resource(void* context,Word pointer)noexcept {
        auto& f=*static_cast<Fake*>(context);
        if(!f.allow_resource)return std::nullopt;
        return Resource{static_cast<Word>(pointer+5),0x4545};
    }
};
int main(){
    std::vector<Word> ram(0x10000,0); // the whole 16-bit near space, as the record writes wrap there
    Fake fake;
    State state{ram,Backend{&fake,&Fake::play,&Fake::stop,&Fake::active,&Fake::resource}};
    CHECK(reset_0258C6(state));
    for(std::size_t i=0;i<4;++i){
        CHECK(ram[0x219E + 7*i]==0xFFFF);
        CHECK(ram[0x218D+i]==0);
        CHECK(ram[0x2195+i]==0xFFFF);
    }
    CHECK(dispatch(0x01C709,state,{}).ok);
    CHECK(active_025B1F(state,0).ok&&active_025B1F(state,0).value==0);
    fake.next=3;
    auto result=play_0258EA(state,0x100,0x21,6,2);
    CHECK(result.ok&&result.value==7);
    CHECK(fake.played.back()[0]==0x100);
    CHECK(fake.played.back()[1]==0x21);
    CHECK(fake.played.back()[2]==6);
    CHECK(fake.played.back()[3]==2);
    fake.next=0xffff;
    result=play_0258EA(state,0x100,0x21,6,2);
    CHECK(result.ok&&result.value==0xffff);
    fake.next=3;
    ram[0x219B]=2;
    result=play_0258EA(state,0x2100,0x55,8,0);
    CHECK(result.ok&&result.value==0);
    CHECK(ram[0x3D2F]==8);
    CHECK(ram[0x219E]==3);
    CHECK(ram[0x219C]==8 && ram[0x219D]==0x4545);
    CHECK(ram[0x219F]==0x55 && ram[0x21A0]==8);
    CHECK(ram[0x2191]==8 && ram[0x2195]==0);
    CHECK(active_025B1F(state,0).ok&&active_025B1F(state,0).value==1);
    CHECK(active_025B1F(state,4).value==1);
    CHECK(dispatch(0x025B3F,state,std::array<Word,1>{0}).ok);
    CHECK(ram[0x219E]==0xFFFF && ram[0x21A2]==0);
    CHECK(fake.stopped.back()==3);
    CHECK(stop_025B3F(state,4).ok&&fake.stopped.back()==0);
    CHECK(stop_025B3F(state,15).ok&&fake.stopped.back()==15);
    CHECK(reset_0258C6(state));
    ram[0x219E]=2;ram[0x2195]=0;ram[0x218D]=1;ram[0x2191]=10;
    fake.next=3;
    fake.stopped.clear();
    result=play_0258EA(state,0x2100,0x51,9,0x8001);
    CHECK(result.ok&&result.value==0xffff&&fake.stopped.empty());
    result=play_0258EA(state,0x2100,0x51,11,0x8001);
    CHECK(result.ok&&result.value==0);
    CHECK(!fake.stopped.empty());
    CHECK(ram[0x2191]==11 && ram[0x2195]==0 && ram[0x219E]==3);
    CHECK(play_0258EA(state,0x2100,0,11,0x8001).value==0xffff);
    CHECK(play_0258EA(state,0x2100,0,11,0x8002).ok);
    fake.allow_status=false;
    CHECK(!play_0258EA(state,0x2100,0,12,0x8002).ok);
    fake.allow_status=true;fake.allow_resource=false;
    CHECK(!play_0258EA(state,0x2100,0,12,0).ok);
    fake.allow_resource=true;
    CHECK(!dispatch(0x0258EA,state,std::array<Word,3>{1,2,3}).ok);
    CHECK(!dispatch(0xFFFFFF,state,{}).ok);
    State short_state{std::span<Word>(ram).first(64),state.backend};
    CHECK(!reset_0258C6(short_state));
    CHECK(!play_0258EA(short_state,0,0,0,0).ok);
    std::mt19937 rng(0x258EA);
    for(int i=0;i<4000;++i){
        CHECK(reset_0258C6(state));
        const Word v=static_cast<Word>(rng());
        fake.next=static_cast<Word>(v&3);
        const auto ordinary=play_0258EA(state,static_cast<Word>(v&0x1FFF),v,
                                         static_cast<Word>(rng()),static_cast<Word>(v&3));
        CHECK(ordinary.ok&&ordinary.value==static_cast<Word>(fake.next+4));
        CHECK(ram[0x219E]==0xFFFF);
    }
}
