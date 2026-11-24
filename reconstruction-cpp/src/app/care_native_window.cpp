// Interactive host for the original-event reconstruction, not MenuSession.
#include <care/runtime/RetailBootProbe.hpp>
#include <care/audio/NativeRuntimeAudio.hpp>
#include <care/audio/HostSdlAudio.hpp>
#include <care/runtime/RetailEventStep.hpp>
#include <care/runtime/RetailNativeRouter.hpp>
#include <care/runtime/RetailRootStartup.hpp>
#include <care/runtime/RetailSystemRom.hpp>
#include <care/graphics/RetailBoundRenderer.hpp>
#include <care/graphics/Rgb555.hpp>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string_view>
#include <thread>
#include <vector>

namespace cr=care::runtime;
namespace cg=care::graphics;
using Word=cr::delegate::Word;
namespace {
struct Session {
    std::vector<Word> ram=std::vector<Word>(0x400000);
    std::vector<std::uint8_t> bytes=std::vector<std::uint8_t>(0x800000);
    std::array<Word,256> object{};
    cr::direct::State memory{object,ram};
    care::audio::retail::State audio{ram,{},true};
    cr::native::Router router{memory};
    cg::SpgLogicalFrameResult frame;
    care::audio::RetailPcmBank bank;
    care::audio::RetailPcmMixer mixer{bank};
    care::audio::NativeRuntimeAudio audio_bridge{mixer};
    care::audio::HostSdlAudio device;
    bool audio_ready{};
    std::uint64_t quanta{},handlers{},inputs{};
    Session()=default;
    Session(const Session&)=delete;
    Session& operator=(const Session&)=delete;
    bool drain(){
        for(unsigned i=0;i<512;++i){
            const auto step=cr::startup::dispatch_event_0240CA(router,ram);
            if(audio_ready&&!audio_bridge.sync(ram)){std::cerr<<"Native PCM bridge failed; disabling audio\n";audio_ready=false;router.audio_observer=nullptr;}
            if(step.status==cr::startup::StepStatus::Idle)return true;
            if(step.status!=cr::startup::StepStatus::HandlerExecuted){
                std::cerr<<"Event dispatch stopped at 0x"<<std::hex<<step.blocked_target<<std::dec<<'\n';return false;
            }
            ++handlers;
        }
        std::cerr<<"Event drain budget exhausted\n";return false;
    }
    bool open(const char* path){
        std::ifstream in(path,std::ios::binary|std::ios::ate);
        if(!in)return false;
        const auto size=in.tellg();
        if(size!=0x600000&&size!=0x800000)return false;
        in.seekg(0);
        if(!in.read(reinterpret_cast<char*>(bytes.data()),size))return false;
        for(std::size_t i=0x8000;i<static_cast<std::size_t>(size)/2;++i)
            ram[i]=static_cast<Word>(bytes[2*i]|(std::uint16_t(bytes[2*i+1])<<8));
        if(!cr::startup::GameCompatibleSystemRom::install(ram))return false;
        router.audio_effects=&audio;router.native_startup_tables=true;
        router.game_compatible_sysrom=true;router.logical_video_waits=true;router.color_gravity=2;
        audio_ready=bank.load(std::span<const std::uint8_t>(bytes).first(static_cast<std::size_t>(size)))&&device.open();
        if(audio_ready)audio_bridge.attach(router);
        else std::cerr<<"PCM output unavailable; continuing without sound\n";
        const auto result=cr::boot::probe_02B9A5<true>(router,ram);
        if(!result.reached_event_loop){std::cerr<<"Startup stopped at 0x"<<std::hex<<result.blocked_target<<std::dec<<'\n';return false;}
        return drain()&&refresh();
    }
    bool advance(unsigned count){
        for(unsigned i=0;i<count;++i){
            if(!router.advance_opening_clock(quanta%4==0)||!drain())return false;
            ++quanta;
        }
        return true;
    }
    bool input(Word event,Word bits=0){
        const auto mode=ram[0x21FE],target=ram[0x22CD];
        const bool menu=cr::startup::generic_menu_mode(mode)&&target==0xB3A6;
        const bool color=mode==0x13&&target==0xB97C;
        const bool rating=cr::startup::rating_mode(mode)&&target==0xB581;
        // Ignore keys while an original transition owns input, rather than
        // injecting an event into an unregistered object.
        if(!menu&&!color&&!rating)return true;
        if(color&&(event==0x2101||event==0x2102||event==0x2104))return true;
        if(rating&&event!=0x2101&&event!=0x2102&&event!=0x2104)return true;
        if(!router.post_menu_input(event,bits)||!drain())return false;
        ++inputs;
        if(event==0x2105){
            // One discrete host keypress is a normalized press/release pair.
            if(ram[0x22CD]==target&&ram[0x21FE]==mode&&
               (!router.post_menu_input(0x2107)||!drain()))return false;
        }
        return true;
    }
    bool refresh(){
        for(unsigned i=0;i<0x8000;++i){bytes[2*i]=std::uint8_t(ram[i]);bytes[2*i+1]=std::uint8_t(ram[i]>>8);}
        const auto binding=cg::retail::bind_frame(ram);
        if(!binding.ok()){std::cerr<<"PPU binding failed: "<<int(binding.error)<<'\n';return false;}
        frame=cg::retail::render_bound_frame(binding,bytes);
        if(!frame.ok())std::cerr<<"PPU render failed at scanline "<<frame.failed_scanline<<'\n';
        return frame.ok();
    }
    std::string title()const{
        std::ostringstream s;s<<"Care Bears - Original native runtime [mode 0x"<<std::hex<<unsigned(ram[0x21FE])<<std::dec;
        if(ram[0x21FE]==0x13)s<<" round "<<ram[0x34]<<'/'<<ram[0x33]<<(ram[0x35]?" waiting":" MOVE")<<" score "<<ram[0x43];
        s<<']';return s.str();
    }
};
bool key(Session& s,KeySym sym){
    switch(sym){
    case XK_Up:return s.input(0x2105,0x10);
    case XK_Down:return s.input(0x2105,0x20);
    case XK_Left:return s.input(0x2105,1);
    case XK_Right:return s.input(0x2105,2);
    case XK_Return:return s.input(0x2101);
    case XK_BackSpace:return s.input(0x2102);
    case XK_h:return s.input(0x2103);
    case XK_z:return s.input(0x2104);
    default:return true;
    }
}
void paint(Display* d,Window w,GC gc,XImage* im,const Session& s){
    for(unsigned y=0;y<240;++y)for(unsigned x=0;x<320;++x){
        const auto c=cg::decode_spg_palette_word(s.frame.pixels[y*320+x]);
        const unsigned long rgb=c.transparent?0:cg::rgb888_packed(c.rgb);
        XPutPixel(im,2*x,2*y,rgb);XPutPixel(im,2*x+1,2*y,rgb);
        XPutPixel(im,2*x,2*y+1,rgb);XPutPixel(im,2*x+1,2*y+1,rgb);
    }
    XPutImage(d,w,gc,im,0,0,0,0,640,480);XFlush(d);
}
}
int main(int argc,char** argv){
    if(argc!=2&&!(argc==3&&std::string_view(argv[2])=="--diagnostic-fast-clock")){
        std::cerr<<"Usage: care_native_window <assembled ROM> [--diagnostic-fast-clock]\n";return 2;
    }
    const bool fast=argc==3;
    Session s;if(!s.open(argv[1])){std::cerr<<"Native startup failed\n";return 3;}
    Display* d=XOpenDisplay(nullptr);if(!d)return 2;
    const int screen=DefaultScreen(d);auto* visual=DefaultVisual(d,screen);
    if(visual->c_class!=TrueColor||visual->red_mask!=0xFF0000||visual->green_mask!=0xFF00||visual->blue_mask!=0xFF){XCloseDisplay(d);return 2;}
    Window w=XCreateSimpleWindow(d,RootWindow(d,screen),0,0,640,480,0,0,0);
    XSizeHints hints{};hints.flags=PMinSize|PMaxSize;hints.min_width=hints.max_width=640;hints.min_height=hints.max_height=480;XSetWMNormalHints(d,w,&hints);
    Atom close=XInternAtom(d,"WM_DELETE_WINDOW",False);XSetWMProtocols(d,w,&close,1);
    XSelectInput(d,w,ExposureMask|KeyPressMask|StructureNotifyMask);
    GC gc=XCreateGC(d,w,0,nullptr);
    XImage* im=XCreateImage(d,visual,DefaultDepth(d,screen),ZPixmap,0,nullptr,640,480,32,0);
    if(im)im->data=static_cast<char*>(std::calloc(static_cast<std::size_t>(im->bytes_per_line),480));
    if(!im||!im->data){if(im)XDestroyImage(im);XFreeGC(d,gc);XDestroyWindow(d,w);XCloseDisplay(d);return 2;}
    XStoreName(d,w,s.title().c_str());XMapWindow(d,w);
    std::cout<<"Original native event window: arrows/Enter, Backspace, H, Z; Escape exits.\n"
             <<"Logical clock, compatibility ROM, provisional gravity 2; PCM output uses native decoded assets when available.\n"<<std::flush;
    using Clock=std::chrono::steady_clock;
    auto next=Clock::now();auto base=next;
    bool running=true;int status=0;
    while(running){
        // Bound the host event batch so input cannot starve the timer.
        for(unsigned i=0;i<128&&running&&XPending(d);++i){
            XEvent e{};XNextEvent(d,&e);
            if(e.type==Expose&&e.xexpose.count==0)paint(d,w,gc,im,s);
            else if(e.type==KeyPress){const auto sym=XLookupKeysym(&e.xkey,0);if(sym==XK_Escape)running=false;
                else if(!key(s,sym)){status=3;running=false;}}
            else if(e.type==ClientMessage&&static_cast<Atom>(e.xclient.data.l[0])==close)running=false;
            else if(e.type==DestroyNotify){w=0;running=false;}
        }
        if(!running)break;
        const auto now=Clock::now();
        if(now>=next){
            // Host policy only: nominal 4 ms scheduler quantum; accelerated
            // mode exists for integration testing, not timing fidelity.
            const auto elapsed=std::chrono::duration_cast<std::chrono::milliseconds>(now-base).count();
            const unsigned n=fast?64u:static_cast<unsigned>(std::clamp<long long>(elapsed/4,1,64));
            base+=std::chrono::milliseconds(4*n);
            if(fast||now-base>std::chrono::milliseconds(256))base=now;
            if(!s.advance(n)||!s.refresh()){status=3;break;}
            if(s.audio_ready&&!s.device.pump(s.mixer)){std::cerr<<"PCM transport failed\n";s.audio_ready=false;s.router.audio_observer=nullptr;}
            paint(d,w,gc,im,s);XStoreName(d,w,s.title().c_str());XFlush(d);
            next=now+std::chrono::milliseconds(17);
        }else std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    std::cout<<"Quanta "<<s.quanta<<" handlers "<<s.handlers<<" inputs "<<s.inputs<<" native "<<s.router.native_invocations<<" external "<<s.router.external_invocations<<" frontier 0x"<<std::hex<<s.router.blocked_target<<std::dec<<'\n';
    std::cout<<"PCM active "<<s.audio_ready<<" music "<<s.audio_bridge.music_starts<<" stops "<<s.audio_bridge.music_stops<<" pauses "<<s.audio_bridge.pauses<<" resumes "<<s.audio_bridge.resumes<<" direct "<<s.audio_bridge.direct<<" grouped "<<s.audio_bridge.grouped<<" rejected "<<s.audio_bridge.rejected<<" errors "<<s.audio_bridge.errors<<'\n';
    XDestroyImage(im);XFreeGC(d,gc);if(w)XDestroyWindow(d,w);XCloseDisplay(d);return status;
}
