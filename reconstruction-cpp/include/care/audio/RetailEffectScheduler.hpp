#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace care::audio::retail {
using Word = std::uint16_t;
inline constexpr Word InvalidVoice = 0xFFFF;
inline constexpr std::size_t VoiceSlotCount = 4;

// The original uses µ'nSP word-addressed RAM. Hooks represent operations
// whose original bodies are not linked yet: 0x01C578, 0x01C710,
// 0x01C774, and the high-resource pointer decoder.
struct Resource final {
    Word sample{};
    Word metadata_address{};
};
struct Backend final {
    void* user{};
    Word (*play)(void*, Word sample, Word options, std::int16_t priority, Word policy) noexcept{};
    bool (*stop)(void*, Word voice) noexcept{};
    std::optional<bool> (*active)(void*, Word voice) noexcept{};
    std::optional<Resource> (*resource)(void*, Word pointer) noexcept{};
};
struct State final {
    std::span<Word> ram{};
    Backend backend{};
};
struct Result final {
    bool ok{};
    Word value{InvalidVoice};
};

// Address-specific Ghidra-derived implementations with explicit host bounds.
[[nodiscard]] bool reset_0258C6(State&) noexcept;
[[nodiscard]] Result active_025B1F(State&, Word voice) noexcept;
[[nodiscard]] Result stop_025B3F(State&, Word voice) noexcept;
[[nodiscard]] Result last_slot_01C709(State&) noexcept;
[[nodiscard]] Result play_0258EA(State&, Word resource, Word options,
                                Word priority, Word flags) noexcept;
[[nodiscard]] Result dispatch(std::uint32_t original_word, State&,
                              std::span<const Word> args) noexcept;
} // namespace care::audio::retail
