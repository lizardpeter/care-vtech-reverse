#include <care/runtime/RetailBootProbe.hpp>
#include <care/runtime/RetailEventStep.hpp>
#include <care/runtime/RetailNativeRouter.hpp>
#include <care/runtime/RetailSystemRom.hpp>
#include <array>
#include <charconv>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <span>
#include <string_view>
#include <vector>

namespace {
using Word=care::runtime::delegate::Word;
constexpr std::size_t word_count=0x400000;
bool load_image(const char* path,std::span<Word> memory){
    std::ifstream f(path,std::ios::binary|std::ios::ate);
    if(!f)return false;
    const auto size=f.tellg();
    if(size!=0x600000&&size!=0x800000)return false;
    f.seekg(0);
    std::vector<unsigned char> bytes(static_cast<std::size_t>(size));
    if(!f.read(reinterpret_cast<char*>(bytes.data()),size))return false;
    // The verified cartridge has no payload below byte 0x10000.
    // Keep RAM and MMIO below word 0x8000 separate from the cartridge.
    for(std::size_t i=0x8000;i<bytes.size()/2;++i)
        memory[i]=static_cast<Word>(bytes[2*i]|(std::uint16_t(bytes[2*i+1])<<8));
    return true;
}
}
int main(int argc,char** argv){
    const bool compatible=argc>=4&&std::string_view(argv[3])=="--compatible-system";
    const bool logical=compatible&&argc>=5&&std::string_view(argv[4])=="--logical-video";
    int extra=logical?5:compatible?4:3;
    unsigned quanta=0;
    const bool run_opening=logical&&argc>=extra+2&&std::string_view(argv[extra])=="--opening-quanta";
    if(run_opening){
        const std::string_view count(argv[extra+1]);
        const auto parsed=std::from_chars(count.data(),count.data()+count.size(),quanta);
        if(parsed.ec!=std::errc{}||parsed.ptr!=count.data()+count.size()||quanta>4096){
            std::cerr<<"Opening quanta must be an integer in 0..4096.\n";return 2;
        }
        extra+=2;
    }
    const bool zone_probe=run_opening&&argc>extra&&std::string_view(argv[extra])=="--zone-probe";
    if(zone_probe)++extra;
    const bool color_probe=zone_probe&&argc>extra&&std::string_view(argv[extra])=="--color-probe";
    if(color_probe)++extra;
    const bool snapshot=argc==extra+2&&std::string_view(argv[extra])=="--ram-out";
    if((argc!=extra&&!snapshot)||argc<3||std::string_view(argv[1])!="--boot-probe"){
        std::cerr<<"Usage: care_native --boot-probe <verified logical cartridge image> [--compatible-system [--logical-video [--opening-quanta N [--zone-probe [--color-probe]]]]] [--ram-out snapshot.bin]\n"
                 <<"Diagnostic native startup only; not yet a playable game.\n";
        return 2;
    }
    std::vector<Word> ram(word_count);
    if(!load_image(argv[2],ram)){
        std::cerr<<"Expected a readable 6 or 8 MiB assembled cartridge image.\n";
        return 2;
    }
    std::array<Word,256> object{};
    care::runtime::direct::State memory{object,ram};
    care::audio::retail::State audio{ram,{},true};
    care::runtime::native::Router router{memory};
    router.audio_effects=&audio;
    router.native_startup_tables=true;
    router.logical_video_waits=logical;
    if(logical){router.color_gravity=2;std::cout<<"Color movement uses provisional gravity 2; retail setter caller unresolved.\n";}
    if(logical)std::cout<<"Using explicit logical video quanta (not hardware timing).\n";
    if(compatible){
        if(!care::runtime::startup::GameCompatibleSystemRom::install(ram))return 2;
        router.game_compatible_sysrom=true;
        std::cout<<"Using explicit non-original CSB3 compatibility profile.\n";
    }
    const auto result=care::runtime::boot::probe_02B9A5<true>(router,ram);
    std::cout<<"Native startup probe 0x02B9A5 (candidate segmented-table replay)\n"
             <<"Completed original startup calls: "<<result.completed_calls<<"\n"
             <<"Completed nested startup calls: "<<result.completed_nested_calls<<"\n"
             <<"Native router calls: "<<router.native_invocations<<"\n"
             <<"External router calls: "<<router.external_invocations<<"\n"
             <<"Blocked parent: 0x"<<std::hex<<std::uppercase<<std::setw(6)
             <<std::setfill('0')<<result.blocked_parent<<"\n"
             <<"Blocked target: 0x"<<std::setw(6)<<result.blocked_target<<"\n"
             <<(result.reached_event_loop?"Event loop reached; bounded diagnostic follows.\n":
                                         "Startup incomplete: no playable state claimed.\n");
    if(result.reached_event_loop&&run_opening){
        using namespace care::runtime::startup;
        unsigned handlers=0,ticks=0;
        auto drain=[&](){
            for(unsigned i=0;i<512;++i){
                const auto step=dispatch_event_0240CA(router,ram);
                if(step.status!=StepStatus::HandlerExecuted)return step.status==StepStatus::Idle;
                ++handlers;
            }
            return false;
        };
        bool idle=drain();
        for(unsigned i=0;i<quanta&&idle;++i){
            if(!router.advance_opening_clock(i%4==0))break;
            ++ticks;idle=drain();
        }
        if(zone_probe){
            auto input=[&](Word event,Word bits=0){return router.post_menu_input(event,bits)&&drain();};
            auto wait=[&](){for(unsigned i=0;i<101;++i){if(!router.advance_opening_clock(i%4==0)||!drain())return false;++ticks;}return true;};
            idle=idle&&ram[0x21FE]==0x1D&&input(0x2105,0x20)&&input(0x2107)&&input(0x2101)&&wait()&&ram[0x21FE]==0x1A&&input(0x2101)&&wait();
            if(idle&&ram[0x21FE]==0x1C)idle=input(0x2101)&&wait();
            idle=idle&&ram[0x21FE]==0x1B;
            for(unsigned i=0;i<3&&idle;++i)idle=input(0x2105,2)&&input(0x2107);
            std::cout<<(idle?"Learning Zone selector reached; Color Champion highlighted.\n":"Learning Zone diagnostic incomplete.\n");
            if(color_probe){
                idle=idle&&input(0x2101)&&wait()&&ram[0x21FE]==0x13;
                for(unsigned i=0;i<560&&idle;++i){if(!router.advance_opening_clock(i%4==0))idle=false;else{++ticks;idle=drain();}}
                std::cout<<(idle?"Color Champion first board reveal complete.\n":"Color Champion diagnostic incomplete.\n");
            }
        }
        std::cout<<std::dec<<"Logical timer quanta: "<<ticks<<"\nCompleted event handlers: "<<handlers
                 <<"\nTotal native router calls: "<<router.native_invocations<<"\nTotal external router calls: "<<router.external_invocations
                 <<"\nRegistered objects: "<<ram[0x1D05]<<"\nMode: 0x"<<std::hex<<ram[0x21FE]
                 <<"\nEvent frontier: 0x"<<router.blocked_target<<"\n";
    }else if(result.reached_event_loop){
        const auto step=logical?care::runtime::startup::dispatch_event_0240CA(router,ram):care::runtime::startup::select_event_0240CA(router,ram);
        std::cout<<"Bounded event status: "<<std::dec<<static_cast<int>(step.status)
                 <<"\nHandler slot: 0x"<<std::hex<<step.handler_slot
                 <<"\nHandler address: 0x"<<step.handler_target
                 <<"\nObject handle: 0x"<<step.handle
                 <<"\nEvent frontier: 0x"<<step.blocked_target<<"\n";
    }
    if(snapshot){
        // Never truncate an existing file, especially the input cartridge.
        std::ofstream out(argv[extra+1],std::ios::binary|std::ios::noreplace);
        if(!out){std::cerr<<"Cannot create fresh RAM snapshot.\n";return 2;}
        for(unsigned i=0;i<0x8000;++i){
            const char bytes[2]={static_cast<char>(ram[i]&0xFF),
                                 static_cast<char>(ram[i]>>8)};
            out.write(bytes,2);
        }
        out.close();
        if(!out){std::cerr<<"RAM snapshot write failed.\n";return 2;}
        std::cout<<"Saved 64 KiB near-RAM diagnostic snapshot: "<<argv[extra+1]<<"\n"
                 <<"Partial startup state may not contain a renderable scene.\n";
    }
    // A partial prefix is never reported as a successful game boot.
    return 3;
}
