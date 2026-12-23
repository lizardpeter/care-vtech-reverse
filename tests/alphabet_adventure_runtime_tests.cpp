#include <care/runtime/RetailAlphabetScene.hpp>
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
    std::vector<unsigned char> b((std::istreambuf_iterator<char>(f)),{});
    std::vector<Word> r(b.size()/2);for(unsigned i=0;i<r.size();++i)r[i]=Word(b[2*i]+256u*b[2*i+1]);
    unsigned runs=0,wrong=0,ratings=0,choices=0,constructors=0,removals=0,spawns=0,scores=0,lanes=0,launches=0,directions=0;
    for(unsigned flags=0;flags<4;++flags){
        const bool hard=flags&1,two=flags&2;r[0x21fd]=Word(flags);
        for(unsigned n=0;n<65536;++n){
            r[0x3d2c]=Word(n);r[0x3d2d]=0;r[0x3d0b]=n&1?14:0;
            assert(alphabet::initialize_02AD74(r));assert(r[0x88]==(hard?15:10)&&r[0x89]==(two?r[0x88]:0));
            assert(r[0x8a]==0&&r[0x8b]==0&&r[0x90]==0);
            const Word a=Word((n&1)*256+n%(hard?10:7));assert(alphabet::choose_run_02ADAC(r)==a);r[0x86]=a;
            assert(r[0x90]==1);r[0x8a]=8;r[0x8b]=two?7:0;
            if(two||!hard)assert(alphabet::choose_run_02ADAC(r)==a);
            r[0x8b]=8;const Word expected=hard?Word((n&1)*256+13+n%10):a;
            assert(alphabet::choose_run_02ADAC(r)==expected);r[0x86]=expected;
            assert(r[0x90]==(hard?2:1));assert(alphabet::choose_run_02ADAC(r)==expected);
            const auto d=alphabet::distractor_02AE41(r);assert(d&&(*d>>8)==(expected>>8)&&(*d&255)<26&&*d!=expected);
            ++runs;++wrong;
        }
        for(unsigned a=0;a<=15;++a)for(unsigned b=0;b<=15;++b){
            const auto low=hard?6u:4u,mid=hard?11u:7u;
            const auto expected=two?(a<=low&&b<=low?3:a>b?2:a==b?1:0):a<=low?0:a<=mid?1:2;
            assert(alphabet::rating_01942B(hard,two,a,b)==expected);++ratings;
        }
        // Exhaustive 4^6 slot states, for the exact score thresholds and
        // every lane. Invalid combinations with no legal spawn are rejected.
        r[0x86]=3;
        for(unsigned p:{0u,2u,3u,6u,7u,10u,11u,15u})for(unsigned lane=1;lane<=4;++lane)for(unsigned mask=0;mask<4096;++mask){
            r[0x8a]=r[0x8b]=Word(p);std::array<Word,9> o{};o[3]=lane;o[6]=Word(2+lane);
            unsigned free=6;for(unsigned i=0;i<6;++i){const unsigned v=(mask>>(2*i))&3;const Word values[]{0xffff,0xfffe,o[6],25};r[alphabet::lane_slot(lane,i)+3]=values[v];if(!v)free=i;}
            for(unsigned sum=0;sum<3;++sum){r[0x3d2c]=Word(sum);const auto s=alphabet::select_01AC15(r,o);
                if(free==6){assert(!s);continue;}if(!s)continue;
                assert(s->slot==free&&s->animation==(s->letter==0xfffe?0x29:r[0xb414+(s->letter&255)]));
                if(lane==1||(p<3&&!hard&&lane==2))assert(s->letter==o[6]);
                ++choices;
            }
        }
        for(unsigned seed=0;seed<32;++seed){
            std::fill_n(r.begin(),0x8000,Word(0));r[0x21fd]=Word(flags);r[0x3d2c]=Word(seed);
            assert(reset_records_00DD30(r).ok);r[0xe04]=r[0xe05]=0;r[0xe06]=512;r[0xe07]=256;r[0xdda]=160;r[0xddb]=120;
            assert(alphabet::initialize_02AD74(r));r[0x86]=*alphabet::choose_run_02ADAC(r);
            TestRouter router{r};ShapeSorterServices svc{router,std::span<Word>(r)};
            std::array<std::array<Word,16>,2> players{};
            unsigned id=1;for(unsigned base:{0x4a256u,0x4a2acu})for(unsigned i=0;i<12;++i){const unsigned q=base+7*i;const Word d=r[q];if(d==0xb8a1)continue;
                std::vector<Word> o(r[d]);const auto result=alphabet_construct_record(r,o,d,Word(id++),0x4444,q,svc);
                assert(result==ShapeConstruct::Created||result==ShapeConstruct::QueuedRemoval);
                if(d==0xb332)std::copy(o.begin(),o.end(),players[o[0]].begin());
                if(result==ShapeConstruct::QueuedRemoval){++removals;continue;}
                const Word s=d==0xb332?r[0x1e + 5*o[0]]:o[2];assert(shape::owned_sprite(r,s));
                const unsigned z=shape::sprite_record(s);assert(r[z+5]==r[q+3]);
                assert(r[z+7]==r[q+5]&&r[z+8]==r[q+6]);++constructors;
            }
            assert(router.events.size()==(two?1u:10u));
            for(unsigned p=0;p<(two?2u:1u);++p)for(unsigned i=1;i<=15;++i){assert(alphabet_score(r,p,svc));assert(r[0x8a+p]==i);
                const unsigned z=shape::sprite_record(r[0x8c+2*p]);assert(r[z+7]==(i<10?i:1));if(i>=10)assert(r[shape::sprite_record(r[0x8d+2*p])+7]==i%10);++scores;
            }
            r[0xdd6]=0;r[0xdd7]=40;r[0xdd8]=319;r[0xdd9]=279;
            for(unsigned lane=1;lane<=4;++lane){std::array<Word,9> o{};
                const auto create=[&](unsigned slot,unsigned l,Word x)->std::optional<std::array<Word,2>>{
                    std::array<Word,2> child{};const Word key=Word(id++);
                    if(!alphabet_construct_child(r,child,key,0x4444,l,slot,x,svc))return {};
                    assert(child[0]==slot&&child[1]==l);return std::array<Word,2>{key,0x4444};};
                const unsigned q=0x4a2e4 + 7*(lane-1);const Word key=Word(id++);
                assert(alphabet_construct_lane(r,o,key,0x4444,q,svc,create));++lanes;
                assert(o[3]==lane&&r[8+2*lane]==key&&o[4]==(lane&1?1:0xffff));
                assert(o[6]==r[0x86]+lane-1&&o[7]==(lane==4?2:0));
                for(unsigned i=0;i<6;++i){const auto p=alphabet::lane_slot(lane,i);assert(r[p]&&r[p+1]==0x4444&&shape::owned_sprite(r,r[p+2]));
                    if(r[p+3]!=0xffff)++spawns;}
                assert(alphabet_retarget(r,o)&&o[7]==1);
            }
            for(unsigned p=0;p<(two?2u:1u);++p){auto& o=players[p];const unsigned a=0x1c+5*p;
                const auto old=r[0x88+p];assert(alphabet_launch(r,o,svc));++launches;
                assert(r[0x88+p]==old-1&&r[a+4]==3&&r[a+3]==0xffff&&o[2]);
                assert((router.events.back()==shape::Event{0x2034,0,0,Word(p),0,0xffff,0xffff}));
                const unsigned z=shape::sprite_record(r[a+2]);assert(r[z+5]==48&&r[z+6]==(!two?156:p?180:102)&&r[z+9]==(p?0xb:0x13));
                // Explicit attached-state fixture; actual collision handler is not yet connected.
                r[a+4]=2;r[a+3]=0;o[14]=1;
                for(Word dir:{1,2,0x10,0x20}){assert(alphabet_direction(r,o,dir,svc)&&r[a+4]==9&&!o[14]);
                    assert(alphabet_release(r,o,svc)&&r[a+4]==2&&o[14]&&r[z+9]==(p?0x10:0x19));++directions;}
                assert(alphabet_launch(r,o,svc)&&r[0x88+p]==old-1&&r[a+4]==3);++launches;
            }
        }
    }
    std::cout<<runs<<" seed/setting runs, "<<wrong<<" distractors, "<<ratings<<" ratings, "<<choices<<" valid lane selections, "<<constructors<<" serialized constructors, "<<removals<<" queued removals, "<<scores<<" score sprite updates, "<<spawns<<" lane child spawns, "<<lanes<<" lane constructors, "<<launches<<" launch transitions, "<<directions<<" directional transitions passed\n";
}
