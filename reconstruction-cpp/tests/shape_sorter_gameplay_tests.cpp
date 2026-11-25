#include <care/activities/ShapeSorterGameplay.hpp>
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <vector>
#include <iostream>
using namespace care::activities::shape_native;
struct Services {
    std::vector<Event> events;
    std::vector<std::array<Word,3>> starts, positions;
    unsigned advances{},stops{},transfers{},collisions{};
    std::vector<std::array<Word,4>> effects;
    std::vector<std::array<Word,2>> ratings;
    bool effect(Word id,Word gain,Word pan,Word flags){effects.push_back({id,gain,pan,flags});return true;}
    bool rating(Word grade,Word wait){ratings.push_back({grade,wait});return true;}
    bool set_frame(Word h,Word a,Word f){return start(h,a,f);}
    bool running=true, fail_post=false;
    Collision hit{true,{}};
    bool post(const Event& e){events.push_back(e);return !fail_post;}
    bool start(Word h,Word a,Word f){starts.push_back({h,a,f});return true;}
    bool position(Word h,Word x,Word y){positions.push_back({h,x,y});return true;}
    bool transfer(Word){++transfers;return true;}
    bool stop(Word){++stops;return true;}
    std::optional<bool> advance(Word){++advances;return running;}
    Collision collision(Word){++collisions;return hit;}
};
int main(){
    std::vector<Word> ram(0x4000),rom(0xba00);
    std::array<Word,0x23> pair{};
    const std::array<Word,6> draws{0,1,2,3,4,5};
    unsigned checks=0;
    for(Word settings=0;settings<4;++settings){
        ram[0x21fd]=settings;
        unsigned n=settings&1?3:2;
        assert(initialize_02B4C7(ram,std::span(draws).first(2*n),{0,0}));
        assert(ram[0x50]==n&&ram[0x31]==0&&ram[0x3f]==0);
        for(unsigned i=0;i<3;++i){
            assert(ram[0x25+i]==(i<n?2*i:Empty));
            assert(ram[0x33+i]==(i<n?2*i+1:Empty));
            assert(ram[0x2e + i]==(i<n?5:0));
            assert(ram[0x3c+i]==(i<n&&(settings&2)?5:0));
        }
        for(unsigned mask=0;mask<16;++mask)
        for(unsigned p=0;p<2;++p)
        for(Word a=0;a<6;++a)
        for(Word b=0;b<6;++b){
            for(unsigned i=0;i<4;++i){
                const auto base=slot_base(i);
                ram[base]=word(0xa000+i);ram[base+1]=word(0xb000+i);
                ram[base+2]=(mask&(1u<<i))?(i&1?b:a):Empty;
                ram[base+3]=3;
            }
            pair[0x1a]=pair[0x1b]=1;pair[0x1e]=80;pair[0x1f]=192;
            const std::array<Word,2> sides{0,1};
            auto s=select_0232CA(ram,pair,sides,word(p),[](Word n){return std::optional<Word>(word(n-1));});
            assert(s.result!=SpawnResult::Invalid);
            unsigned total=0;for(unsigned i=0;i<4;++i)total+=(mask>>i)&1;
            if(total>=(settings?4u:3u))assert(s.result==SpawnResult::Idle);
            if(s.result==SpawnResult::Ready){
                assert(s.side==1&&s.shape<6&&s.slot<4);
                assert(ram[slot_base(s.slot)+2]==Empty);
                for(unsigned i=s.slot+1;i<4;++i)assert(ram[slot_base(i)+2]!=Empty);
                assert(s.speed==(total>1?(settings&1?4:2+p):3));
                assert((s.event==Event{0x201e,ram[slot_base(s.slot)],ram[slot_base(s.slot)+1],1,0,192,0}));
                Services svc;
                assert(commit_0232CA(ram,pair,s,svc));
                assert(pair[0x1b]==0&&ram[slot_base(s.slot)+2]==s.shape&&svc.events.size()==1);
            }
            ++checks;
        }
    }
    const unsigned b=slot_base(2);
    ram[b]=0xaaaa;ram[b+1]=0xbbbb;ram[b+2]=5;ram[b+3]=3;
    ram[0x10]=0x1111;ram[0x11]=0x2222;rom[0xb9c5]=0x45;
    std::array<Word,8> o{2,0x37};
    Services svc;
    assert(spawn_027F77(ram,o,rom,Event{0x201e,0xaaaa,0xbbbb,1,0,84,0},svc));
    assert((o==std::array<Word,8>{2,0x37,2,1,1,84,40,0}));
    assert((svc.starts.back()==std::array<Word,3>{0x37,0x45,0}));
    o[6]=70;assert(tick_027E98(ram,o,svc));
    assert(o[6]==73&&svc.advances==1&&svc.collisions==0);
    assert((svc.events.back()==Event{0x2010,0x1111,0x2222,1,0,0,0}));
    svc.hit={true,std::array<Word,2>{0xdead,0xbeef}};
    assert(tick_027E98(ram,o,svc));
    assert(o[2]==0&&svc.collisions==1&&svc.advances==1);
    assert((svc.events.back()==Event{0x2004,0xdead,0xbeef,0xaaaa,0xbbbb,5,0}));
    assert(svc.starts.back()[1]==2);
    svc.running=false;assert(tick_027E98(ram,o,svc));
    assert(o[3]==0&&ram[b+2]==Empty&&svc.stops==1&&svc.transfers==1);
    assert((svc.positions.back()==std::array<Word,3>{0x37,0xff80,0xff80}));
    ram[b+2]=4;o[2]=2;o[3]=1;o[6]=214;svc.running=true;
    assert(tick_027E98(ram,o,svc));assert(o[2]==1&&o[6]==217&&svc.starts.back()[1]==3);
    o[7]=1;auto count=svc.advances;assert(tick_027E98(ram,o,svc));assert(o[7]==2&&svc.advances==count);
    svc.running=false;assert(resume_027E6C(ram,o,svc));assert(!o[3]&&!o[7]&&ram[b+2]==Empty);
    assert(!spawn_027F77(ram,o,rom,Event{0x201e},svc));
    // Full coordinator tick; two sprite updates, retarget and spawn.
    ram[0x21fd]=0;
    assert(initialize_02B4C7(ram,std::span(draws).first(4),{0,0}));
    for(unsigned i=0;i<4;++i){ram[slot_base(i)+2]=Empty;}
    pair.fill(0);pair[1]=0x35;pair[0x1a]=pair[0x1b]=1;
    pair[0x1e]=75;pair[0x1f]=191;pair[0x1c]=76;pair[0x1d]=192;
    pair[0x20]=pair[0x21]=1;ram[0x1e]=7;ram[0x1f]=8;
    auto mod0=[](Word){return std::optional<Word>(0);};
    auto parity0=[](){return Word(0);};
    Services moving;
    assert(tick_0232CA(ram,pair,Event{1,0xabcd,0x1234,0x35,0,0,0},moving,mod0,parity0));
    assert(pair[0x1e]==76&&pair[0x1f]==192&&pair[0x1a]==0&&pair[0x1b]==1);
    assert(pair[0x1c]==0x48&&pair[0x20]==Empty&&pair[0x1d]==0xb8&&pair[0x21]==Empty);
    assert(moving.positions.size()==2&&moving.transfers==2&&moving.events.size()==1);
    auto before=pair;
    assert(tick_0232CA(ram,pair,Event{1,0,0,0x35,1,0,0},moving,mod0,parity0));
    assert(pair==before);
    // B97E: wrong shape, correct shape, delayed target publication,
    // and completion for both one-player and two-player games.
    for(Word mode=0;mode<4;++mode)for(Word player=0;player<(mode&2?2:1);++player){
        ram[0x21fd]=mode;const unsigned n=mode&1?3:2;
        assert(initialize_02B4C7(ram,std::span(draws).first(2*n),{0,0}));
        const unsigned base=14*player;
        ram[8+2*player]=0x1234;ram[9+2*player]=0x5678;
        ram[base+0x28]=0x1111;ram[base+0x29]=0x2222;
        const Word target=ram[base+0x25];
        rom[0xb9c6+target]=0x206d;rom[0xb9cc+2*target]=0x2182;
        rom[0xb9ba+ram[base+0x26]]=0x7;
        std::array<Word,8> target_obj{};target_obj[2]=19;target_obj[6]=player;
        Services scoring;
        ram[base+0x2e]=5;
        assert(score_022673(ram,target_obj,rom,Event{0x2004,0,0,0,0,target,1},scoring,mod0,parity0));
        assert(ram[base+0x31]==1&&ram[base+0x2e]==5);
        assert((scoring.events.back()==Event{0x2029,0x1234,0x5678,4,0,0,0}));
        assert(scoring.effects[0][0]==0xc005&&scoring.effects[1][0]==((mode&2)?0x213a:0x2130));
        assert(score_022673(ram,target_obj,rom,Event{0x2004,0,0,0,0,target,0},scoring,mod0,parity0));
        assert(ram[base+0x2e]==4&&ram[base+0x24]==Empty&&target_obj[3]==1&&target_obj[4]==1);
        assert((scoring.events[1]==Event{0x200b,0x1111,0x2222,0,0,0,0}));
        const auto event_count=scoring.events.size();
        assert(score_022673(ram,target_obj,rom,Event{0x2004,0,0,0,0,target,0},scoring,mod0,parity0));
        assert(scoring.events.size()==event_count);
        scoring.running=false;assert(target_tick_022608(ram,target_obj,rom,scoring));
        assert(ram[base+0x24]==1&&!target_obj[3]&&!target_obj[5]);
        // Finish player; an unfinished second player must defer the rating.
        ram[base+0x24]=0;ram[base+0x2e]=1;ram[base+0x2f]=ram[base+0x30]=0;
        const unsigned other=14*(1-player);
        ram[other+0x2e]=1;ram[other+0x2f]=ram[other+0x30]=0;
        assert(score_022673(ram,target_obj,rom,Event{0x2004,0,0,0,0,target,0},scoring,mod0,parity0));
        assert(ram[base+0x24]==Empty&&target_obj[3]==2&&scoring.ratings.empty());
        // Re-arm a final isolated count to exercise the completion branch.
        ram[base+0x24]=0;ram[base+0x2e]=1;ram[other+0x2e]=0;
        assert(score_022673(ram,target_obj,rom,Event{0x2004,0,0,0,0,target,0},scoring,mod0,parity0));
        assert(scoring.ratings.size()==1&&scoring.ratings[0][1]==4000);
    }
    for(Word e1=0;e1<32;++e1)for(Word e2=0;e2<32;++e2){
        assert(completion_grade_022839(false,e1,e2)==(e1<5?2:e1<11?1:0));
        assert(completion_grade_022839(true,e1,e2)==(e1<e2?2:e1==e2?1:0));
    }
    std::cout<<checks<<" candidate states and lifecycle checks passed\n";
}
