#pragma once

#include <array>
#include <cstdint>

#include <care/runtime/ClassId.hpp>
#include <care/runtime/EventId.hpp>

namespace care::runtime {

inline constexpr std::uint32_t LateBootstrapWord = 0x2B9A5;
inline constexpr std::uint32_t StartupRoutineWord = 0x2405D;
inline constexpr std::uint32_t RuntimeEntryWord = 0x240CA;

inline constexpr std::uint16_t RootRuntimeInstanceWords = 10;
inline constexpr std::uint32_t RootRuntimeConstructorWord = 0x24D27;
inline constexpr std::uint32_t RootRuntimeDestructorWord = 0x24D54;

struct ProvenHandlerTarget final {
    EventId event{};
    std::uint32_t target_word{};
};

inline constexpr std::array<ProvenHandlerTarget, 4> RootRuntimeHandlers{{
    {EventId::RequestModeTransition, 0x24D59},
    {EventId::ModeObjectsUnloaded, 0x24DC9},
    {EventId::UpdateTick, 0x24DE6},
    {EventId::ModeResourcesLoaded, 0x25005},
}};

[[nodiscard]] constexpr std::uint32_t
root_runtime_handler(EventId event) noexcept {
    for (const auto& handler : RootRuntimeHandlers) {
        if (handler.event == event) {
            return handler.target_word;
        }
    }
    return 0;
}

static_assert(to_underlying(ClassId::RootRuntime) == 0xBB62);

} // namespace care::runtime
