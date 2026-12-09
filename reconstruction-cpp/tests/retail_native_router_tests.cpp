#include <care/runtime/RetailNativeRouter.hpp>
#include <array>
#include <cassert>
#include <cstdint>
#include <vector>
#include <stdexcept>

#define REQUIRE(expr) do {if(!(expr))throw std::runtime_error("Native router regression: " #expr);}while(false)

using Word=std::uint16_t;
using care::runtime::delegate::Invocation;
struct External {
    std::vector<std::uint32_t> targets;
    bool accept{true};
};
static bool external(void* ptr,Invocation call)noexcept {
    auto& state=*static_cast<External*>(ptr);
    state.targets.push_back(call.target_word);
    return state.accept;
}

int main() {
    std::array<Word,64> object{};
    std::vector<Word> ram(0x400000);
    care::runtime::direct::State memory{object,ram};
    External seen{};
    care::runtime::native::Router router{memory,&seen,&external};

    // 0x017F34 first calls the already-native original function 0x014A4E,
    // then three as-yet-untranslated functions. First stage really mutates RAM.
    care::runtime::delegate::Args args{1};
    auto result=router.run_delegate(0x017F34,args);
    REQUIRE(result.all_targets_executed && result.calls_executed==4);
    REQUIRE(ram[0x140B]==1 && router.native_invocations==1);
    REQUIRE(router.external_invocations==3);
    REQUIRE((seen.targets==std::vector<std::uint32_t>{0x0181DE,0x0183A4,0x0258EA}));

    // Missing callee is an explicit incomplete operation, never a success.
    care::runtime::native::Router missing{memory};
    result=missing.run_delegate(0x017F34,args);
    REQUIRE(!result.all_targets_executed && result.calls_executed==1);
    REQUIRE(result.unresolved_target_word==0x0181DE);
    REQUIRE(missing.native_invocations==1);

    // A failed provider does not allow later calls to execute.
    // Check original-address native leaf call through actual delegate router.
    const std::array<Word,1> leaf_arg{0xCAFE};
    REQUIRE(router.invoke(Invocation{0x025E20,leaf_arg}));
    REQUIRE(ram[0x3d24]==0x55aa);
    REQUIRE(router.native_invocations>=2);
    // Newly linked native scheduler, graphics, and generated Ghidra routines
    // are all routed without requiring an external callback.
    seen.targets.clear();
    REQUIRE(router.invoke(Invocation{0x026D30,{}}));
    const std::array<Word,4> scheduler_args{0x101,0x202,40,0};
    REQUIRE(router.invoke(Invocation{0x026D55,scheduler_args}));
    REQUIRE(ram[0x1F13]==0x101 && ram[0x1F14]==0x202);
    const std::array<Word,2> priority_args{3,1};
    REQUIRE(router.invoke(Invocation{0x01A3C6,priority_args}));
    REQUIRE((ram[0x2812]&0x3000)==0x3000);
    // Original five-array object-record writes use the new linked batch.
    const std::array<Word,4> record_args{0x12,0x44,2,1};
    REQUIRE(router.invoke(Invocation{0x01C546,record_args}));
    REQUIRE(ram[0x217B]==0x12 && ram[0x217F]==0x44);
    REQUIRE(ram[0x2183]==2 && ram[0x2187]==0x122 && ram[0x218B]==1);
    const std::array<Word,1> clear_args{2};
    REQUIRE(router.invoke(Invocation{0x01C42B,clear_args}));
    REQUIRE(ram[0x217B]==0xffff && ram[0x217F]==0);
    const std::array<Word,2> palette_args{0x137,0x1234};
    REQUIRE(router.invoke(Invocation{0x01A396,palette_args}));
    REQUIRE(ram[0x2B37]==0x1234);
    REQUIRE(seen.targets.empty());

    // Original call-bearing audio functions are native, not external delegates.
    ram[0x2199]=7;ram[0x2232]=1;
    const std::array<Word,2> volume{7,200};
    REQUIRE(router.invoke(Invocation{0x01C91C,volume}));
    REQUIRE(ram[0x225E]==127);
    REQUIRE(!router.invoke(Invocation{0x01C91C,{}}));
    REQUIRE(!router.invoke(Invocation{0x01C954,volume}));
    REQUIRE(router.invoke(Invocation{0x01C954,{}}));
    REQUIRE(ram[0x2199]==0xffff && ram[0x219A]==0);
    REQUIRE(router.invoke(Invocation{0x02B8AB,{}}));
    REQUIRE(ram[0x2854]==6 && ram[0x3D01]==0x3000);
    REQUIRE(seen.targets.empty());

    // The exact original sound scheduler addresses are routed to native
    // code only when an actual backend is attached.
    int sound_calls=0;
    care::audio::retail::Backend sound_backend{
        &sound_calls,
        +[](void* user,Word,Word,std::int16_t,Word) noexcept -> Word {
            ++*static_cast<int*>(user); return 3;
        },
        +[](void*,Word) noexcept -> bool {return true;},
        +[](void*,Word) noexcept -> std::optional<bool> {return true;},
        +[](void*,Word) noexcept -> std::optional<care::audio::retail::Resource> {
            return care::audio::retail::Resource{0x1234,0x0100};
        }
    };
    care::audio::retail::State effects{ram,sound_backend};
    router.audio_effects=&effects;
    REQUIRE(router.invoke(Invocation{0x0258C6,{}}));
    const std::array<Word,4> play_args{0x0100,1,4,2};
    REQUIRE(router.invoke(Invocation{0x0258EA,play_args}));
    REQUIRE(sound_calls==1);
    REQUIRE(router.invoke(Invocation{0x01C709,{}}));
    const std::array<Word,1> voice_arg{0};
    REQUIRE(router.invoke(Invocation{0x025B1F,voice_arg}));
    ram[0x219B]=2;
    const std::array<Word,4> high_resource{0x2100,1,8,1};
    REQUIRE(router.invoke(Invocation{0x0258EA,high_resource}));
    REQUIRE(sound_calls==2 && ram[0x219E]==3);
    REQUIRE(router.invoke(Invocation{0x025B3F,voice_arg}));
    REQUIRE(ram[0x219E]==0xffff);
    REQUIRE(seen.targets.empty());

    // The cartridge physical-voice routines now have native addresses
    // and share the linked 0x01C42B cleanup with ordinary audio state.
    ram[0x2189+2]=0;ram[0x2185+2]=0xAA;
    ram[0x2179+2]=0x4000;ram[0x2181+2]=0x22;
    const std::array<Word,1> physical_voice{0xAA};
    REQUIRE(router.invoke(Invocation{0x01C774,physical_voice}));
    REQUIRE(ram[0x2189+2]==0);
    REQUIRE(router.invoke(Invocation{0x01C710,physical_voice}));
    REQUIRE(ram[0x2189+2]==0xffff && ram[0x2185+2]==0xffff);
    REQUIRE(seen.targets.empty());

    // Physical replacement now invokes the original stop/reclaim path.
    ram[0x2189+1]=0;ram[0x2185+1]=0x71;
    ram[0x2179+1]=0x4000;ram[0x217D+1]=5;ram[0x2181+1]=1;
    const std::array<Word,4> replacement{0x4002,10,1,0};
    REQUIRE(router.invoke(Invocation{0x01C4FD,replacement}));
    REQUIRE(ram[0x219B]==0x71 && ram[0x2185+1]==0x21);
    REQUIRE(ram[0x217D+1]==10 && ram[0x2189+1]==0);
    REQUIRE(!router.invoke(Invocation{0x01C4FD,voice_arg}));
    // The logical memory-map mask operand of original hardware idle.
    ram[0x340F]=0x0008;ram[static_cast<Word>(2u-0x5DD7u)]=0x0008;
    const std::array<Word,1> channel_two{2};
    REQUIRE(router.invoke(Invocation{0x00A77F,channel_two}));
    REQUIRE(ram[0x3D2F]==0);
    REQUIRE(seen.targets.empty());

    // New original-address evidence batch is reachable without an external
    // handler, and rejects unsupported or malformed invocation arities.
    for (Word i=0;i<4;++i) ram[0x0255+i]=static_cast<Word>(i+0x900);
    REQUIRE(router.invoke(Invocation{0x0174FE,{}}));
    REQUIRE(ram[0x2C00]==0x900 && ram[0x2C03]==0x903);
    const std::array<Word,2> indexed_instance{0,2};
    REQUIRE(router.invoke(Invocation{0x0232BD,indexed_instance}));
    REQUIRE(ram[0x1C]==1); // object pointer 0: [0 + 26 + 2]
    REQUIRE(!router.invoke(Invocation{0x0232BD,{}}));
    ram[0x1423]=0x35;ram[0x1424]=0;
    const std::array<Word,1> find_resource{0x35};
    REQUIRE(router.invoke(Invocation{0x023E46,find_resource}));
    REQUIRE(ram[0x1423]==0x8035);
    REQUIRE(seen.targets.empty());

    // Original, genuinely extended ABI: no argument truncation at four words.
    const std::array<Word,8> intersect_args{0,0,12,12,2,2,5,5};
    REQUIRE(router.invoke(Invocation{0x00CFD5,intersect_args}));
    REQUIRE(!router.invoke(Invocation{0x00CFD5,std::span<const Word>(intersect_args).first(4)}));
    ram[0x18]=0x500;ram[0x501]=0x600;
    const std::array<Word,5> command_args{1,2,3,4,5};
    REQUIRE(router.invoke(Invocation{0x01A642,command_args}));
    REQUIRE(ram[0x600]==1 && ram[0x604]==5 &&
            ram[0x605]==0xffff && ram[0x501]==0x605);
    const std::array<Word,1> graphics_flags{0x800};
    REQUIRE(router.invoke(Invocation{0x00A710,graphics_flags}));
    REQUIRE(ram[0x2241]==4 && ram[0x3410]==0x8000);
    const std::array<Word,4> sound_slot{0x100,0x200,8,0x30};
    ram[0x1f12]=49;
    REQUIRE(router.invoke(Invocation{0x026E69,sound_slot}));
    REQUIRE(ram[0x1f13+49*5]==0x100 && ram[0x1f14+49*5]==0x200);
    const std::array<Word,2> event_post{0x1900,0x100};
    for (unsigned i=0;i<7;++i)ram[0x100+i]=static_cast<Word>(i+0x10);
    ram[0x1900]=0;ram[0x1902]=0;
    REQUIRE(router.invoke(Invocation{0x01C137,event_post}));
    REQUIRE(ram[0x1900]==1 && ram[0x1902]==1 &&
            ram[0x1903]==0x10 && ram[0x1909]==0x16);
    REQUIRE(seen.targets.empty());

    // Source-backed two-stage ROM sample bank decoding and SPG2xx mute.
    ram[0x3400]=0xFFFF;
    const auto mask_at=static_cast<Word>(2u-0x5DD7u);
    ram[mask_at]=0x00F0;
    const std::array<Word,1> mute_channel{2};
    REQUIRE(router.invoke(Invocation{0x00A5A2,mute_channel}));
    REQUIRE(ram[0x3400]==0xFF0F);
    ram[0x2256]=2;ram[0x2257]=0x1400;
    for(Word i=0;i<20;++i)ram[0x21400+i]=static_cast<Word>(0x80+i);
    REQUIRE(router.invoke(Invocation{0x00A7CC,{}}));
    REQUIRE(ram[0x2242]==0x80&&ram[0x2255]==0x93);
    constexpr auto base_at=static_cast<Word>(8u-0x40u);
    // The base is system-ROM entry 4 at 3F:FFC8 (0x026A70), not bank 0.
    ram[0x3F0000u+base_at]=0x1000;ram[0x3F0000u+base_at+1]=8;
    ram[0x81004]=0x1800;ram[0x81005]=3;
    ram[0x31800+2*5]=0xA123;ram[0x31800+2*5+1]=0xB456;
    const std::array<Word,3> nested_sample{5,0x2100,0x2101};
    REQUIRE(router.invoke(Invocation{0x0269DF,nested_sample}));
    REQUIRE(ram[0x2101]==0xA123 && ram[0x2100]==0xB456);
    REQUIRE(!router.invoke(Invocation{0x0269DF,mute_channel}));
    ram[0x1FFFE]=0x11;ram[0x1FFFF]=0x22;
    ram[0x20000]=0x33;ram[0x20001]=0x44;
    const std::array<Word,4> far_copy{0x3100,1,0xFFFE,4};
    REQUIRE(router.invoke(Invocation{0x0174C7,far_copy}));
    REQUIRE(ram[0x3100]==0x11&&ram[0x3103]==0x44);
    // count words exactly (`cmp i,count; JB`), crossing into the next bank.
    ram[0x3203]=0;
    const std::array<Word,4> counted_copy{0xFFFE,1,0x3200,3};
    REQUIRE(router.invoke(Invocation{0x025D29,counted_copy}));
    REQUIRE(ram[0x3200]==0x11&&ram[0x3202]==0x33&&ram[0x3203]==0);
    REQUIRE(!router.invoke(Invocation{0x025D29,mute_channel}));
    REQUIRE(seen.targets.empty());

    // Native return values are distinct from success, and never silently
    // truncated or provided by the bool-only external callback.
    ram[0x2232]=0;
    REQUIRE(router.invoke_value(Invocation{0x00A655,{}}).value()==0);
    ram[0x2232]=0xABCD;
    REQUIRE(router.invoke_value(Invocation{0x00A655,{}}).value()==0xABCD);
    REQUIRE(!router.invoke_value(Invocation{0x00A655,mute_channel}).has_value());
    REQUIRE(!router.invoke_value(Invocation{0x01C954,{}}).has_value());
    REQUIRE(!router.invoke_value(Invocation{0x3FFFFF,{}}).has_value());
    REQUIRE(seen.targets.empty());
    ram[0x2199]=0xFFFF;
    REQUIRE(router.invoke_value(Invocation{0x01C93E,mute_channel}).value()==0xFFFF);
    ram[0x21FD]=0;
    const std::array<Word,3> position{0,2,3};
    REQUIRE(router.invoke_value(Invocation{0x0255B0,position}).value()==
            ((2*0x46+100U)<<16 | (3*0x4F+0x4C)));
    ram[0x34567]=0x1234;
    const std::array<Word,2> far_read{0x4567,3};
    REQUIRE(router.invoke_value(Invocation{0x01A60E,far_read}).value()==0x1234);
    // Full original ABI: do not pad a one-word Ghidra call to seven.
    ram[0x1BA4]=0;ram[0x1BA5]=0;ram[0x1BA6]=0;
    const std::array<Word,7> seven{0x2003,1,2,3,4,5,6};
    REQUIRE(!router.invoke(Invocation{0x01C278,mute_channel}));
    REQUIRE(router.invoke(Invocation{0x01C278,seven}));
    REQUIRE(ram[0x1BA4]==1&&ram[0x1BA6]==1);
    for(unsigned i=0;i<7;++i)REQUIRE(ram[0x1BA7+i]==seven[i]);
    REQUIRE(seen.targets.empty());

    seen.accept=false;seen.targets.clear();
    result=router.run_delegate(0x017F34,args);
    REQUIRE(!result.all_targets_executed && result.calls_executed==1);
    REQUIRE(result.unresolved_target_word==0x0181DE);
    REQUIRE((seen.targets==std::vector<std::uint32_t>{0x0181DE}));

    // Unknown original entrypoint is not fabricated.
    REQUIRE(!router.run_delegate(0x3FFFFF,args).all_targets_executed);
}
