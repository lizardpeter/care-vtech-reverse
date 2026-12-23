// The enhanced game in a window (Windows): the changes of
// enhanced/src/machine/Patches.cpp, WASD as well as the arrows, gamepads, keys
// of the player's choice (care-keys.ini beside the program) and full screen
// (F11 or Alt+Enter). Takes the same arguments as care_game_windows.
#include <care/app/GameWindow.hpp>
#include <care/enhanced/Patches.hpp>

#include <xinput.h>

#include <map>
#include <sstream>

namespace {
using namespace care::app;
constexpr const char* Actions[] = {"Up", "Down", "Left", "Right", "OK", "Back", "Help", "LearningZone", "Green", "Blue", "Yellow", "Red"};
constexpr unsigned ActionCount = std::size(Actions);
// The keys of each action, first and second joystick.
constexpr const char* Defaults[2][ActionCount] = {
    {"Up W", "Down S", "Left A", "Right D", "Enter Space", "Backspace", "H", "Z", "1", "2", "3", "4"},
    {"I", "K", "J", "L", "P", "O", "U", "M", "7", "8", "9", "0"}};

int key_code(const std::string& name) {
    static const std::map<std::string, int> names{
        {"Up", VK_UP}, {"Down", VK_DOWN}, {"Left", VK_LEFT}, {"Right", VK_RIGHT}, {"Enter", VK_RETURN}, {"Space", VK_SPACE},
        {"Backspace", VK_BACK}, {"Tab", VK_TAB}, {"Shift", VK_SHIFT}, {"Ctrl", VK_CONTROL}, {"Insert", VK_INSERT}, {"Delete", VK_DELETE},
        {"Home", VK_HOME}, {"End", VK_END}, {"PageUp", VK_PRIOR}, {"PageDown", VK_NEXT}, {"Comma", VK_OEM_COMMA}, {"Period", VK_OEM_PERIOD},
        {"Num0", VK_NUMPAD0}, {"Num1", VK_NUMPAD1}, {"Num2", VK_NUMPAD2}, {"Num3", VK_NUMPAD3}, {"Num4", VK_NUMPAD4},
        {"Num5", VK_NUMPAD5}, {"Num6", VK_NUMPAD6}, {"Num7", VK_NUMPAD7}, {"Num8", VK_NUMPAD8}, {"Num9", VK_NUMPAD9}};
    if (name.size() == 1 && std::isalnum(static_cast<unsigned char>(name[0]))) return std::toupper(static_cast<unsigned char>(name[0]));
    const auto at = names.find(name);
    return at == names.end() ? 0 : at->second;
}

class Enhanced final : public GameWindow {
public:
    Enhanced() {
        const auto file = beside_program(L"care-keys.ini").string();
        if (GetFileAttributesA(file.c_str()) == INVALID_FILE_ATTRIBUTES) write_defaults(file);
        for (unsigned player = 0; player < 2; ++player)
            for (unsigned action = 0; action < ActionCount; ++action) {
                char keys[256];
                GetPrivateProfileStringA(player ? "Joystick2" : "Joystick1", Actions[action], Defaults[player][action], keys, sizeof keys, file.c_str());
                std::istringstream in(keys);
                for (std::string name; in >> name;)
                    if (const int code = key_code(name)) keys_[code] = {player, action};
            }
        for (const wchar_t* name : {L"xinput1_4.dll", L"xinput1_3.dll", L"xinput9_1_0.dll"})
            if (const HMODULE library = LoadLibraryExW(name, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32)) {
                gamepad_ = reinterpret_cast<decltype(&XInputGetState)>(reinterpret_cast<void*>(GetProcAddress(library, "XInputGetState")));
                break;
            }
    }

    std::span<const cm::HandWritten> changes() const override { return care::enhanced::patches(); }

    bool key(HWND w, WPARAM k, bool down) override {
        if (k == VK_F11 || (k == VK_RETURN && GetKeyState(VK_MENU) < 0)) {
            if (down) full_screen(w);
            return true;
        }
        const auto at = keys_.find(static_cast<int>(k));
        if (at == keys_.end()) return false;
        const std::uint32_t bit = 1u << (at->second.action + 16 * at->second.player);
        if (down) held_keys_[static_cast<int>(k)] = bit;
        else held_keys_.erase(static_cast<int>(k));
        update();
        return true;
    }
    void let_go() override {
        held_keys_.clear();
        update();
    }

