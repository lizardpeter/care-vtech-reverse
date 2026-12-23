#pragma once
#include <care/audio/RetailPcm.hpp>
#include <care/runtime/RetailNativeRouter.hpp>

namespace care::audio {
// Passive observer of original calls and music registers. The mixer has
// two latest-wins effect lanes, not physical voice emulation.
class NativeRuntimeAudio {
    RetailPcmMixer& mixer_;
    std::uint16_t music_id_{0xFFFF};
    std::array<std::uint16_t,2> handles_{0xFFFF,0xFFFF};
    bool paused_{};
public:
    unsigned music_starts{},music_stops{},pauses{},resumes{},direct{},grouped{},rejected{},errors{};
    explicit NativeRuntimeAudio(RetailPcmMixer& mixer):mixer_(mixer){}
    void attach(runtime::native::Router& router) noexcept {
        router.audio_observer_context=this;
        router.audio_observer=[](void* context,std::uint32_t target,std::span<const std::uint16_t> args,std::uint32_t value) noexcept {
            static_cast<NativeRuntimeAudio*>(context)->observe(target,args,value);
        };
    }
    void observe(std::uint32_t target,std::span<const std::uint16_t> args,std::uint32_t value) noexcept {
        try {
            if(target==0x0258EA&&args.size()==4){
                if(value==0xFFFF){++rejected;return;}
                const bool group=(args[0]&0xE000)==0x2000;
                if(!mixer_.effect(args[0],std::min<unsigned>(args[1],127))){++errors;return;}
                handles_[group]=static_cast<std::uint16_t>(value);
                if(group)++grouped;else ++direct;
            }else if(target==0x025B3F&&args.size()==1){
                for(unsigned i=0;i<2;++i)if(args[0]==15||args[0]==handles_[i]){mixer_.stop_effect_lane(i);handles_[i]=0xFFFF;}
            }else if(target==0x0258C6||target==0x01C496){
                mixer_.stop_effect();handles_.fill(0xFFFF);
                if(target==0x01C496)stop_music();
            }else if(target==0x01C954)stop_music();
        }catch(...){++errors;}
    }
    void stop_music() noexcept {
        if(music_id_!=0xFFFF)++music_stops;
        music_id_=0xFFFF;paused_=false;mixer_.stop_music();
    }
    bool sync(std::span<const std::uint16_t> ram) noexcept {
        if(ram.size()<=0x225E)return false;
        const auto id=ram[0x2199];const auto status=ram[0x2232];
        if(id==0xFFFF||!(status&1)){if(music_id_!=0xFFFF)stop_music();return errors==0;}
        if(id!=music_id_){
            if((id&0xFFE0)!=0x8000||!mixer_.music(id&31,(status&0x200)!=0)){++errors;return false;}
            music_id_=id;paused_=false;++music_starts;
        }
        mixer_.music_volume(std::min<unsigned>(ram[0x225E],127));
        const bool pause=(status&0x400)!=0;
        if(pause!=paused_){if(pause)++pauses;else ++resumes;paused_=pause;mixer_.pause(pause);}
        return errors==0;
    }
};
} // namespace care::audio
