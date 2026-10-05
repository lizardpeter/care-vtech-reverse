#pragma once

#include <cstdint>

#include <care/runtime/ClassId.hpp>
#include <care/runtime/ModeId.hpp>
#include <care/runtime/PersistentState.hpp>

namespace care::runtime {

inline constexpr std::uint32_t ResultCategoryMapperWord = 0x295B9;
inline constexpr std::uint32_t AdventureCompletionPersistTransitionWord = 0x29614;
inline constexpr std::uint32_t AdventureAllCompleteCheckWord = 0x295EC;
inline constexpr std::uint16_t ResourceModeIndexGlobal = 0x2052;
inline constexpr std::uint16_t SavedCurrentActivityModeGlobal = 0x21FA;
inline constexpr std::uint16_t PersistentSettingsProgressGlobal = 0x21FD;
inline constexpr std::uint16_t CurrentRuntimeModeGlobal = 0x21FE;

struct RetailRuntimeGlobals final {
    ModeId saved_current_activity_mode{ModeId::StartupTransition};
    PersistentState persistent{};
    ModeId current_mode{ModeId::StartupTransition};
    std::uint16_t resource_mode_index{};

    constexpr void select_mode(ModeId mode) noexcept {
        current_mode = mode;
        resource_mode_index = static_cast<std::uint16_t>(mode);
    }

    constexpr void remember_current_activity() noexcept {
        saved_current_activity_mode = current_mode;
    }
};

static_assert(to_underlying(ClassId::SharedFeedbackController) == 0xB99C);

} // namespace care::runtime
