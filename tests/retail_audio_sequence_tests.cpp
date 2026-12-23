#include <care/audio/RetailEffectScheduler.hpp>
#include <array>
#include <cstdint>
#include <stdexcept>
#include <vector>
using namespace care::audio::retail;
#define CHECK(e) do { if(!(e))throw std::runtime_error(#e); } while(false)
namespace {
constexpr std::uint32_t at(Word bank,Word offset){return (std::uint32_t(bank)<<16)|offset;}
constexpr unsigned rec(unsigned i){return 0x219C+7*i;}
void pair(std::span<Word> r,Word bank,Word off,Word lo,Word hi){
    r[at(bank,off)]=lo;r[at(bank,static_cast<Word>(off+1))]=hi;
}
void setup(std::span<Word> r){
    r[0x2178]=0;
    pair(r,0,0xFFC8,0x1000,8);
    pair(r,8,0x1004,0x2000,3);
    for(Word i=0;i<8;++i){
        const Word off=static_cast<Word>(0x3000+32*i);
        pair(r,3,static_cast<Word>(0x2000+2*i),off,4);
        r[at(4,off)+8]=1000;
    }
    for(unsigned i=0;i<16;++i)r[0xA229+i]=static_cast<Word>(1u<<i);
}
void sequence(std::span<Word> r,unsigned i,Word voice,Word off,Word finished){
    const auto b=rec(i);
    r[b]=8;r[b+1]=off;r[b+2]=voice;r[b+3]=64;
    r[b+4]=20;r[b+5]=2;r[b+6]=finished;
}
}
int main(){
    std::vector<Word> r(0x400000);
    State s{r,{},true};
    setup(r);
    CHECK(dispatch(0x01C442,s,{}).ok);
    CHECK(r[0x3D2E]==1&&r[0x220D]==0x0FF0&&(r[0x3401]&127)==127);
    for(unsigned i=0;i<4;++i){
        CHECK(r[0x2179+i]==0xFFFF&&r[0x2181+i]==0xFFFF);
        CHECK(r[0x2185+i]==0xFFFF&&r[0x2189+i]==0xFFFF);
    }
    CHECK(r[0x2199]==0xFFFF&&r[0x219A]==0&&r[0x219B]==0xFFFF);
    CHECK(reset_0258C6(s));

    // Gain writes preserve the upper bits and affect every matching record.
    for(Word channel=0;channel<16;++channel){
        r[0x2189]=0;r[0x2185]=0x5555;r[0x2181]=channel;
        r[0x2189+1]=0;r[0x2185+1]=0x5555;r[0x2181+1]=static_cast<Word>((channel+1)%16);
        auto a=0x3003+16u*channel,b=0x3003+16u*((channel+1)%16);
        r[a]=0xA580;r[b]=0x5A80;
        CHECK(set_voice_volume_01C68A(s,0x5555,0xFFFF).ok);
        CHECK(r[a]==0xA580&&r[b]==0x5A80);
        CHECK(set_voice_volume_01C68A(s,0x5555,64).ok);
        CHECK(r[a]==0xA5C0&&r[b]==0x5AC0);
        CHECK(set_voice_volume_01C68A(s,0x5555,32767).ok);
        CHECK(r[a]==0xA5FF&&r[b]==0x5AFF);
        CHECK(set_voice_volume_01C68A(s,0xF,0).ok&&r[a]==0xA5FF);
    }
    r[0x2181+1]=16;
    const auto saved=r[0x30F3];
    CHECK(!set_voice_volume_01C68A(s,0x5555,0).ok&&r[0x30F3]==saved);
    CHECK(initialize_audio_01C442(s).ok);
    CHECK(reset_0258C6(s));

    const auto first=allocate_physical_01C578(s,0x4001,64,10,1);
    CHECK(first.ok&&first.value!=0xFFFF);
    sequence(r,0,first.value,0x7000,0);
    r[at(8,0x7000)]=0x4002;
    r[at(8,0x7001)]=0xFFFE;r[at(8,0x7002)]=0x7777;
    r[at(8,0x7003)]=0x4003;r[at(8,0x7004)]=0xFFFF;
    r[0x340F]=2;
    CHECK(tick_sequences_025A33(s).ok&&r[rec(0)+1]==0x7000);
    r[0x340F]=0;
    CHECK(tick_sequences_025A33(s).ok);
    CHECK(r[rec(0)+1]==0x7001&&r[rec(0)+2]==0x21);
    CHECK(tick_sequences_025A33(s).ok);
    CHECK(r[rec(0)+1]==0x7003&&r[rec(0)+6]==0xFFF4);
    CHECK(tick_sequences_025A33(s).ok);
    CHECK(r[rec(0)+1]==0x7004&&r[rec(0)+2]==0x31&&r[rec(0)+6]==0xFFF4);
    CHECK(tick_sequences_025A33(s).ok);
    CHECK(r[rec(0)+1]==0x7005&&r[rec(0)+2]==0xFFFF&&r[rec(0)+6]==0);

    // Positive countdown and the original signed <=0 branch.
    sequence(r,1,0x1234,0x7010,3);
    r[at(8,0x7010)]=0xFFFF;
    CHECK(tick_sequences_025A33(s).ok&&r[rec(1)+6]==2);
    CHECK(tick_sequences_025A33(s).ok&&r[rec(1)+6]==1);
    CHECK(tick_sequences_025A33(s).ok&&r[rec(1)+2]==0xFFFF);
    sequence(r,2,0xF,0x7020,0);
    CHECK(tick_sequences_025A33(s).ok&&r[rec(2)+2]==0xFFFF);
    CHECK(r[rec(2)+1]==0x7020);

    // All three physical slots busy: replacement invalidates the old
    // logical sequence, not the sequence that started the new sample.
    CHECK(initialize_audio_01C442(s).ok);
    CHECK(reset_0258C6(s));
    r[0x340F]=0;
    const auto old=allocate_physical_01C578(s,0x4001,64,1,1);
    CHECK(old.ok&&old.value==0x11);
    r[0x340F]=2;
    CHECK(allocate_physical_01C578(s,0x4002,64,5,1).value==0x22);
    r[0x340F]=6;
    CHECK(allocate_physical_01C578(s,0x4003,64,5,1).value==0x33);
    r[0x340F]=14;
    sequence(r,0,0x9999,0x7030,1);
    sequence(r,1,old.value,0x7040,0);
    r[at(8,0x7030)]=0x4004;
    CHECK(tick_sequences_025A33(s).ok);
    CHECK(r[rec(0)+2]==0x41&&r[rec(1)+2]==0xFFFF);
    CHECK(r[rec(1)+6]==0&&r[0x219B]==old.value);
    // Shutdown also releases the separately selected music handle.
    r[0x2199]=0x1234;r[0x219A]=3;r[0x2232]|=1;
    CHECK(dispatch(0x01C496,s,{}).ok);
    CHECK(r[0x2199]==0xFFFF&&r[0x219A]==0);
    for(unsigned i=1;i<4;++i)CHECK(r[0x2189+i]==0xFFFF);
    CHECK(!dispatch(0x025A33,s,std::array<Word,1>{0}).ok);
    State callback_mode{r,{},false};
    CHECK(!tick_sequences_025A33(callback_mode).ok);
    State short_memory{std::span<Word>(r).first(0xFFFF),{},true};
    CHECK(!initialize_audio_01C442(short_memory).ok);
}
