#include <care/audio/NativeRuntimeAudio.hpp>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>
using namespace care::audio;
using Word=std::uint16_t;
#define CHECK(x) do{if(!(x))throw std::runtime_error(#x);}while(false)
int main(int argc,char** argv){
    CHECK(argc==2);std::ifstream in(argv[1],std::ios::binary|std::ios::ate);CHECK(in);
    const auto size=in.tellg();CHECK(size==0x600000||size==0x800000);
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));in.seekg(0);CHECK(in.read(reinterpret_cast<char*>(bytes.data()),size));
    RetailPcmBank bank;CHECK(bank.load(bytes));RetailPcmMixer mixer(bank);NativeRuntimeAudio bridge(mixer);
    std::vector<Word> ram(0x3000);ram[0x2199]=0x8003;ram[0x2232]=0x201;ram[0x225E]=40;
    std::array<std::int16_t,9600> pcm{};
    auto audible=[&]{mixer.render(pcm);return std::any_of(pcm.begin(),pcm.end(),[](auto v){return v!=0;});};
    CHECK(bridge.sync(ram)&&bridge.music_starts==1&&audible());
    CHECK(bridge.sync(ram)&&bridge.music_starts==1);
    const auto pos=mixer.music_position();ram[0x2232]|=0x400;
    CHECK(bridge.sync(ram)&&bridge.pauses==1&&!audible()&&mixer.music_position()==pos);
    // Rejected calls must not interrupt an accepted sound lane.
    const std::array<Word,4> direct{0xC01B,70,0x3F,1},group{0x2002,127,0x3F,0x8001};
    bridge.observe(0x0258EA,direct,0xFFFF);CHECK(bridge.rejected==1&&!mixer.effect_active(false));
    bridge.observe(0x0258EA,direct,4);bridge.observe(0x0258EA,group,0);
    CHECK(bridge.direct==1&&bridge.grouped==1&&mixer.effect_active(false)&&mixer.effect_active(true)&&audible());
    bridge.observe(0x025B3F,std::array<Word,1>{4},0);CHECK(!mixer.effect_active(false));
    bridge.observe(0x025B3F,std::array<Word,1>{15},0);CHECK(!mixer.effect_active(true)&&!audible());
    ram[0x2232]&=0xFBFF;CHECK(bridge.sync(ram)&&bridge.resumes==1&&audible()&&mixer.music_position()!=pos);
    ram[0x225E]=0;CHECK(bridge.sync(ram)&&!audible());
    ram[0x225E]=127;CHECK(bridge.sync(ram)&&audible());
    // An explicit stop followed by a restart of the same ID must restart.
    bridge.observe(0x01C954,{},0);CHECK(bridge.music_stops==1&&!audible());
    CHECK(bridge.sync(ram)&&bridge.music_starts==2&&mixer.music_position()==0);
    ram[0x2199]=0xFFFF;ram[0x2232]=0;CHECK(bridge.sync(ram)&&bridge.music_stops==2&&!audible());
    CHECK(!bridge.errors&&!bridge.sync(std::span<const Word>(ram).first(2)));
    std::cout<<"Native PCM observer: original music registers, accepted/rejected effects, lane stop, mute, pause/resume and same-ID restart passed\n";
}
