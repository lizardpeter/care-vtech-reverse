#pragma once

#include <cstdint>

#include <care/rom/WordView.hpp>

namespace care::platform {

inline constexpr std::uint32_t StartupResourceVmWrapperWord = 0x15980;
inline constexpr std::uint32_t StartupResourceVmWord = 0x159B3;
inline constexpr std::uint32_t StartupFirmwareSignatureCheckWord = 0x157CC;
inline constexpr std::uint32_t FarWordReadServiceWord = 0x1A60E;
inline constexpr std::uint32_t GlobalTickReadServiceWord = 0x26E62;
inline constexpr std::uint16_t GlobalTickWord = 0x1F11;
inline constexpr std::uint16_t StartupVmEndWord = 0xFFFF;

enum class StartupVmOpcode : std::uint16_t {
    LoadPalette = 0x0001,
    WritePaletteEntry = 0x0002,
    PaletteTransitionA = 0x0003,
    PaletteTransitionB = 0x0004,
    ConfigurePage2 = 0x0005,
    ConfigurePage1 = 0x0006,
    ResourceObjectList = 0x0007,
    ServiceDelay = 0x0008,
    FarJump = 0x0009,
    Service258EA = 0x000A,
    WaitTicks = 0x000B,
    IoService = 0x000C,
    StoreLocalState = 0x000D,
    FillPalette = 0x000E,
};

enum class StartupVmPageAction : std::uint8_t {
    Configure,
    Disable,
};

[[nodiscard]] constexpr StartupVmPageAction
startup_vm_page_action(std::uint16_t parameter) noexcept {
    return parameter == 0xFFFF
        ? StartupVmPageAction::Disable
        : StartupVmPageAction::Configure;
}

struct StartupVmPaletteWrite final {
    std::uint16_t index{};
    std::uint16_t value{};
};

struct StartupVmFarJump final {
    // Opcode 9 consumes two words and replaces the active script offset and
    // segment. Their exact serialized order is kept raw until independently
    // pinned from the interpreter instruction sequence.
    std::uint16_t word0{};
    std::uint16_t word1{};
};

struct StartupVmTickWait final {
    std::uint16_t duration_ticks{};
};

struct StartupVmPaletteFill final {
    std::uint16_t color_word{};
};

inline constexpr std::uint32_t Page1SetupServiceWord = 0x1A07A;
inline constexpr std::uint32_t Page2SetupServiceWord = 0x1A266;
inline constexpr std::uint32_t FullPaletteLoadServiceWord = 0x1A10F;
inline constexpr std::uint32_t PaletteTransparencyServiceWord = 0x1A388;
inline constexpr std::uint32_t PaletteEntryWriteServiceWord = 0x1A396;
inline constexpr std::uint32_t Page1DisableServiceWord = 0x1A3A4;
inline constexpr std::uint32_t Page2DisableServiceWord = 0x1A3B5;
inline constexpr std::uint32_t PaletteFillServiceWord = 0x1A6B0;

} // namespace care::platform
