#pragma once
// Windows host transport: no synthesis, decoding, or emulation here.
#include <care/audio/RetailPcm.hpp>
#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>

namespace care::audio {
class HostWasapiAudio {
    IMMDeviceEnumerator* enumerator_{};
    IMMDevice* endpoint_{};
    IAudioClient* client_{};
    IAudioRenderClient* render_{};
    UINT32 frames_{};
    bool com_{},started_{};
    HRESULT error_{S_OK};
    template<class T> static void release(T*& p) noexcept {if(p){p->Release();p=nullptr;}}
    bool check(HRESULT hr) noexcept {error_=hr;return SUCCEEDED(hr);}
public:
    HostWasapiAudio()=default;
    HostWasapiAudio(const HostWasapiAudio&)=delete;
    HostWasapiAudio& operator=(const HostWasapiAudio&)=delete;
    ~HostWasapiAudio(){close();}
    HRESULT error() const noexcept{return error_;}
    void close() noexcept {
        if(started_&&client_)client_->Stop();
        started_=false;frames_=0;
        release(render_);release(client_);release(endpoint_);release(enumerator_);
        if(com_){CoUninitialize();com_=false;}
    }
    // Use the SDK's type-bound GUIDs rather than external IID symbols,
    // which are not supplied by every MinGW import library.
    bool open(){
        close();
        if(!check(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)))return false;
        com_=true;
        if(!check(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_INPROC_SERVER,__uuidof(IMMDeviceEnumerator),reinterpret_cast<void**>(&enumerator_)))||
           !check(enumerator_->GetDefaultAudioEndpoint(eRender,eConsole,&endpoint_))||
           !check(endpoint_->Activate(__uuidof(IAudioClient),CLSCTX_INPROC_SERVER,nullptr,reinterpret_cast<void**>(&client_)))){close();return false;}
        WAVEFORMATEX format{};
        format.wFormatTag=WAVE_FORMAT_PCM;format.nChannels=2;format.nSamplesPerSec=PcmRate;
        format.wBitsPerSample=16;format.nBlockAlign=4;format.nAvgBytesPerSec=PcmRate*4;
        constexpr DWORD flags=AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM|AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY;
        // Shared-mode OS conversion only if endpoint format differs.
        if(!check(client_->Initialize(AUDCLNT_SHAREMODE_SHARED,flags,400000,0,&format,nullptr))||
           !check(client_->GetBufferSize(&frames_))||!frames_||
           !check(client_->GetService(__uuidof(IAudioRenderClient),reinterpret_cast<void**>(&render_)))){close();return false;}
        return true;
    }
    // Mixer: anything with render(span of interleaved stereo samples).
    template<class Mixer> bool pump(Mixer& mixer){
        if(!client_||!render_)return false;
        UINT32 padding{};if(!check(client_->GetCurrentPadding(&padding))||padding>frames_)return false;
        const UINT32 count=frames_-padding;
        if(count){
            BYTE* data{};if(!check(render_->GetBuffer(count,&data)))return false;
            mixer.render(std::span(reinterpret_cast<std::int16_t*>(data),std::size_t(count)*2));
            if(!check(render_->ReleaseBuffer(count,0)))return false;
        }
        if(!started_){if(!check(client_->Start()))return false;started_=true;}
        return true;
    }
};
} // namespace care::audio
