#include <care/runtime/NativeHostSession.hpp>
#include <care/runtime/RetailAlphabetGameplay.hpp>
#include <iostream>
#include <stdexcept>
using namespace care::runtime;
using K=host_native::Input;
using Word=host_native::Word;
#define CHECK(x) do {if(!(x))throw std::runtime_error(#x);}while(false)
struct Totals {unsigned games{},launches{},attaches{},goals{},returns{},ratings[4]{};std::uint64_t native{},handlers{};};
static void run(const char* path,bool hard,bool two,unsigned delay,Totals& totals){
    host_native::Session s;CHECK(s.open(path,two));auto& r=s.ram;
    auto fail=[&](){std::cerr<<s.error<<" mode="<<std::hex<<s.mode()<<" blocked="<<s.blocked<<" parent="<<s.router.blocked_parent<<" target="<<s.router.blocked_target<<" event="<<r[0x22c2]<<" payload="<<r[0x22c5]<<","<<r[0x22c6]<<std::dec<<"\n";throw std::runtime_error("runtime stopped");};
    auto advance=[&](unsigned n){if(!s.advance(n))fail();};
    auto until=[&](Word mode){for(unsigned i=0;i<5000&&s.mode()!=mode;++i)advance(1);CHECK(s.mode()==mode);};
    auto tap=[&](K k,unsigned p=0){if(!s.key(k,true,p)||!s.key(k,false,p))fail();};
    auto render=[&](){if(!s.refresh())fail();CHECK(s.frame.ok());};
    until(0x1d);tap(K::Down);tap(K::Confirm);until(0x1a);if(hard)tap(K::Down);tap(K::Confirm);advance(101);
    if(s.mode()==0x1c){if(two)tap(K::Down);tap(K::Confirm);until(0x1b);}
    CHECK(s.mode()==0x1b);tap(K::Confirm);until(0x12);advance(101+delay);render();
    const unsigned count=hard?15:10;CHECK((r[0x21fd]&3)==unsigned(hard|(two?2:0))&&r[0x88]==count&&r[0x89]==(two?count:0));
    CHECK(s.held_receiver(0)&&s.held_receiver(1)==two);
    RetailObjectHeap heap;CHECK(heap.bind_existing(r)&&heap.valid_chain());
    const auto registry=r[startup::RegistryCount],sprites=r[0xd97];CHECK(registry==(two?50:41)&&sprites==(two?47:38));
    auto xy=[&](unsigned p){const auto z=startup::shape::sprite_record(r[0x1e +5*p]);return std::array<Word,2>{r[z+5],r[z+6]};};
    // Initial launch through the actual input receiver. Freeze midflight,
    // confirm the original modal owns input, then resume the native timers.
    tap(K::Confirm);CHECK(r[0x88]==count-1&&r[0x20]==3);advance(24);
    tap(K::Back);CHECK(r[0x21fb]&&r[0x22cd]==0xbf65);auto before=xy(0);advance(100);CHECK(xy(0)==before&&r[0x20]==3);
    tap(K::Confirm);CHECK(!r[0x21fb]&&s.held_receiver(0));render();
    unsigned launches=1,attaches=0,returns=0;std::array<Word,2> last_state{r[0x20],r[0x25]};
    std::array<unsigned,2> next_launch{0,0};std::array<bool,2> directions{};
    // Read-only agent: launch when idle, relaunch on attachment. Delay
    // varies the lane phase; never alter positions, RNG, counters or events.
    for(unsigned i=0;i<180000&&s.mode()==0x12;++i){
        for(unsigned p=0;p<(two?2u:1u);++p){const unsigned a=0x1c+5*p;const Word state=r[a+4];
            if(state==0&&last_state[p]==6){++returns;next_launch[p]=i+delay+13*p;}
            last_state[p]=state;
            if(!state&&r[0x88+p]&&i>=next_launch[p]){tap(K::Confirm,p);++launches;}
            else if(state==2){
                if(!directions[p]){
                    // Actual held-direction state and release (including
                    // focus-loss release); no synthetic movement in RAM.
                    const auto previous=s.inputs;
                    CHECK(s.key(K::Right,true,p));CHECK(r[a+4]==9);
                    CHECK(s.key(K::Right,true,p)&&s.inputs==previous+1);
                    advance(8);CHECK(s.release_all()&&r[a+4]==2);
                    CHECK(s.key(K::Right,false,p)&&s.inputs==previous+2);directions[p]=true;
                }
                tap(K::Confirm,p);++attaches;
            }
        }
        advance(1);
        if(i%4096==0){render();CHECK(heap.valid_chain());}
    }
    CHECK(startup::rating_mode(s.mode()));render();
    CHECK(r[0x88]==0&&r[0x89]==0&&launches==count*(two?2u:1u));
    CHECK(attaches&&directions[0]);
    const Word grade=startup::alphabet::rating_01942B(hard,two,r[0x8a],r[0x8b]);
    CHECK(s.mode()==startup::shape_rating_mode(grade));const unsigned goals=r[0x8a]+r[0x8b];
    CHECK(goals<=launches&&heap.valid_chain()&&!s.router.external_invocations&&!s.router.blocked_target);
    CHECK(s.audio_ready&&!s.audio_bridge.errors&&s.audio_bridge.grouped>0);
    std::array<std::int16_t,9600> pcm{};s.mixer.render(pcm);CHECK(std::any_of(pcm.begin(),pcm.end(),[](auto x){return x!=0;}));
    tap(K::Confirm);until(0x1e);tap(K::Confirm);until(0x12);advance(100);render();
    CHECK(r[0x88]==count&&r[0x89]==(two?count:0)&&!r[0x8a]&&!r[0x8b]&&!r[0x20]&&!r[0x25]);
    CHECK(r[startup::RegistryCount]==registry&&r[0xd97]==sprites&&heap.valid_chain());
    tap(K::Zone);CHECK(r[0x21fb]);tap(K::Down);tap(K::Confirm);until(0x1a);render();
    CHECK(heap.valid_chain()&&!s.router.external_invocations&&!s.router.blocked_target&&!r[0x21fb]);
    ++totals.games;totals.launches+=launches;totals.attaches+=attaches;totals.goals+=goals;totals.returns+=returns;++totals.ratings[grade];totals.native+=s.router.native_invocations;totals.handlers+=s.handlers;
    std::cout<<"hard="<<hard<<" two="<<two<<" delay="<<delay<<" launches="<<launches<<" relaunches="<<attaches<<" goals="<<goals<<" returns="<<returns<<" rating="<<grade<<" native="<<s.router.native_invocations<<" handlers="<<s.handlers<<"\n"<<std::flush;
}
int main(int argc,char** argv){CHECK(argc==2||argc==5);Totals totals;
    if(argc==5)run(argv[1],std::stoi(argv[2]),std::stoi(argv[3]),std::stoi(argv[4]),totals);
    else for(bool hard:{false,true})for(bool two:{false,true})for(unsigned delay:{0u,60u,120u,180u})run(argv[1],hard,two,delay,totals);
    std::cout<<totals.games<<" complete Alphabet Adventure runs, "<<totals.launches<<" launches, "<<totals.attaches<<" relaunches, "<<totals.goals<<" goals, "<<totals.returns<<" return arcs, "<<totals.native<<" native calls, "<<totals.handlers<<" handlers, ratings ["<<totals.ratings[0]<<','<<totals.ratings[1]<<','<<totals.ratings[2]<<','<<totals.ratings[3]<<"]\n";
}
