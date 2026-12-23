// The game in a window (Windows): the native machine of care/machine.
//
//   care_game_windows.exe [care.bin] [--two-players]
//   care_game_windows.exe --self-test care.bin report.txt   (no input needed)
//
// Without a file it takes care.bin beside the program, or asks.
#include <care/app/GameWindow.hpp>

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    care::app::GameWindow game;
    return care::app::run(instance, show, game);
}
