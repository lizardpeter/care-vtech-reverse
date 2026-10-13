#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include <care/graphics/GraphicsHardware.hpp>
#include <care/graphics/GraphicsLifecycle.hpp>
#include <care/rom/WordView.hpp>

namespace care::graphics {

// Executable, linked reimplementations of ROM-proven graphics operations.
// This is a bounded reconstruction of the named writes, not a full SPG2xx
// emulator, and it does not assume that all writes of 0x1A145 are recovered.
struct RetailGraphicsMemory final {
    std::array<std::uint16_t, 0x100> video_registers{}; // 0x2800..0x28FF
    std::array<std::uint16_t, ScrollRamWords> scroll_ram{}; // 0x2900..0x29FF
    std::array<std::uint16_t, FullPaletteWords> palette_ram{}; // 0x2B00..0x2BFF

    [[nodiscard]] std::uint16_t read(PpuRegister reg) const noexcept {
        return video_registers[static_cast<std::uint16_t>(reg) - 0x2800U];
    }

    void write(PpuRegister reg, std::uint16_t value) noexcept {
        video_registers[static_cast<std::uint16_t>(reg) - 0x2800U] = value;
    }
};

enum class RetailPaletteLoadStatus : std::uint8_t {
    Loaded,
    RomOutOfBounds,
    BankOutOfRange,
};

// Word-addressed 0x1A107 fill operation. The caller provides the destination
// window so the native implementation does not invent µ'nSP RAM mappings.
void retail_fill_words(std::span<std::uint16_t> destination, std::uint16_t value) noexcept;

// Exact 256-word 0x1A10F and 16-word 0x1A127 palette transfers. Reads are
// validated before committing, preventing partially applied invalid ROM data.
[[nodiscard]] RetailPaletteLoadStatus retail_load_full_palette(
    RetailGraphicsMemory& state,
    const care::rom::WordView& rom,
    std::uint32_t source_word
) noexcept;

[[nodiscard]] RetailPaletteLoadStatus retail_load_palette_bank(
    RetailGraphicsMemory& state,
    const care::rom::WordView& rom,
    std::uint32_t source_word,
    std::uint8_t bank
) noexcept;

// ROM 0x1A388, 0x1A396, 0x1A3A4, 0x1A3B5, 0x1A3D0/0x1A3DF, and 0x25C9F.
void retail_mark_palette_transparent(RetailGraphicsMemory& state, std::uint8_t index) noexcept;
void retail_write_palette(RetailGraphicsMemory& state, std::uint8_t index, std::uint16_t value) noexcept;
void retail_disable_page1(RetailGraphicsMemory& state) noexcept;
void retail_disable_page2(RetailGraphicsMemory& state) noexcept;

// The ROM's adjacent 0x1A3D0/0x1A3DF helpers replace attribute priority bits
// 12-13 on Page 2/Page 1 while retaining every other attribute bit.
void retail_set_page_priority(
    RetailGraphicsMemory& state,
    PageId page,
    std::uint8_t priority
) noexcept;
void retail_disable_video_irqs(RetailGraphicsMemory& state) noexcept;

// Composition of confirmed 0x1A145 startup effects: clear scroll RAM, set
// shared graphics segments, base page controls, and enable sprites. Does not
// claim to include unresolved bank/tile/sprite data selection.
void retail_apply_proven_video_startup(
    RetailGraphicsMemory& state,
    std::uint16_t graphics_segment
) noexcept;

// 0x286D5 post-DMA shutdown register result; does not model the DMA wait.
void retail_apply_post_dma_video_shutdown(RetailGraphicsMemory& state) noexcept;

} // namespace care::graphics
