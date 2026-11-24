#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <span>

namespace care::runtime {
// 16-bit ROM word addresses and actual engine record/handle layout.
// Reconstructed from LOW ROM and Ghidra 0x23D42-0x24001, 0x2BAE4.
class RetailObjectHeap final {
public:
    using Word = std::uint16_t;
    static constexpr Word BitmapBegin=0x1413, BitmapWords=16;
    static constexpr Word HeapBegin=0x1423, HeapEnd=0x1A23;
    static constexpr Word LockedFlag=0x8000, PendingReleaseFlag=0x4000, HandleMask=0x3fff;
    struct Allocation {
        Word handle{}, header{}, payload{}, requested_words{};
        friend bool operator==(const Allocation&, const Allocation&) = default;
    };
    enum class ReleaseResult {Missing, Deferred, Released};
    RetailObjectHeap() noexcept { reset(); }
    // Attach to an existing, initialized logical RAM heap without clearing it.
    // The caller owns the backing span and must keep it alive and fixed.
    // Attached copies share the external storage; owned copies remain independent.
    [[nodiscard]] bool bind_existing(std::span<Word> logical_ram) noexcept;
    [[nodiscard]] bool shared_memory() const noexcept {return !external_.empty();}
    [[nodiscard]] std::optional<std::span<Word>> locked_words(Word handle,Word words) noexcept;
    void reset() noexcept; // 0x23D42
    [[nodiscard]] Word reserve_handle() noexcept; // 0x23D5C
    [[nodiscard]] bool release_handle(Word handle) noexcept; // 0x23D9A
    [[nodiscard]] std::optional<Allocation> allocate(Word words) noexcept; // 0x23DC4
    [[nodiscard]] std::optional<Word> lock(Word handle) noexcept; // 0x23E46
    [[nodiscard]] std::optional<Word> locked_payload(Word handle) const noexcept; // 0x23E9B
    [[nodiscard]] ReleaseResult unlock(Word handle) noexcept; // 0x23E69
    [[nodiscard]] ReleaseResult erase(Word handle) noexcept; // 0x23EC3
    [[nodiscard]] bool locked_between(Word first, Word last) const noexcept; // 0x23F69
    [[nodiscard]] std::pair<Word,Word> next_two_free(Word from) const noexcept; // 0x23F88
    [[nodiscard]] Word free_word_count() const noexcept; // 0x23FBF
    [[nodiscard]] Word free_block_count() const noexcept; // 0x23FE6
    [[nodiscard]] Word largest_free_block() const noexcept; // 0x24001
    [[nodiscard]] bool compact_free() noexcept; // 0x23EF3
    [[nodiscard]] std::optional<Word> read_word(Word address) const noexcept;
    [[nodiscard]] bool write_payload(Word handle, Word offset, Word value) noexcept;
    [[nodiscard]] bool valid_chain() const noexcept;
    [[nodiscard]] static constexpr Word shift_right_02bae4(Word x, Word n) noexcept {
        return n > 16 ? 0 : static_cast<Word>(x >> n);
    }
private:
    std::array<Word,HeapEnd-BitmapBegin> ram_{};
    std::span<Word> external_{};
    [[nodiscard]] std::span<Word> storage() noexcept {
        return external_.empty()?std::span<Word>(ram_):external_;
    }
    [[nodiscard]] Word& at(Word address) noexcept {return storage()[address-BitmapBegin];}
    [[nodiscard]] Word at(Word address) const noexcept {
        return external_.empty()?ram_[address-BitmapBegin]:external_[address-BitmapBegin];
    }
    [[nodiscard]] Word find_header(Word handle) const noexcept;
    [[nodiscard]] Word available(Word header) const noexcept;
    void reclaim(Word header, Word handle) noexcept;
};
} // namespace care::runtime
