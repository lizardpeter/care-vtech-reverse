#include <care/graphics/RetailGraphicsServices.hpp>

#include <array>

namespace care::graphics {

void retail_fill_words(
    std::span<std::uint16_t> destination,
    std::uint16_t value
) noexcept {
    for (auto& word : destination) {
        word = value;
    }
}

RetailPaletteLoadStatus retail_load_full_palette(
    RetailGraphicsMemory& state,
    const care::rom::WordView& rom,
    std::uint32_t source_word
) noexcept {
    const auto plan = full_palette_upload(source_word);
    std::array<std::uint16_t, FullPaletteWords> pending{};
    for (std::size_t i = 0; i < pending.size(); ++i) {
        // Keep the original far segment fixed while the 16-bit offset wraps.
        const auto address = (plan.source_word & 0xFFFF0000U)
            | ((plan.source_word + static_cast<std::uint32_t>(i)) & 0xFFFFU);
        const auto word = rom.word(address);
        if (!word) {
            return RetailPaletteLoadStatus::RomOutOfBounds;
        }
        pending[i] = *word;
    }
    state.palette_ram = pending;
    return RetailPaletteLoadStatus::Loaded;
}

RetailPaletteLoadStatus retail_load_palette_bank(
    RetailGraphicsMemory& state,
    const care::rom::WordView& rom,
    std::uint32_t source_word,
    std::uint8_t bank
) noexcept {
    if (bank >= FullPaletteWords / PaletteBankWords) {
        return RetailPaletteLoadStatus::BankOutOfRange;
    }

    const auto plan = palette_bank_upload(source_word, bank);
    std::array<std::uint16_t, PaletteBankWords> pending{};
    for (std::size_t i = 0; i < pending.size(); ++i) {
        // Segmented µ'nSP palette addressing preserves the far segment when
        // the low 16-bit word offset wraps.
        const auto address = (plan.source_word & 0xFFFF0000U)
            | ((plan.source_word + static_cast<std::uint32_t>(i)) & 0xFFFFU);
        const auto word = rom.word(address);
        if (!word) {
            return RetailPaletteLoadStatus::RomOutOfBounds;
        }
        pending[i] = *word;
    }

    const std::size_t destination = plan.destination_word - PaletteRamStart;
    for (std::size_t i = 0; i < pending.size(); ++i) {
        state.palette_ram[destination + i] = pending[i];
    }
    return RetailPaletteLoadStatus::Loaded;
}

void retail_mark_palette_transparent(
    RetailGraphicsMemory& state, std::uint8_t index
) noexcept {
    mark_palette_entry_transparent(state.palette_ram, index);
}

void retail_write_palette(
    RetailGraphicsMemory& state,
    std::uint8_t index,
    std::uint16_t value
) noexcept {
    palette_write_entry(state.palette_ram, index, value);
}

void retail_disable_page1(RetailGraphicsMemory& state) noexcept {
    state.write(
        PpuRegister::Page1Control,
        disable_page(state.read(PpuRegister::Page1Control))
    );
}

void retail_disable_page2(RetailGraphicsMemory& state) noexcept {
    state.write(
        PpuRegister::Page2Control,
        disable_page(state.read(PpuRegister::Page2Control))
    );
}

void retail_set_page_priority(
    RetailGraphicsMemory& state,
    PageId page,
    std::uint8_t priority
) noexcept {
    const auto reg = page == PageId::Page1
        ? PpuRegister::Page1Attributes
        : PpuRegister::Page2Attributes;
    state.write(reg, with_page_priority(state.read(reg), priority));
}

void retail_disable_video_irqs(RetailGraphicsMemory& state) noexcept {
    const auto result = disable_and_ack_video_irqs(
        state.read(PpuRegister::VideoIrqEnable)
    );
    state.write(PpuRegister::VideoIrqEnable, result.irq_enable);
    state.write(PpuRegister::VideoIrqStatus, result.status_ack);
}

void retail_apply_proven_video_startup(
    RetailGraphicsMemory& state,
    std::uint16_t graphics_segment
) noexcept {
    retail_fill_words(state.scroll_ram, clear_scroll_ram().value);
    const auto segments = shared_graphics_segments(graphics_segment);
    state.write(PpuRegister::Page1Segment, segments.page1_segment);
    state.write(PpuRegister::Page2Segment, segments.page2_segment);
    state.write(PpuRegister::SpriteSegment, segments.sprite_segment);
    state.write(PpuRegister::Page1Control, initial_page_control(PageId::Page1));
    state.write(PpuRegister::Page2Control, initial_page_control(PageId::Page2));
    // 0x1A145 writes 0x0001, discarding any prior sprite-control bits.
    state.write(PpuRegister::SpriteControl, SpriteEnableMask);
}

void retail_apply_post_dma_video_shutdown(RetailGraphicsMemory& state) noexcept {
    const auto result = video_shutdown_state();
    state.write(PpuRegister::SpriteControl, result.sprite_control);
    state.write(PpuRegister::Page1Control, result.page1_control);
    state.write(PpuRegister::Page2Control, result.page2_control);
}

} // namespace care::graphics
