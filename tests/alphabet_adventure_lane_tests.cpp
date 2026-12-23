#include <care/runtime/RetailAlphabetGameplay.hpp>
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>
using namespace care::runtime;
using namespace care::runtime::startup;
struct TestRouter {
    std::span<Word> r;
    std::vector<shape::Event> events;
    std::vector<std::array<Word,4>> effects;
    bool invoke(delegate::Invocation a) noexcept {
        if(a.target_word==0x01c278&&a.args.size()==7){
            shape::Event e{};std::copy(a.args.begin(),a.args.end(),e.begin());events.push_back(e);return true;
        }
        if(a.target_word==0x026e30&&a.args.size()==3){
            if(a.args[2]<50){const unsigned p=0x1f13+5*a.args[2];if(r[p]==a.args[0]&&r[p+1]==a.args[1])r[p]=r[p+1]=0;}
            return true;
        }
        return false;
    }
    std::optional<std::uint32_t> invoke_value(delegate::Invocation a) noexcept {
        if(a.args.size()!=4)return {};
        if(a.target_word==0x0258ea){
            std::array<Word,4> e{};std::copy(a.args.begin(),a.args.end(),e.begin());effects.push_back(e);return 4;
        }
        if(a.target_word!=0x026e69&&a.target_word!=0x026d55)return {};
        for(unsigned i=0;i<50;++i){
            const unsigned p=0x1f13+5*i;
            if(r[p]||r[p+1])continue;
            r[p]=a.args[0];r[p+1]=a.args[1];r[p+2]=a.target_word==0x026d55?a.args[2]:0;
            r[p+3]=a.args[2];r[p+4]=a.target_word==0x026e69?a.args[3]:0xffff;return i;
        }
        return {};
    }
    void fire(Word slot){assert(slot<50);const unsigned p=0x1f13+5*slot;r[p]=r[p+1]=0;}
};
int main(int argc,char** argv){
    assert(argc==2);std::ifstream f(argv[1],std::ios::binary);assert(f);
    std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(f)),{});
    std::vector<Word> r(bytes.size()/2);for(unsigned i=0;i<r.size();++i)r[i]=Word(bytes[2*i]+256u*bytes[2*i+1]);
    unsigned runs=0,ticks=0,recycled=0,retargets=0,exits=0,pauses=0;
    for(unsigned flags=0;flags<4;++flags)for(unsigned seed=0;seed<16;++seed){
        const bool hard=flags&1,two=flags&2;
        std::fill_n(r.begin(),0x8000,Word(0));r[0x21fd]=Word(flags);r[0x3d2c]=Word(seed);
        assert(reset_records_00DD30(r).ok);r[0xe04]=r[0xe05]=0;r[0xe06]=512;r[0xe07]=320;r[0xdda]=160;r[0xddb]=160;
        assert(alphabet::initialize_02AD74(r));r[0xdd6]=0;r[0xdd7]=40;r[0xdd8]=319;r[0xdd9]=279;
        TestRouter router{r};ShapeSorterServices svc{router,std::span<Word>(r)};
        std::array<std::array<Word,9>,4> lanes{};unsigned id=1;
        for(unsigned l=1;l<=4;++l){
            auto create=[&](unsigned slot,unsigned lane,Word x)->std::optional<std::array<Word,2>>{
                std::array<Word,2> child{};const Word key=Word(id++);
                if(!alphabet_construct_child(r,child,key,0x4444,lane,slot,x,svc))return {};
                return std::array<Word,2>{key,0x4444};};
            assert(alphabet_construct_lane(r,lanes[l-1],Word(id++),0x4444,0x4a2e4 + 7*(l-1),svc,create));
            assert(svc.start(lanes[l-1][0],lanes[l-1][1],0));
        }
        const Word first=r[0x86];
        for(unsigned p=0;p<2;++p){r[0x1f+5*p]=0xffff;if(p&&!two)continue;
            const auto sprite=svc.create(0x32,Word(100+p),0x4444,Word(88+48*p),p?56:278);assert(sprite);
            const unsigned a=0x1c+5*p;r[a]=Word(100+p);r[a+1]=0x4444;r[a+2]=*sprite;r[a+3]=Word(p);r[a+4]=2;
        }
        // Isolate the high-progress run switch in this test fixture.
        r[0x8a]=8;r[0x8b]=8;
        for(unsigned i=0;i<1024;++i){
            r[0x3d2c]=Word(seed+i);
            for(unsigned l=0;l<4;++l){auto& o=lanes[l];const unsigned z=shape::sprite_record(o[0]);
                std::array<Word,6> prior{};for(unsigned k=0;k<6;++k)prior[k]=r[alphabet::lane_slot(l+1,k)+3];
                const auto n=router.events.size();
                router.fire(r[z+11]);
                if(i==10){o[8]=1;const auto y=r[z+6];assert(alphabet_lane_tick(r,o,svc)&&o[8]==2&&r[z+6]==y);
                    // Original 01A954 resumes the deferred animation only.
                    assert(svc.advance(o[0]).has_value());o[8]=0;++pauses;continue;}
                assert(alphabet_lane_tick(r,o,svc));++ticks;
                for(unsigned k=0;k<6;++k){const Word next=r[alphabet::lane_slot(l+1,k)+3];if(prior[k]!=0xffff&&next==0xffff)++recycled;}
                for(unsigned e=n;e<router.events.size();++e){const auto event=router.events[e];
                    if(event[0]==0x2032){const unsigned next=(l+1)&3;assert(event[1]==r[0xa+2*next]&&event[2]==r[0xb+2*next]);
                        assert(alphabet_retarget(r,lanes[next]));++retargets;}
                    else {assert(event[0]==0x2029&&event[3]==6&&event[1]>=100&&event[1]<=101);
                        const unsigned a=0x1c+5*(event[1]-100);assert(r[a+4]==8);r[a+3]=0xffff;++exits;}
                }
            }
        }
        if(hard)assert(r[0x86]!=first&&r[0x90]==2);else assert(r[0x86]==first);
        assert(r[0xd97]==28+(two?2:1));++runs;
    }
    std::cout<<runs<<" scrolling scenes, "<<ticks<<" lane ticks, "<<recycled<<" recycled slots, "<<retargets<<" queued retargets, "<<exits<<" player boundary events, "<<pauses<<" paused lane ticks passed\n";
}
