#pragma once

#include <cstdint>

#include <care/graphics/Spg2xxPpu.hpp>

namespace care::graphics {

enum class PageId : std::uint8_t {
    Page1,
    Page2,
};

struct WordTransfer final {
    std::uint32_t source_word{};
    std::uint16_t destination_word{};
    std::uint16_t count_words{};
};

struct WordFill final {
    std::uint16_t value{};
    std::uint16_t destination_word{};
    std::uint16_t count_words{};
};

// Retail 0x01A10F: copy one complete 256-word palette to 0x2B00.
[[nodiscard]] constexpr WordTransfer
full_palette_upload(std::uint32_t source_word) noexcept {
    return {
        .source_word = source_word,
        .destination_word = PaletteRamStart,
        .count_words = FullPaletteWords,
    };
}

// Retail 0x01A127: source and destination both advance by 16 words per bank.
[[nodiscard]] constexpr WordTransfer
palette_bank_upload(std::uint32_t source_word, std::uint8_t bank) noexcept {
    const auto bank_offset = static_cast<std::uint32_t>(bank) * PaletteBankWords;
    return {
        // The retail descriptor carries a 16-bit offset plus a separate\n        // segment. Bank stepping wraps the offset without carrying into DS.\n        .source_word = (source_word & 0xFFFF0000U)\n            | ((source_word + bank_offset) & 0xFFFFU),
        .destination_word = static_cast<std::uint16_t>(PaletteRamStart + bank_offset),
        .count_words = PaletteBankWords,
    };
}

// Retail 0x01A145 -> 0x01A107 clears the complete scroll-RAM window.
[[nodiscard]] constexpr WordFill clear_scroll_ram() noexcept {
    return {
        .value = 0,
        .destination_word = ScrollRamStart,
        .count_words = ScrollRamWords,
    };
}

[[nodiscard]] constexpr std::uint16_t
initial_page_control(PageId page) noexcept {
    return page == PageId::Page1 ? 0x0002 : 0x0006;
}

[[nodiscard]] constexpr std::uint16_t
enable_page(std::uint16_t control) noexcept {
    return static_cast<std::uint16_t>(control | PageEnableMask);
}

[[nodiscard]] constexpr std::uint16_t
disable_page(std::uint16_t control) noexcept {
    return static_cast<std::uint16_t>(
        control & static_cast<std::uint16_t>(~PageEnableMask)
    );
}

struct VideoShutdownState final {
    std::uint16_t sprite_control{};
    std::uint16_t page1_control{};
    std::uint16_t page2_control{};
};

// Retail 0x0286D5 reaches this state after waiting for sprite DMA to clear.
[[nodiscard]] constexpr VideoShutdownState video_shutdown_state() noexcept {
    return {};
}

} // namespace care::graphics
