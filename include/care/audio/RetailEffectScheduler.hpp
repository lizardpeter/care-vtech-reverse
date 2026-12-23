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

// The original uses µ'nSP word-addressed RAM. External hooks remain
// available for host audio integration. The opt-in native register path
// executes original-address code with no external playback callback.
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
    // Logical word-space/MMIO model, not a synthesizer or a timing model.
    bool native_registers{};
};
struct Result final {
    bool ok{};
    Word value{InvalidVoice};
};

// Shared free/idle/lowest-priority selection subpath of 0x01C578.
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
[[nodiscard]] Result hardware_stop_00A5A2(State&,Word channel) noexcept;

// Source-backed physical sample setup; DS and SPG2xx registers are logical
// words. Return values denote host completion, not audible playback.
[[nodiscard]] Result configure_sample_00A5B6(State&) noexcept;
[[nodiscard]] Result start_sample_00A572(State&,Word channel,Word segment,
                                         Word offset,Word pan,Word volume) noexcept;
[[nodiscard]] Result allocate_physical_01C578(State&,Word descriptor,Word volume,
                                              Word priority,Word policy) noexcept;

// Original connected initialization, shutdown, per-voice gain and
// special-sequence tick. No host callback is needed in native mode.
[[nodiscard]] Result initialize_audio_01C442(State&) noexcept;
[[nodiscard]] Result shutdown_audio_01C496(State&) noexcept;
[[nodiscard]] Result set_voice_volume_01C68A(State&,Word voice,Word volume) noexcept;
[[nodiscard]] Result tick_sequences_025A33(State&) noexcept;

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
