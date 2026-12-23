#include <care/runtime/RetailColorTimeline.hpp>
#include <care/runtime/RetailFeedbackRecords.hpp>
#include <algorithm>
#include <stdexcept>
#define CHECK(x) do { if(!(x)) throw std::runtime_error(#x); } while(false)
#include <fstream>
#include <iostream>
#include <vector>
using namespace care::runtime::menu_native;
// Test double for the timeline's explicitly documented round session API.
struct Session {
    enum class Phase {Idle,Reveal,Move,Settled,Finished};
    Phase phase{Phase::Reveal};
    struct Position {int row{-1};unsigned col{};};
    std::array<Position,4> players{};
    std::array<std::uint16_t,0x47> words{};
    unsigned reveal{},rounds{},settings{},moves{},total{6};
    struct Rng {unsigned i{};bool init(unsigned n){i=0;return n==4;}std::optional<unsigned> next(){if(i==4)return {};return i++;}}rng;
    Session(){for(unsigned i=0;i<4;++i)players[i].col=i;words[8]=5;}
    bool reveal_step(){if(phase!=Phase::Reveal)return false;if(++reveal==16)phase=Phase::Move;return true;}
    bool move(unsigned p,unsigned d){if(phase!=Phase::Move)return false;auto& x=players[p];++moves;if(d==0x20)x.row=(x.row+1)%3;return true;}
    bool settle(){if(phase!=Phase::Move)return false;phase=++rounds==total?Phase::Finished:Phase::Settled;return true;}
    bool next_round(){if(phase!=Phase::Settled)return false;phase=Phase::Reveal;reveal=0;for(auto& p:players)p.row=-1;return true;}
};
int main(int argc,char** argv){
    CHECK(argc==2);std::ifstream in(argv[1],std::ios::binary);std::vector<std::uint16_t> rom(0x200000);CHECK(in.read(reinterpret_cast<char*>(rom.data()),rom.size()*2));
    for(auto [address,value]:std::array<std::pair<unsigned,unsigned>,10>{{{0x183cc,0x8c},{0x180b4,0x0bb8},{0x180ea,0x1068},{0x180d8,0x1518},{0x1815f,0x0a8c},{0x18172,0x16a8},{0x18389,0x0dac},{0x18390,0x1388},{0x152f3,0x0258},{0x152f9,0x0514}}}) { if(rom[address]!=value){std::cerr<<std::hex<<address<<":"<<rom[address]<<" expected "<<value<<"\n";return 2;} }
    for(unsigned flag=0;flag<4;++flag)for(unsigned counter=0;counter<65536;counter+=257){
        Session s;s.settings=flag;s.total=flag&1?10:6;ColorTimeline t;CHECK(t.start(s,counter));
        for(unsigned r=0;r<s.total;++r){
            CHECK(t.stage==ColorTimeline::Stage::Reveal);CHECK(t.tick(s,16*ColorTiming::reveal-1));CHECK(s.reveal==15);
            CHECK(t.tick(s,1));CHECK(s.reveal==16&&t.stage==ColorTimeline::Stage::MusicWait&&!t.movement_allowed());
            const auto wait=t.remaining;CHECK(t.tick(s,wait-1));CHECK(!t.movement_allowed());CHECK(t.tick(s,1)&&t.movement_allowed());
            CHECK(t.tick(s,ColorTiming::cutoff-1)&&t.movement_allowed());CHECK(t.tick(s,1)&&!t.movement_allowed()&&s.words[0x35]==1);
            CHECK(t.tick(s,ColorTiming::judgement-ColorTiming::cutoff-1));CHECK(s.rounds==r);
            CHECK(t.tick(s,1)&&s.rounds==r+1);CHECK(t.tick(s,ColorTiming::settle(flag&2)-ColorTiming::judgement));
        }
        CHECK(t.stage==ColorTimeline::Stage::Done&&!t.running()&&s.phase==Session::Phase::Finished&&s.moves>0);
        CHECK(t.tick(s,100)&&s.rounds==s.total);CHECK(!t.tick(s,65537));
    }
    Session s;ColorNpc n;s.players[1]={0,1};s.words[0x1c]=s.words[8];CHECK(n.advance(s,1)&&n.stopped&&s.moves==0);
    const std::array<unsigned,4> modes{0x21,0x22,0x23,0x26},counts{17,14,15,13},sprite_counts{26,27,19,24};
    const unsigned group=(unsigned(rom[0xadf5+2*0x4b])<<16)|rom[0xadf6+2*0x4b];CHECK(rom[0x29727]==0x4b&&rom[0x29729]==0xf040&&rom[0x2972a]==0xf062);
    for(unsigned i=0;i<4;++i){auto r=read_feedback_records(rom,modes[i]);CHECK(r&&r->count==counts[i]);unsigned sprites=0;
        for(unsigned j=0;j<r->count;++j){const auto a=r->entries[j].animation;CHECK(a<rom[group+2]&&rom[group+3+2*a]==a);const unsigned sequence=group+rom[group+4+2*a];const unsigned h=sequence+rom[sequence+2];sprites+=rom[h+7];}
        CHECK(sprites==sprite_counts[i]);auto bad=rom;bad[r->resource+0x12f]=0;CHECK(!read_feedback_records(bad,modes[i]));
    }
    CHECK(!read_feedback_records(rom,0x13));CHECK(!read_feedback_records(std::span(rom).first(0xada7),0x21));
    std::cout<<"1024 timed test sessions, 8192 rounds, verified ROM timer constants and 59 feedback records passed\n";
}
