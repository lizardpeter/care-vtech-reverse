#include <care/runtime/NearMemory.hpp>
#include <care/audio/RetailEffectScheduler.hpp>
#include <cstddef>

namespace care::audio::retail {
namespace {
constexpr Word kInvalid = 0xFFFF;
constexpr std::uint32_t kPlayed = 0x219E;
constexpr std::uint32_t kFinished = 0x21A2;
constexpr std::uint32_t kBusy = 0x218D;
constexpr std::uint32_t kPriority = 0x2191;
constexpr std::uint32_t kTrack = 0x2195;
[[nodiscard]] bool room(const State& s, std::uint32_t index) noexcept {
    return index < s.ram.size();
}
[[nodiscard]] bool voice_room(const State& s) noexcept {
    return room(s, 0x21A2 + (VoiceSlotCount - 1) * 7) &&
           room(s, 0x2195 + VoiceSlotCount - 1) && room(s, 0x3D2F);
}
[[nodiscard]] Word& field(State& s, std::uint32_t base, std::size_t i) noexcept {
    return s.ram[base + (i * (base >= 0x219C && base <= 0x21A2 ? 7 : 1))];
}
// Native mode uses the reconstructed physical functions, preserving their
// distinct voice-ID and channel-ID conventions. Host hooks retain the
// existing compatibility behavior for clients that opt out.
Result playback(State& s,Word sample,Word options,Word priority,Word policy) noexcept {
    if(s.native_registers)
        return allocate_physical_01C578(s,sample,options,priority,policy);
    if(!s.backend.play)return {};
    return {true,s.backend.play(s.backend.user,sample,options,
                                static_cast<std::int16_t>(priority),policy)};
}
bool stop_voice(State& s,Word voice) noexcept {
    if(s.native_registers)return stop_physical_01C710(s,voice).ok;
    return s.backend.stop&&s.backend.stop(s.backend.user,voice);
}
std::optional<Resource> resolve_resource(State& s,Word pointer) noexcept {
    if(!s.native_registers)
        return s.backend.resource?s.backend.resource(s.backend.user,pointer):std::nullopt;
    constexpr std::uint32_t bank=8u<<16;
    if(bank+pointer>=s.ram.size())return std::nullopt;
    const Word address=s.ram[bank+pointer];
    if(address==0xFFFF||bank+address>=s.ram.size())return std::nullopt;
    return Resource{s.ram[bank+address],static_cast<Word>(address+1)};
}
} // namespace

bool reset_0258C6(State& s) noexcept {
    if (!voice_room(s)) return false;
    for (std::size_t i = 0; i < VoiceSlotCount; ++i) {
        field(s, kPlayed, i) = kInvalid;
        field(s, kFinished, i) = 0;
        field(s, kBusy, i) = 0;
        field(s, kPriority, i) = 0;
        field(s, kTrack, i) = kInvalid;
    }
    return true;
}

Result last_slot_01C709(State& s) noexcept {
    if (!room(s, 0x219B)) return {};
    return {true, s.ram[0x219B]};
}

Result active_025B1F(State& s, Word voice) noexcept {
    if (voice < VoiceSlotCount) {
        if (!voice_room(s)) return {};
        return {true, static_cast<Word>(field(s, kPlayed, voice) != kInvalid)};
    }
    if(s.native_registers)return active_physical_01C774(s,static_cast<Word>(voice-4));
    if (!s.backend.active) return {};
    const auto found = s.backend.active(s.backend.user, static_cast<Word>(voice - 4));
    if (!found.has_value()) return {};
    return {true, static_cast<Word>(*found)};
}

Result stop_025B3F(State& s, Word voice) noexcept {
    if (!voice_room(s) || (!s.native_registers&&!s.backend.stop)) return {};
    if (voice == 0x000F) {
        // Native mode preserves the original clear-then-stop order.
        // Callback mode retains its host failure preflight contract.
        if(!s.native_registers&&!stop_voice(s,0xF))return {};
        for (std::size_t i = 0; i < VoiceSlotCount; ++i) {
            field(s, kPlayed, i) = kInvalid;
            field(s, kFinished, i) = 0;
        }
        if(s.native_registers&&!stop_voice(s,0xF))return {};
        return {true,0};
    }
    if (voice < VoiceSlotCount) {
        const auto raw = field(s, kPlayed, voice);
        if (field(s, kFinished, voice) == 0 && raw != kInvalid &&
            !stop_voice(s,raw)) return {};
        field(s, kPlayed, voice) = kInvalid;
        field(s, kFinished, voice) = 0;
        return {true, 0};
    }
    if (!stop_voice(s,static_cast<Word>(voice-4))) return {};
    return {true, 0};
}

Result play_0258EA(State& s, Word resource, Word options,
                   Word priority, Word flags) noexcept {
    if (!voice_room(s) || (!s.native_registers&&!s.backend.play)) return {};
    const Word policy = static_cast<Word>(flags & 0x7FFF);
    const auto signed_priority = static_cast<std::int16_t>(priority);
    // Standard sound IDs: 0x1C578() result is returned after adding 4.
    if ((resource & 0x2000) == 0) {
        const auto result=playback(s,resource,options,priority,policy);
        if(!result.ok)return {};
        return {true,result.value==kInvalid?kInvalid:static_cast<Word>(result.value+4)};
    }
    std::optional<Resource> sample;
    if(!s.native_registers){
        sample=resolve_resource(s,static_cast<Word>(resource&0xDFFF));
        if(!sample)return {};
    }
    // In the original high-resource path, each earlier cancellation is
    // committed before examining the next slot. Native mode must not turn
    // that observable sequence into an all-or-nothing priority precheck.
    if(s.native_registers&&(flags&0x8000)){
        for(std::size_t i=0;i<VoiceSlotCount;++i){
            const Word track=field(s,kTrack,i);
            if(track!=kInvalid){
                const auto active=active_025B1F(s,track);
                if(!active.ok)return {};
                if(active.value!=1)field(s,kBusy,i)=0;
            }
            if(field(s,kBusy,i)==0)continue;
            const auto old_priority=static_cast<std::int16_t>(field(s,kPriority,i));
            if((policy==1&&signed_priority<=old_priority)||
               (policy==2&&signed_priority<old_priority))return {true,kInvalid};
            const auto stopped=stop_025B3F(s,track);
            if(!stopped.ok)return stopped;
            field(s,kBusy,i)=0;
            field(s,kTrack,i)=kInvalid;
            field(s,kPriority,i)=0;
        }
    }

    std::array<bool, VoiceSlotCount> cancel{};
    if (!s.native_registers&&(flags & 0x8000) != 0) {
        if (!s.backend.active || !s.backend.stop) return {};
        for (std::size_t i = 0; i < VoiceSlotCount; ++i) {
            if (field(s, kTrack, i) != kInvalid) {
                const auto active=s.backend.active(s.backend.user,field(s,kTrack,i));
                if (!active.has_value()) return {};
                if (!*active) field(s,kBusy,i) = 0;
            }
            if (field(s,kBusy,i) == 0) continue;
            const auto old_priority = static_cast<std::int16_t>(field(s,kPriority,i));
            const bool can_replace = policy == 1 ? signed_priority > old_priority :
                                     policy == 2 ? signed_priority >= old_priority : true;
            if (!can_replace) return {true,kInvalid};
            cancel[i] = true;
        }
        for (std::size_t i = 0; i < VoiceSlotCount; ++i) {
            if (!cancel[i]) continue;
            const auto result = stop_025B3F(s,field(s,kTrack,i));
            if (!result.ok) return result;
            field(s,kBusy,i) = 0;
            field(s,kTrack,i) = kInvalid;
            field(s,kPriority,i) = 0;
        }
    }

    s.ram[0x3D2F] = 8;
    if(s.native_registers){
        sample=resolve_resource(s,static_cast<Word>(resource&0xDFFF));
        if(!sample)return {};
    }
    const auto started=playback(s,sample->sample,options,priority,policy);
    if(!started.ok)return {};
    const auto sound=started.value;
    if (sound == kInvalid) return {true,kInvalid};
    const auto selected = last_slot_01C709(s);
    if (!selected.ok) return {};
    // Slot: the first record whose sound is free (0xFFFF) or is the one
    // 01C709 reports. When none is, the original keeps slot = 0xFFFF and
    // writes the record and busy[slot] anyway, with 16-bit addresses, so the
    // writes land before the tables (busy[-1] is 0x218C); see records/bugs.tsv.
    Word slot = kInvalid;
    for (Word i = 0; i < VoiceSlotCount; ++i) {
        const Word played = s.ram[static_cast<Word>(0x219E + 7*i)];
        if (played == kInvalid || played == selected.value) {slot = i;break;}
    }
    care::runtime::NearMemory m(s.ram);
    if (!m.valid()) return {};
    const auto record=[&](Word field_offset){
        return static_cast<Word>(0x219C + field_offset + static_cast<Word>(slot*7u));
    };
    m.write(record(0), 8);
    m.write(record(1), static_cast<Word>(sample->metadata_address));
    m.write(record(3), options);
    m.write(record(2), sound);
    m.write(record(4), priority);
    m.write(record(5), policy);
    m.write(record(6), 0);
    m.write(static_cast<Word>(kBusy + slot), 1);
    for (Word i = 0; i < VoiceSlotCount; ++i) {
        if (m.read(static_cast<Word>(kBusy + i)) != 1) continue;
        m.write(static_cast<Word>(kPriority + i), priority);
        m.write(static_cast<Word>(kTrack + i), slot);
    }
    return {true,slot};
}

Result dispatch(std::uint32_t word, State& s,
                std::span<const Word> args) noexcept {
    switch (word) {
        case 0x01C442: return args.empty() ? initialize_audio_01C442(s) : Result{};
        case 0x01C496: return args.empty() ? shutdown_audio_01C496(s) : Result{};
        case 0x01C68A: return args.size()==2 ? set_voice_volume_01C68A(s,args[0],args[1]) : Result{};
        case 0x025A33: return args.empty() ? tick_sequences_025A33(s) : Result{};
        case 0x00A572: return args.size()==5 ?
            start_sample_00A572(s,args[0],args[1],args[2],args[3],args[4]) : Result{};
        case 0x00A5B6: return args.empty() ? configure_sample_00A5B6(s) : Result{};
        case 0x00A5A2: return args.size()==1 ? hardware_stop_00A5A2(s,args[0]) : Result{};
        case 0x01C578: return args.size()==4 ?
            allocate_physical_01C578(s,args[0],args[1],args[2],args[3]) : Result{};
        case 0x01C4FD: return args.size()==4 ?
            replace_physical_01C4FD(s,args[0],args[1],args[2],args[3]) : Result{};
        case 0x00A77F: return args.size()==1 ?
            hardware_idle_00A77F(s,args[0]) : Result{};
        case 0x01C710: return args.size()==1 ? stop_physical_01C710(s,args[0]) : Result{};
        case 0x01C774: return args.size()==1 ? active_physical_01C774(s,args[0]) : Result{};
        case 0x0258C6: return args.empty() ? Result{reset_0258C6(s),0} : Result{};
        case 0x01C709: return args.empty() ? last_slot_01C709(s) : Result{};
        case 0x025B1F: return args.size()==1 ? active_025B1F(s,args[0]) : Result{};
        case 0x025B3F: return args.size()==1 ? stop_025B3F(s,args[0]) : Result{};
        case 0x0258EA: return args.size()==4 ? play_0258EA(s,args[0],args[1],args[2],args[3]) : Result{};
        default: return {};
    }
}
} // namespace care::audio::retail
