# Public technical references

The project uses public emulator/reverse-engineering work as hardware documentation and cross-checking material. Game-specific findings in `analysis/92180-us` are derived from the cartridge dump.

- **MAME** — V.Smile driver, V.Smile software list, µ'nSP CPU core/disassembler, and SPG2xx video/audio implementation. License varies by source file; see the MAME repository headers. <https://github.com/mamedev/mame>
- **MooglyGuy/unsp** — µ'nSP/SPG2xx/V.Smile reverse-engineering notes, including CPU architecture and peripheral ranges. MIT license. <https://github.com/MooglyGuy/unsp>
- **SamuelWAnderson45/ghidra-unSP** — Ghidra processor module for SunPlus/GeneralPlus µ'nSP. Apache-2.0. <https://github.com/SamuelWAnderson45/ghidra-unSP>
- **RebeccaRGB/unununium** — historical µ'nSP emulator/disassembler used as a behavioral cross-check. GPL-2.0; its source is not vendored here. <https://github.com/RebeccaRGB/unununium>
- **BLiNXthetimesweeperGOD/SPG2xx-sound-engines** — public SunPlus/V.Smile audio-format research, useful for format signatures and sequence semantics. <https://github.com/BLiNXthetimesweeperGOD/SPG2xx-sound-engines>

When external code is adapted in the future, it should be clearly isolated and carry the upstream license/attribution. The current Python scanners are original project code built from observed format/architecture behavior rather than copied external implementations.
