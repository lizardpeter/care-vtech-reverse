#pragma once
#include <care/audio/RetailPcm.hpp>
#include <dlfcn.h>
#include <array>
#include <cstdint>

namespace care::audio {
// Linux host PCM transport only. SDL2 is dynamically optional; it receives
// already-decoded stereo signed-16 PCM. No codec or synthesis from SDL.
class HostSdlAudio {
    struct Spec {int freq;std::uint16_t format;std::uint8_t channels,silence;std::uint16_t samples,padding;std::uint32_t size;void(*callback)(void*,std::uint8_t*,int);void* userdata;};
    void* lib_{};std::uint32_t device_{};bool initialized_{};
    int(*init_)(std::uint32_t){};void(*quit_)(std::uint32_t){};
    std::uint32_t(*open_)(const char*,int,const Spec*,Spec*,int){};
    void(*close_)(std::uint32_t){};void(*pause_)(std::uint32_t,int){};
    std::uint32_t(*size_)(std::uint32_t){};int(*queue_)(std::uint32_t,const void*,std::uint32_t){};
    template<class T> bool load(T& ptr,const char* name){ptr=reinterpret_cast<T>(dlsym(lib_,name));return ptr!=nullptr;}
public:
    HostSdlAudio()=default;HostSdlAudio(const HostSdlAudio&)=delete;HostSdlAudio& operator=(const HostSdlAudio&)=delete;
    ~HostSdlAudio(){if(device_)close_(device_);if(initialized_)quit_(0x10);if(lib_)dlclose(lib_);}
    bool open(){
        lib_=dlopen("libSDL2-2.0.so.0",RTLD_NOW|RTLD_LOCAL);if(!lib_)return false;
        if(!load(init_,"SDL_InitSubSystem")||!load(quit_,"SDL_QuitSubSystem")||!load(open_,"SDL_OpenAudioDevice")||!load(close_,"SDL_CloseAudioDevice")||!load(pause_,"SDL_PauseAudioDevice")||!load(size_,"SDL_GetQueuedAudioSize")||!load(queue_,"SDL_QueueAudio"))return false;
        if(init_(0x10)!=0)return false;
        initialized_=true;
        const Spec desired{int(PcmRate),0x8010,2,0,512,0,0,nullptr,nullptr};Spec obtained{};
        device_=open_(nullptr,0,&desired,&obtained,0);
        if(!device_||obtained.freq!=desired.freq||obtained.format!=desired.format||obtained.channels!=2)return false;
        pause_(device_,0);return true;
    }
    bool pump(RetailPcmMixer& mixer){
        if(!device_)return false;
        std::array<std::int16_t,960> block{};
        for(unsigned i=0;i<4&&size_(device_)<3840;++i){mixer.render(block);if(queue_(device_,block.data(),sizeof(block)))return false;}
        return true;
    }
};
} // namespace care::audio
