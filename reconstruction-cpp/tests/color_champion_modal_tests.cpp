#include <care/runtime/NativeHostSession.hpp>
#include <care/runtime/RetailObjectHeap.hpp>
#include <care/runtime/RetailColorRules.hpp>
#include <iostream>
#include <stdexcept>
using namespace care::runtime;
using K=host_native::Input;
using Word=host_native::Word;
#define CHECK(x) do {if(!(x))throw std::runtime_error(std::string(#x)+" at line "+std::to_string(__LINE__));}while(false)
static void run(const char* path,bool hard,bool two){
    host_native::Session s;CHECK(s.open(path,true));auto& r=s.ram;
    auto fail=[&](){std::cerr<<s.error<<" mode="<<std::hex<<s.mode()<<" blocked="<<s.blocked<<" parent="<<s.router.blocked_parent<<" target="<<s.router.blocked_target<<std::dec<<"\n";throw std::runtime_error("runtime stopped");};
    auto advance=[&](unsigned n){if(!s.advance(n))fail();};
    auto until=[&](Word mode){for(unsigned i=0;i<10000&&s.mode()!=mode;++i)advance(1);CHECK(s.mode()==mode);};
    auto tap=[&](K k,unsigned p=0){if(!s.key(k,true,p)||!s.key(k,false,p))fail();};
    until(0x1d);tap(K::Down);tap(K::Confirm);until(0x1a);if(hard)tap(K::Down);tap(K::Confirm);until(0x1c);if(two)tap(K::Down);tap(K::Confirm);until(0x1b);
    for(unsigned i=0;i<3;++i)tap(K::Right);tap(K::Confirm);until(0x13);advance(16);
    CHECK((r[0x21fd]&3)==Word(hard+2*two));CHECK(s.receiver(0).table==0xb97c);
    RetailObjectHeap heap;CHECK(heap.bind_existing(r)&&heap.valid_chain());
    auto state=[&]<unsigned N>(Word desc,unsigned instance=0){
        for(unsigned i=0;i<r[startup::RegistryCount];++i){const auto p=startup::record_at(i);if(r[p]!=desc)continue;if(instance){--instance;continue;}
            auto h=r[p+4];auto ptr=heap.lock(h);CHECK(ptr);std::array<Word,N> o{};std::copy_n(r.begin()+*ptr,N,o.begin());CHECK(heap.unlock(h)!=RetailObjectHeap::ReleaseResult::Missing);return o;
        }throw std::runtime_error("missing descriptor");
    };
    auto round=[&](){return state.operator()<19>(0xb9d8);};
    auto player=[&](unsigned p){return state.operator()<26>(0xb3a8,p);};
    auto wait_slot=[&](unsigned k){for(unsigned i=0;i<50000&&round()[k]==0xffff;++i)advance(1);CHECK(round()[k]!=0xffff);};
    unsigned pauses=0;
    auto pause=[&](bool zone,bool back_cancel,unsigned opener=0){
        const auto before=round();const auto a=player(0),b=player(3);const auto p0=0x655+16u*a[11],p1=0x655+16u*b[11];
        const std::array<Word,4> positions{r[p0+5],r[p0+6],r[p1+5],r[p1+6]};const std::array<Word,3> scores{r[0x34],r[0x43],r[0x44]};
        constexpr std::array<unsigned,6> slots{0,1,2,3,5,6};
        std::array<Word,6> expected{};for(unsigned i=0;i<slots.size();++i){const Word slot=before[slots[i]];
            if(slot!=0xffff){CHECK(slot<50);const auto q=0x1f13+5u*slot;const Word time=(r[q]==before[16]&&r[q+1]==before[17])?Word(r[q+3]*4):0;expected[i]=time<=99?200:time;}}
        const Word count=r[0xd97];CHECK(s.refresh());const auto frame=s.frame.pixels;
        tap(zone?K::Zone:K::Back,opener);CHECK(r[0x21fb]||r[0x21fc]);CHECK(s.receiver(0).table==0xbf65);if(two)CHECK(s.receiver(1).table==0xbf63);
        CHECK(s.refresh()&&s.frame.pixels!=frame&&r[0xd97]==count+1);
        auto paused=round();CHECK(paused[18]==1&&paused[4]==before[4]);
        for(unsigned i=0;i<slots.size();++i){CHECK(paused[slots[i]]==0xffff);CHECK(paused[7+i]==expected[i]);}
        for(unsigned i=0;i<4;++i)CHECK(player(i)[14]>=1);
        tap(K::Help);advance(400);CHECK(s.mode()==0x13&&heap.valid_chain());
        CHECK((std::array<Word,4>{r[p0+5],r[p0+6],r[p1+5],r[p1+6]}==positions));
        CHECK((std::array<Word,3>{r[0x34],r[0x43],r[0x44]}==scores));CHECK(round()[13]==before[13]);
        if(back_cancel)tap(K::Back);else tap(K::Confirm);
        CHECK(!r[0x21fb]&&!r[0x21fc]&&s.receiver(0).table==0xb97c&&r[0xd97]==count);if(two)CHECK(s.receiver(1).table==0xb97a);
        auto after=round();CHECK(!after[18]);for(unsigned i=0;i<slots.size();++i)CHECK((after[slots[i]]==0xffff)==(paused[7+i]==0));
        for(unsigned i=0;i<4;++i)CHECK(!player(i)[14]);
        ++pauses;
    };
    wait_slot(4);pause(false,false); // reveal
    wait_slot(2);pause(true,true,two?1:0); // music/target countdown
    wait_slot(1);pause(false,true); // round deadline
    // Pause in an actual jump, not just on a static waiting screen.
    const auto initial=player(0);CHECK(initial[0]==0x17&&!r[0x35]);
    constexpr std::array<K,4> keys{K::Left,K::Right,K::Up,K::Down};
    constexpr std::array<Word,4> dirs{1,2,0x10,0x20};
    bool launched=false;
    for(unsigned i=0;i<4&&!launched;++i){
        menu_native::ColorPosition pos{static_cast<std::int16_t>(initial[5]),initial[6]};
        std::array<Word,0x35> copy{};std::copy_n(r.begin(),copy.size(),copy.begin());
        const auto move=menu_native::color_move_014FE7(copy,pos,dirs[i]);
        if(move.valid&&move.moved){tap(keys[i]);launched=true;}
    }
    CHECK(launched&&player(0)[0]==0x1d);advance(4);CHECK(player(0)[0]==0x1d);
    pause(true,false);for(unsigned i=0;i<1000&&player(0)[0]==0x1d;++i)advance(1);CHECK(player(0)[0]!=0x1d);
    const Word deadline=round()[1];CHECK(deadline<50);
    for(unsigned i=0;i<1000&&r[0x1f16+5u*deadline]>24;++i)advance(1);
    CHECK(round()[1]==deadline&&r[0x1f16+5u*deadline]&&r[0x1f16+5u*deadline]<=24);
    pause(false,false); // exact <=99 logical-time clamp
    wait_slot(3);pause(true,false); // score and lock timers
    wait_slot(0);pause(false,false); // rating/next board hold
    for(unsigned i=0;i<150000&&s.mode()==0x13;++i)advance(1);
    CHECK(startup::rating_mode(s.mode())&&r[0x34]==(hard?10:6));
    CHECK(s.mode()==menu_native::color_feedback_mode(menu_native::color_rating_018469(r[0x21fd],r[0x43],r[0x44])));
    tap(K::Confirm);until(0x1e);tap(K::Confirm);until(0x13);advance(16);
    CHECK(!r[0x34]&&!r[0x43]&&!r[0x44]);
    tap(K::Back);tap(K::Down);tap(K::Confirm);until(0x1b);CHECK(heap.valid_chain());
    tap(K::Confirm);until(0x13);advance(16);CHECK(r[0x34]==0&&r[0x43]==0&&r[0x44]==0);tap(K::Zone);tap(K::Down);tap(K::Confirm);until(0x1a);
    CHECK(!s.router.external_invocations&&!s.router.blocked_target&&heap.valid_chain());
    std::cout<<"hard="<<hard<<" two="<<two<<" phases="<<pauses<<" native="<<s.router.native_invocations<<" handlers="<<s.handlers<<"\n";
}
int main(int argc,char** argv){CHECK(argc==2);for(bool hard:{false,true})for(bool two:{false,true})run(argv[1],hard,two);}
