#pragma once
#include <cstdint>
#include <span>
namespace care::platform {
using Word = std::uint16_t;
struct SegmentedWordAddress {Word segment{},offset{};};
// Function suffixes denote original µ'nSP word addresses, not file offsets.
[[nodiscard]] bool copy_forward_0174ab(std::span<Word> ram,Word dst,Word src,Word count) noexcept;
[[nodiscard]] bool copy_backward_0174b9(std::span<Word> ram,Word dst_last,Word src_last,Word count) noexcept;
[[nodiscard]] bool copy_far_source_0174c7(std::span<Word> ram,Word dst,SegmentedWordAddress src,Word count) noexcept;
[[nodiscard]] bool copy_startup_0174fe(std::span<Word> ram) noexcept;
[[nodiscard]] bool fill_words_01750b(std::span<Word> ram,Word dst,Word value,Word count) noexcept;
void add_far_offset_017518(SegmentedWordAddress& dst,Word low) noexcept;
void add_far_017526(SegmentedWordAddress& dst,Word high,Word low) noexcept;
[[nodiscard]] bool fill_words_01a107(std::span<Word> ram,Word dst,Word value,Word count) noexcept;
[[nodiscard]] bool fill_words_00b40c(std::span<Word> ram,Word dst,Word value,Word count) noexcept;
[[nodiscard]] bool copy_far_to_near_025d29(std::span<Word> ram,SegmentedWordAddress src,Word dst,Word count) noexcept;
[[nodiscard]] bool copy_near_to_far_025d3b(std::span<Word> ram,Word src,SegmentedWordAddress dst,Word count) noexcept;
}
