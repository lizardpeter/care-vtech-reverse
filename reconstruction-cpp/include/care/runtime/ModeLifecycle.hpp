#pragma once

#include <array>

#include <care/runtime/EventId.hpp>

namespace care::runtime {

// Proven retail mode-transition lifecycle.
//
// RequestModeTransition is delivered to root class BB62. The root then drives
// release/teardown, selects and loads the new mode/resources/object set, and
// finally enters the new mode.
//
// The non-event work between ModeObjectsUnloaded and ModeResourcesLoaded is
// intentionally not represented as a synthetic event.
inline constexpr std::array<EventId, 5> ModeTransitionLifecycleEvents{
    EventId::RequestModeTransition,
    EventId::PreUnloadRelease,
    EventId::ModeObjectsUnloaded,
    EventId::ModeResourcesLoaded,
    EventId::ModeEnter,
};

} // namespace care::runtime
