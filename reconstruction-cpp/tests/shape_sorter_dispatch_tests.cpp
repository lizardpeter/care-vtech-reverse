#include <care/activities/ShapeSorterDispatch.hpp>
#include <cassert>
#ifdef NDEBUG
#undef NDEBUG
#include <cassert>
#endif
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>
using namespace care::activities::shape_native;
struct Services {
    std::vector<Event> events;
    std::vector<std::array<Word,2>> ratings;
    std::vector<std::array<Word,4>> effects;
    Collision hit{true,{}};
    bool active=true;
    bool post(const Event& e){events.push_back(e);return true;}
    bool start(Word,Word,Word){return true;}
    bool set_frame(Word,Word,Word){return true;}
    bool position(Word,Word,Word){return true;}
    bool transfer(Word){return true;}
    bool stop(Word){return true;}
    std::optional<bool> advance(Word){return active;}
    Collision collision(Word){return hit;}
    bool effect(Word a,Word b,Word c,Word d){effects.push_back({a,b,c,d});return true;}
    bool rating(Word a,Word b){ratings.push_back({a,b});return true;}
    std::optional<Word> timer(Word a,Word b,Word c,Word d){assert(a==0x1234&&b==0x2345&&c==100&&d==1);return 7;}
};
int main(int argc,char** argv) {
    assert(argc==2); std::ifstream f(argv[1],std::ios::binary);assert(f);
    std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(f)),{});
    assert(bytes.size()>=0x600000);
    std::vector<Word> rom(bytes.size()/2);
    for(unsigned i=0;i<rom.size();++i)rom[i]=word(bytes[2*i]+256u*bytes[2*i+1]);
    for(const auto& b:bindings){
        bool found=false;
        for(unsigned i=0;i<rom[b.descriptor+1];++i){
            const unsigned p=b.descriptor+4+2*i;
            if(rom[p]!=b.event)continue;
            const unsigned s=rom[p+1];
            assert(((std::uint32_t(rom[s])<<16)|rom[s+1])==b.handler);found=true;
        }
        assert(found);
    }
    unsigned rounds=0,hits=0;
    for(Word settings=0;settings<4;++settings)for(unsigned seed=0;seed<32;++seed){
        std::vector<Word> ram(0x4000);ram[0x21fd]=settings;ram[0x2308]=word(seed*997);
        ram[0x3d2c]=word(seed);ram[0x10]=0x1234;ram[0x11]=0x2345;
        ram[0x1e]=1;ram[0x1f]=2;ram[0x66a]=76;ram[0x67a]=192;
        assert(initialize_from_ram_02B4B5(ram));
        Services svc; std::array<Word,0x23> coordinator{};coordinator[0x1a]=coordinator[0x1b]=1;
        auto run=[&](Word cls,std::uint32_t fn,std::span<Word> obj,const Event& e){assert(dispatch(cls,fn,ram,obj,rom,e,svc)==Dispatch::Completed);};
        run(0xb8e1,0x0231cf,coordinator,{0x201a,0x1234,0x2345,0,0,0,0});
        assert(coordinator[1]==7&&coordinator[0x1e]==76&&coordinator[0x1f]==192);
        assert(dispatch(0xb8e1,0x0232ca,ram,coordinator,rom,{0x2010,0,0,0,0,0,0},svc)==Dispatch::Unhandled);
        run(0xb8e1,0x023238,coordinator,{0x2014,0,0,0,0,0,0});
        run(0xb8e1,0x023241,coordinator,{0x2015,0,0,0,0,0,0});
        for(unsigned i=0;i<4;++i){const unsigned b=slot_base(i);ram[b]=word(0x5000+i);ram[b+1]=0x6000;ram[b+2]=Empty;}
        std::array<std::array<Word,8>,2> target{};target[0][2]=8;target[1][2]=9;target[1][6]=1;
        for(unsigned player=0;player<((settings&2)?2u:1u);++player){
            const unsigned b=14*player;
            unsigned n=0;
            while(remaining(ram,player)){
                assert(++n<=15);
                const Word index=ram[b+0x24];assert(index!=Empty);
                const Word shape=ram[b+0x25+index];
                // Collision injection is deliberate: this test verifies the event
                // and state chain, not the unresolved engine collision service.
                const unsigned slot=slot_base(0);ram[slot+2]=shape;ram[slot+3]=3;
                std::array<Word,8> falling{0,3};svc.active=true;
                run(0xbab8,0x027f77,falling,{0x201e,ram[slot],ram[slot+1],0,0,76,0});
                falling[6]=70;
                run(0xbab8,0x027e98,falling,{0x103,ram[slot],ram[slot+1],0,0,0,0});
                const auto ready=svc.events.back();assert(ready[0]==0x2010);
                run(0xb8e1,0x0232bd,coordinator,ready);assert(coordinator[0x1a]);
                svc.hit={true,std::array<Word,2>{word(0x7000+player),0x7001}};
                run(0xbab8,0x027e98,falling,{0x103,ram[slot],ram[slot+1],0,0,0,0});
                const auto hit=svc.events.back();assert(hit[0]==0x2004&&hit[5]==shape);
                const Word before=remaining(ram,player);
                run(0xb97e,0x022673,target[player],hit);assert(remaining(ram,player)==before-1);
                svc.active=false;
                run(0xb97e,0x022608,target[player],{0x103,0,0,0,0,0,0});
                run(0xbab8,0x027e98,falling,{0x103,0,0,0,0,0,0});assert(ram[slot+2]==Empty);
                ++hits;
            }
            assert(n==((settings&1)?15u:10u));
        }
        assert(svc.ratings.size()==1&&svc.ratings[0][0]==((settings&2)?1:2));
        assert(ram[0x31]==0&&ram[0x3f]==0);++rounds;
    }
    std::cout<<bindings.size()<<" cartridge handler bindings, "<<rounds<<" complete event traces, "<<hits<<" correct collision events\n";
}
