#pragma once
// The game in a window (Windows). The faithful program is this and nothing
// more; the enhanced one (enhanced/src/app) builds on GameWindow.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>

#include <care/audio/HostWasapiAudio.hpp>
// windows.h still defines these for 16-bit pointers
#undef near
#undef far
#include <care/machine/GameThread.hpp>

#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <string_view>

namespace care::app {
namespace cm = care::machine;
inline constexpr int Width = cm::GameThread::Width, Height = cm::GameThread::Height;
inline constexpr wchar_t Title[] = L"Care Bears: A Lesson in Caring";

inline std::vector<cm::Word> load(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::vector<char> b{std::istreambuf_iterator<char>(in), {}};
    if (b.size() != 0x600000 && b.size() != 0x800000) return {}; // not the assembled cartridge
    std::vector<cm::Word> words(b.size() / 2);
    for (std::size_t i = 0; i < words.size(); ++i)
        words[i] = static_cast<cm::Word>(static_cast<unsigned char>(b[2 * i]) | static_cast<unsigned char>(b[2 * i + 1]) << 8);
    return words;
}

inline std::filesystem::path beside_program(const wchar_t* name) {
    std::wstring path(32768, L'\0');
    path.resize(GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size())));
    return std::filesystem::path(path).parent_path() / name;
}

inline std::filesystem::path choose() {
    std::error_code ec;
    if (const auto p = beside_program(L"care.bin"); std::filesystem::is_regular_file(p, ec)) return p;
    std::wstring path(32768, L'\0');
    OPENFILENAMEW o{};
    o.lStructSize = sizeof o;
    o.lpstrFilter = L"Assembled cartridge (*.bin)\0*.bin\0All files\0*.*\0";
    o.lpstrFile = path.data();
    o.nMaxFile = static_cast<DWORD>(path.size());
    o.lpstrTitle = L"Select the assembled cartridge (care.bin)";
    o.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_EXPLORER;
    return GetOpenFileNameW(&o) ? std::filesystem::path(path.c_str()) : std::filesystem::path{};
}

class GameWindow {
public:
    virtual ~GameWindow() = default;
    std::array<std::uint32_t, static_cast<std::size_t>(Width) * Height> pixels{};
    std::array<cm::PadInput, 2> pads{};
    care::audio::HostWasapiAudio device; // opened, used and closed on the game's thread
    bool sound_tried{}, sound{};
    std::unique_ptr<cm::GameThread> game;
    bool two_players{};

    void start(std::vector<cm::Word> rom) {
        game = std::make_unique<cm::GameThread>(std::move(rom), two_players, [this](cm::SoundOutput& out) {
            if (!sound_tried) { sound_tried = true; sound = device.open(); }
            if (sound && !device.pump(out)) { device.close(); sound = false; }
        }, changes());
    }
    // Changed functions of the game.
    virtual std::span<const cm::HandWritten> changes() const { return {}; }
    // Before every look for a new picture.
    virtual void poll(HWND) {}
    // Keys, true when used.
    virtual bool key(HWND, WPARAM k, bool down) {
        cm::PadInput& a = pads[0];
        cm::PadInput& b = pads[1];
        const auto bit = [down](std::uint8_t& v, int n) { v = static_cast<std::uint8_t>(down ? v | 1 << n : v & ~(1 << n)); };
        switch (k) {
        case VK_UP: a.up = down; break;
        case VK_DOWN: a.down = down; break;
        case VK_LEFT: a.left = down; break;
        case VK_RIGHT: a.right = down; break;
        case VK_RETURN: case VK_SPACE: bit(a.buttons, 0); break;
        case VK_BACK: bit(a.buttons, 1); break;
        case 'H': bit(a.buttons, 2); break;
        case 'Z': bit(a.buttons, 3); break;
        case '1': bit(a.colors, 0); break;
        case '2': bit(a.colors, 1); break;
        case '3': bit(a.colors, 2); break;
        case '4': bit(a.colors, 3); break;
        case 'I': b.up = down; break;
        case 'K': b.down = down; break;
        case 'J': b.left = down; break;
        case 'L': b.right = down; break;
        case 'P': bit(b.buttons, 0); break;
        case 'O': bit(b.buttons, 1); break;
        default: return false;
        }
        send();
        return true;
    }
    virtual void let_go() { pads = {}; send(); }
    void send() { for (unsigned p = 0; p < 2; ++p) game->set_pad(p, pads[p]); }
};

inline void paint(HWND w, const GameWindow& a) {
    PAINTSTRUCT ps{};
    HDC dc = BeginPaint(w, &ps);
    RECT r{};
    GetClientRect(w, &r);
    const int dw = std::min<int>(r.right, r.bottom * 4 / 3), dh = dw * 3 / 4, x = (r.right - dw) / 2, y = (r.bottom - dh) / 2;
    const auto black = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
    for (const RECT bar : {RECT{0, 0, x, r.bottom}, RECT{x + dw, 0, r.right, r.bottom}, RECT{x, 0, x + dw, y}, RECT{x, y + dh, x + dw, r.bottom}})
        if (bar.right > bar.left && bar.bottom > bar.top) FillRect(dc, &bar, black);
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = Width;
    info.bmiHeader.biHeight = -Height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    SetStretchBltMode(dc, COLORONCOLOR);
    StretchDIBits(dc, x, y, dw, dh, 0, 0, Width, Height, a.pixels.data(), &info, DIB_RGB_COLORS, SRCCOPY);
    EndPaint(w, &ps);
}

