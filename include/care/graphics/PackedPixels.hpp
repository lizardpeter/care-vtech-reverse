#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace care::graphics {

[[nodiscard]] constexpr bool valid_indexed_bpp(std::uint8_t bpp) noexcept {
    return bpp == 2 || bpp == 4 || bpp == 6 || bpp == 8;
}

[[nodiscard]] constexpr std::optional<std::size_t>
packed_tile_bytes(
    std::uint16_t width,
    std::uint16_t height,
    std::uint8_t bpp
) noexcept {
    if (!valid_indexed_bpp(bpp)) {
        return std::nullopt;
    }
    const auto bits = static_cast<std::size_t>(width)
        * static_cast<std::size_t>(height)
        * bpp;
    if ((bits & 7U) != 0) {
        return std::nullopt;
    }
    return bits / 8U;
}

// SPG2xx packed indexed pixels are consumed MSB-first. This bit-oriented
// implementation intentionally handles the retail 6-bpp case across bytes.
[[nodiscard]] inline std::optional<std::vector<std::uint8_t>>
read_packed_indices(
    std::span<const std::uint8_t> bytes,
    std::size_t bit_offset,
    std::size_t count,
    std::uint8_t bpp
) {
    if (!valid_indexed_bpp(bpp)) {
        return std::nullopt;
    }

    const auto total_bits = count * static_cast<std::size_t>(bpp);
    if (bit_offset > bytes.size() * 8U
        || total_bits > bytes.size() * 8U - bit_offset) {
        return std::nullopt;
    }

    std::vector<std::uint8_t> out;
    out.reserve(count);

    auto current_bit = bit_offset;
    for (std::size_t pixel = 0; pixel < count; ++pixel) {
        std::uint8_t value = 0;
        for (std::uint8_t bit = 0; bit < bpp; ++bit) {
            const auto byte_index = current_bit >> 3U;
            const auto bit_in_byte = static_cast<std::uint8_t>(current_bit & 7U);
            const auto source_bit = static_cast<std::uint8_t>(
                (bytes[byte_index] >> (7U - bit_in_byte)) & 1U
            );
            value = static_cast<std::uint8_t>((value << 1U) | source_bit);
            ++current_bit;
        }
        out.push_back(value);
    }

    return out;
}

} // namespace care::graphics
