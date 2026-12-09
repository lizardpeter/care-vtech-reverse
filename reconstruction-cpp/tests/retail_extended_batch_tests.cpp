#include <care/runtime/RetailExtendedBatch.hpp>
#include <algorithm>
#include <array>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <vector>
using namespace care::runtime::extended;
#define REQUIRE(e) do { if (!(e)) throw std::runtime_error(#e); } while(false)
int main(){
    std::vector<Word> mem(0x10000,0);
    std::array<Word,64> obj{};
    State s{obj,mem};
    const auto table=functions();
    REQUIRE(table.size()==6);
    for(std::size_t i=1;i<table.size();++i)
        REQUIRE(table[i-1].original_word<table[i].original_word);
    REQUIRE(!dispatch(0xABCDEF,s,{}).ok);
    std::fill(mem.begin()+0x3000,mem.begin()+0x3310,0xCAFE);
    mem[0x2232]=0x123;mem[0x220f]=0;
    REQUIRE(dispatch(0x00A710,s,{0x800}).ok);
    REQUIRE(mem[0x220f]==12 && mem[0x2232]==0x923);
    REQUIRE(mem[0x2241]==4 && mem[0x340d]==(4|0x1c8));
    REQUIRE(mem[0x3410]==0x8000 && mem[0x3412]==0x8000);
    // Sixteen channels (`cmp 16; JB`); the seventeenth block is untouched.
    REQUIRE(mem[0x3100]==0xCAFE);
    for(unsigned i=0;i<16;i++){
        auto base=0x3000+16*i;
        for(unsigned j=0;j<12;j++)REQUIRE(mem[base+j]==0);
        for(auto j:{0x200u,0x201u,0x202u,0x203u,0x205u,0x206u,0x207u})
            REQUIRE(mem[base+j]==0);
    }
    REQUIRE(dispatch(0x00A710,s,{3}).ok);
    REQUIRE(mem[0x2241]==3 && mem[0x340d]==(3|0x1c8));
    REQUIRE(dispatch(0x026E69,s,{0,0,0,0}).value==0xffff);
    mem[0x1f12]=49;mem[0x3d21]=0xA5A5;
    REQUIRE(dispatch(0x026E69,s,{0x11,0x22,4,0x33}).value==49);
    REQUIRE(mem[0x1f13+49*5]==0x11 && mem[0x1f14+49*5]==0x22);
    REQUIRE(mem[0x1f16+49*5]==4 && mem[0x1f15+49*5]==0);
    REQUIRE(mem[0x1f17+49*5]==0x33);
    REQUIRE(mem[0x1f12]==0 && mem[0x200f]==49 && mem[0x200e]==0);
    REQUIRE((mem[0x3d21]&2)==2);
    mem[0x1f13]=0x44;mem[0x1f14]=0x55;mem[0x1f12]=49;
    REQUIRE(dispatch(0x026E69,s,{1,2,7,3}).value==49);
    REQUIRE(mem[0x1f12]==1 && mem[0x200e]==1);
    // All slots busy: preserve the original terminal scan count of 50.
    for(unsigned i=0;i<50;i++){
        mem[0x1f13+5*i]=static_cast<Word>(i+1);
        mem[0x1f14+5*i]=0x44;
    }
    mem[0x1f12]=10;
    REQUIRE(dispatch(0x026E69,s,{0xA,0xB,7,9}).value==10);
    REQUIRE(mem[0x200e]==50 && mem[0x1f12]==10);
    REQUIRE(dispatch(0x00CFD5,s,{0,0,10,10,3,3,8,8}).value==1);
    REQUIRE(dispatch(0x00CFD5,s,{0,0,2,2,3,3,8,8}).value==0);
    REQUIRE(dispatch(0x00CFD5,s,{0,0,2,2,2,2,8,8}).value==1);
    REQUIRE(dispatch(0x00CFD5,s,{0xfffe,0xfffd,5,5,0,0,7,7}).value==1);
    mem[0x18]=0x500;mem[0x501]=0x600;
    REQUIRE(dispatch(0x01A642,s,{1,2,3,4,5}).ok);
    REQUIRE(mem[0x600]==1 && mem[0x604]==5 && mem[0x605]==0xffff);
    REQUIRE(mem[0x501]==0x605);
    REQUIRE(dispatch(0x01A642,s,{6,7,8,9,10}).ok);
    REQUIRE(mem[0x605]==6 && mem[0x60a]==0xffff && mem[0x501]==0x60a);
    // A destination at 0xFFFF wraps (0xFFFF itself is ignored cartridge space).
    mem[0x501]=0xffff;
    REQUIRE(dispatch(0x01A642,s,{1,2,3,4,5}).ok);
    REQUIRE(mem[0x0000]==2 && mem[0x0003]==5 && mem[0x0004]==0xffff && mem[0x501]==0x0004);
    for(unsigned i=0;i<7;i++)mem[0x700+i]=static_cast<Word>(0x100+i);
    mem[0x800]=0;mem[0x801]=0;mem[0x802]=49;
    REQUIRE(dispatch(0x01C137,s,{0x800,0x700}).value==1);
    REQUIRE(mem[0x800]==1 && mem[0x802]==0);
    for(unsigned i=0;i<7;i++)REQUIRE(mem[0x800+3+49*7+i]==0x100+i);
    REQUIRE(dispatch(0x01C137,s,{0x800,0x700}).value==1);
    REQUIRE(mem[0x800]==2 && mem[0x802]==1 && mem[0x803]==0x100);
    mem[0x800]=50;
    REQUIRE(dispatch(0x01C137,s,{0x800,0x700}).value==0);
    REQUIRE(mem[0x800]==50);
    // A tail past 49 is not refused: the slot is written and the new tail is
    // (60 + 1) mod 50 through 02BB0B (checked against the cartridge).
    mem[0x800]=0;mem[0x802]=60;
    REQUIRE(dispatch(0x01C137,s,{0x800,0x700}).value==1);
    REQUIRE(mem[0x802]==11 && mem[0x800+3+60*7]==0x100);
    // Explicit seven-word original main-queue post: preserve every word,
    // wrap at slot 49, and retain the outer IRQ enable even on full queue.
    constexpr std::uint32_t q=0x1BA4;
    mem[q]=0;mem[q+1]=49;mem[q+2]=49;mem[0x3D21]=0xA5A5;
    REQUIRE(dispatch(0x01C278,s,{0x2003,0x1111,0x2222,3,4,5,6}).ok);
    REQUIRE(mem[q]==1&&mem[q+1]==49&&mem[q+2]==0&&mem[0x3D21]==0xA5A7);
    const std::array<Word,7> first{0x2003,0x1111,0x2222,3,4,5,6};
    for(unsigned i=0;i<7;++i)REQUIRE(mem[q+3+49*7+i]==first[i]);
    for(unsigned j=1;j<50;++j){
        REQUIRE(dispatch(0x01C278,s,{static_cast<Word>(0x2000+j),
                    0xFFFF,0xAAAA,0xBBBB,0xCCCC,0xDDDD,0xEEEE}).ok);
        REQUIRE(mem[q]==j+1&&mem[q+2]==j);
    }
    std::array<Word,353> saved{};
    std::copy_n(mem.begin()+q,saved.size(),saved.begin());
    mem[0x3D21]=0xA5A5;
    REQUIRE(dispatch(0x01C278,s,{1,2,3,4,5,6,7}).ok);
    REQUIRE(std::equal(saved.begin(),saved.end(),mem.begin()+q));
    REQUIRE(mem[0x3D21]==0xA5A7);
    mem[q]=0;mem[q+2]=60;mem[0x3D21]=0x1234;
    REQUIRE(!dispatch(0x01C278,s,{1,2,3,4,5,6,7}).ok);
    REQUIRE(mem[0x3D21]==0x1234);
    // Queue destinations cannot silently cross the 16-bit near boundary
    // even if the flat host span has additional far-bank words.
    std::vector<Word> banked(0x20000);
    State far{obj,banked};banked[0xFFFC]=0;banked[0xFFFE]=0;
    REQUIRE(dispatch(0x01C137,far,{0xFFFC,0x700}).ok); // 16-bit queue addresses wrap
    State small{obj,std::span<Word>(mem).first(10)};
    REQUIRE(!dispatch(0x00A710,small,{1}).ok);
    REQUIRE(!dispatch(0x026E69,small,{1,2,4,8}).ok);
    REQUIRE(!dispatch(0x01A642,small,{1,2,3,4,5}).ok);
    REQUIRE(!dispatch(0x01C137,small,{0,1}).ok);
    REQUIRE(!dispatch(0x01C278,small,{1,2,3,4,5,6,7}).ok);
    std::cout<<"6 original functions: focused regressions passed\n";
}
