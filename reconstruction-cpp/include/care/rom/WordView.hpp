#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace care::rom {

class WordView final {
public:
    constexpr WordView() noexcept = default;
    explicit constexpr WordView(std::span<const std::uint8_t> bytes) noexcept
        : bytes_{bytes} {}

    [[nodiscard]] constexpr std::size_t word_count() const noexcept {
        return bytes_.size() / 2U;
    }

    [[nodiscard]] constexpr std::optional<std::uint16_t>
    word(std::size_t word_address) const noexcept {
        const auto byte_offset = word_address * 2U;
        if (byte_offset + 2U > bytes_.size()) {
            return std::nullopt;
        }
        return static_cast<std::uint16_t>(
            static_cast<std::uint16_t>(bytes_[byte_offset])
            | (static_cast<std::uint16_t>(bytes_[byte_offset + 1U]) << 8U)
        );
    }

    [[nodiscard]] constexpr std::span<const std::uint8_t> bytes() const noexcept {
        return bytes_;
    }

private:
    std::span<const std::uint8_t> bytes_{};
};

[[nodiscard]] constexpr std::uint32_t
far_word_address(std::uint16_t segment, std::uint16_t offset) noexcept {
    return (static_cast<std::uint32_t>(segment) << 16U) | offset;
}

} // namespace care::rom
