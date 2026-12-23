#pragma once

#include <cstdint>

namespace care::runtime {

enum class AdventureActivity : std::uint8_t {
    Friend,
    Share,
    Tenderheart,
    Bedtime,
    Funshine,
};

class PersistentState final {
public:
    static constexpr std::uint16_t DifficultyMask = 0x0001;
    static constexpr std::uint16_t TwoPlayerMask = 0x0002;
    static constexpr std::uint16_t MusicEnabledMask = 0x0004;
    static constexpr std::uint16_t AdventureCompletionMask = 0x00F8;
    static constexpr std::uint16_t ContinueAvailableMask = 0x0100;

    constexpr PersistentState() noexcept = default;
    explicit constexpr PersistentState(std::uint16_t raw) noexcept : raw_{raw} {}

    [[nodiscard]] constexpr std::uint16_t raw() const noexcept { return raw_; }

    [[nodiscard]] constexpr bool difficult() const noexcept {
        return (raw_ & DifficultyMask) != 0;
    }

    [[nodiscard]] constexpr bool two_player() const noexcept {
        return (raw_ & TwoPlayerMask) != 0;
    }

    [[nodiscard]] constexpr bool music_enabled() const noexcept {
        return (raw_ & MusicEnabledMask) != 0;
    }

    [[nodiscard]] constexpr bool continue_available() const noexcept {
        return (raw_ & ContinueAvailableMask) != 0;
    }

    [[nodiscard]] constexpr bool adventure_complete(AdventureActivity activity) const noexcept {
        return (raw_ & completion_mask(activity)) != 0;
    }

    [[nodiscard]] constexpr bool all_adventure_activities_complete() const noexcept {
        return (raw_ & AdventureCompletionMask) == AdventureCompletionMask;
    }

    constexpr void set_difficult(bool value) noexcept { assign_bit(DifficultyMask, value); }
    constexpr void set_two_player(bool value) noexcept { assign_bit(TwoPlayerMask, value); }
    constexpr void set_music_enabled(bool value) noexcept { assign_bit(MusicEnabledMask, value); }
    constexpr void set_continue_available(bool value) noexcept { assign_bit(ContinueAvailableMask, value); }

    constexpr void set_adventure_complete(AdventureActivity activity, bool value = true) noexcept {
        assign_bit(completion_mask(activity), value);
    }

    // Retail helper 0x29614 accepts a compact completion field where
    // Friend/Share/Tenderheart/Bedtime/Funshine are bits 0..4, then merges
    // that field into persistent bits 3..7 of 0x21FD.
    constexpr void merge_compact_adventure_completion(
        std::uint16_t compact_flags
    ) noexcept {
        const auto persistent_bits = static_cast<std::uint16_t>(
            (compact_flags & 0x001FU) << 3U
        );
        raw_ = static_cast<std::uint16_t>(raw_ | persistent_bits);
    }

    [[nodiscard]] static constexpr std::uint16_t
    persistent_completion_bits_from_compact(std::uint16_t compact_flags) noexcept {
        return static_cast<std::uint16_t>(
            (compact_flags & 0x001FU) << 3U
        );
    }

    [[nodiscard]] static constexpr std::uint16_t completion_mask(AdventureActivity activity) noexcept {
        switch (activity) {
        case AdventureActivity::Friend: return 0x0008;
        case AdventureActivity::Share: return 0x0010;
        case AdventureActivity::Tenderheart: return 0x0020;
        case AdventureActivity::Bedtime: return 0x0040;
        case AdventureActivity::Funshine: return 0x0080;
        }
        return 0;
    }

private:
    constexpr void assign_bit(std::uint16_t mask, bool value) noexcept {
        if (value) {
            raw_ = static_cast<std::uint16_t>(raw_ | mask);
        } else {
            raw_ = static_cast<std::uint16_t>(raw_ & ~mask);
        }
    }

    std::uint16_t raw_{};
};

} // namespace care::runtime
