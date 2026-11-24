#include <care/runtime/RetailMenuSprites.hpp>
#include <care/graphics/RetailBoundRenderer.hpp>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <array>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace mn=care::runtime::menu_native;
namespace cg=care::graphics;
namespace {
struct Session {
    std::vector<std::uint8_t> bytes;
    std::vector<mn::Word> rom,ram=std::vector<mn::Word>(0x8000);
    std::array<mn::Word,15> object{};
    mn::Config config{};
    mn::Word mode{0x1D},settings{},flags{};
    cg::SpgLogicalFrameResult frame{};
    bool open(const char* path){
        std::ifstream in(path,std::ios::binary|std::ios::ate);
        if(!in)return false;
        const auto size=in.tellg();if(size!=0x600000&&size!=0x800000)return false;
        in.seekg(0);bytes.resize(static_cast<std::size_t>(size));
        if(!in.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size())))return false;
        rom.resize(bytes.size()/2);
        for(std::size_t i=0;i<rom.size();++i)rom[i]=static_cast<mn::Word>(bytes[2*i]|(std::uint16_t(bytes[2*i+1])<<8));
        return enter(0x1D);
    }
    bool enter(mn::Word next){
        const auto c=mn::config_for_mode(rom,next);
        if(!c)return false;
        std::array<mn::Word,15> o{};
        if(!mn::construct_0186EE(o,0,0,static_cast<mn::Word>(c->address>>16),static_cast<mn::Word>(c->address),*c)||
           !mn::enter_selection_01877B(o,next,0))return false;
        config=*c;object=o;mode=next;return render();
    }
    bool render(){
        if(!mn::load_background(ram,rom,mode)||!mn::load_menu_sprites(ram,rom,mode,config,object[4]))return false;
        for(std::size_t i=0;i<ram.size();++i){bytes[2*i]=static_cast<std::uint8_t>(ram[i]);bytes[2*i+1]=static_cast<std::uint8_t>(ram[i]>>8);}
        const auto binding=cg::retail::bind_frame(ram);
        if(!binding.ok())return false;
        frame=cg::retail::render_bound_frame(binding,bytes);
        if(!frame.ok())return false;
        std::cout<<"Mode 0x"<<std::hex<<mode<<std::dec<<" selection "<<object[4]<<std::endl;
        return true;
    }
    bool key(KeySym key){
        mn::Word bits=0;
        switch(key){
        case XK_Up:bits=0x10;break;case XK_Down:bits=0x20;break;
        case XK_Left:bits=1;break;case XK_Right:bits=2;break;
        case XK_s:settings^=0x100;std::cout<<"Diagnostic saved-progress bit: "<<bool(settings&0x100)<<std::endl;return true;
        case XK_BackSpace:return mode==0x1D?true:enter(0x1D);
        case XK_Return:{
            if(mode!=0x1D){std::cout<<"Submenu confirmation not yet connected to gameplay.\n";return true;}
            const auto next=mn::confirm_main(object,config,settings,flags,0);
            if(!next.ok||next.blocked)return false;
            flags=next.cursor_flags;return enter(next.target);
        }
        default:return true;
        }
        // Each host key press is a bounded press/release pair. Original
        // controller polling and temporal repeat are still unresolved.
        if(!mn::release_018B53(object))return false;
        const auto result=mn::direction_018B5C(object,bits);
        return result.ok&&(!result.changed||render());
    }
};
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
    if(argc!=2){std::cerr<<"Usage: care_menu_window <verified assembled ROM>\n";return 2;}
    Session s;if(!s.open(argv[1])){std::cerr<<"Original menu could not be initialized.\n";return 3;}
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
    std::cout<<"Arrow keys select, Enter enters reconstructed destination, Backspace returns, S toggles diagnostic saved bit, Escape exits.\n"<<std::flush;
    bool running=true;int status=0;
    while(running){
        XEvent event{};XNextEvent(display,&event);
        if(event.type==Expose&&event.xexpose.count==0)paint(display,window,gc,image,s);
        else if(event.type==KeyPress){
            const auto key=XLookupKeysym(&event.xkey,0);
            if(key==XK_Escape)running=false;
            else if(!s.key(key)){status=3;running=false;}
            else paint(display,window,gc,image,s);
        }else if(event.type==ClientMessage&&static_cast<Atom>(event.xclient.data.l[0])==close)running=false;
        else if(event.type==DestroyNotify){window=0;running=false;}
    }
    XDestroyImage(image);XFreeGC(display,gc);if(window)XDestroyWindow(display,window);XCloseDisplay(display);
    return status;
}
