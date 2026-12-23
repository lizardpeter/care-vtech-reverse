# Care Bears native Windows runtime

## The game: `care_game_windows`

The whole game from the cartridge's reset code, as the original functions in
C++ on a model of the console's hardware (`docs/VERIFICATION.md`, "The whole
game"). It needs `care.bin` (from `tools/build_rom.py`) beside it, as its
argument, or chosen when it asks.

| key | joystick 1 | joystick 2 (`--two-players`) |
|---|---|---|
| move | arrows | I J K L |
| OK | Enter or Space | P |
| quit / back | Backspace | O |
| help | H | |
| Learning Zone | Z | |
| green, blue, yellow, red | 1 2 3 4 | |

Escape closes it. `--self-test care.bin report.txt` runs it without a window.

## The enhanced game: `care_bears_windows`

The same with the fixes of `records/patches.tsv` and more controls:

- WASD as well as the arrows; joystick 2 also has U (help), M (Learning Zone)
  and 7 8 9 0 (colours).
- Any key can be changed in `care-keys.ini`, which it writes beside itself.
- Gamepads (XInput): stick or D-pad, A = OK, B = back, X = Learning Zone,
  Y = help, shoulders and triggers = green, blue, yellow, red. The first is
  joystick 1.
- F11 or Alt+Enter: full screen.

The rest of this file is about the older `care_native_windows`, which routes
events through hand-written code and covers only part of the game.

## The older runtime

The full original-event native runtime is available as the `care_native_windows` CMake target. The older `care_menu_windows` target remains an independent direct-entry diagnostic, not the full startup path. Neither executable packages cartridge data.

## Build on Windows

Use MSYS2 UCRT64 with GCC 14 or newer, CMake 3.30 or newer, Ninja and Python. Build from a complete repository checkout, including the checked-in Ghidra corpus and source-generation tools.

```sh
cmake -S . -B build/windows -G Ninja -DCARE_DIAGNOSTICS_ONLY=OFF -DCARE_WINDOWS_MENU_WINDOW=ON -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build/windows --parallel 2
ctest --test-dir build/windows --output-on-failure
```

For cartridge-backed tests, also configure `-DCARE_RETAIL_ROM=C:/path/to/care.bin`. The new executable has `--self-test` (offscreen GDI pixel and letterbox verification) and `--rom-self-test <assembled ROM>` (actual Win32 messages through original startup, menu selection, held two-player movement, focus release, pause/resume and exit). The shared host-session tests cover all 16 Shape Sorter configurations. The separate menu diagnostic retains its own synthetic and retail self-tests.

The Windows workflow builds both targets, tests them, checks x64 architecture and imports, and packages executables without the cartridge.

## Run

A prebuilt Windows package is available from [successful Windows Actions runs](https://github.com/lizardpeter/care-vtech-reverse/actions/workflows/care-windows-native.yml). Download the `care-native-windows-x64` artifact, extract it, and use `care_native_windows.exe` rather than the direct-entry menu diagnostic. No compiler installation is needed to run the packaged executables.


Assemble your own verified USA two-chip cartridge dump with the existing checksum-verifying tool:

```powershell
python build_rom.py "path-to-LOW.bin" "path-to-HIGH.bin" care.bin
.\care_native_windows.exe care.bin --two-players
```

In the repository the script is `tools/build_rom.py`. Alternatively place the assembled `care.bin` alongside the executable, or select it in the ROM chooser. Omit `--two-players` for the single-controller configuration.

Use arrows and Enter for the first controller; IJKL and P for the second. In Shape Sorter, left/right are held controls. Backspace opens the original Continue/Exit modal, H requests help, Z opens the original zone/difficulty exit modal, and Escape closes the desktop window. Losing focus releases active movement.

The frontend uses Win32 input, GDI nearest-neighbor presentation of the live 320x240 framebuffer and WASAPI shared-mode audio for reconstructed stereo PCM. The core is shared with the X11 frontend; there is no CPU emulator or external game runtime. If audio is unavailable, the window continues without sound.

## Diagnose an actual cartridge run

The native executable writes `care-native.log` beside itself when startup
fails, gameplay stops, or a normal session closes. The directory must be
writable. The log contains the original function frontier, parent address,
mode, native and external dispatch counts, and input/timing counters, not
cartridge bytes.

To run the deterministic original-event integration check without playing
through the menu manually, use PowerShell:

```powershell
$p = Start-Process -FilePath .\care_native_windows.exe -ArgumentList '--rom-self-test','"care.bin"' -Wait -PassThru
$p.ExitCode
Get-Content .\care-native.log
```

A zero exit code means the tested startup, menu, Shape Sorter input, GDI,
PCM, pause and exit path completed. A nonzero exit code preserves the
failed stage in the report. This check does not cover every activity.

## Validation boundary

The shared host runtime was compiled and exercised on Linux, including all 16 Shape Sorter configurations, decoded PCM and actual X11 keyboard/focus events. The Windows x64 workflow passed all 51 configured synthetic and offscreen GDI tests on commit `4d1b91e349dc40192926b16a55723db13ca68ad7` (Actions run 47178101423). Both executables passed the PE x64 architecture and import checks. This was a ROM-free CI run: the cartridge-backed Win32 integration test has not yet been executed. Physical WASAPI output, original controller UART and hardware-cycle timing are not verified. Startup still uses the explicitly identified compatibility ROM and logical clock. Unimplemented activities remain outside this checkpoint.
