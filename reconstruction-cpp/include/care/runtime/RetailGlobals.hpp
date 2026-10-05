#pragma once

#include <cstdint>

#include <care/runtime/ClassId.hpp>

namespace care::runtime {

inline constexpr std::uint32_t ResultCategoryMapperWord = 0x295B9;
inline constexpr std::uint32_t AdventureCompletionPersistTransitionWord = 0x29614;
inline constexpr std::uint32_t AdventureAllCompleteCheckWord = 0x295EC;
inline constexpr std::uint16_t SavedCurrentActivityModeGlobal = 0x21FA;
inline constexpr std::uint16_t PersistentSettingsProgressGlobal = 0x21FD;

static_assert(to_underlying(ClassId::SharedFeedbackController) == 0xB99C);

} // namespace care::runtime
