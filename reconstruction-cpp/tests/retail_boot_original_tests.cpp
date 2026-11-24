#include <care/runtime/RetailBootProbe.hpp>
#include <care/runtime/RetailNativeRouter.hpp>
#include <care/runtime/RetailSystemRom.hpp>
#include <care/runtime/RetailVideoStartup.hpp>
#include <care/runtime/RetailRawRegistry.hpp>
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
    CHECK(startup::GameCompatibleSystemRom::install(ram));
    CHECK(startup::GameCompatibleSystemRom::compatible(ram));
    std::array<Word,256> object{};
    direct::State memory{object,ram};care::audio::retail::State audio{ram,{},true};
    native::Router router{memory};router.audio_effects=&audio;router.native_startup_tables=true;router.game_compatible_sysrom=true;
    const auto result=boot::probe_02B9A5<true>(router,ram);
    // The root constructor is not optional: its far call was lost in Ghidra.
    CHECK(result.completed_calls>=10&&result.completed_nested_calls>=17);
    CHECK(router.native_invocations>=30&&router.external_invocations==0);
    CHECK(result.blocked_target==0x00C1FD);
    CHECK(result.blocked_parent==0x00C021&&!result.reached_event_loop);
    CHECK(router.interrupts.accepted==startup::InterruptMask::Both&&ram[0x220B]==0x11);
    CHECK(ram[0x001A]==0&&ram[0x0009]==0xFFFF&&ram[0x0008]==0);
    CHECK(ram[0x0013]==0&&ram[0x0014]==0x31&&ram[0x0015]==0&&ram[0x0016]==0x31);
    CHECK(ram[0x2900]==0&&ram[0x29FF]==0);
    CHECK(ram[0x2C00]==0&&ram[0x2C01]==0x0100&&ram[0x2C02]==0x0100&&ram[0x2C03]==0x000C);
    CHECK(ram[0x2EFF]==0x000C);
    CHECK(ram[0x0944]==0x1298&&ram[0x1298]==0x9A90);
    CHECK(ram[0x1109]==0x0F08&&ram[0x0F08]==0xFFFF);
    CHECK(ram[0x1108]==0x1118&&ram[0x1118]==0x9A90);
    CHECK(ram[0x2B00]==0x7FFF&&ram[0x2BFF]==0x7FFF);
    CHECK(ram[0x2814]==0x0E08&&ram[0x2815]==0x1008&&ram[0x281A]==0x1108&&ram[0x281B]==0x1308);
    CHECK(ram[0x2816]==0&&ram[0x2817]==0&&ram[0x2818]==0&&ram[0x2819]==0x000E);
    CHECK((ram[0x3D20]&0x0006)==0&&ram[0x3D0B]==(ram[0x3D0C]&0xFFBF));
    CHECK(ram[0x2178]==1&&ram[0x2207]==0x31&&ram[0x2208]==0);
    CHECK(ram[0x80C77]==0x0BEB&&ram[0x80C78]==8&&ram[0x80C79]==0x0BFA&&ram[0x80C7A]==8);
    CHECK(ram[0x80C7B]==0x0C19&&ram[0x80C7C]==8&&ram[0x80C7D]==0x0C57&&ram[0x80C7E]==8);
    CHECK(ram[0x20B4]==0&&ram[0x20B5]==1&&ram[0x20C2]==0x001F);
    CHECK(ram[0x20C4]==0&&ram[0x20C5]==0&&ram[0x20C6]==0x3C47&&ram[0x20C7]==0x486C);
    CHECK(ram[0x20CE]==0&&ram[0x20D2]==0&&ram[0x20D3]==0x2D34);
    CHECK(ram[0x20E4]==0xFFFF&&ram[0x20E5]==0x0012&&ram[0x20E6]==0xFFFF&&ram[0x20E7]==0x0013);
    CHECK(ram[0x2123]==0x0022&&ram[0x2124]==0x6FB8&&ram[0x2131]==0x0022&&ram[0x2132]==0xDD7F);
    CHECK(ram[0x20B1]==0x000D&&ram[0x20B2]==0&&ram[0x20B3]==0);
    CHECK(ram[0x3E00]==0x0C67&&ram[0x3E01]==8&&ram[0x3E02]==0&&ram[0x3E03]==0x2133);
    CHECK(ram[0x3D2F]==0);
    CHECK(ram[0x1D05]==1&&ram[0x1D11]==0xBB62&&ram[0x1D12]==0);
    CHECK(ram[0x1D13]==0xCC02&&ram[0x1D14]==0x003D);
    CHECK(ram[0x1D15]>0&&ram[0x1D15]<256&&startup::valid_registry(ram));
    CHECK(ram[0x1F0D]==0xCC02&&ram[0x1F0E]==0x003D&&ram[0x1F0F]==ram[0x1D15]);
    CHECK(ram[0x1412]==1&&(ram[0x1A23]&0x4000)!=0);
    CHECK(ram[0xBB78]==2&&ram[0xBB79]==0x4D27&&ram[0x2131A]==0x9A92);
    CHECK(ram[0x2209]==0xCC02&&ram[0x220A]==0x003D);
    CHECK(ram[0x21FD]==4&&ram[0x2720]==0x8004&&ram[0x2721]==2&&ram[0x27B6]==0x8006);
    CHECK(ram[0x1423]==0x8001&&ram[0x142A]==8&&ram[0x142B]==8&&ram[0x142E]==0x8003);
    CHECK(ram[0x2820]==0x4000&&ram[0x2821]==0x4000&&ram[0x2822]==0x4000);
    std::cout<<"Original interrupt opcodes verified; native startup calls "<<router.native_invocations
             <<", external calls "<<router.external_invocations<<", constructor frontier 0x"<<std::hex<<result.blocked_target
             <<", registry entries "<<std::dec<<ram[0x1D05]<<"\n";
}
