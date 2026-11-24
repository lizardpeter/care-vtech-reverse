#include <care/runtime/RetailMenuSession.hpp>
#include <care/runtime/RetailColorAudio.hpp>
#include <care/audio/HostSdlAudio.hpp>
#include <care/graphics/RetailBoundRenderer.hpp>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <array>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>
#include <chrono>
#include <poll.h>
#include <cerrno>

namespace mn=care::runtime::menu_native;
namespace cg=care::graphics;
namespace {
using Session=mn::MenuSession;
std::string title(const Session& s){
    std::string name="Care Bears - Native menu reconstruction";
    if(s.kind==mn::SceneKind::FeedbackPreview)name+=" [original feedback artwork preview - Enter to continue]";
    else if(s.kind==mn::SceneKind::ActivityBackground)name+=" [activity background only]";
    else if(s.kind==mn::SceneKind::ColorChampionPrefix){
        if(s.color.phase==mn::ColorSession::Phase::Idle)name+=" [Color Champion: Enter to begin timed diagnostic]";
        else{
            name+=(s.automatic_color?" [Color Champion timed: ":" [Color Champion round-step: ")+std::to_string(s.color.rounds)+"/"+std::to_string(s.color.words[0x33]);
            if(s.automatic_color){
                using Stage=mn::ColorTimeline::Stage;
                switch(s.timeline.stage){
                case Stage::Reveal:name+=" reveal";break;
                case Stage::MusicWait:name+=" music-wait";break;
                case Stage::Active:name+=" MOVE";break;
                case Stage::Locked:name+=" locked";break;
                case Stage::Judged:name+=" scored";break;
                default:break;
                }
            }
            name+=" score "+std::to_string(s.color.words[0x43]);
            if(s.color.settings&2)name+=" / "+std::to_string(s.color.words[0x44]);
            if(s.color.phase==mn::ColorSession::Phase::Finished)name+=" finished; feedback mode "+std::to_string(s.color.feedback());
            name+="]";
        }
    }
    else if(s.kind==mn::SceneKind::AdventureSelector||s.mode==0x1B)name+=" [selection: "+std::to_string(s.selection)+"]";
    if(s.preview)name+=" [animation preview]";
    return name;
}
void report(const Session& s){
    std::cout<<"Mode 0x"<<std::hex<<s.mode<<std::dec<<" selection "<<s.selection
             <<" settings 0x"<<std::hex<<s.state.settings<<std::dec<<std::endl;
}
bool key(Session& s,KeySym key){
    switch(key){
    case XK_Up:return s.direction(0x10);case XK_Down:return s.direction(0x20);
    case XK_Left:return s.direction(1);case XK_Right:return s.direction(2);
    case XK_m:if(s.kind==mn::SceneKind::ColorChampionPrefix&&s.color.phase==mn::ColorSession::Phase::Idle)s.automatic_color=!s.automatic_color;return true;
    case XK_g:return s.start_color();
    case XK_i:return s.color_direction(3,0x10);case XK_k:return s.color_direction(3,0x20);
    case XK_j:return s.color_direction(3,1);case XK_l:return s.color_direction(3,2);
    case XK_s:s.state.settings^=0x100;return true;
    case XK_p:s.preview=!s.preview;return true;
    case XK_c:s.state.player_count_available=!s.state.player_count_available;return true;
    case XK_BackSpace:return s.back();
    case XK_Return:return s.confirm(); // deterministic selector input; original RNG not wired
    default:return true;
    }
}
void paint(Display* display,Window window,GC gc,XImage* image,const Session& s){
    // Original camera's 320x240 visible area, from 320x256 logical frame.
    for(unsigned y=0;y<240;++y)for(unsigned x=0;x<320;++x){
        const auto c=cg::decode_spg_palette_word(s.frame.pixels[y*320+x]);
        const unsigned long rgb=c.transparent?0:cg::rgb888_packed(c.rgb);
        XPutPixel(image,2*x,2*y,rgb);XPutPixel(image,2*x+1,2*y,rgb);
        XPutPixel(image,2*x,2*y+1,rgb);XPutPixel(image,2*x+1,2*y+1,rgb);
    }
    XPutImage(display,window,gc,image,0,0,0,0,640,480);XFlush(display);
}
}
int main(int argc,char** argv){
    if(argc!=2&&!(argc==3&&std::string_view(argv[2])=="--diagnostic-fast-clock")){std::cerr<<"Usage: care_menu_window <verified assembled ROM> [--diagnostic-fast-clock]\n";return 2;}
    const bool fast_clock=argc==3;
    Session s;s.automatic_color=true;if(!s.open(argv[1])){std::cerr<<"Original menu could not be initialized.\n";return 3;}
    care::audio::RetailPcmBank audio_bank;
    care::audio::RetailPcmMixer mixer(audio_bank);
    care::audio::HostSdlAudio audio_device;
    mn::ColorAudioBridge audio_bridge;
    bool audio_ready=audio_bank.load(s.bytes)&&audio_device.open();
    std::cout<<(audio_ready?"Native cartridge PCM audio active\n":"Native PCM audio unavailable (no compatible host device or bank)\n");
    Display* display=XOpenDisplay(nullptr);if(!display){std::cerr<<"No X11 display.\n";return 2;}
    const int screen=DefaultScreen(display);Visual* visual=DefaultVisual(display,screen);
    if(visual->c_class!=TrueColor||visual->red_mask!=0xFF0000||visual->green_mask!=0xFF00||visual->blue_mask!=0xFF){XCloseDisplay(display);return 2;}
    Window window=XCreateSimpleWindow(display,RootWindow(display,screen),0,0,640,480,0,0,0);
    XStoreName(display,window,"Care Bears - Native menu reconstruction");
    XSizeHints hints{};hints.flags=PMinSize|PMaxSize;hints.min_width=hints.max_width=640;hints.min_height=hints.max_height=480;XSetWMNormalHints(display,window,&hints);
    Atom close=XInternAtom(display,"WM_DELETE_WINDOW",False);XSetWMProtocols(display,window,&close,1);
    XSelectInput(display,window,ExposureMask|KeyPressMask|StructureNotifyMask);
    GC gc=XCreateGC(display,window,0,nullptr);
    XImage* image=XCreateImage(display,visual,DefaultDepth(display,screen),ZPixmap,0,nullptr,640,480,32,0);
    if(!image){XFreeGC(display,gc);XDestroyWindow(display,window);XCloseDisplay(display);return 2;}
    image->data=static_cast<char*>(std::calloc(static_cast<std::size_t>(image->bytes_per_line),480));
    if(!image->data){XDestroyImage(image);XFreeGC(display,gc);XDestroyWindow(display,window);XCloseDisplay(display);return 2;}
    XMapWindow(display,window);
    std::cout<<"Arrows/Enter navigate; Backspace returns; S toggles saved bit; C toggles player-count capability; P previews animations; Escape exits. Color Champion: Enter starts timed rounds; IJKL moves player two; G restarts; M before starting selects manual diagnostic mode.\n";
    report(s);
    bool running=true;int status=0;
    using Clock=std::chrono::steady_clock;
    constexpr auto interval=std::chrono::milliseconds(17); // explicit preview clock, not verified retail timing
    auto tick_base=Clock::now();
    auto next=tick_base+interval;
    while(running){
        // Provisional host mapping: one recovered scheduler unit per
        // 4 ms. Keep it independent of key events; do not reset the
        // deadline on every input. Original hardware calibration pending.
        if(audio_ready&&(!audio_bridge.sync(s,mixer)||!audio_device.pump(mixer))){std::cerr<<"Audio output disabled after backend/asset error\n";audio_ready=false;}
        const auto now=Clock::now();
        if(s.needs_tick()&&now>=next){
            const bool timed=s.timeline.running();
            unsigned ticks=1;
            if(timed){
                const auto elapsed=std::chrono::duration_cast<std::chrono::milliseconds>(now-tick_base).count();
                ticks=fast_clock?64u:static_cast<unsigned>(std::clamp<long long>(elapsed/4,1,64));
                tick_base+=std::chrono::milliseconds(4*ticks);
                if(fast_clock||now-tick_base>std::chrono::milliseconds(256))tick_base=now;
            }else tick_base=now;
            if(!s.tick(ticks)){status=3;break;}
            const auto name=title(s);XStoreName(display,window,name.c_str());
            paint(display,window,gc,image,s);next=now+interval;
        }
        if(!XPending(display)){
            pollfd fd{ConnectionNumber(display),POLLIN,0};
            const auto wait=s.needs_tick()?std::max<long long>(0,std::chrono::duration_cast<std::chrono::milliseconds>(next-Clock::now()).count()): -1;
            const int ready=poll(&fd,1,static_cast<int>(audio_ready?(wait<0?10:std::min<long long>(10,wait)):wait));
            if(ready<0){if(errno==EINTR)continue;status=2;break;}
            if(ready>0&&(fd.revents&(POLLERR|POLLHUP|POLLNVAL))){status=2;break;}
            if(!XPending(display))continue;
        }
        XEvent event{};XNextEvent(display,&event);
        if(event.type==Expose&&event.xexpose.count==0)paint(display,window,gc,image,s);
        else if(event.type==KeyPress){
            const auto sym=XLookupKeysym(&event.xkey,0);
            if(sym==XK_Escape)running=false;
            else {
                const bool was_ticking=s.needs_tick();
                if(!key(s,sym)){status=3;running=false;}
                else {
                    if(!was_ticking&&s.needs_tick()){tick_base=Clock::now();next=tick_base+interval;}
                    report(s);const auto name=title(s);XStoreName(display,window,name.c_str());paint(display,window,gc,image,s);
                }
            }
        }else if(event.type==ClientMessage&&static_cast<Atom>(event.xclient.data.l[0])==close)running=false;
        else if(event.type==DestroyNotify){window=0;running=false;}
    }
    if(audio_ready)std::cout<<"Audio cues: "<<audio_bridge.music_starts<<" music starts, "<<audio_bridge.effects_started<<" effects, "<<audio_bridge.menu_sfx_started<<" menu effects, "<<audio_bridge.menu_prompts_started<<" menu prompts\n";
    XDestroyImage(image);XFreeGC(display,gc);if(window)XDestroyWindow(display,window);XCloseDisplay(display);
    return status;
}
