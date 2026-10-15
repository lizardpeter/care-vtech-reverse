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
// for still-unresolved 0x01C578 allocator, 0x00A5A2 hardware stop,
// 0x00A77F hardware status, and the high-resource pointer decoder.
// Physical stop/activity bodies 0x01C710 and 0x01C774 are separately linked.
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

// 0x01C578 is only partially reconstructed. This is the original
// free/idle/lowest-priority channel-selection subpath, not a playback allocator.
struct AllocationChoice final {
    bool ok{};
    Word slot{InvalidVoice};
    bool replace{};
};
[[nodiscard]] AllocationChoice select_slot_01C578(State&,Word priority,
                                                  Word policy) noexcept;
// Separate fully address-routable native operations recovered from the ROM.
[[nodiscard]] Result replace_physical_01C4FD(State&,Word descriptor,
    Word priority,Word slot,Word mute) noexcept;
[[nodiscard]] Result hardware_idle_00A77F(State&,Word channel) noexcept;

// Address-specific Ghidra-derived implementations with explicit host bounds.
[[nodiscard]] bool reset_0258C6(State&) noexcept;
[[nodiscard]] Result active_025B1F(State&, Word voice) noexcept;
[[nodiscard]] Result stop_025B3F(State&, Word voice) noexcept;
[[nodiscard]] Result last_slot_01C709(State&) noexcept;
[[nodiscard]] Result stop_physical_01C710(State&, Word voice) noexcept;
[[nodiscard]] Result active_physical_01C774(State&, Word voice) noexcept;
[[nodiscard]] Result play_0258EA(State&, Word resource, Word options,
                                Word priority, Word flags) noexcept;
[[nodiscard]] Result dispatch(std::uint32_t original_word, State&,
                              std::span<const Word> args) noexcept;
} // namespace care::audio::retail
