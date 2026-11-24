#include <care/runtime/RetailColorState.hpp>
#include <care/runtime/RetailColorTimeline.hpp>
#include <care/runtime/RetailFeedbackRecords.hpp>
#include <iostream>
#include <stdexcept>
#define CHECK(x) do { if(!(x)) throw std::runtime_error(#x); } while(false)
using namespace care::runtime::menu_native;
void occupancy(const ColorRoundState& s){
    unsigned mask=0;
    for(auto p:s.players){
        CHECK(p.row>=-1&&p.row<=2&&p.col<4);
        if(p.row>=0){unsigned i=4*p.row+p.col;CHECK(!(mask&(1u<<i)));mask|=1u<<i;}
    }
    for(unsigned i=0;i<12;++i)CHECK(s.words[0x27+i]==((mask&(1u<<i))?0xF:0));
}
bool correct(const ColorRoundState& s,unsigned player){auto p=s.players[player];return p.row>=0&&s.words[0x1B+4*p.row+p.col]==s.words[8];}
int main(){
    unsigned sessions=0,rounds=0,moves=0;
    constexpr std::array<Word,4> directions{1,0x20,2,0x10};
    for(unsigned flags=0;flags<4;++flags)for(unsigned seed=0;seed<65536;seed+=257){
        ColorRoundState s;ColorTimeline t;
        CHECK(s.start(flags,seed)&&t.start(s,seed));
        const auto total=s.words[0x33];Word old=0xFFFF;
        unsigned p1=0,p2=0;
        for(unsigned r=0;r<total;++r){
            CHECK(s.words[8]!=old);old=s.words[8];
            occupancy(s);
            std::array<unsigned,6> counts{};
            for(unsigned i=0;i<12;++i){const auto c=s.words[0x1B+i];CHECK(c<((flags&1)?6:4));++counts[c];}
            for(unsigned i=0;i<6;++i)CHECK(counts[i]==((flags&1)?2u:i<4?3u:0u));
            CHECK(t.tick(s,ColorTiming::reveal*16));CHECK(t.stage==ColorTimeline::Stage::MusicWait);
            CHECK(t.tick(s,t.remaining));CHECK(t.movement_allowed());
            for(unsigned elapsed=0;elapsed<ColorTiming::cutoff;){
                CHECK(s.move(0,directions[(seed+r+elapsed/100)%4]));
                if(flags&2)CHECK(s.move(3,directions[(seed+r+elapsed/100+1)%4]));
                const auto snapshot=s.players;
                unsigned step=std::min(100u,ColorTiming::cutoff-elapsed);
                CHECK(t.tick(s,step));elapsed+=step;occupancy(s);
                for(unsigned i=1;i<4;++i){
                    if(i==3&&(flags&2)){CHECK(snapshot[i].row==s.players[i].row&&snapshot[i].col==s.players[i].col);continue;}
                    if(snapshot[i].row!=s.players[i].row||snapshot[i].col!=s.players[i].col)++moves;
                    if(t.npcs[i].stopped)CHECK(correct(s,i));
                }
            }
            CHECK(!t.movement_allowed()&&t.stage==ColorTimeline::Stage::Locked);CHECK(!s.move(0,2));
            p1+=correct(s,0);p2+=(flags&2)&&correct(s,3);
            CHECK(t.tick(s,ColorTiming::judgement-ColorTiming::cutoff));
            CHECK(s.words[0x43]==p1&&s.words[0x44]==p2&&s.rounds==r+1);
            CHECK(!s.settle());
            CHECK(t.tick(s,ColorTiming::settle(flags&2)-ColorTiming::judgement));++rounds;
        }
        CHECK(t.stage==ColorTimeline::Stage::Done&&color_feedback_screen(s.feedback()));++sessions;
    }
    CHECK(moves>0);std::cout<<sessions<<" actual native state sessions, "<<rounds<<" rounds, "<<moves<<" autonomous movement observations passed\n";
}
