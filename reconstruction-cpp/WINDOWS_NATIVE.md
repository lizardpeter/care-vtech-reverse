# Care Bears native Windows diagnostic

This x64 Windows frontend is for the existing direct-entry native menu and Color Champion reconstruction. The cartridge assets are not distributed with it. The other activities remain graphics previews, not complete playable activities. Full original startup and exact hardware timing/audio equivalence remain unfinished.

## Build on Windows

Use MSYS2 UCRT64 with GCC 14 or newer, CMake 3.30 or newer, Ninja and Python. The GitHub Actions workflow installs these dependencies and produces a Windows x64 diagnostic artifact if the build and synthetic tests pass.

```sh
cmake -S reconstruction-cpp -B build/windows -G Ninja -DCARE_DIAGNOSTICS_ONLY=ON -DCARE_WINDOWS_MENU_WINDOW=ON -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build/windows --parallel
ctest --test-dir build/windows --output-on-failure
```

For optional real-cartridge tests, configure with `-DCARE_RETAIL_ROM=C:/path/to/care.bin`. The Windows self-test checks actual offscreen GDI blitting without requiring the original ROM or a sound device. It does not demonstrate gameplay or audible WASAPI playback.

## Run

Use your own verified USA two-chip dump. In the artifact directory (or repository root), assemble it with the existing checksum-verifying Python tool:

```powershell
python build_rom.py "path-to-LOW.bin" "path-to-HIGH.bin" care.bin
```

In the repository, the script is `tools/build_rom.py`. Put the resulting `care.bin` next to `care_menu_windows.exe`, or launch the executable and select the assembled ROM in its file chooser. The executable also accepts a ROM path on the command line. No individual chip is sufficient by itself.

Keyboard: arrow keys move/select, Enter confirms, Backspace returns, Escape quits. Navigate Learning Zone -> difficulty -> Color Champion; Enter starts automatic rounds. IJKL controls the second player when enabled. C enables the player-count capability, S toggles the diagnostic Continue bit, P toggles animation preview, G restarts Color Champion, and M before starting selects manual round-step mode. These diagnostic controls are not original V.Smile controller events. Settings are not persisted.

The frontend uses Win32 keyboard/window events, GDI for a 4:3 nearest-neighbor framebuffer display, and WASAPI shared-mode audio for the reconstructed 48 kHz stereo PCM. No Vulkan, SDL2, external codec or emulation is required by this Windows target. If the audio device cannot open or fails, the window continues with an audio-unavailable title indicator.

## Validation boundary

On Linux, all 14 diagnostic tests passed using the verified cartridge, including the shared host adapter's exhaustive 65,536 RGB555 conversions, bounds checks, and real-ROM six-round Color Champion gameplay and replay. The Windows-specific source has not yet been compiled or executed locally because the Windows compiler/SDK is unavailable. Windows build and GDI self-test are configured in CI; actual ROM-backed gameplay and physical audio output on Windows require separate testing.
