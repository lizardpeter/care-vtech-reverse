#pragma once
// The picture the machine's video registers describe, through the scanline
// renderer the reconstruction already has.
#include <care/graphics/FrameRenderer.hpp>
#include <care/graphics/RetailBoundRenderer.hpp>
#include <care/graphics/Rgb555.hpp>
#include <care/machine/Spg24x.hpp>

#include <algorithm>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace care::machine {

class Picture {
public:
    static constexpr unsigned Width = graphics::SpgLogicalFrameWidth, Height = Spg24x::DisplayLines;

    // `memory` is the machine's; its cartridge part is copied once.
    explicit Picture(std::span<const std::uint16_t> memory) : memory_(memory), bytes_(memory.size() * 2) { copy(0x8000, memory.size()); }

    // Draws into rgb() (3 bytes a pixel). False, with why(), when the registers
    // ask for something the renderer does not do; the last picture stays.
    bool draw() {
        why_.clear();
        const auto binding = graphics::retail::bind_frame(memory_);
        if (binding.error == graphics::retail::BindError::NoEnabledLayer) { std::fill(rgb_.begin(), rgb_.end(), std::uint8_t{0}); return true; }
        if (!binding.ok()) { why_ = "video registers not supported, error " + std::to_string(static_cast<int>(binding.error)); return false; }
        copy(0, 0x8000);
        const auto frame = graphics::retail::render_bound_frame(binding, bytes_);
        if (!frame.ok()) { why_ = "scanline " + std::to_string(frame.failed_scanline) + " did not render"; return false; }
        const int fade = memory_[0x2830] & 0xFF;
        for (std::size_t i = 0; i < Width * Height; ++i) {
            const std::uint16_t p = frame.pixels[i];
            const auto c = p & 0x8000 ? graphics::Rgb8{} : graphics::decode_spg_palette_word(p).rgb;
            const auto dim = [&](std::uint8_t v) { return static_cast<std::uint8_t>(std::max(0, v - fade)); };
            rgb_[3 * i] = dim(c.red);
            rgb_[3 * i + 1] = dim(c.green);
            rgb_[3 * i + 2] = dim(c.blue);
        }
        return true;
    }
    [[nodiscard]] std::span<const std::uint8_t> rgb() const { return rgb_; }
    [[nodiscard]] const std::string& why() const { return why_; }

private:
    void copy(std::size_t from, std::size_t to) {
        for (std::size_t i = from; i < to; ++i) {
            bytes_[2 * i] = static_cast<std::uint8_t>(memory_[i]);
            bytes_[2 * i + 1] = static_cast<std::uint8_t>(memory_[i] >> 8);
        }
    }
    std::span<const std::uint16_t> memory_;
    std::vector<std::uint8_t> bytes_, rgb_ = std::vector<std::uint8_t>(Width * Height * 3);
    std::string why_;
};

} // namespace care::machine
