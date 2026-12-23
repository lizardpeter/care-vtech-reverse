#pragma once

#include <cstdint>

#include <care/runtime/EventId.hpp>

namespace care::runtime {

struct ActivationState final {
    std::uint16_t active_word{};

    [[nodiscard]] constexpr bool active() const noexcept {
        return active_word != 0;
    }

    constexpr void activate() noexcept {
        active_word = 1;
    }

    constexpr void deactivate() noexcept {
        active_word = 0;
    }

    constexpr void apply(EventId event) noexcept {
        if (event == EventId::Activate) {
            activate();
        } else if (event == EventId::Deactivate) {
            deactivate();
        }
    }
};

} // namespace care::runtime