inline LRESULT CALLBACK procedure(HWND w, UINT message, WPARAM wp, LPARAM lp) {
    if (message == WM_NCCREATE)
        SetWindowLongPtrW(w, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(reinterpret_cast<const CREATESTRUCTW*>(lp)->lpCreateParams));
    auto* a = reinterpret_cast<GameWindow*>(GetWindowLongPtrW(w, GWLP_USERDATA));
    if (a) switch (message) {
    case WM_PAINT: paint(w, *a); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_SIZE: InvalidateRect(w, nullptr, FALSE); return 0;
    case WM_KILLFOCUS: a->let_go(); return 0;
    case WM_KEYDOWN: case WM_KEYUP: case WM_SYSKEYDOWN: case WM_SYSKEYUP: {
        const bool down = message == WM_KEYDOWN || message == WM_SYSKEYDOWN;
        if (down && wp == VK_ESCAPE) { DestroyWindow(w); return 0; }
        if (a->key(w, wp, down)) return 0;
        break;
    }
    case WM_DESTROY: PostQuitMessage(0); return 0;
    default: break;
    }
    return DefWindowProcW(w, message, wp, lp);
}

inline int window(HINSTANCE instance, int show, GameWindow& a, std::vector<cm::Word> rom) {
    WNDCLASSW c{};
    c.lpfnWndProc = procedure;
    c.hInstance = instance;
    c.lpszClassName = L"CareGame";
    c.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    if (!RegisterClassW(&c)) return 2;
    RECT bounds{0, 0, Width * 3, Height * 3};
    AdjustWindowRect(&bounds, WS_OVERLAPPEDWINDOW, FALSE);
    a.start(std::move(rom));
    HWND w = CreateWindowExW(0, c.lpszClassName, Title, WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, bounds.right - bounds.left,
                             bounds.bottom - bounds.top, nullptr, nullptr, instance, &a);
    if (!w) return 2;
    ShowWindow(w, show);
    for (;;) {
        MSG m{};
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
            if (m.message == WM_QUIT) return static_cast<int>(m.wParam);
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
        a.poll(w);
        if (a.game->take_picture(a.pixels)) InvalidateRect(w, nullptr, FALSE);
        if (const std::string why = a.game->stopped(); !why.empty()) {
            MessageBoxA(w, why.c_str(), "Care Bears stopped", MB_OK | MB_ICONERROR);
            return 3;
        }
        MsgWaitForMultipleObjectsEx(0, nullptr, 4, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
    }
}

// Runs the game without a window until its menu, presses OK there, and says
// whether that worked: 0 when the picture and the mode changed and it sounded.
inline int self_test(std::vector<cm::Word> rom, const std::filesystem::path& report, std::span<const cm::HandWritten> changes) {
    struct Finished {};
    cm::NativeMachine game(rom);
    game.replace(changes);
    cm::Picture picture(game.memory());
    game.chip().record_audio = true;
    std::string failure;
    cm::Word menu = 0;
    game.on_frame = [&] {
        const auto f = game.chip().frames();
        if (f % 30 == 0 && !picture.draw()) { failure = picture.why(); throw Finished{}; }
        if (f == 600) { menu = game.memory()[0x21FE]; game.chip().set_pad(0, {.buttons = 1}); }
        if (f == 610) game.chip().set_pad(0, {});
        if (f == 900) throw Finished{};
    };
    try { game.run(); } catch (const Finished&) {} catch (const std::exception& e) { failure = e.what(); }
    const auto lit = std::count_if(picture.rgb().begin(), picture.rgb().end(), [](auto v) { return v > 64; });
    const auto loud = std::count_if(game.chip().audio.begin(), game.chip().audio.end(), [](auto v) { return v > 500 || v < -500; });
    if (failure.empty() && (menu != 0x1D || game.memory()[0x21FE] == menu)) failure = "OK in the menu did nothing";
    if (failure.empty() && lit < Width * Height) failure = "the picture is dark";
    if (failure.empty() && loud < 1000) failure = "no sound";
    std::ofstream(report) << (failure.empty() ? "ok" : failure) << "\nframes " << game.chip().frames() << "\nmode " << game.memory()[0x21FE] << "\n";
    return failure.empty() ? 0 : 3;
}

// The program: see care_game_windows.cpp for its arguments.
inline int run(HINSTANCE instance, int show, GameWindow& app) {
    int count = 0;
    wchar_t** args = CommandLineToArgvW(GetCommandLineW(), &count);
    if (!args) return 2;
    if (count == 4 && std::wstring_view(args[1]) == L"--self-test") return self_test(load(args[2]), args[3], app.changes());
    std::filesystem::path rom;
    for (int i = 1; i < count; ++i) {
        if (std::wstring_view(args[i]) == L"--two-players") app.two_players = true;
        else rom = args[i];
    }
    LocalFree(args);
    if (rom.empty()) rom = choose();
    if (rom.empty()) return 0;
    auto words = load(rom);
    if (words.empty()) {
        MessageBoxW(nullptr, L"That is not the assembled cartridge (care.bin, 6 or 8 MiB).", Title, MB_OK | MB_ICONERROR);
        return 2;
    }
    return window(instance, show, app, std::move(words));
}
} // namespace care::app
