#pragma once

#include <array>
#include <cstdint>
#include <optional>

#include <care/runtime/ClassId.hpp>
#include <care/runtime/EventId.hpp>
#include <care/runtime/ModeId.hpp>
#include <care/runtime/ModeTransition.hpp>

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

enum class RootTransitionPhase : std::uint8_t {
    Idle,
    ReleaseRequested,
    OldObjectsDestroyed,
    LoadingNewMode,
    ResourcesReady,
    Entered,
};

struct RootRuntimeState final {
    RootTransitionPhase phase{RootTransitionPhase::Idle};
    std::optional<ModeTransitionRequest> pending_transition{};
    std::optional<ModeId> current_mode{};

    [[nodiscard]] constexpr bool transition_pending() const noexcept {
        return pending_transition.has_value();
    }

    // Proven BB62 0x2003 contract: retain the requested target/control and
    // begin the old-mode release path.
    constexpr void request_transition(ModeTransitionRequest request) noexcept {
        pending_transition = request;
        phase = RootTransitionPhase::ReleaseRequested;
    }

    // 0x0102 is delivered only after 0x0101 and bulk teardown 0x212BB.
    constexpr void mode_objects_unloaded() noexcept {
        if (phase == RootTransitionPhase::ReleaseRequested) {
            phase = RootTransitionPhase::OldObjectsDestroyed;
        }
    }

    // The intervening resource/object load is ordinary work, not a synthetic
    // retail event. This marks the point at which the new mode has been chosen.
    constexpr void begin_loading_pending_mode() noexcept {
        if (phase == RootTransitionPhase::OldObjectsDestroyed
            && pending_transition.has_value()) {
            phase = RootTransitionPhase::LoadingNewMode;
        }
    }

    // Root-only 0x0100 arrives after graphics/resources and the new object set
    // have been created; its handler then broadcasts 0x201A.
    constexpr void mode_resources_loaded() noexcept {
        if (phase == RootTransitionPhase::LoadingNewMode) {
            phase = RootTransitionPhase::ResourcesReady;
        }
    }

    constexpr void mode_enter_broadcast_complete() noexcept {
        if (phase != RootTransitionPhase::ResourcesReady
            || !pending_transition.has_value()) {
            return;
        }
        current_mode = pending_transition->target;
        pending_transition.reset();
        phase = RootTransitionPhase::Entered;
    }

    constexpr void settle() noexcept {
        if (phase == RootTransitionPhase::Entered) {
            phase = RootTransitionPhase::Idle;
        }
    }
};

[[nodiscard]] constexpr bool
root_transition_sequence_valid(const RootRuntimeState& state) noexcept {
    switch (state.phase) {
    case RootTransitionPhase::Idle:
        return !state.transition_pending();
    case RootTransitionPhase::ReleaseRequested:
    case RootTransitionPhase::OldObjectsDestroyed:
    case RootTransitionPhase::LoadingNewMode:
    case RootTransitionPhase::ResourcesReady:
        return state.transition_pending();
    case RootTransitionPhase::Entered:
        return !state.transition_pending() && state.current_mode.has_value();
    }
    return false;
}

static_assert(to_underlying(ClassId::RootRuntime) == 0xBB62);

} // namespace care::runtime
