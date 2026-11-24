#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <care/runtime/HostMenuPresentation.hpp>
#include <care/runtime/RetailColorAudio.hpp>
#include <care/audio/HostWasapiAudio.hpp>
#include <chrono>
#include <cstdio>
#include <memory>
#include <optional>
#include <string_view>

namespace mn=care::runtime::menu_native;
namespace au=care::audio;
namespace {
using Clock=std::chrono::steady_clock;
constexpr auto interval=std::chrono::milliseconds(17);
constexpr wchar_t ClassName[]=L"CareNativeMenuWindow";
struct App {
    mn::MenuSession session;
    au::RetailPcmBank bank;
    au::RetailPcmMixer mixer{bank};
    au::HostWasapiAudio audio;
    mn::ColorAudioBridge bridge;
    std::array<std::uint32_t,mn::HostWidth*mn::HostHeight> pixels{};
    bool audio_ready{},running{true},diagnostic{};
    int status{};
    Clock::time_point tick_base=Clock::now(),next=tick_base+interval;
    bool refresh(HWND hwnd){
        if(!mn::host_frame_bgrx(session.frame.pixels,pixels))return false;
        auto title=mn::host_menu_title(session);
        if(!audio_ready)title+=" [audio unavailable]";
        SetWindowTextA(hwnd,title.c_str());InvalidateRect(hwnd,nullptr,FALSE);return true;
    }
    void fail(HWND hwnd){status=3;running=false;if(!diagnostic)MessageBoxW(hwnd,L"Native reconstruction stopped at an unsupported or invalid state.",L"Care Bears",MB_OK|MB_ICONERROR);}
    bool tick(HWND hwnd){
        if(audio_ready&&(!bridge.sync(session,mixer)||!audio.pump(mixer))){audio_ready=false;audio.close();refresh(hwnd);}
        const auto now=Clock::now();
        if(session.needs_tick()&&now>=next){
            unsigned ticks=1;
            if(session.timeline.running()){
                const auto elapsed=std::chrono::duration_cast<std::chrono::milliseconds>(now-tick_base).count();
                ticks=static_cast<unsigned>(std::clamp<long long>(elapsed/4,1,64));
                tick_base+=std::chrono::milliseconds(4*ticks);
                if(now-tick_base>std::chrono::milliseconds(256))tick_base=now;
            }else tick_base=now;
            if(!session.tick(ticks)||!refresh(hwnd))return false;
            next=now+interval;
        }
        return true;
    }
};
std::optional<mn::HostMenuKey> key(WPARAM k){
    using K=mn::HostMenuKey;
    switch(k){
    case VK_UP:return K::Up;case VK_DOWN:return K::Down;case VK_LEFT:return K::Left;case VK_RIGHT:return K::Right;
    case VK_RETURN:return K::Confirm;case VK_BACK:return K::Back;
    case 'M':return K::Manual;case 'G':return K::Restart;
    case 'I':return K::Player2Up;case 'K':return K::Player2Down;case 'J':return K::Player2Left;case 'L':return K::Player2Right;
    case 'S':return K::SavedBit;case 'P':return K::Preview;case 'C':return K::PlayerCount;
    default:return {};
    }
}
BITMAPINFO bitmap_info(int width=mn::HostWidth,int height=mn::HostHeight){
    BITMAPINFO info{};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth=width;info.bmiHeader.biHeight=-height;
    info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;return info;
}
// Both WM_PAINT and the offscreen test exercise this exact display path.
bool draw_frame(HDC dc,const RECT& rect,std::span<const std::uint32_t> pixels){
    if(pixels.size()!=mn::HostWidth*mn::HostHeight)return false;
    const int w=rect.right-rect.left,h=rect.bottom-rect.top;
    if(w<=0||h<=0)return true;
    if(!FillRect(dc,&rect,reinterpret_cast<HBRUSH>(GetStockObject(BLACK_BRUSH))))return false;
    const int dw=std::min(w,h*4/3),dh=dw*3/4;
    if(dw<=0||dh<=0)return true;
    auto info=bitmap_info();
    if(!SetStretchBltMode(dc,COLORONCOLOR))return false;
    const int lines=StretchDIBits(dc,rect.left+(w-dw)/2,rect.top+(h-dh)/2,dw,dh,0,0,mn::HostWidth,mn::HostHeight,pixels.data(),&info,DIB_RGB_COLORS,SRCCOPY);
    return lines!=GDI_ERROR&&lines!=0;
}
void paint(HWND hwnd,const App& a){
    PAINTSTRUCT ps{};HDC dc=BeginPaint(hwnd,&ps);RECT rect{};GetClientRect(hwnd,&rect);
    if(dc)draw_frame(dc,rect,a.pixels);
    EndPaint(hwnd,&ps);
}
LRESULT CALLBACK procedure(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){
    if(msg==WM_NCCREATE){const auto* c=reinterpret_cast<const CREATESTRUCTW*>(lp);SetWindowLongPtrW(hwnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(c->lpCreateParams));}
    auto* a=reinterpret_cast<App*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
    if(a){
        switch(msg){
        case WM_PAINT:paint(hwnd,*a);return 0;
        case WM_ERASEBKGND:return 1;
        case WM_SIZE:InvalidateRect(hwnd,nullptr,FALSE);return 0;
        case WM_KEYDOWN:
            if(wp==VK_ESCAPE){DestroyWindow(hwnd);return 0;}
            if(auto k=key(wp)){
                // Only directional controls auto-repeat; toggles/confirm do not.
                if((lp&(1LL<<30))&&wp!=VK_UP&&wp!=VK_DOWN&&wp!=VK_LEFT&&wp!=VK_RIGHT&&wp!='I'&&wp!='J'&&wp!='K'&&wp!='L')return 0;
                const bool was=a->session.needs_tick();
                if(!mn::dispatch_host_key(a->session,*k)||!a->refresh(hwnd)){a->fail(hwnd);return 0;}
                if(!was&&a->session.needs_tick()){a->tick_base=Clock::now();a->next=a->tick_base+interval;}
                return 0;
            }break;
        case WM_DESTROY:a->running=false;PostQuitMessage(0);return 0;
        case WM_NCDESTROY:SetWindowLongPtrW(hwnd,GWLP_USERDATA,0);break;
        default:break;
        }
    }
    return DefWindowProcW(hwnd,msg,wp,lp);
}
std::filesystem::path select_rom(){
    std::wstring path(32768,L'\0');
    const auto n=GetModuleFileNameW(nullptr,path.data(),static_cast<DWORD>(path.size()));
    if(n&&n<path.size()){
        path.resize(n);auto dir=std::filesystem::path(path).parent_path();
        std::error_code ec;for(auto name:{L"care.bin",L"retail.rom"}){auto p=dir/name;if(std::filesystem::is_regular_file(p,ec))return p;}
    }
    path.assign(32768,L'\0');OPENFILENAMEW ofn{};ofn.lStructSize=sizeof(ofn);
    ofn.lpstrFilter=L"Assembled cartridge (*.bin;*.rom)\0*.bin;*.rom\0All files\0*.*\0";
    ofn.lpstrFile=path.data();ofn.nMaxFile=static_cast<DWORD>(path.size());ofn.lpstrTitle=L"Select the assembled Care Bears cartridge";
    ofn.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_EXPLORER;
    return GetOpenFileNameW(&ofn)?std::filesystem::path(path.c_str()):std::filesystem::path{};
}
// Test exact 2x nearest-neighbor pixels and 80-pixel black side bars
// using a real memory DC, DIB and the same drawing routine as WM_PAINT.
bool check_blit(std::span<const std::uint32_t> src){
    constexpr int w=800,h=480,border=80;
    HDC dc=CreateCompatibleDC(nullptr);if(!dc)return false;
    auto info=bitmap_info(w,h);void* bits{};
    HBITMAP bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
    if(!bitmap||!bits){if(bitmap)DeleteObject(bitmap);DeleteDC(dc);return false;}
    auto old=SelectObject(dc,bitmap);
    bool ok=old&&old!=HGDI_ERROR;
    if(ok){
        std::fill_n(static_cast<std::uint32_t*>(bits),w*h,0x00FFFFFF);
        ok=draw_frame(dc,RECT{0,0,w,h},src)&&GdiFlush();
        const auto* out=static_cast<const std::uint32_t*>(bits);
        for(int y=0;ok&&y<h;++y)for(int x=0;x<w;++x){
            const auto expected=x<border||x>=w-border?0u:src[(y/2)*mn::HostWidth+(x-border)/2]&0xFFFFFFu;
            if((out[y*w+x]&0xFFFFFFu)!=expected){ok=false;break;}
        }
        SelectObject(dc,old);
    }
    DeleteObject(bitmap);DeleteDC(dc);return ok;
}
int self_test(){
    std::vector<mn::Word> frame(mn::HostWidth*mn::HostHeight);
    for(unsigned i=0;i<frame.size();++i)frame[i]=static_cast<mn::Word>(i);
    std::vector<std::uint32_t> src(frame.size());
    return mn::host_frame_bgrx(frame,src)&&check_blit(src)?0:3;
}
HWND create_window(HINSTANCE instance,App& a){
    WNDCLASSW wc{};wc.lpfnWndProc=procedure;wc.hInstance=instance;wc.lpszClassName=ClassName;wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    if(!RegisterClassW(&wc))return nullptr;
    RECT bounds{0,0,640,480};constexpr DWORD style=WS_OVERLAPPEDWINDOW;
    if(!AdjustWindowRect(&bounds,style,FALSE))return nullptr;
    return CreateWindowExW(0,ClassName,L"Care Bears - Native menu reconstruction",style,CW_USEDEFAULT,CW_USEDEFAULT,bounds.right-bounds.left,bounds.bottom-bounds.top,nullptr,nullptr,instance,&a);
}
// Optional original-cartridge integration test. The real window procedure
// receives WM_KEYDOWN; the actual GDI path is compared pixel-for-pixel and
// reconstructed PCM is rendered to memory. Timing is advanced explicitly
// rather than waiting for a physical audio endpoint or wall-clock frames.
int rom_self_test(HINSTANCE instance,const std::filesystem::path& rom){
    using Stage=mn::ColorTimeline::Stage;
    auto a=std::make_unique<App>();a->diagnostic=true;a->session.automatic_color=true;
    auto& s=a->session;
    if(!s.open(rom)||!a->bank.load(s.bytes))return 3;
    HWND hwnd=create_window(instance,*a);if(!hwnd)return 2;
    struct WindowGuard {HWND handle;~WindowGuard(){if(IsWindow(handle))DestroyWindow(handle);}} guard{hwnd};
    const auto require=[](bool ok,const char* step){if(!ok)std::fprintf(stderr,"Windows ROM self-test failed: %s\n",step);return ok;};
    const auto sync=[&]{return a->running&&a->status==0&&a->bridge.sync(s,a->mixer);};
    const auto keypress=[&](WPARAM k,LPARAM flags=1){SendMessageW(hwnd,WM_KEYDOWN,k,flags);return sync();};
    const auto advance=[&](unsigned n){return s.tick(n)&&a->refresh(hwnd)&&sync();};
    if(!require(a->refresh(hwnd)&&check_blit(a->pixels)&&sync(),"main menu GDI/audio"))return 3;
    if(!require(keypress(VK_DOWN)&&keypress(VK_RETURN)&&keypress(VK_RETURN)&&s.mode==0x1B,"Learning Zone/difficulty"))return 3;
    const auto epoch=s.audio_epoch;
    if(!require(keypress(VK_RETURN,LPARAM{1}<<30)&&s.mode==0x1B&&s.audio_epoch==epoch,"confirm repeat suppressed"))return 3;
    for(int i=0;i<3;++i)if(!require(keypress(VK_RIGHT),"activity selection"))return 3;
    if(!require(s.selection==3&&keypress(VK_RETURN)&&s.mode==0x13&&keypress(VK_RETURN)&&s.timeline.stage==Stage::Reveal,"Color Champion start"))return 3;
    for(unsigned round=0;round<6;++round){
        if(!require(advance(16*mn::ColorTiming::reveal)&&s.timeline.stage==Stage::MusicWait&&advance(s.timeline.remaining)&&s.timeline.stage==Stage::Active,"reveal/music/active"))return 3;
        std::vector<std::int16_t> pcm(96000);
        a->mixer.render(pcm);
        if(!require(std::any_of(pcm.begin(),pcm.end(),[](auto sample){return sample!=0;}),"native PCM prompt"))return 3;
        if(round==0){
            if(!require(keypress(VK_DOWN)&&s.color.jumps[0].active&&check_blit(a->pixels),"movement and GDI frame"))return 3;
        }
        const unsigned pause=mn::color_timer_units(900);
        if(!require(advance(pause)&&advance(mn::ColorTiming::target_pause-pause)&&advance(mn::ColorTiming::cutoff-mn::ColorTiming::target_pause)&&s.timeline.stage==Stage::Locked,"movement cutoff"))return 3;
        if(!require(advance(mn::ColorTiming::judgement-mn::ColorTiming::cutoff)&&s.timeline.stage==Stage::Judged,"judgement"))return 3;
        if(!require(advance(mn::ColorTiming::settle(false)-mn::ColorTiming::judgement),"round completion"))return 3;
    }
    if(!require(s.kind==mn::SceneKind::FeedbackPreview&&check_blit(a->pixels)&&keypress(VK_RETURN)&&keypress(VK_DOWN)&&keypress(VK_RETURN)&&s.mode==0x13,"feedback and replay"))return 3;
    return 0;
}
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR,int show){
    int argc{};auto args=CommandLineToArgvW(GetCommandLineW(),&argc);if(!args)return 2;
    if(argc==2&&std::wstring_view(args[1])==L"--self-test"){LocalFree(args);return self_test();}
    if(argc==3&&std::wstring_view(args[1])==L"--rom-self-test"){const std::filesystem::path rom(args[2]);LocalFree(args);return rom_self_test(instance,rom);}
    if(argc>2){LocalFree(args);MessageBoxW(nullptr,L"Usage: care_menu_windows.exe [assembled cartridge]",L"Care Bears",MB_OK);return 2;}
    auto rom=argc==2?std::filesystem::path(args[1]):std::filesystem::path{};LocalFree(args);
    if(rom.empty())rom=select_rom();
    if(rom.empty())return 0;
    auto a=std::make_unique<App>();a->session.automatic_color=true;
    if(!a->session.open(rom)){MessageBoxW(nullptr,L"Could not initialize the cartridge. Select the assembled 6 or 8 MiB ROM, not an individual chip.",L"Care Bears",MB_OK|MB_ICONERROR);return 3;}
    a->audio_ready=a->bank.load(a->session.bytes)&&a->audio.open();
    HWND hwnd=create_window(instance,*a);
    if(!hwnd)return 2;
    if(!a->refresh(hwnd)){DestroyWindow(hwnd);return 3;}ShowWindow(hwnd,show);UpdateWindow(hwnd);
    while(a->running){
        MSG msg{};
        // Bound input batches so a busy message queue cannot starve audio.
        for(unsigned i=0;i<64&&PeekMessageW(&msg,nullptr,0,0,PM_REMOVE);++i){if(msg.message==WM_QUIT){a->running=false;break;}TranslateMessage(&msg);DispatchMessageW(&msg);if(!a->running)break;}
        if(!a->running)break;
        if(!a->tick(hwnd)){a->fail(hwnd);break;}
        const DWORD wait=(a->audio_ready||a->session.needs_tick())?5:INFINITE;
        if(MsgWaitForMultipleObjectsEx(0,nullptr,wait,QS_ALLINPUT,MWMO_INPUTAVAILABLE)==WAIT_FAILED){a->status=2;break;}
    }
    if(IsWindow(hwnd))DestroyWindow(hwnd);
    return a->status;
}
