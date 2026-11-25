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
    std::vector<unsigned char> b((std::istreambuf_iterator<char>(f)),{});
    std::vector<Word> r(b.size()/2);for(unsigned i=0;i<r.size();++i)r[i]=Word(b[2*i]+256u*b[2*i+1]);
    assert(r[0x4a300]==0&&r[0x4a301]==0); // mode 12 has no scene collision geometry
    unsigned hits=0,wrong=0,goals=0,misses=0,animations=0,returns=0,completed=0;
    for(unsigned settings=0;settings<4;++settings)for(unsigned bank=0;bank<2;++bank)for(unsigned base=0;base<23;++base)for(unsigned parity=0;parity<2;++parity){
        const bool two=settings&2;
        std::fill_n(r.begin(),0x8000,Word(0));r[0x21fd]=Word(settings);r[0x3d2c]=Word(parity);r[0x3d0b]=bank?14:0;
        assert(reset_records_00DD30(r).ok);r[0xe04]=0;r[0xe05]=0;r[0xe06]=512;r[0xe07]=320;r[0xdda]=160;r[0xddb]=160;
        assert(alphabet::initialize_02AD74(r));r[0x86]=Word(base+256*bank);
        TestRouter router{r};ShapeSorterServices svc{router,std::span<Word>(r)};
        auto create=[&](Word group,Word key,Word x,Word y,Word anim){auto s=svc.create(group,key,0x4444,x,y);assert(s&&svc.set_frame(*s,anim,0)&&svc.transfer(*s));return *s;};
        // A legitimate zero-tag collision precedes the typed letter target.
        const auto untyped=create(0x31,1,88,100,0xa);
        const auto letter_sprite=create(0x2f,2,88,100,r[0xb414+base+26*bank]);
        const auto goal=create(0x33,3,288,160,0);
        const auto player=create(0x32,4,48,100,0);
        const auto ignored=shape::sprite_geometry(r,untyped,true);assert(ignored.ok&&ignored.has_box&&!ignored.box.type);
        assert(!shape::sprite_geometry(r,untyped).ok); // Shape Sorter opt-in unchanged
        for(unsigned p=0;p<(two?2u:1u);++p){std::array<Word,16> o{};o[0]=Word(p);const unsigned a=0x1c+5*p;
            r[0xdd6]=0;r[0xdd7]=40;r[0xdd8]=319;r[0xdd9]=279;
            r[a]=4;r[a+1]=0x4444;r[a+2]=player;r[a+3]=0xffff;r[a+4]=4;r[8]=5;r[9]=0x4444;
            assert(svc.position(player,48,100)&&svc.transfer(player));const auto empty=alphabet_post_contact(r,o,svc);assert(empty&&!*empty);++misses;
            for(unsigned lane=1;lane<=4;++lane){
                const unsigned q=alphabet::lane_slot(lane,0);r[q]=2;r[q+1]=0x4444;r[q+2]=letter_sprite;r[q+3]=Word(base+256*bank+lane-1);
                std::array<Word,2> child{0,Word(lane)};
                assert(svc.set_frame(letter_sprite,r[0xb414+base+lane-1+26*bank],0)&&svc.position(letter_sprite,88,100)&&svc.transfer(letter_sprite));
                assert(svc.position(player,88,101)&&svc.set_frame(player,p?5:0,0)&&svc.transfer(player));r[a+4]=4;
                const auto hit=alphabet_post_contact(r,o,svc);assert(hit&&*hit&&r[a+4]==8);
                assert((router.events.back()==shape::Event{0x2004,2,0x4444,4,0x4444,0,0}));
                assert(alphabet_child_contact(r,child,4,0x4444,svc));assert(r[q+3]==0xfffe);
                assert((router.events.back()==shape::Event{0x2029,4,0x4444,2,0,Word(lane-1),0}));
                const auto expected=two?std::array<Word,4>{0x2133,0x2132,0x2131,0x2134}[lane-1]:
                    Word(base+lane-1==25?(parity?0x20a9:0x20df)+bank:(parity?0x2090:0x20c6)+base+lane-1);
                assert(router.effects.back()[0]==expected);
                assert(alphabet_player_contact(r,o,2,0,Word(lane-1),svc)&&r[a+4]==2&&r[a+3]==lane-1);++hits;
                const unsigned z=shape::sprite_record(letter_sprite);assert(r[z+9]==6);
                // Real contact animation advances until its terminal frame.
                for(unsigned n=0;n<100;++n){router.fire(r[z+11]);assert(alphabet_child_tick(r,child,svc));++animations;if(r[z+11]==0xffff){assert(r[z+7]==0x29);break;}assert(n<99);}
                assert(svc.stop(letter_sprite));
                // Wrong letter on lanes 2..4, or consumed/obstacle on lane 1.
                r[q+3]=lane==1?0xfffe:Word(256*bank+(base+lane)%26);
                assert(svc.set_frame(letter_sprite,r[0xb414+base+26*bank],0)&&svc.transfer(letter_sprite));
                assert(svc.position(player,88,101)&&svc.set_frame(player,p?5:0,0)&&svc.transfer(player));r[a+4]=4;
                const auto wrong_hit=alphabet_post_contact(r,o,svc);assert(wrong_hit&&*wrong_hit);
                const auto prior=router.effects.size();assert(alphabet_child_contact(r,child,4,0x4444,svc));
                assert(router.effects.size()==prior&&(router.events.back()==shape::Event{0x2029,4,0x4444,6,0,0,0}));++wrong;
                assert(r[z+9]==0x30);
                for(unsigned n=0;n<100;++n){router.fire(r[z+11]);assert(alphabet_child_tick(r,child,svc));++animations;if(r[z+11]==0xffff){assert(r[z+7]==0x29);break;}assert(n<99);}
                assert(svc.stop(letter_sprite));
                assert(alphabet_player_contact(r,o,6,0,0,svc)&&r[a+4]==6);
                const unsigned player_record=shape::sprite_record(player);
                for(unsigned n=0;n<100;++n){router.fire(r[player_record+11]);assert(alphabet_player_tick(r,o,svc));if(!r[a+4])break;assert(n<99);}
                assert(r[a+4]==0&&r[a+3]==0xffff);++returns;
            }
            assert(svc.position(player,288,170)&&svc.set_frame(player,p?5:0,0)&&svc.transfer(player));r[a+4]=4;
            const auto hit=alphabet_post_contact(r,o,svc);assert(hit&&*hit&&r[a+4]==8);
            assert((router.events.back()==shape::Event{0x2004,3,0x4444,4,0x4444,0,0}));
            assert(alphabet_goal_contact(r,4,0x4444,svc));assert((router.events.back()==shape::Event{0x2029,4,0x4444,1,0,0,0}));
            assert(alphabet_player_contact(r,o,1,0,0,svc));assert((router.events.back()==shape::Event{0x200b,5,0x4444,Word(p),0,0,0}));++goals;
            // Completion is triggered by the terminal animation, not by the contact handler.
            const unsigned player_record=shape::sprite_record(player);r[0x88+p]=0;r[0x89-p]=0;r[0x20+5*(1-p)]=0;
            r[0x2209]=9;r[0x220a]=0x4444;
            for(unsigned n=0;n<100;++n){router.fire(r[player_record+11]);assert(alphabet_player_tick(r,o,svc));if(!r[a+4])break;assert(n<99);}
            assert(r[a+4]==0&&(router.events.back()==shape::Event{0x2003,9,0x4444,shape_rating_mode(alphabet::rating_01942B(settings&1,two,r[0x8a],r[0x8b])),0x0804,1000,0}));++completed;
            assert(svc.stop(player));
        }
    }
    std::cout<<hits<<" real letter contacts, "<<wrong<<" wrong contact branches, "<<goals<<" goal contacts, "<<misses<<" no-contact cases, "<<animations<<" contact animation ticks, "<<returns<<" return arcs, "<<completed<<" terminal ratings passed\n";
}
