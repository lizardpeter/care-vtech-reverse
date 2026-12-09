#include <care/audio/RetailEffectScheduler.hpp>
#include <care/runtime/RetailResourceDecode.hpp>
#include <array>
#include <cstdint>
#include <stdexcept>
#include <vector>
using namespace care::audio::retail;
#define CHECK(e) do { if(!(e))throw std::runtime_error(#e); } while(false)
namespace {
constexpr std::uint32_t at(Word segment,Word offset) noexcept {
    return (std::uint32_t(segment&0x3F)<<16)|offset;
}
void pair(std::span<Word> r,Word bank,Word offset,Word low,Word high){
    r[at(bank,offset)]=low;
    r[at(bank,static_cast<Word>(offset+1))]=high;
}
void header(std::span<Word> r,Word bank,Word offset,Word flags,Word rate){
    for(unsigned i=0;i<22;++i)r[at(bank,offset)+i]=static_cast<Word>(0xA000+i);
    r[at(bank,offset)+8]=rate;
    r[at(bank,offset)+16]=flags;
}
void clear_physical(std::span<Word> r){
    for(unsigned i=0;i<4;++i){
        r[0x2179+i]=0xFFFF;r[0x217D+i]=0;
        r[0x2181+i]=0xFFFF;r[0x2185+i]=0xFFFF;r[0x2189+i]=0xFFFF;
    }
    r[0x219B]=0xFFFF;r[0x340F]=0;r[0x3400]=0;
}
void setup_banks(std::span<Word> r){
    r[0x2178]=1;
    pair(r,0x3F,0xFFC8,0x1000,8);
    pair(r,8,0x1004,0x2000,3);
    pair(r,8,0x0BE9,0x2000,5);
    for(Word i=0;i<4;++i){
        pair(r,3,static_cast<Word>(0x2000+2*i),static_cast<Word>(0x3000+i*0x100),4);
        pair(r,5,static_cast<Word>(0x2000+2*i),static_cast<Word>(0x6000+i*0x100),6);
        header(r,4,static_cast<Word>(0x3000+i*0x100),0,static_cast<Word>(1000+i));
        header(r,6,static_cast<Word>(0x6000+i*0x100),0,static_cast<Word>(2000+i));
    }
}
}
int main(){
    std::vector<Word> ram(0x400000);
    State s{ram,{},true};
    for(unsigned i=0;i<16;++i)
        ram[0xA229+i]=static_cast<Word>(1u<<i);

    // Exercise all 16 channels and all four flag combinations.
    for(Word ch=0;ch<16;++ch){
        for(Word flags:{Word{0},Word{0x10},Word{0x40},Word{0x50}}){
            const Word offset=0x5000;
            header(ram,2,offset,flags,0xABCD);
            ram[at(2,offset)+20]=0x1357; // the 0x40 path reads ds:[payload] in the sample's segment
            ram[0x340F]=0x4000;ram[0x3415]=0x80;
            CHECK(start_sample_00A572(s,ch,2,offset,0x3F,127).ok);
            for(unsigned i=0;i<20;++i)CHECK(ram[0x2242+i]==ram[at(2,offset)+i]);
            const auto reg=0x3000+16u*ch,phase=0x3200+16u*ch;
            const Word segment=static_cast<Word>(0x1002|(flags&0x40?0x8000:flags&0x10?0x4000:0));
            const Word loop=flags&0x40?0x1357:flags&0x10?0x8000:0x8080;
            CHECK(ram[reg]==offset+20+bool(flags&0x40));
            CHECK(ram[reg+1]==segment&&ram[reg+3]==0x3F7E);
            CHECK(ram[reg+5]==0x7F&&ram[reg+0xA]==0xC00&&ram[reg+0xB]==loop);
            CHECK(ram[phase+1]==0&&ram[phase+3]==2&&ram[phase+5]==0);
            CHECK(ram[0x340B]==(1u<<ch)&&ram[0x3400]==(0x4000|(1u<<ch)));
            CHECK(ram[0x340F]==0x4000&&ram[0x3415]==(0x80|(1u<<ch)));
            CHECK(ram[0x3D2F]==0);
        }
    }
    // Cross-segment header copy and carry into the payload address.
    header(ram,3,0xFFF0,0x40,0x4321);
    ram[at(4,4)]=0x55AA; // payload carried into segment 4
    CHECK(start_sample_00A572(s,3,3,0xFFF0,0x3F,64).ok);
    CHECK(ram[0x3030]==5&&ram[0x3031]==0x9004&&ram[0x303B]==0x55AA);
    CHECK(ram[0x2242]==0xA000&&ram[0x2255]==0xA013);
    // The cartridge takes any channel (00A5B6 masks it with 15; the mask
    // word is read from 0xA229 + channel) and any source address.
    CHECK(start_sample_00A572(s,16,3,0x1000,0,0).ok&&ram[0x225A]==16&&ram[0x3001]==0x1003);
    CHECK(start_sample_00A572(s,0,0x3F,0xFFF0,0,0).ok&&ram[0x225A]==0);
    State short_memory{std::span<Word>(ram).first(0xFFFF),{},true};
    CHECK(!configure_sample_00A5B6(short_memory).ok);

    // Exhaust the exported phase arithmetic, independently unpacking the
    // product's bit fields instead of repeating the CONCAT expression.
    ram[0x225A]=1;ram[0x2252]=0;ram[0x2256]=2;ram[0x2257]=0x5000;
    for(std::uint32_t rate=0;rate<=0xFFFF;++rate){
        ram[0x224A]=static_cast<Word>(rate);
        CHECK(configure_sample_00A5B6(s).ok);
        const std::uint32_t product=rate*477u;
        CHECK(ram[0x3210]==((product%16u)*4096u+product/16777216u));
        CHECK(ram[0x3214]==((product/256u)%65536u));
    }
    // Original 16-bit gain expression wraps before the logical shift.
    CHECK(start_sample_00A572(s,0,2,0x5000,0,0xFFFF).ok);
    CHECK(ram[0x225B]==static_cast<Word>((static_cast<Word>(0xFFFFu*508u))>>9));

    // All 65,536 descriptors: two valid address ranges and a reserved
    // sentinel, using genuinely distinct bank tables.
    pair(ram,0x3F,0xFFC8,0x1000,8);
    pair(ram,8,0x1004,0x2000,3);pair(ram,8,0x0BE9,0x2000,5);
    ram[0x2178]=1;
    for(unsigned i=0;i<0x4000;++i){
        pair(ram,3,static_cast<Word>(0x2000+2*i),static_cast<Word>(i^0xA5A5),4);
        pair(ram,5,static_cast<Word>(0x2000+2*i),static_cast<Word>(i^0x5A5A),6);
    }
    for(unsigned i=0;i<=0xFFFF;++i){
        const auto found=care::runtime::resources::resolve_sample_address(ram,static_cast<Word>(i));
        const bool valid=(i&0x4000)&&i!=0xFFFF;
        CHECK(found.has_value()==valid);
        if(found){
            CHECK(found->segment==(i>=0xC000?6:4));
            CHECK(found->offset==((i&0x3FFF)^(i>=0xC000?0x5A5A:0xA5A5)));
        }
    }
    setup_banks(ram);clear_physical(ram);
    CHECK(reset_0258C6(s));
    CHECK(allocate_physical_01C578(s,0xFFFF,0,0,0).value==0xFFFF);
    CHECK(allocate_physical_01C578(s,0x1234,0,0,0).value==0xFFFF);
    CHECK(allocate_physical_01C578(s,0x4001,0xFFFF,10,1).value==0x11);
    CHECK(ram[0x2182]==1&&ram[0x2186]==0x11&&ram[0x223D]==0);
    CHECK(ram[0x2256]==4&&ram[0x2257]==0x3100);
    ram[0x340F]=2;
    CHECK(allocate_physical_01C578(s,0x4002,200,5,1).value==0x22);
    CHECK(ram[0x223D]==127&&ram[0x2257]==0x3200);
    ram[0x340F]=6;
    CHECK(allocate_physical_01C578(s,0xC003,60,20,1).value==0x33);
    CHECK(ram[0x2256]==6&&ram[0x2257]==0x6300);
    ram[0x340F]=14;
    CHECK(allocate_physical_01C578(s,0x4003,80,5,1).value==0xFFFF);
    CHECK(allocate_physical_01C578(s,0x4003,80,4,2).value==0xFFFF);
    CHECK(allocate_physical_01C578(s,0x4003,80,5,2).value==0x32);
    CHECK(ram[0x219B]==0x22&&ram[0x2187]==0x32&&ram[0x2183]==2);
    CHECK(active_physical_01C774(s,0x32).value==1);
    ram[0x340F]=10;
    CHECK(active_physical_01C774(s,0x32).value==0);
    CHECK(ram[0x2183]==0xFFFF&&ram[0x2187]==0xFFFF);
    CHECK(stop_physical_01C710(s,0xF).ok);
    CHECK(ram[0x2182]==0xFFFF&&ram[0x2184]==0xFFFF);

    // Scheduler normal and high-resource paths with zero backend hooks.
    clear_physical(ram);CHECK(reset_0258C6(s));
    auto regular=play_0258EA(s,0x4001,64,3,0);
    CHECK(regular.ok&&regular.value==0x15);
    ram[0x340F]=2;
    CHECK(active_025B1F(s,regular.value).value==1);
    ram[at(8,0x100)]=0x6000;ram[at(8,0x6000)]=0xC002;
    const auto special=play_0258EA(s,0x2100,80,6,0);
    CHECK(special.ok&&special.value==0);
    CHECK(ram[0x219C]==8&&ram[0x219D]==0x6001&&ram[0x219E]==0x22);
    CHECK(ram[0x2256]==6&&ram[0x2257]==0x6200);
    ram[0x340F]=6;
    CHECK(active_025B1F(s,0).value==1&&stop_025B3F(s,0).ok);
    CHECK(ram[0x219E]==0xFFFF&&ram[0x2183]==0xFFFF);
    CHECK(stop_025B3F(s,0xF).ok&&ram[0x2182]==0xFFFF);
    // Exact dispatch arities; the native path cannot be enabled accidentally.
    CHECK(!dispatch(0x00A572,s,std::array<Word,4>{0,2,0x5000,0}).ok);
    CHECK(dispatch(0x00A572,s,std::array<Word,5>{0,2,0x5000,0,64}).ok);
    CHECK(!dispatch(0x01C578,s,std::array<Word,3>{0x4001,0,0}).ok);
    State legacy{ram,{}};
    CHECK(!allocate_physical_01C578(legacy,0x4001,0,0,0).ok);
}
