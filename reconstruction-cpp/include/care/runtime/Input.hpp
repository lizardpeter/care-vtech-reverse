#pragma once

#include <cstdint>

namespace care::runtime {

enum class DirectionMask : std::uint16_t {
    Left  = 0x0001,
    Right = 0x0002,
    Up    = 0x0010,
    Down  = 0x0020,
};

[[nodiscard]] constexpr std::uint16_t to_underlying(DirectionMask value) noexcept {
    return static_cast<std::uint16_t>(value);
}

[[nodiscard]] constexpr bool has_direction(
    std::uint16_t encoded_directions,
    DirectionMask direction
) noexcept {
    return (encoded_directions & to_underlying(direction)) != 0;
}

} // namespace care::runtime
