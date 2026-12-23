#include <care/runtime/NearMemory.hpp>
#include <care/audio/RetailEffectScheduler.hpp>
#include <cstddef>
#include <cstdint>

namespace care::audio::retail {
namespace {
[[nodiscard]] bool has_physical_state(const State& s) noexcept {
    return s.ram.size()>0x219B;
}
[[nodiscard]] std::int16_t signed_priority(Word value) noexcept {
    return static_cast<std::int16_t>(value);
}
}

// Recovered channel-selection subpath of 0x01C578. The opt-in register
// path calls the original idle predicate rather than an external callback.
AllocationChoice select_slot_01C578(State& s, Word priority, Word policy) noexcept {
    if (!has_physical_state(s)) return {};
    for (Word slot=1;slot<4;++slot) {
        if(s.ram[0x2181+slot]==InvalidVoice) return {true,slot,false};
        if(s.native_registers){
            const auto idle=hardware_idle_00A77F(s,slot);
            if(!idle.ok)return {};
            if(idle.value==1)return {true,slot,false};
        }else{
            if (!s.backend.active) return {};
            const auto playing=s.backend.active(s.backend.user,slot);
            if (!playing.has_value()) return {};
            if (!*playing) return {true,slot,false};
        }
    }
    if (policy<1 || policy>3) return {true,InvalidVoice,false};
    Word minimum=1;
    for (Word slot=2;slot<4;++slot)
        if (signed_priority(s.ram[0x217D+slot])<signed_priority(s.ram[0x217D+minimum]))
            minimum=slot;
    const auto previous=signed_priority(s.ram[0x217D+minimum]);
    const auto incoming=signed_priority(priority);
    if ((policy==1 && incoming<=previous) ||
        (policy==2 && incoming<previous)) return {true,InvalidVoice,false};
    return {true,minimum,true};
}

// Original 0x01C4FD: preserve old hardware channel, stop its previous
// owner through 0x01C710, update the physical record and old-voice tracker.
// Original 0x01C4FD as the cartridge runs it: any slot; the channel and old
// voice are read from 0x2181/0x2185 + slot (16-bit addresses), the old voice
// goes to 0x219B before 0x01C710 stops it, then the slot is rewritten.
Result replace_physical_01C4FD(State& s,Word descriptor,Word priority,
                              Word slot,Word mute) noexcept {
    if (!has_physical_state(s)) return {};
    care::runtime::NearMemory m(s.ram);
    if (!m.valid()) return {};
    const auto at=[&](Word base){return static_cast<Word>(base+slot);};
    const Word channel=m.read(at(0x2181));
    const Word old_voice=m.read(at(0x2185));
    m.write(0x219B,old_voice);
    if(!stop_physical_01C710(s,old_voice).ok) return {};
    m.write(at(0x2179),descriptor);
    m.write(at(0x217D),priority);
    m.write(at(0x2181),channel);
    m.write(at(0x2185),static_cast<Word>((descriptor<<4)|channel));
    m.write(at(0x2189),static_cast<Word>(mute!=0));
    return {true,0};
}

// Original 0x00A77F: DAT_003D2F=0; return (DAT_00340F &
// memory[(channel-0x5DD7) mod 65536])==0. The original ROM mask table
// must be present in the host's logical 16-bit CPU memory mapping.
Result hardware_idle_00A77F(State& s,Word channel) noexcept {
    const Word table=static_cast<Word>(channel-0x5DD7u);
    if(s.ram.size()<=0x3D2F || table>=s.ram.size())return {};
    s.ram[0x3D2F]=0;
    return {true,static_cast<Word>((s.ram[0x340F]&s.ram[table])==0)};
}
} // namespace care::audio::retail
