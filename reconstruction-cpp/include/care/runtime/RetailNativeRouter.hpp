#pragma once

#include <care/runtime/RetailDelegateBatch.hpp>
#include <care/runtime/RetailDirectBatch.hpp>
#include <care/audio/RetailEffectScheduler.hpp>
#include <care/runtime/RetailInterruptControl.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <optional>

namespace care::runtime::native {

// Connect exact Ghidra-derived forwarding routines to linked native bodies.
// Missing implementations fail explicitly, rather than pretending to succeed.
struct Router final {
    direct::State& memory;
    void* external_context{};
    delegate::InvokeCallback external_handler{};
    std::size_t native_invocations{};
    std::size_t external_invocations{};
    // Optional original 0x0258EA audio backend. Appended to preserve aggregate
    // initialization of the existing Router{memory,ctx,handler} callers.
    care::audio::retail::State* audio_effects{};
    // Experimental source-backed startup table replay; opt-in until the
    // segmented destination interpretation is confirmed against retail.
    bool native_startup_tables{};
    // Explicitly opt into the non-original, game-compatible CSB3 dummy-ROM profile.
    bool game_compatible_sysrom{};
    startup::InterruptControl interrupts{};
    // Original indirect call frontier, including a partially initialized object.
    std::uint32_t blocked_parent{},blocked_target{};
    // Explicit host clock policy for finite original video waits.
    bool logical_video_waits{};
    // Explicit host gravity assumption; retail setter caller not recovered.
    delegate::Word color_gravity{};
    // Scoped host representation of the four original constructor stack words.
    std::span<const delegate::Word> menu_stack_record{};
    // Passive host observation; never changes original return values or RAM.
    void* audio_observer_context{};
    void (*audio_observer)(void*,std::uint32_t,std::span<const delegate::Word>,std::uint32_t) noexcept{};
    // Explicit host capability: two logical input channels, not UART discovery.
    bool host_second_controller{};
    [[nodiscard]] bool post_menu_input(delegate::Word event,delegate::Word bits=0,unsigned player=0) noexcept;
    [[nodiscard]] bool advance_opening_clock(bool video) noexcept;
    [[nodiscard]] bool invoke_event_handler(std::uint32_t target, delegate::Word handle,
                                             std::span<const delegate::Word> arguments) noexcept;

    [[nodiscard]] bool invoke(delegate::Invocation request) noexcept;
    // Result-bearing original calls are admitted only with an audited
    // by-value ABI. A nullopt is a failed or unsupported call, not zero.
    // No external bool-only callback can manufacture a returned word.
    [[nodiscard]] std::optional<std::uint32_t> invoke_value(
        delegate::Invocation request) noexcept;

    [[nodiscard]] delegate::State callback_state() noexcept;
    [[nodiscard]] delegate::Result run_delegate(
        std::uint32_t original_word, delegate::Args args
    ) noexcept;
private:
    [[nodiscard]] bool invoke_impl(delegate::Invocation request,
                                   std::uint32_t* value) noexcept;
};

} // namespace care::runtime::native
