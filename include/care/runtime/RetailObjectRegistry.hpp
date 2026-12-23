#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
namespace care::runtime {
// ROM 0x20F58/0x2103D/0x2109D/0x212AC/0x212BB:
// five-word records at 0x1D11 + 5*index:
// [descriptor pointer, flags, key low, key high, heap handle].
// Original key-generation ABI and cursor side effects require further proof.
class RetailObjectRegistry final {
public:
    using Word=std::uint16_t;
    static constexpr std::size_t MaxRecords=100;
    static constexpr Word InvalidIndex=0xffff;
    static constexpr std::size_t WordsPerRecord=5;
    struct Record final {
        Word descriptor_word{},flags{},key_low{},key_high{},handle{};
        [[nodiscard]] constexpr std::uint32_t key() const noexcept {
            return (static_cast<std::uint32_t>(key_high)<<16)|key_low;
        }
        [[nodiscard]] constexpr std::array<Word,5> words() const noexcept {
            return {descriptor_word,flags,key_low,key_high,handle};
        }
    };
    [[nodiscard]] bool insert(Record) noexcept;
    [[nodiscard]] Word find_index(std::uint32_t) const noexcept;
    [[nodiscard]] const Record* lookup(std::uint32_t) const noexcept;
    [[nodiscard]] const Record* lookup_handle(Word) const noexcept;
    [[nodiscard]] bool remove_key(std::uint32_t) noexcept;
    [[nodiscard]] bool remove_handle(Word) noexcept;
    [[nodiscard]] bool select_index(std::size_t) noexcept;
    [[nodiscard]] const Record* selected() const noexcept;
    [[nodiscard]] std::optional<Word> selected_handle() const noexcept;
    [[nodiscard]] std::optional<std::uint32_t> selected_key() const noexcept;
    [[nodiscard]] bool valid() const noexcept;
    [[nodiscard]] std::size_t size() const noexcept {return size_;}
    [[nodiscard]] bool empty() const noexcept {return size_==0;}
    [[nodiscard]] const Record* at(std::size_t i) const noexcept {
        return i<size_?&records_[i]:nullptr;
    }
    [[nodiscard]] std::span<const Record> records() const noexcept {
        return {records_.data(),size_};
    }
    [[nodiscard]] std::optional<std::array<Word,5>> raw_record(std::size_t i) const noexcept {
        if(const auto* r=at(i))return r->words();
        return std::nullopt;
    }
    void clear() noexcept;
private:
    std::array<Record,MaxRecords> records_{};
    std::size_t size_{};
    std::optional<std::size_t> cursor_{};
    [[nodiscard]] bool erase_index(std::size_t) noexcept;
};
// Address-specific linked functions, backed by the checked registry.
// This does not imply proof of the cartridge's register/ownership ABI.
[[nodiscard]] bool retail_020F58_insert(RetailObjectRegistry&,RetailObjectRegistry::Record) noexcept;
[[nodiscard]] RetailObjectRegistry::Word retail_02103D_find(const RetailObjectRegistry&,std::uint32_t) noexcept;
[[nodiscard]] bool retail_02109D_remove(RetailObjectRegistry&,std::uint32_t) noexcept;
[[nodiscard]] std::optional<std::uint16_t> retail_0212AC_selected_handle(const RetailObjectRegistry&) noexcept;
[[nodiscard]] std::optional<std::uint32_t> retail_0212BB_selected_key(const RetailObjectRegistry&) noexcept;
} // namespace care::runtime
