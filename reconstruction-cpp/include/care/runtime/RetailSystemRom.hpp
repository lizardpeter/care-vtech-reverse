#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>

namespace care::runtime::startup {
using Word = std::uint16_t;

// The two-chip cartridge image does not contain the SPG2xx CSB3 system ROM.
// This title-specific compatibility profile supplies only the zero-filled
// CSB3 window and marker words read by this game. It is not an original BIOS
// dump and deliberately does not claim to reproduce the system-ROM firmware.
struct GameCompatibleSystemRom final {
    static constexpr std::uint32_t BaseWord = 0x300000;
    static constexpr std::uint32_t WordCount = 0x100000;
    static constexpr Word Marker = 0x0031;

    [[nodiscard]] static bool install(std::span<Word> memory) noexcept {
        if (memory.size() < BaseWord + WordCount) return false;
        std::fill(memory.begin() + BaseWord,
                  memory.begin() + BaseWord + WordCount, Word{0});
        // 01A68C checks twelve words through 3F:FFDD, so the marker run
        // extends two words beyond the shorter generic dummy profile.
        for (std::uint32_t offset = 0xFFFC0; offset < 0xFFFDE; offset += 2)
            memory[BaseWord + offset + 1] = Marker;
        return true;
    }

    [[nodiscard]] static Word read(std::span<const Word> memory,
                                   std::uint32_t offset) noexcept {
        const auto address = BaseWord + offset;
        return address < memory.size() ? memory[address] : Word{0};
    }

    [[nodiscard]] static Word read_segmented(std::span<const Word> memory,
                                             Word segment,
                                             std::uint16_t offset) noexcept {
        const auto address = (std::uint32_t{segment} << 16) | offset;
        return address < memory.size() ? memory[address] : Word{0};
    }

    [[nodiscard]] static bool compatible(std::span<const Word> memory) noexcept {
        if (memory.size() < BaseWord + WordCount) return false;
        if (read(memory, 0xFFFF0) != 0 || read(memory, 0xFFFF1) != 0 ||
            read(memory, 0xFFFDA) != 0) return false;
        if (read(memory, 0xFFFC1) != Marker || read(memory, 0xFFFC3) != Marker)
            return false;
        for (std::uint32_t offset = 0xFFFC7; offset <= 0xFFFDD; offset += 2)
            if (read(memory, offset) != Marker)
                return false;
        return true;
    }
};
} // namespace care::runtime::startup
