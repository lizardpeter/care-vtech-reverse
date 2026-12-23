#pragma once

#include <cstddef>

namespace care::runtime {

// Verified 92180-US class/object-system census.
inline constexpr std::size_t RetailClassDescriptorCount = 95;
inline constexpr std::size_t RetailDirectObjectCreateCalls = 81;
inline constexpr std::size_t RetailRecoveredConstantCreateCalls = 74;
inline constexpr std::size_t RetailDistinctDirectlyInstantiatedClasses = 36;
inline constexpr std::size_t RetailDistinctClassMethodEntrypoints = 645;
inline constexpr std::size_t RetailPreUnloadReceiverClasses = 79;
inline constexpr std::size_t RetailUpdateTickReceiverClasses = 27;

} // namespace care::runtime
