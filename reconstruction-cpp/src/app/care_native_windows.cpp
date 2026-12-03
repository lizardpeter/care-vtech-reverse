#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <care/runtime/NativeHostSession.hpp>
#include <care/audio/HostWasapiAudio.hpp>
#include <algorithm>
#include <array>
#include <chrono>
#include <memory>
#include <optional>
#include <string_view>

namespace hn=care::runtime::host_native;
namespace {
using Clock=std::chrono::steady_clock;
constexpr wchar_t ClassName[]=L"CareNativeRuntimeWindow";
struct Key {hn::Input input;unsigned player;};
std::optional<Key> translate(WPARAM k){
    using I=hn::Input;
    switch(k){
    case VK_UP:return Key{I::Up,0};case VK_DOWN:return Key{I::Down,0};
    case VK_LEFT:return Key{I::Left,0};case VK_RIGHT:return Key{I::Right,0};
    case VK_RETURN:return Key{I::Confirm,0};case VK_BACK:return Key{I::Back,0};
    case 'H':return Key{I::Help,0};case 'Z':return Key{I::Zone,0};
    case 'I':return Key{I::Up,1};case 'K':return Key{I::Down,1};
    case 'J':return Key{I::Left,1};case 'L':return Key{I::Right,1};case 'P':return Key{I::Confirm,1};
    default:return {};
    }
}
BITMAPINFO bitmap_info(int width=hn::width,int height=hn::height){
    BITMAPINFO info{};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth=width;info.bmiHeader.biHeight=-height;
    info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;return info;
}
bool draw_frame(HDC dc,const RECT& rect,std::span<const std::uint32_t> pixels){
    if(pixels.size()!=hn::width*hn::height)return false;
    const int w=rect.right-rect.left,h=rect.bottom-rect.top;
    if(w<=0||h<=0)return true;
    if(!FillRect(dc,&rect,reinterpret_cast<HBRUSH>(GetStockObject(BLACK_BRUSH))))return false;
    const int dw=std::min(w,h*4/3),dh=dw*3/4;
    if(dw<=0||dh<=0)return true;
    auto info=bitmap_info();
    if(!SetStretchBltMode(dc,COLORONCOLOR))return false;
    const int lines=StretchDIBits(dc,rect.left+(w-dw)/2,rect.top+(h-dh)/2,dw,dh,0,0,hn::width,hn::height,pixels.data(),&info,DIB_RGB_COLORS,SRCCOPY);
    return lines!=GDI_ERROR&&lines!=0;
}
// Always report the exact original-function frontier when boot or gameplay
// fails. A log in the executable directory is optional and contains no ROM.
std::filesystem::path report_path(){
    std::wstring path(32768,L'\0');
    const auto n=GetModuleFileNameW(nullptr,path.data(),static_cast<DWORD>(path.size()));
    if(!n||n>=path.size())return {};
    path.resize(n);return std::filesystem::path(path).parent_path()/L"care-native.log";
}
void write_report(const hn::Session& session,const char* stage,int code){
    const auto path=report_path();if(path.empty())return;
    std::ofstream out(path,std::ios::trunc);
    if(out)out<<"stage="<<stage<<"\nexit_code="<<code<<"\n"<<session.diagnostic_report();
}
struct App {
    hn::Session session;
    care::audio::HostWasapiAudio device;
    std::array<std::uint32_t,hn::width*hn::height> pixels{};
    bool running=true,diagnostic=false;
    int status=0;
    Clock::time_point base=Clock::now(),next=base;
    bool present(HWND hwnd){
        if(!hn::frame_bgrx(session.frame.pixels,pixels))return false;
        auto title=session.title();if(!session.audio_ready)title+=" [audio unavailable]";
        SetWindowTextA(hwnd,title.c_str());InvalidateRect(hwnd,nullptr,FALSE);return true;
    }
    bool refresh(HWND hwnd){return session.refresh()&&present(hwnd);}
    void fail(HWND hwnd){
        status=3;running=false;
        write_report(session,"gameplay",status);
        if(!diagnostic){
            std::ostringstream message;message<<session.diagnostic_report()<<"\nSee care-native.log if writable.";
            MessageBoxA(hwnd,message.str().c_str(),"Care Bears native runtime stopped",MB_OK|MB_ICONERROR);
        }
    }
    bool tick(HWND hwnd){
        const auto now=Clock::now();
        if(now>=next){
            const auto ms=std::chrono::duration_cast<std::chrono::milliseconds>(now-base).count();
            const unsigned n=static_cast<unsigned>(std::clamp<long long>(ms/4,0,64));
            if(n){
                base+=std::chrono::milliseconds(n*4);
                if(now-base>std::chrono::milliseconds(256))base=now;
                if(!session.advance(n)||!refresh(hwnd))return false;
            }
            next=now+std::chrono::milliseconds(16);
        }
        if(session.audio_ready&&!device.pump(session.mixer)){session.disable_audio();device.close();present(hwnd);}
        return true;
    }
};
LRESULT CALLBACK procedure(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){
    if(msg==WM_NCCREATE){
        const auto* c=reinterpret_cast<const CREATESTRUCTW*>(lp);
        SetWindowLongPtrW(hwnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(c->lpCreateParams));
    }
    auto* a=reinterpret_cast<App*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
    if(a)switch(msg){
    case WM_PAINT:{
        PAINTSTRUCT ps{};HDC dc=BeginPaint(hwnd,&ps);RECT rect{};GetClientRect(hwnd,&rect);
        if(dc)draw_frame(dc,rect,a->pixels);EndPaint(hwnd,&ps);return 0;}
    case WM_ERASEBKGND:return 1;
    case WM_SIZE:InvalidateRect(hwnd,nullptr,FALSE);return 0;
    case WM_KILLFOCUS:if(a->running&&!a->session.release_all())a->fail(hwnd);return 0;
    case WM_KEYDOWN:case WM_KEYUP:{
        if(!a->running)return 0;
        const bool down=msg==WM_KEYDOWN;
        if(down&&wp==VK_ESCAPE){DestroyWindow(hwnd);return 0;}
        if(auto k=translate(wp)){
            if(down&&(lp&(1LL<<30)))return 0; // OS repeat is not a fresh input
            if(!a->session.key(k->input,down,k->player))a->fail(hwnd);
            return 0;
        }
        break;}
    case WM_DESTROY:a->running=false;PostQuitMessage(0);return 0;
    case WM_NCDESTROY:SetWindowLongPtrW(hwnd,GWLP_USERDATA,0);break;
    default:break;
    }
    return DefWindowProcW(hwnd,msg,wp,lp);
}
HWND create_window(HINSTANCE instance,App& a){
    WNDCLASSW wc{};wc.lpfnWndProc=procedure;wc.hInstance=instance;wc.lpszClassName=ClassName;wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    if(!RegisterClassW(&wc))return nullptr;
    RECT bounds{0,0,640,480};constexpr DWORD style=WS_OVERLAPPEDWINDOW;
    if(!AdjustWindowRect(&bounds,style,FALSE))return nullptr;
    return CreateWindowExW(0,ClassName,L"Care Bears - Original native runtime",style,CW_USEDEFAULT,CW_USEDEFAULT,bounds.right-bounds.left,bounds.bottom-bounds.top,nullptr,nullptr,instance,&a);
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
bool check_blit(std::span<const std::uint32_t> src){
    constexpr int w=800,h=480,border=80;
    HDC dc=CreateCompatibleDC(nullptr);if(!dc)return false;
    auto info=bitmap_info(w,h);void* bits{};
    HBITMAP bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
    if(!bitmap||!bits){if(bitmap)DeleteObject(bitmap);DeleteDC(dc);return false;}
    auto old=SelectObject(dc,bitmap);bool ok=old&&old!=HGDI_ERROR;
    if(ok){
        std::fill_n(static_cast<std::uint32_t*>(bits),w*h,0x00FFFFFF);
        ok=draw_frame(dc,RECT{0,0,w,h},src)&&GdiFlush();
        const auto* out=static_cast<const std::uint32_t*>(bits);
        for(int y=0;ok&&y<h;++y)for(int x=0;x<w;++x){
            const auto expected=x<border||x>=w-border?0u:src[(y/2)*hn::width+(x-border)/2]&0xFFFFFFu;
            if((out[y*w+x]&0xFFFFFFu)!=expected){ok=false;break;}
        }
        SelectObject(dc,old);
    }
    DeleteObject(bitmap);DeleteDC(dc);return ok;
}
int self_test(){
    std::vector<hn::Word> frame(hn::width*hn::height);
    for(unsigned i=0;i<frame.size();++i)frame[i]=static_cast<hn::Word>(i);
    std::vector<std::uint32_t> pixels(frame.size());
    if(!hn::frame_bgrx(frame,pixels)||!check_blit(pixels))return 3;
    // Verify the first failure is retained and the original word addresses
    // are written in the report, without needing a cartridge fixture.
    auto session=std::make_unique<hn::Session>();
    session->fail("first failure",0x021A90,0x021825);
    session->fail("later failure",0xFFFF,0xFFFF);
    const auto report=session->diagnostic_report();
    if(report.find("status=failed")==std::string::npos||
       report.find("error=first failure")==std::string::npos||
       report.find("blocked_target=0x21a90")==std::string::npos||
       report.find("blocked_parent=0x21825")==std::string::npos||
       report.find("external_invocations=0")==std::string::npos)return 3;
    return 0;
}
// Drive the actual Win32 key messages, original runtime, and GDI blit.
// Logical clock is advanced explicitly, no physical endpoint required.
int rom_test(HINSTANCE instance,const std::filesystem::path& rom){
    auto a=std::make_unique<App>();a->diagnostic=true;
    auto& s=a->session;
    const char* stage="startup";
    int result=3;
    struct ReportGuard {hn::Session& s;const char*& stage;int& result;~ReportGuard(){write_report(s,stage,result);}} report{s,stage,result};
    if(!s.open(rom,true))return result;
    stage="window";
    HWND hwnd=create_window(instance,*a);if(!hwnd){result=2;return result;}
    struct Guard{HWND w;~Guard(){if(IsWindow(w))DestroyWindow(w);}} guard{hwnd};
    auto advance=[&](unsigned n){return s.advance(n)&&a->refresh(hwnd)&&a->running;};
    auto until=[&](hn::Word mode){for(unsigned i=0;i<3000&&s.mode()!=mode;++i)if(!s.advance(1))return false;return s.mode()==mode&&a->refresh(hwnd);};
    auto press=[&](WPARAM k){SendMessageW(hwnd,WM_KEYDOWN,k,1);return a->running;};
    auto release=[&](WPARAM k){SendMessageW(hwnd,WM_KEYUP,k,(1LL<<30)|(1LL<<31));return a->running;};
    auto tap=[&](WPARAM k){return press(k)&&release(k);};
    stage="main-menu-and-player-selection";
    if(!until(0x1D)||!check_blit(a->pixels)||!tap(VK_DOWN)||!tap(VK_RETURN)||!until(0x1A)||
       !tap(VK_RETURN)||!advance(101)||s.mode()!=0x1C||!tap(VK_DOWN)||!tap(VK_RETURN)||!until(0x1B))return 3;
    stage="activity-selection";
    const auto m=care::runtime::menu_native::read_mode(s.ram,0x1B);if(!m||!m->count)return 3;
    const auto c=care::runtime::menu_native::read_config(s.ram,m->spawns[0].arg0,m->spawns[0].arg1);if(!c)return 3;
    unsigned choice=4;for(unsigned i=0;i<c->count;++i)
        if(c->choices[i].count==4&&care::runtime::startup::shape_sorter_mode(c->choices[i].targets[0]))choice=i;
    if(choice>=4)return 3;
    for(unsigned i=0;i<choice;++i)if(!tap(VK_RIGHT))return 3;
    if(!tap(VK_RETURN)||!advance(101)||!care::runtime::startup::shape_sorter_mode(s.mode())||!check_blit(a->pixels))return 3;
    stage="held-input-and-focus";
    const auto before=a->pixels;const auto inputs=s.inputs;
    if(!press(VK_RIGHT)||!press('J'))return 3;
    SendMessageW(hwnd,WM_KEYDOWN,VK_RIGHT,1LL<<30);
    if(s.inputs!=inputs+2||!advance(48)||a->pixels==before||!check_blit(a->pixels))return 3;
    SendMessageW(hwnd,WM_KILLFOCUS,0,0);
    if(!a->running||s.controls[0].sent||s.controls[1].sent||s.inputs!=inputs+4||!release(VK_RIGHT)||!release('J'))return 3;
    stage="pcm";
    std::array<std::int16_t,9600> pcm{};s.mixer.render(pcm);
    if(!s.audio_ready||!std::any_of(pcm.begin(),pcm.end(),[](auto x){return x!=0;}))return 3;
    stage="pause-and-exit";
    const auto shape_mode=s.mode();
    if(!tap(VK_BACK)||!advance(1)||!s.ram[0x21FB]||!check_blit(a->pixels))return 3;
    if(!tap(VK_DOWN)||!tap(VK_UP)||!tap(VK_RETURN)||!advance(1)||s.ram[0x21FB]||s.mode()!=shape_mode)return 3;
    if(!tap('Z')||!advance(1)||!s.ram[0x21FB]||!tap(VK_DOWN)||!tap(VK_RETURN)||!until(0x1A))return 3;
    result=a->running&&!s.router.external_invocations?0:3;
    if(!result)stage="complete";
    return result;
}
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR,int show){
    int argc{};auto args=CommandLineToArgvW(GetCommandLineW(),&argc);if(!args)return 2;
    if(argc==2&&std::wstring_view(args[1])==L"--self-test"){LocalFree(args);return self_test();}
    if(argc==3&&std::wstring_view(args[1])==L"--rom-self-test"){std::filesystem::path rom(args[2]);LocalFree(args);return rom_test(instance,rom);}
    bool two=false,valid=true;std::filesystem::path rom;
    for(int i=1;i<argc;++i){const std::wstring_view arg(args[i]);
        if(arg==L"--two-players"&&!two)two=true;
        else if(rom.empty()&&!arg.starts_with(L"--"))rom=args[i];
        else valid=false;
    }
    LocalFree(args);
    if(!valid){MessageBoxW(nullptr,L"Usage: care_native_windows.exe [assembled cartridge] [--two-players]",L"Care Bears",MB_OK);return 2;}
    if(rom.empty())rom=select_rom();if(rom.empty())return 0;
    auto a=std::make_unique<App>();
    if(!a->session.open(rom,two)){write_report(a->session,"startup",3);MessageBoxA(nullptr,a->session.diagnostic_report().c_str(),"Care Bears",MB_OK|MB_ICONERROR);return 3;}
    if(a->session.audio_ready&&!a->device.open())a->session.disable_audio();
    HWND hwnd=create_window(instance,*a);if(!hwnd){write_report(a->session,"window-creation",2);return 2;}
    if(!a->present(hwnd)){write_report(a->session,"first-frame",3);DestroyWindow(hwnd);return 3;}ShowWindow(hwnd,show);UpdateWindow(hwnd);
    a->base=a->next=Clock::now();
    while(a->running){
        MSG msg{};
        for(unsigned i=0;i<64&&PeekMessageW(&msg,nullptr,0,0,PM_REMOVE);++i){if(msg.message==WM_QUIT){a->running=false;break;}TranslateMessage(&msg);DispatchMessageW(&msg);if(!a->running)break;}
        if(!a->running)break;
        if(!a->tick(hwnd)){a->fail(hwnd);break;}
        if(MsgWaitForMultipleObjectsEx(0,nullptr,5,QS_ALLINPUT,MWMO_INPUTAVAILABLE)==WAIT_FAILED){a->status=2;break;}
    }
    if(IsWindow(hwnd))DestroyWindow(hwnd);
    if(!a->session.failed)write_report(a->session,a->status?"runtime-stopped":"closed",a->status);
    return a->status;
}
