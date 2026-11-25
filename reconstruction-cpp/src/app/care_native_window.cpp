// Interactive host for the original-event reconstruction, not MenuSession.
#include <care/runtime/NativeHostSession.hpp>
#include <care/audio/HostSdlAudio.hpp>
#include <X11/XKBlib.h>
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
using Session=cr::host_native::Session;
using Input=cr::host_native::Input;
bool key(Session& s,KeySym sym,bool down){
    switch(sym){
    case XK_Up:return s.key(Input::Up,down);
    case XK_Down:return s.key(Input::Down,down);
    case XK_Left:return s.key(Input::Left,down);
    case XK_Right:return s.key(Input::Right,down);
    case XK_Return:return s.key(Input::Confirm,down);
    case XK_BackSpace:return s.key(Input::Back,down);
    case XK_h:case XK_H:return s.key(Input::Help,down);
    case XK_z:case XK_Z:return s.key(Input::Zone,down);
    case XK_i:case XK_I:return s.key(Input::Up,down,1);
    case XK_k:case XK_K:return s.key(Input::Down,down,1);
    case XK_j:case XK_J:return s.key(Input::Left,down,1);
    case XK_l:case XK_L:return s.key(Input::Right,down,1);
    case XK_p:case XK_P:return s.key(Input::Confirm,down,1);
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
    bool fast=false,two=false;
    if(argc<2||argc>4){std::cerr<<"Usage: care_native_window <assembled ROM> [--two-players] [--diagnostic-fast-clock]\n";return 2;}
    for(int i=2;i<argc;++i){
        if(std::string_view(argv[i])=="--two-players"&&!two)two=true;
        else if(std::string_view(argv[i])=="--diagnostic-fast-clock"&&!fast)fast=true;
        else return 2;
    }
    Session s;if(!s.open(argv[1],two)){std::cerr<<s.error<<" at 0x"<<std::hex<<s.blocked<<'\n';return 3;}
    care::audio::HostSdlAudio device;
    if(s.audio_ready&&!device.open())s.disable_audio();
    Display* d=XOpenDisplay(nullptr);if(!d)return 2;
    const int screen=DefaultScreen(d);auto* visual=DefaultVisual(d,screen);
    if(visual->c_class!=TrueColor||visual->red_mask!=0xFF0000||visual->green_mask!=0xFF00||visual->blue_mask!=0xFF){XCloseDisplay(d);return 2;}
    Window w=XCreateSimpleWindow(d,RootWindow(d,screen),0,0,640,480,0,0,0);
    XSizeHints hints{};hints.flags=PMinSize|PMaxSize;hints.min_width=hints.max_width=640;hints.min_height=hints.max_height=480;XSetWMNormalHints(d,w,&hints);
    Atom close=XInternAtom(d,"WM_DELETE_WINDOW",False);XSetWMProtocols(d,w,&close,1);
    XSelectInput(d,w,ExposureMask|KeyPressMask|KeyReleaseMask|FocusChangeMask|StructureNotifyMask);
    Bool detectable=False;XkbSetDetectableAutoRepeat(d,True,&detectable);
    std::array<bool,256> pressed{};
    GC gc=XCreateGC(d,w,0,nullptr);
    XImage* im=XCreateImage(d,visual,DefaultDepth(d,screen),ZPixmap,0,nullptr,640,480,32,0);
    if(im)im->data=static_cast<char*>(std::calloc(static_cast<std::size_t>(im->bytes_per_line),480));
    if(!im||!im->data){if(im)XDestroyImage(im);XFreeGC(d,gc);XDestroyWindow(d,w);XCloseDisplay(d);return 2;}
    XStoreName(d,w,s.title().c_str());XMapWindow(d,w);
    std::cout<<"Original native event window: arrows/Enter, Backspace, H, Z; IJKL/P for player two; Escape exits.\n"
             <<"Logical clock, compatibility ROM, provisional gravity 2; PCM output uses native decoded assets when available.\n"<<std::flush;
    using Clock=std::chrono::steady_clock;
    auto next=Clock::now();auto base=next;
    bool running=true;int status=0;
    while(running){
        // Bound the host event batch so input cannot starve the timer.
        for(unsigned i=0;i<128&&running&&XPending(d);++i){
            XEvent e{};XNextEvent(d,&e);
            if(e.type==Expose&&e.xexpose.count==0)paint(d,w,gc,im,s);
            else if(e.type==FocusOut){pressed.fill(false);if(!s.release_all()){status=3;running=false;}}
            else if(e.type==KeyPress||e.type==KeyRelease){
                const bool down=e.type==KeyPress;const unsigned code=e.xkey.keycode;
                if(code>=pressed.size())continue;
                // Servers without detectable repeat synthesize release/press pairs.
                if(!down&&!detectable&&XPending(d)){
                    XEvent next{};XPeekEvent(d,&next);
                    if(next.type==KeyPress&&next.xkey.keycode==code&&next.xkey.time==e.xkey.time)continue;
                }
                if(pressed[code]==down)continue;
                pressed[code]=down;
                const auto sym=XLookupKeysym(&e.xkey,0);
                if(down&&sym==XK_Escape)running=false;
                else if(!key(s,sym,down)){status=3;running=false;}
            }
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
            if(s.audio_ready&&!device.pump(s.mixer)){std::cerr<<"PCM transport failed\n";s.disable_audio();}
            paint(d,w,gc,im,s);XStoreName(d,w,s.title().c_str());XFlush(d);
            next=now+std::chrono::milliseconds(17);
        }else std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    std::cout<<"Quanta "<<s.quanta<<" handlers "<<s.handlers<<" inputs "<<s.inputs<<" native "<<s.router.native_invocations<<" external "<<s.router.external_invocations<<" frontier 0x"<<std::hex<<s.router.blocked_target<<std::dec<<'\n';
    std::cout<<"PCM active "<<s.audio_ready<<" music "<<s.audio_bridge.music_starts<<" stops "<<s.audio_bridge.music_stops<<" pauses "<<s.audio_bridge.pauses<<" resumes "<<s.audio_bridge.resumes<<" direct "<<s.audio_bridge.direct<<" grouped "<<s.audio_bridge.grouped<<" rejected "<<s.audio_bridge.rejected<<" errors "<<s.audio_bridge.errors<<'\n';
    if(status)std::cerr<<s.error<<" at 0x"<<std::hex<<s.blocked<<std::dec<<'\n';
    XDestroyImage(im);XFreeGC(d,gc);if(w)XDestroyWindow(d,w);XCloseDisplay(d);return status;
}
