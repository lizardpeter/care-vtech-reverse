#include <care/graphics/RetailGraphicsServices.hpp>

#include <array>
#include <cstdint>
#include <stdexcept>
#include <vector>

using care::graphics::PpuRegister;
using care::graphics::RetailGraphicsMemory;
using care::graphics::RetailPaletteLoadStatus;

namespace {

void require(bool result) {
    if (!result) {
        throw std::runtime_error("Retail graphics service regression");
    }
}

void put_word(std::vector<std::uint8_t>& bytes, std::size_t address, std::uint16_t value) {
    bytes[address * 2U] = static_cast<std::uint8_t>(value);
    bytes[address * 2U + 1U] = static_cast<std::uint8_t>(value >> 8U);
}

} // namespace

int main() {
    using namespace care::graphics;

    // Word fill and startup are executable native calls, not header-only plans.
    RetailGraphicsMemory video{};
    video.scroll_ram.fill(0xABCD);
    video.write(PpuRegister::SpriteControl, 0x0030);
    retail_apply_proven_video_startup(video, 0x003F);
    for (auto v : video.scroll_ram) require(v == 0);
    require(video.read(PpuRegister::Page1Segment) == 0x003F);
    require(video.read(PpuRegister::Page2Segment) == 0x003F);
    require(video.read(PpuRegister::SpriteSegment) == 0x003F);
    require(video.read(PpuRegister::Page1Control) == 0x0002);
    require(video.read(PpuRegister::Page2Control) == 0x0006);
    require(video.read(PpuRegister::SpriteControl) == 0x0001);

    std::array<std::uint16_t, 5> fill{9, 9, 9, 9, 9};
    retail_fill_words(std::span{fill}.subspan(1, 3), 7);
    require((fill == std::array<std::uint16_t, 5>{9, 7, 7, 7, 9}));

    std::vector<std::uint8_t> rom_bytes(0x40000, 0);
    for (std::size_t i = 0; i < 256; ++i) {
        put_word(rom_bytes, 0x100 + i, static_cast<std::uint16_t>(0x2000 + i));
    }
    care::rom::WordView rom{std::span<const std::uint8_t>(rom_bytes)};
    require(retail_load_full_palette(video, rom, 0x100) == RetailPaletteLoadStatus::Loaded);
    require(video.palette_ram[0] == 0x2000);
    require(video.palette_ram[255] == 0x20FF);
    const auto unchanged_palette = video.palette_ram;
    require(retail_load_full_palette(video, rom, 0x2FF80) == RetailPaletteLoadStatus::RomOutOfBounds);
    require(video.palette_ram == unchanged_palette);

    for (std::size_t i = 0; i < 16; ++i) {
        put_word(rom_bytes, 0x230 + i, static_cast<std::uint16_t>(0xA000 + i));
    }
    require(retail_load_palette_bank(video, rom, 0x200, 3) == RetailPaletteLoadStatus::Loaded);
    require(video.palette_ram[0x2F] == 0x202F);
    require(video.palette_ram[0x30] == 0xA000);
    require(video.palette_ram[0x3F] == 0xA00F);
    require(video.palette_ram[0x40] == 0x2040);
    require(retail_load_palette_bank(video, rom, 0x200, 16) == RetailPaletteLoadStatus::BankOutOfRange);

    // Far 16-bit source offsets wrap inside their existing segment.
    for (std::size_t i = 0; i < 16; ++i) {
        put_word(rom_bytes, 0x10000 + i, static_cast<std::uint16_t>(0xB000 + i));
    }
    require(palette_bank_upload(0x1FFF0, 1).source_word == 0x10000);
    require(retail_load_palette_bank(video, rom, 0x1FFF0, 1) == RetailPaletteLoadStatus::Loaded);
    require(video.palette_ram[16] == 0xB000);
    require(video.palette_ram[31] == 0xB00F);

    // Full copies also wrap the offset without carrying into the next bank.
    // A source pointing outside the logical image must fail without mutation.
    for (std::size_t i = 0; i < 240; ++i) {
        put_word(rom_bytes, 0x10000 + i, static_cast<std::uint16_t>(0xC000 + i));
    }
    for (std::size_t i = 0; i < 16; ++i) {
        put_word(rom_bytes, 0x1FFF0 + i, static_cast<std::uint16_t>(0xD000 + i));
    }
    require(retail_load_full_palette(video, rom, 0x1FFF0) == RetailPaletteLoadStatus::Loaded);
    require(video.palette_ram[0] == 0xD000);
    require(video.palette_ram[15] == 0xD00F);
    require(video.palette_ram[16] == 0xC000);
    require(video.palette_ram[255] == 0xC0EF);

    retail_write_palette(video, 4, 0x1234);
    retail_mark_palette_transparent(video, 4);
    require(video.palette_ram[4] == 0x9234);

    video.write(PpuRegister::Page1Control, 0xFFFF);
    video.write(PpuRegister::Page2Control, 0xABCD);
    retail_disable_page1(video);
    retail_disable_page2(video);
    require(video.read(PpuRegister::Page1Control) == 0xFFF7);
    require(video.read(PpuRegister::Page2Control) == (0xABCD & ~0x0008));

    video.write(PpuRegister::Page1Attributes, 0xD42B);
    video.write(PpuRegister::Page2Attributes, 0xA4F2);
    retail_set_page_priority(video, PageId::Page1, 1);
    retail_set_page_priority(video, PageId::Page2, 2);
    require(video.read(PpuRegister::Page1Attributes) == 0xD42B);
    // Page1 initially priority 1 already, so exercise a different value.
    retail_set_page_priority(video, PageId::Page1, 3);
    require(video.read(PpuRegister::Page1Attributes) == 0xF42B);
    require(video.read(PpuRegister::Page2Attributes) == 0xA4F2);
    retail_set_page_priority(video, PageId::Page2, 0);
    require(video.read(PpuRegister::Page2Attributes) == 0x84F2);

    video.write(PpuRegister::VideoIrqEnable, 0xFFFF);
    retail_disable_video_irqs(video);
    require(video.read(PpuRegister::VideoIrqEnable) == 0xFFF8);
    require(video.read(PpuRegister::VideoIrqStatus) == 0x0007);

    retail_apply_post_dma_video_shutdown(video);
    require(video.read(PpuRegister::Page1Control) == 0);
    require(video.read(PpuRegister::Page2Control) == 0);
    require(video.read(PpuRegister::SpriteControl) == 0);
}
