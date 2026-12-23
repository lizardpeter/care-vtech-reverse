#include <care/runtime/RetailFriendMatchingScene.hpp>
#include <array>
#include <stdexcept>
#include <vector>
using namespace care::runtime::startup;
#define CHECK(x) do {if(!(x))throw std::runtime_error(#x);}while(false)
struct Services {
    using Call=std::array<Word,6>;
    std::vector<Call> calls;
    bool effect(Word id,Word gain,Word pan,Word flags){calls.push_back({1,id,gain,pan,flags,0});return true;}
    bool stop(Word i){calls.push_back({2,i,0,0,0,0});return true;}
    bool start(Word i,Word a,Word f){calls.push_back({3,i,a,f,0,0});return true;}
    std::optional<Word> create(Word g,Word lo,Word hi,Word x,Word y){calls.push_back({4,g,lo,hi,x,y});return 7;}
    bool set_frame(Word i,Word a,Word f){calls.push_back({5,i,a,f,0,0});return true;}
    bool transfer(Word i){calls.push_back({6,i,0,0,0,0});return true;}
};
int main(){
    std::vector<Word> r(0x2d467);
    r[0x2a]=9;r[0x28]=0;r[8]=17;r[0x2e]=92;r[0x2f]=87;
    for(Word type:{2,3}){
        std::array<Word,16> o{};o.fill(0xbeef);
        Services svc;bool child_called=false;
        CHECK(friend_construct_falling(r,o,1,2,0,Word(type|0x20),svc,[&](Word,Word){child_called=true;return false;}));
        CHECK(!child_called&&o[0]==type&&o[1]==1&&o[3]==0&&o[8]==7&&o[9]==1&&o[10]==2&&o[15]==0);
        for(unsigned i:{2u,11u,12u,13u,14u})CHECK(o[i]==0xffff);
        CHECK(r[0x2b]==0);
        CHECK((svc.calls[0]==Services::Call{4,0x28,1,2,92,87}));
        CHECK((svc.calls[1]==Services::Call{5,7,3,0,0,0}));
        if(type==2)CHECK((svc.calls[2]==Services::Call{1,0xc00b,0x46,0x3f,1,0}));
        CHECK((svc.calls[svc.calls.size()-2]==Services::Call{3,7,Word(type==2?0:2),0,0,0}));
        CHECK((svc.calls.back()==Services::Call{6,7,0,0,0,0}));
    }
    for(Word state:{0,1})for(Word variant:{0,1,2,3})for(Word id:{17,18}){
        std::array<Word,16> o{};o[0]=4;o[1]=variant;o[3]=state;o[8]=7;o[11]=id;
        Services svc;
        CHECK(friend_falling_animation_01F896(r,o,svc));
        CHECK(o[3]==0&&svc.calls.size()==(state?1u:2u));
        if(!state)CHECK((svc.calls.front()==Services::Call{2,7,0,0,0,0}));
        CHECK((svc.calls.back()==Services::Call{3,7,Word(id==17?1:variant==1?0x13:0x14),0,0,0}));
    }
    // Final-pair progression deliberately reads the original lookahead word.
    r[0x28]=r[0x2a];r[17]=42;
    std::array<Word,16> o{};o[0]=4;o[3]=1;o[8]=7;o[11]=42;
    Services svc;CHECK(friend_falling_animation_01F896(r,o,svc));
    CHECK((svc.calls.back()==Services::Call{3,7,1,0,0,0}));
    svc.calls.clear();o[0]=1;CHECK(!friend_falling_animation_01F896(r,o,svc)&&svc.calls.empty());
    o[0]=4;r[0x28]=10;CHECK(!friend_falling_animation_01F896(r,o,svc)&&svc.calls.empty());
}
