#include <care/audio/RetailEffectScheduler.hpp>
#include <care/runtime/RetailExtendedBatch.hpp>
#include <care/runtime/RetailLinkedPrimitives.hpp>
#include <care/runtime/RetailHardwareLeafBatch.hpp>
#include <algorithm>
#include <cstdint>

namespace care::audio::retail {
namespace {
constexpr Word invalid=0xFFFF;
constexpr std::uint32_t near_words=0x10000;
constexpr std::uint32_t sequence_base=0x219C;
constexpr std::uint32_t sequence_stride=7;
constexpr std::uint32_t linear(Word segment,Word offset) noexcept {
    return (std::uint32_t(segment&0x3F)<<16)|offset;
}
constexpr Word add(Word offset,unsigned count) noexcept {
    return static_cast<Word>(std::uint32_t(offset)+count);
}
constexpr bool native_ready(const State& s) noexcept {
    return s.native_registers&&s.ram.size()>=near_words;
}
}

// Original 0x01C442: the literal single-word bodies of 0x00A772 and
// 0x01C997(0x7F) are inlined. All channel clearing and hardware setup
// use the existing native implementations.
Result initialize_audio_01C442(State& s) noexcept {
    if(!native_ready(s))return {};
    auto r=s.ram;
    r[0x3D2E]=1;
    care::runtime::extended::State extended{{},r};
    if(!care::runtime::extended::dispatch(0x00A710,extended,{0x800}).ok)
        return {};
    r[0x220D]=0x0FF0; // 0x00A772
    care::runtime::linked::State linked{r};
    for(Word i=0;i<4;++i){
        if(!hardware_stop_00A5A2(s,i).ok||
           !care::runtime::linked::fn_01C42B(linked,{i}).ok)return {};
    }
    r[0x2199]=invalid;r[0x219A]=0;r[0x219B]=invalid;
    r[0x3401]=static_cast<Word>((r[0x3401]&0xFF80)|0x7F);
    return {true,0};
}

// Original 0x01C496 calls physical stop-all followed by 0x01C954.
// Its redundant Ghidra argument to the void selected-handle release
// is not treated as a newly inferred input register.
Result shutdown_audio_01C496(State& s) noexcept {
    if(!native_ready(s))return {};
    if(!stop_physical_01C710(s,0xF).ok)return {};
    auto r=s.ram;
    if(r[0x2199]!=invalid){
        care::runtime::direct::State leaf{{},r};
        if(!care::runtime::leaf::fn_00A3E4(leaf,{}).ok)return {};
        r[0x2199]=invalid;r[0x219A]=0;
    }
    return {true,0};
}

// Original 0x01C68A: update every matching active voice, not just
// the first. The signed clamp is the original 0x01C904(.,127,0).
Result set_voice_volume_01C68A(State& s,Word voice,Word volume) noexcept {
    if(!native_ready(s))return {};
    if(voice==invalid||voice==0xF)return {true,0};
    auto r=s.ram;
    const auto matches=[&](unsigned i) noexcept {
        return r[0x2189+i]==0&&r[0x2185+i]==voice;
    };
    for(unsigned i=0;i<4;++i)
        if(matches(i)&&r[0x2181+i]>=16)return {};
    const Word gain=static_cast<Word>(std::clamp<int>(
        static_cast<std::int16_t>(volume),0,127));
    for(unsigned i=0;i<4;++i){
        if(!matches(i))continue;
        auto& reg=r[0x3003+16u*r[0x2181+i]];
        reg=static_cast<Word>(reg&0xFF80);
        reg=static_cast<Word>(reg|gain);
    }
    return {true,0};
}

// Original 0x025A33 advances the four seven-word special-resource
// records. It uses signed finished-state tests, not an invented
// unsigned delay counter. The -2 command writes FFF4 and skips one
// word; -1 terminates. Hardware completion comes from 0x01C774.
// The new sample may reclaim another sequence's old physical voice.
Result tick_sequences_025A33(State& s) noexcept {
    if(!native_ready(s))return {};
    auto r=s.ram;
    for(unsigned i=0;i<4;++i){
        const auto b=sequence_base+sequence_stride*i;
        auto& played=r[b+2];
        auto& finished=r[b+6];
        if(played==invalid)continue;
        const auto state=static_cast<std::int16_t>(finished);
        if(state>1){
            finished=static_cast<Word>(state-1);
            continue;
        }
        if(state==1){
            finished=0;
        }else{
            const auto active=active_physical_01C774(s,played);
            if(!active.ok)return {};
            if(active.value==1)continue;
            if(active.value==invalid){
                played=invalid;
                finished=0;
                continue;
            }
        }

        const Word segment=r[b],offset=r[b+1];
        const auto address=linear(segment,offset);
        if(address>=r.size())return {};
        r[0x3D2F]=segment;
        const Word command=r[address];
        Word next=add(offset,1);
        if(command==0xFFFE){
            finished=0xFFF4;
            next=add(offset,2);
        }else if(command==invalid){
            played=invalid;
            finished=0;
        }else{
            const auto started=allocate_physical_01C578(
                s,command,r[b+3],r[b+4],r[b+5]);
            if(!started.ok)return {};
            if(started.value==invalid){
                played=invalid;
                finished=0;
            }else{
                r[b+1]=next;
                played=started.value;
                const auto old=last_slot_01C709(s);
                if(!old.ok)return {};
                if(old.value!=invalid){
                    for(unsigned j=0;j<4;++j){
                        const auto other=sequence_base+sequence_stride*j;
                        if(r[other+2]!=old.value)continue;
                        r[other+2]=invalid;
                        r[other+6]=0;
                        break;
                    }
                }
            }
        }
        r[b+1]=next;
    }
    return {true,0};
}
} // namespace care::audio::retail
