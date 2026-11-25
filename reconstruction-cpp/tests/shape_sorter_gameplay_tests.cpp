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
    std::cout<<checks<<" candidate states and lifecycle checks passed\n";
}
