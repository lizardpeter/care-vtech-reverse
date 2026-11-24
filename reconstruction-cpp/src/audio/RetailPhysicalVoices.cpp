#include <care/audio/RetailEffectScheduler.hpp>
#include <care/runtime/RetailLinkedPrimitives.hpp>

namespace care::audio::retail {
namespace {
[[nodiscard]] bool physical_room(const State& s) noexcept {
    return s.ram.size() > 0x218C;
}

// Normalized from the two equivalent CARRY2 branch predicates in the
// Ghidra bodies of 0x01C710 and 0x01C774 (16-bit µ'nSP arithmetic).
[[nodiscard]] bool supported_descriptor(Word address) noexcept {
    return (address >= 0x4000 && address < 0x8000) || address >= 0xC000;
}

[[nodiscard]] bool stop_channel(State& s,Word channel) noexcept {
    if(s.native_registers)return hardware_stop_00A5A2(s,channel).ok;
    return s.backend.stop&&s.backend.stop(s.backend.user,channel);
}
[[nodiscard]] std::optional<bool> channel_active(State& s,Word channel) noexcept {
    if(s.native_registers){
        const auto idle=hardware_idle_00A77F(s,channel);
        if(!idle.ok)return std::nullopt;
        return idle.value==0;
    }
    if(!s.backend.active)return std::nullopt;
    return s.backend.active(s.backend.user,channel);
}

[[nodiscard]] bool release(State& s, std::size_t slot) noexcept {
    care::runtime::linked::State memory{s.ram};
    return care::runtime::linked::fn_01C42B(
        memory, {static_cast<Word>(slot), 0, 0, 0}).ok;
}

[[nodiscard]] std::size_t find_voice(const State& s, Word voice) noexcept {
    for (std::size_t i = 0; i < VoiceSlotCount; ++i) {
        if (s.ram[0x2189 + i] == 0 && s.ram[0x2185 + i] == voice)
            return i;
    }
    return VoiceSlotCount;
}
} // namespace

// Original 0x01C710: stop a physical voice, or stop slots 1..3 on 0xF.
// Native register mode executes original 0x00A5A2; host mode uses the
// attached physical stop callback. Original 0x01C42B is linked in both.
Result stop_physical_01C710(State& s, Word voice) noexcept {
    if (voice == InvalidVoice) return {true, 0};
    if (!physical_room(s)) return {};
    if (voice == 0x000F) {
        for (std::size_t i = 1; i < VoiceSlotCount; ++i) {
            if (s.ram[0x2189 + i] != 0) continue;
            if (!stop_channel(s,static_cast<Word>(i))) return {};
            if (!release(s, i)) return {};
        }
        return {true, 0};
    }
    const auto slot = find_voice(s, voice);
    if (slot == VoiceSlotCount || !supported_descriptor(s.ram[0x2179 + slot]))
        return {true, 0};
    if (!stop_channel(s,s.ram[0x2181 + slot])) return {};
    if (!release(s, slot)) return {};
    return {true, 0};
}

// Original 0x01C774: check the matching physical channel, then release
// completed channels through original 0x01C42B.
// Backend::active expresses playback activity (true = still playing),
// while original FUN_00A77F's nonzero return means completion.
Result active_physical_01C774(State& s, Word voice) noexcept {
    if (voice == InvalidVoice || voice == 0x000F)
        return {true, InvalidVoice};
    if (!physical_room(s)) return {};
    const auto slot = find_voice(s, voice);
    if (slot == VoiceSlotCount || !supported_descriptor(s.ram[0x2179 + slot]))
        return {true, 0};
    const auto active = channel_active(s,s.ram[0x2181 + slot]);
    if (!active) return {};
    if (*active) return {true, 1};
    if (!release(s, slot)) return {};
    return {true, 0};
}
} // namespace care::audio::retail
