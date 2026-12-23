#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace care::audio {

struct RetailSequenceRange final {
    std::uint32_t high_start{};
    std::uint32_t high_end{};

    [[nodiscard]] constexpr std::uint32_t size_bytes() const noexcept {
        return high_end - high_start;
    }
};

// Exact pointer-delimited HIGH-image ranges for the verified 92180-US dump.
// Every stream ends with little-endian 0x2000 exactly at high_end.
inline constexpr std::array<RetailSequenceRange, 27> RetailSequenceRanges{{
    {0x06F230, 0x06F720},
    {0x06F720, 0x06FB1C},
    {0x06FB1C, 0x06FF7E},
    {0x06FF7E, 0x070378},
    {0x070378, 0x070764},
    {0x070764, 0x070D08},
    {0x070D08, 0x070F7E},
    {0x070F7E, 0x072F7C},
    {0x072F7C, 0x07336E},
    {0x07336E, 0x074CBA},
    {0x074CBA, 0x074FB8},
    {0x074FB8, 0x075D14},
    {0x075D14, 0x076156},
    {0x076156, 0x076FA6},
    {0x076FA6, 0x07725A},
    {0x07725A, 0x078248},
    {0x078248, 0x078546},
    {0x078546, 0x0789EE},
    {0x0789EE, 0x07939A},
    {0x07939A, 0x079EE4},
    {0x079EE4, 0x07A6BC},
    {0x07A6BC, 0x07AE7C},
    {0x07AE7C, 0x07B42E},
    {0x07B42E, 0x07B880},
    {0x07B880, 0x07BC86},
    {0x07BC86, 0x07C10C},
    {0x07C10C, 0x07C698},
}};

[[nodiscard]] constexpr bool retail_sequence_ranges_contiguous() noexcept {
    for (std::size_t i = 1; i < RetailSequenceRanges.size(); ++i) {
        if (RetailSequenceRanges[i - 1].high_end != RetailSequenceRanges[i].high_start) {
            return false;
        }
    }
    return true;
}

[[nodiscard]] constexpr std::uint32_t retail_sequence_total_bytes() noexcept {
    return RetailSequenceRanges.back().high_end - RetailSequenceRanges.front().high_start;
}

} // namespace care::audio
