#include <care/runtime/RetailBootProbe.hpp>
#include <care/runtime/RetailNativeRouter.hpp>
#include <array>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>
using namespace care::runtime;
using Word=delegate::Word;
#define CHECK(x) do{if(!(x))throw std::runtime_error(#x);}while(false)
int main(int argc,char** argv){
    CHECK(argc==2);
    std::ifstream in(argv[1],std::ios::binary|std::ios::ate);
    CHECK(in);const auto size=in.tellg();CHECK(size==0x600000||size==0x800000);
    std::vector<unsigned char> bytes(static_cast<std::size_t>(size));
    in.seekg(0);CHECK(in.read(reinterpret_cast<char*>(bytes.data()),size));
    std::vector<Word> ram(0x400000);
    for(std::size_t i=0x8000;i<bytes.size()/2;++i)ram[i]=static_cast<Word>(bytes[2*i]|(unsigned(bytes[2*i+1])<<8));
    // Original interrupt-control instructions lost in Ghidra's pseudocode.
    CHECK(ram[0x25C3D]==0xF143&&ram[0x25C3F]==0xF140);
    CHECK(ram[0x25C41]==0xF141&&ram[0x25C43]==0xF142&&ram[0x25C9F]==0xF140);
    std::array<Word,256> object{};
    direct::State memory{object,ram};care::audio::retail::State audio{ram,{},true};
    native::Router router{memory};router.audio_effects=&audio;router.native_startup_tables=true;
    const auto result=boot::probe_02B9A5<true>(router,ram);
    // A regression floor, not a requirement to remain stuck at this target.
    CHECK(result.completed_calls>=9&&result.completed_nested_calls>=13);
    CHECK(router.native_invocations>=22&&router.external_invocations==0);
    if(result.blocked_target==0x0156BC){
        CHECK(result.blocked_parent==0x02405D&&!result.reached_event_loop);
        CHECK(router.interrupts.accepted==startup::InterruptMask::Both&&ram[0x220B]==0x11);
    }
    std::cout<<"Original interrupt opcodes verified; native startup calls "<<router.native_invocations
             <<", external calls "<<router.external_invocations<<", frontier 0x"<<std::hex<<result.blocked_target<<"\n";
}