    // The first gamepad is the first joystick.
    void poll(HWND w) override {
        const ULONGLONG now = GetTickCount64();
        if (!gamepad_ || now == looked_ || GetForegroundWindow() != w) return;
        looked_ = now;
        std::uint32_t held = 0;
        unsigned player = 0;
        for (DWORD i = 0; i < XUSER_MAX_COUNT && player < 2; ++i) {
            // Asking for one that is not there is slow: look again each second.
            if (now < again_[i]) continue;
            XINPUT_STATE state{};
            if (gamepad_(i, &state) != ERROR_SUCCESS) { again_[i] = now + 1000; continue; }
            held |= actions(state.Gamepad) << 16 * player++;
        }
        if (held != held_pads_) { held_pads_ = held; update(); }
    }

private:
    struct Use { unsigned player, action; };

    static void write_defaults(const std::string& file) {
        std::ofstream out(file);
        out << "; The keys of each button, with spaces between them. Letters, digits, and: Up Down Left Right Enter Space\n"
               "; Backspace Tab Shift Ctrl Insert Delete Home End PageUp PageDown Comma Period Num0..Num9\n";
        for (unsigned player = 0; player < 2; ++player) {
            out << "[Joystick" << player + 1 << "]\n";
            for (unsigned a = 0; a < ActionCount; ++a) out << Actions[a] << '=' << Defaults[player][a] << '\n';
        }
    }

    static std::uint32_t actions(const XINPUT_GAMEPAD& g) {
        constexpr int Far = 16384;
        const auto on = [&](WORD button) { return (g.wButtons & button) != 0; };
        const bool list[ActionCount] = {
            on(XINPUT_GAMEPAD_DPAD_UP) || g.sThumbLY > Far, on(XINPUT_GAMEPAD_DPAD_DOWN) || g.sThumbLY < -Far,
            on(XINPUT_GAMEPAD_DPAD_LEFT) || g.sThumbLX < -Far, on(XINPUT_GAMEPAD_DPAD_RIGHT) || g.sThumbLX > Far,
            on(XINPUT_GAMEPAD_A), on(XINPUT_GAMEPAD_B), on(XINPUT_GAMEPAD_Y), on(XINPUT_GAMEPAD_X),
            on(XINPUT_GAMEPAD_LEFT_SHOULDER), on(XINPUT_GAMEPAD_RIGHT_SHOULDER), g.bLeftTrigger > 100, g.bRightTrigger > 100};
        std::uint32_t bits = 0;
        for (unsigned a = 0; a < ActionCount; ++a) bits |= std::uint32_t{list[a]} << a;
        return bits;
    }

    void update() {
        std::uint32_t held = held_pads_;
        for (const auto& [_, bit] : held_keys_) held |= bit;
        for (unsigned p = 0; p < 2; ++p) {
            const std::uint32_t h = held >> 16 * p;
            pads[p] = {.up = (h & 1) != 0, .down = (h & 2) != 0, .left = (h & 4) != 0, .right = (h & 8) != 0,
                       .colors = static_cast<std::uint8_t>(h >> 8 & 15), .buttons = static_cast<std::uint8_t>(h >> 4 & 15)};
        }
        send();
    }

    void full_screen(HWND w) {
        const LONG_PTR style = GetWindowLongPtrW(w, GWL_STYLE);
        if (style & WS_OVERLAPPEDWINDOW) {
            MONITORINFO monitor{};
            monitor.cbSize = sizeof monitor;
            GetWindowPlacement(w, &before_);
            GetMonitorInfoW(MonitorFromWindow(w, MONITOR_DEFAULTTONEAREST), &monitor);
            const RECT r = monitor.rcMonitor;
            SetWindowLongPtrW(w, GWL_STYLE, style & ~static_cast<LONG_PTR>(WS_OVERLAPPEDWINDOW));
            SetWindowPos(w, HWND_TOP, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        } else {
            SetWindowLongPtrW(w, GWL_STYLE, style | WS_OVERLAPPEDWINDOW);
            SetWindowPlacement(w, &before_);
            SetWindowPos(w, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        }
    }

    std::map<int, Use> keys_;                 // by virtual key
    std::map<int, std::uint32_t> held_keys_;  // the bit of each held one
    std::uint32_t held_pads_{};
    decltype(&XInputGetState) gamepad_{};
    ULONGLONG looked_{}, again_[XUSER_MAX_COUNT]{};
    WINDOWPLACEMENT before_{sizeof(WINDOWPLACEMENT), 0, 0, {}, {}, {}};
};
} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    Enhanced game;
    return run(instance, show, game);
}
