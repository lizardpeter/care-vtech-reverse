#include <care/audio/RetailEffectScheduler.hpp>
#include <care/runtime/RetailResourceDecode.hpp>
#include <care/runtime/RetailLinkedPrimitives.hpp>
#include <care/runtime/RetailHardwareLeafBatch.hpp>
#include <algorithm>
#include <cstdint>

namespace care::audio::retail {
namespace {
constexpr std::uint32_t logical_words=0x400000;
constexpr std::uint32_t near_words=0x10000;
constexpr std::uint32_t linear(Word segment,Word offset) noexcept {
    return (std::uint32_t(segment&0x3F)<<16)|offset;
}
constexpr Word narrow(std::uint32_t value) noexcept {
    return static_cast<Word>(value);
}
bool start_room(const State& s,Word,Word,Word) noexcept {
    // The original takes any channel and source: 00A5B6 masks the channel
    // with 15, the mask lookup is the 16-bit address 0xA229 + channel, and
    // far reads past the cartridge are open bus. Only the memory view is
    // checked (the whole word space, as NativeHostSession provides it).
    return s.ram.size()>=logical_words;
}
}

// LOW-ROM 0x00A5B6, as the cartridge runs it (proven by the differential
// test). The 0x40 branch sets DS to the sample's segment and reads
// ds:[payload]. The phase words come from [0x224A] * 0x1DD (mul.us, R4:R3)
// rotated right through the shift buffer four times (it is 0 at that point
// on every path): [0x3204] = product >> 8, [0x3200] = (product >> 24) |
// ((product & 0xF) << 12).
Result configure_sample_00A5B6(State& s) noexcept {
    if(s.ram.size()<near_words)return {};
    auto r=s.ram;
    const Word channel=static_cast<Word>(r[0x225A]&0xF);
    const auto stride=std::uint32_t(channel)*16;
    const Word offset=r[0x2257];
    Word segment=r[0x2256];
    const Word payload=narrow(std::uint32_t(offset)+0x14);
    if(offset>0xFFEB)segment=narrow(std::uint32_t(segment)+1);

    r[0x3D2F]=0;
    r[0x2241]=r[0xA229+channel];
    r[0x3415]=static_cast<Word>(r[0x3415]|r[0x2241]);
    r[0x3000+stride]=payload;
    r[0x225D]=0x8080;
    if((r[0x2252]&0x40)==0){
        if(r[0x2252]&0x10){
            segment=static_cast<Word>(segment|0x4000);
            r[0x225D]=0x8000;
        }
    }else{
        r[0x3000+stride]=narrow(std::uint32_t(offset)+0x15);
        const std::uint32_t far=(std::uint32_t(segment&0x3Fu)<<16)|payload;
        r[0x225D]=far<r.size()?r[far]:Word{0};
        segment=static_cast<Word>(segment|0x8000);
    }
    r[0x3001+stride]=static_cast<Word>(segment|0x1000);
    r[0x3002+stride]=0;
    r[0x3003+stride]=r[0x225B];
    r[0x3004+stride]=0;
    r[0x3006+stride]=0;
    r[0x3007+stride]=0;
    r[0x3008+stride]=0;
    r[0x300A+stride]=0x0C00;
    r[0x3005+stride]=0x7F;
    r[0x300B+stride]=r[0x225D];
    r[0x300D+stride]=0;
    const std::uint32_t product=std::uint32_t(r[0x224A])*0x1DDu;
    r[0x3200+stride]=narrow((product>>24)|((product&0xFu)<<12));
    r[0x3204+stride]=narrow(product>>8);
    r[0x3201+stride]=0;
    r[0x3205+stride]=0;
    r[0x3203+stride]=2;
    return {true,0};
}

// LOW-ROM 0x00A572: program globals, compute pan/volume, copy the
// original 20-word header, configure the channel, then arm its mask.
// The activity register 0x340F is hardware-owned and is not invented here.
Result start_sample_00A572(State& s,Word channel,Word segment,
                           Word offset,Word pan,Word volume) noexcept {
    if(!start_room(s,channel,segment,offset))return {};
    auto r=s.ram;
    r[0x225A]=channel;
    r[0x2256]=segment;
    r[0x2257]=offset;
    r[0x223B]=pan;
    r[0x223D]=volume;
    r[0x223E]=0x7F;
    care::runtime::direct::State leaf_state{{},r};
    const auto gain=care::runtime::leaf::fn_00A7B1(leaf_state,{});
    if(!gain.ok)return {};
    r[0x225B]=gain.value;
    care::runtime::resources::State resource_state{{},r};
    if(!care::runtime::resources::invoke(0x00A7CC,resource_state,{}).ok)return {};
    if(!configure_sample_00A5B6(s).ok)return {};
    r[0x3D2F]=0;
    const Word mask=r[narrow(0xA229u+channel)];
    r[0x340B]=mask;
    r[0x3400]=static_cast<Word>(mask|r[0x340F]);
    return {true,0};
}

// LOW-ROM 0x01C578, as the cartridge runs it. The slot record is
// committed (0x01C546 or 0x01C4FD) and the sample resolved before the
// channel is checked: a reclaimed slot whose stored channel is above 15
// still stops its old voice and is rewritten, then the call returns
// FFFF without starting anything.
Result allocate_physical_01C578(State& s,Word descriptor,Word volume,
                                Word priority,Word policy) noexcept {
    if(!s.native_registers)return {};
    if(descriptor==InvalidVoice)return {true,InvalidVoice};
    if(s.ram.size()<near_words)return {};
    s.ram[0x219B]=InvalidVoice;
    if((descriptor&0x4000)==0)return {true,InvalidVoice};
    const auto choice=select_slot_01C578(s,priority,policy);
    if(!choice.ok)return {};
    if(choice.slot==InvalidVoice)return {true,InvalidVoice};
    const Word channel=choice.replace?s.ram[0x2181+choice.slot]:choice.slot;
    if(choice.replace){
        if(!replace_physical_01C4FD(s,descriptor,priority,choice.slot,0).ok)return {};
    }else{
        care::runtime::linked::State memory{s.ram};
        if(!care::runtime::linked::fn_01C546(memory,{descriptor,priority,choice.slot,0}).ok)
            return {};
    }
    const auto sample=care::runtime::resources::resolve_sample_address(s.ram,descriptor);
    if(!sample)return {};
    const Word clamped=static_cast<Word>(std::clamp<int>(
        static_cast<std::int16_t>(volume),0,127));
    if(channel>15)return {true,InvalidVoice};
    if(!start_sample_00A572(s,channel,sample->segment,sample->offset,0x3F,clamped).ok)
        return {};
    return {true,narrow((std::uint32_t(descriptor)<<4)|channel)};
}

Result hardware_stop_00A5A2(State& s,Word channel) noexcept {
    care::runtime::resources::State memory{{},s.ram};
    const auto r=care::runtime::resources::invoke(0x00A5A2,memory,{channel});
    return {r.ok,r.value};
}
} // namespace care::audio::retail
