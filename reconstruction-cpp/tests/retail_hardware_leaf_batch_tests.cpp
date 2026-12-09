#include <care/runtime/RetailHardwareLeafBatch.hpp>
#include <array>
#include <span>
#include <stdexcept>
#include <vector>
using namespace care::runtime::leaf;
#define CHECK(x) do{if(!(x))throw std::runtime_error("hardware leaf: " #x);}while(false)
int main(){
    std::vector<Word> ram(65536);
    // Objects are RAM pointers in the original; the tests keep one at ObjectAt.
    constexpr Word ObjectAt=0x1000;
    const std::span<Word> object=std::span<Word>(ram).subspan(ObjectAt,16);
    State s{{},ram};
    const auto entries=functions();
    CHECK(entries.size()==FunctionCount);
    for(std::size_t i=1;i<entries.size();++i)
        CHECK(entries[i-1].original_word<entries[i].original_word);
    for(const auto e:entries)CHECK(e.implementation!=nullptr);
    ram[0x2232]=0x401;
    CHECK(fn_00A3CD(s,{}).ok && ram[0x2232]==1 && ram[0x3405]==0xc000);
    ram[0x2232]=0x4001;ram[0x340f]=0xffff;ram[0x220d]=0xff00;
    CHECK(fn_00A3E4(s,{}).ok && ram[0x3400]==0x00ff);
    object[0]=0x11;object[1]=0x22;
    CHECK(fn_00A792(s,{ObjectAt}).ok && ram[0x2237]==0x11 && ram[0x2238]==0x22);
    ram[0x223b]=1;ram[0x223d]=16;ram[0x223e]=16;
    CHECK(fn_00A7B1(s,{}).value==static_cast<Word>((16*2*16*2>>9)|256));
    ram[0x201b]=99;
    CHECK(fn_00D9E4(s,{1,0,0,0}).ok && ram[0x201b]==0 && (ram[0x2813]&0x10));
    // Values checked against the cartridge code by the differential harness.
    ram[0x2306]=0;CHECK(fn_01670C(s,{}).value==1);
    ram[0x2306]=14;CHECK(fn_01670C(s,{}).value==1);
    ram[0x2306]=15;CHECK(fn_01670C(s,{}).value==2);
    ram[0x2306]=37;CHECK(fn_01670C(s,{}).value==2);
    ram[0x2306]=38;CHECK(fn_01670C(s,{}).value==3);
    ram[0x2306]=60;CHECK(fn_01670C(s,{}).value==3);
    ram[0x2306]=61;CHECK(fn_01670C(s,{}).value==4);
    ram[0x2306]=0x7FFF;CHECK(fn_01670C(s,{}).value==1426);
    ram[0x2306]=0x8000;CHECK(fn_01670C(s,{}).value==1);
    ram[0x3d06]=0x80;CHECK(fn_017566(s,{5,0,0,0}).value==5);
    CHECK((ram[0x3d02]&0x8000) && (ram[0x3d03]&0x8000));
    object[0]=3;object[1]=2;object[2]=1;
    CHECK(fn_01BD3D(s,{ObjectAt}).ok && !object[0] && !object[1] && !object[2]);
    CHECK(fn_01FEC0(s,{}).ok && ram[0x27f0]==0x38 && ram[0x27f9]==0x30);
    CHECK(fn_01FED6(s,{}).ok && ram[0x27e0]==0x38 && ram[0x27e9]==0x30);
    CHECK(fn_02181C(s,{1,2,3,4}).ok && ram[0x3e03]==1 && ram[0x3e01]==2 && ram[0x3e00]==3 && ram[0x3e02]==4);
    ram[0x21ce]=2;ram[0x21cf]=20;
    CHECK(fn_02436B(s,{}).ok && ram[0x651]==0x815 && ram[0x654]==0x3061);
    CHECK(fn_024393(s,{}).ok && ram[0x2ffc]==0x815 && ram[0x2fff]==0x3061);
    ram[0x21cf]=0;
    CHECK(fn_02436B(s,{}).ok && ram[0x651]==0);
    CHECK(fn_024393(s,{}).ok && ram[0x2ffc]==0);
    CHECK(fn_025B92(s,{}).ok && ram[0x3d00]==8 && ram[0x3d0d]==0x88c0);
    CHECK(fn_025BD6(s,{}).ok && ram[0x3d03]==0xffff && ram[0x3d06]==0xe7);
    ram[0x3d20]=0xffff;CHECK(fn_025E17(s,{3,0,0,0}).value==3 && ram[0x3d20]==0x7fff);
    CHECK(fn_025E20(s,{5,0,0,0}).value==5 && ram[0x3d24]==0x55aa);
    ram[0x3d27]=0x81ab;ram[0x22fc]=6;
    CHECK(fn_02B2D8(s,{}).ok && ram[0x22fa]==0x1ab && ram[0x22fc]==7);
    ram[0x22fc]=7;
    CHECK(fn_02B2D8(s,{}).ok && ram[0x22fb]==0x1ab && ram[0x22fc]==0);
    ram[0x22fc]=8;
    CHECK(!fn_02B2D8(s,{}).ok);
    CHECK(fn_02B878(s,{23,0,0,0}).value==23);
    ram[0x2176]=0;ram[0x2177]=0;
    CHECK(fn_02B224(s,{0xabcd,0,0,0}).ok);
    CHECK(fn_02B209(s,{}).value==0xabcd);
    CHECK(ram[0x2176]==1 && ram[0x2177]==1);
    ram[0x21fd]=3;ram[0x3d2c]=0;ram[0x3d2d]=1;
    CHECK(fn_02AD74(s,{}).ok && ram[0x86]==0x100 && ram[0x88]==15 && ram[0x89]==15);
    CHECK(fn_02BAB9(s,{0,55,0,0}).ok && ram[0x2201]==55);
    std::array<Word,3> tiny{};State short_state{{},tiny};
    CHECK(!fn_025B92(short_state,{}).ok);
}
