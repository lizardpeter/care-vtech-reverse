#include <care/runtime/RetailVideoStartup.hpp>
#include <array>
#include <stdexcept>
#include <vector>
using namespace care::runtime::startup;
#define CHECK(x) do{if(!(x))throw std::runtime_error(#x);}while(false)
int main(){
    std::vector<Word> memory(0x400000);
    CHECK(!initialize_video_0156BC(memory,0x0E08,0x1108).ok);
    CHECK(GameCompatibleSystemRom::install(memory));
    CHECK(GameCompatibleSystemRom::compatible(memory));
    memory[0x1A591]=0x0054;
    CHECK(system_signature_01A565(memory)==0xFFFF);
    CHECK(system_version_check_01A68C(memory)==0);
    // Actual descriptor at DS=1:A1E3: copy four words 0xC0 times.
    constexpr std::array<Word,8> table{0x2C00,0x00C0,0x0004,0x0000,0x0100,0x0100,0x000C,0x0000};
    std::copy(table.begin(),table.end(),memory.begin()+0x1A1E3);
    auto video=initialize_video_0156BC(memory,0x0E08,0x1108);
    CHECK(video.ok&&video.copied_descriptors==1&&video.copied_words==0x300);
    CHECK(memory[0x2C00]==0&&memory[0x2C01]==0x0100&&memory[0x2C02]==0x0100&&memory[0x2C03]==0x000C);
    CHECK(memory[0x2EFF]==0x000C);
    CHECK(memory[0x2900]==0&&memory[0x29FF]==0);
    CHECK(memory[0x0E08]==0&&memory[0x1108]==0&&memory[0x1109]==0x0F08);
    CHECK(memory[0x0944]==0x1298&&memory[0x1298]==0x9A90&&memory[0x0F08]==0xFFFF);
    CHECK(memory[0x2814]==0x0E08&&memory[0x281A]==0x19&&memory[0x2842]==1);
    CHECK(memory[0x2820]==0&&memory[0x2821]==0&&memory[0x2822]==0);
    CHECK(memory[0x0023]==0x1000&&memory[0x0024]==0);
    CHECK(initialize_video_015980(memory).ok);
    CHECK(memory[0x2B00]==0x7FFF&&memory[0x2BFF]==0x7FFF);
    CHECK(memory[0x2816]==0&&memory[0x2817]==0&&memory[0x2818]==0&&memory[0x2819]==0x0E);
    CHECK(memory[0x1108]==0x1118&&memory[0x1118]==0x9A90);
    CHECK(memory[0x0008]==0&&memory[0x0009]==0xFFFF&&memory[0x0012]==0);
    CHECK(finish_video_startup_0157B5(memory).ok);
    // Original 00AD30 source-pair table and four SPG2xx DMA copies.
    constexpr std::array<Word,8> source_pairs{0x0BEB,0x0008,0x0BFA,0x0008,0x0C19,0x0008,0x0C57,0x0008};
    std::copy(source_pairs.begin(),source_pairs.end(),memory.begin()+0x80C77);
    for(unsigned i=0;i<15;++i)memory[0x80BEB+i]=static_cast<Word>(0x100+i);
    for(unsigned i=0;i<31;++i)memory[0x80BFA+i]=static_cast<Word>(0x200+i);
    for(unsigned i=0;i<31;++i)memory[0x80C19+i]=static_cast<Word>(0x300+i);
    for(unsigned i=0;i<16;++i)memory[0x80C57+i]=static_cast<Word>(0x400+i);
    memory[0x80C19]=0xFFFF;memory[0x80C1B]=0xFFFF;memory[0x80C2D]=0xFFFF;
    memory[0x80C1A]=0x0012;memory[0x80C1C]=0x0013;memory[0x80C2E]=0x000D;
    CHECK(initialize_video_bank_01C478(memory,1).ok);
    CHECK(memory[0x2178]==1&&memory[0x2207]==0x31&&memory[0x2208]==0);
    CHECK(memory[0x20B4]==0x100&&memory[0x20C4]==0&&memory[0x20C5]==0&&memory[0x20CE]==0);
    CHECK(memory[0x20E4]==0xFFFF&&memory[0x20E5]==0x0012);
    CHECK(memory[0x20B1]==0x000D&&memory[0x20B2]==0&&memory[0x20B3]==0);
    CHECK(memory[0x2123]==0x400&&memory[0x2132]==0x40F);
    CHECK(memory[0x3E00]==0x0C67&&memory[0x3E01]==8&&memory[0x3E02]==0&&memory[0x3E03]==0x2133);
    CHECK(memory[0x3D2F]==0);
    auto bad=memory;bad[0x3FFFC7]=0;
    CHECK(!GameCompatibleSystemRom::compatible(bad));
    CHECK(!initialize_video_015980(bad).ok);
}
