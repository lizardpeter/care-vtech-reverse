#pragma once
// Near (bank 0) memory exactly as the cartridge code sees it through a
// 16-bit pointer: addresses wrap at 0x10000 (pointer arithmetic is 16-bit),
// reads see RAM, the SPG24x registers and the cartridge, and writes above RAM
// are ignored, as the cartridge ignores them. Reconstructions that follow a
// pointer argument use this, so they behave like the original for every
// pointer value, not only for sensible ones.
#include <cstddef>
#include <cstdint>
#include <span>

namespace care::runtime {

class NearMemory {
public:
    using Word = std::uint16_t;
    static constexpr std::size_t RamWords = 0x8000; // RAM plus the register window

    // `memory` is the whole word space (RAM, registers, then the cartridge),
    // as NativeHostSession provides it.
    explicit NearMemory(std::span<Word> memory) noexcept : memory_(memory) {}

    [[nodiscard]] bool valid() const noexcept { return memory_.size() >= 0x10000; }
    // 0x3D2F is the SPG24x data-segment register: it reads back six bits.
    static constexpr Word DataSegmentRegister = 0x3D2F;
    [[nodiscard]] Word read(Word address) const noexcept {
        return address == DataSegmentRegister ? static_cast<Word>(memory_[address] & 0x3F) : memory_[address];
    }
    // A DS-relative read: 22-bit address (DS in bits 21..16).
    [[nodiscard]] Word read_far(std::uint32_t address) const noexcept {
        address &= 0x3FFFFF;
        return address < memory_.size() ? memory_[address] : Word{0};
    }
    void write(Word address, Word value) noexcept {
        if (address < RamWords) memory_[address] = value;
    }
    // A DS-relative write: only bank 0 below 0x8000 is writable.
    void write_far(std::uint32_t address, Word value) noexcept {
        address &= 0x3FFFFF;
        if (address < RamWords) memory_[address] = value;
    }

private:
    std::span<Word> memory_;
};

} // namespace care::runtime
