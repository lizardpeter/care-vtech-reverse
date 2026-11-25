#include <care/runtime/RetailBootProbe.hpp>
#include <care/runtime/RetailEventStep.hpp>
#include <care/runtime/RetailNativeRouter.hpp>
#include <care/runtime/RetailSystemRom.hpp>
#include <care/runtime/RetailShapeSorterScene.hpp>
#include <algorithm>
#include <array>
#include <fstream>
#include <iostream>
#include <span>
#include <stdexcept>
#include <vector>

using namespace care::runtime;
using Word=delegate::Word;
#define CHECK(x) do {if(!(x))throw std::runtime_error(#x);}while(false)

namespace {
struct Result { unsigned catches{}, errors{}, handlers{}; std::uint64_t native{}; };
Result run(std::span<const unsigned char> bytes, unsigned board, bool hard, bool two) {
    std::vector<Word> ram(0x400000);
    for(unsigned i=0x8000;i<bytes.size()/2;++i)
        ram[i]=Word(bytes[2*i]|(unsigned(bytes[2*i+1])<<8));
    CHECK(startup::GameCompatibleSystemRom::install(ram));
    std::array<Word,256> object{};
    direct::State memory{object,ram};
    care::audio::retail::State audio{ram,{},true};
    native::Router router{memory};
    router.audio_effects=&audio;
    router.native_startup_tables=true;
    router.game_compatible_sysrom=true;
    router.logical_video_waits=true;
    router.color_gravity=2;
    router.host_second_controller=two;
    CHECK(boot::probe_02B9A5<true>(router,ram).reached_event_loop);
    Result result{};
    std::array<unsigned,2> scored{}, errors{};
    auto remaining=[&](unsigned p){return unsigned(startup::shape::remaining(ram,p));};
    auto drain=[&](){
        for(unsigned j=0;j<512;++j){
            const bool shapes=startup::shape_sorter_mode(ram[0x21FE]);
            const std::array<unsigned,2> before{remaining(0),remaining(1)};
            const std::array<Word,2> wrong{ram[0x31],ram[0x3F]};
            const auto s=startup::dispatch_event_0240CA(router,ram);
            if(s.status==startup::StepStatus::Idle)return;
            if(s.status!=startup::StepStatus::HandlerExecuted){
                std::cerr<<std::hex<<"mode="<<ram[0x21FE]<<" handler="<<s.handler_target
                         <<" blocker="<<s.blocked_target<<" parent="<<router.blocked_parent
                         <<" target="<<router.blocked_target<<std::dec<<"\n";
                throw std::runtime_error("native event blocked");
            }
            ++result.handlers;
            if(shapes&&s.handler_target==0x022673){
                for(unsigned p=0;p<2;++p){
                    CHECK(before[p]>=remaining(p)&&before[p]-remaining(p)<=1);
                    scored[p]+=before[p]-remaining(p);
                    const unsigned after=ram[0x31+14*p];
                    CHECK(after>=wrong[p]&&after-wrong[p]<=1);
                    errors[p]+=after-wrong[p];
                }
            }
        }
        throw std::runtime_error("event drain budget exceeded");
    };
    unsigned ticks=0;
    auto tick=[&](){CHECK(router.advance_opening_clock(ticks++%4==0));drain();};
    auto until=[&](Word mode,unsigned budget=3000){
        for(unsigned i=0;i<budget&&ram[0x21FE]!=mode;++i)tick();
        CHECK(ram[0x21FE]==mode);
    };
    auto input=[&](Word event,Word bits=0,unsigned player=0){
        CHECK(router.post_menu_input(event,bits,player));drain();
    };
    drain();until(0x1D);
    input(0x2105,0x20);input(0x2107);input(0x2101);until(0x1A);
    if(hard){input(0x2105,0x20);input(0x2107);}
    input(0x2101);
    for(unsigned i=0;i<101;++i)tick();
    if(ram[0x21FE]==0x1C){
        if(two){input(0x2105,0x20);input(0x2107);}
        input(0x2101);until(0x1B);
    }
    CHECK(ram[0x21FE]==0x1B);
    const auto m=menu_native::read_mode(ram,0x1B);CHECK(m);
    const auto c=menu_native::read_config(ram,m->spawns[0].arg0,m->spawns[0].arg1);CHECK(c);
    unsigned index=4;
    for(unsigned i=0;i<c->count;++i)
        if(c->choices[i].count==4&&startup::shape_sorter_mode(c->choices[i].targets[0]))index=i;
    CHECK(index<4);
    for(unsigned i=0;i<index;++i){input(0x2105,2);input(0x2107);}
    // Explicit logical hardware-counter fixture selects each original board.
    // After menu confirmation, no gameplay RAM is written by the harness.
    ram[0x3D2C]=Word(board);ram[0x3D2D]=0;
    input(0x2101);ram[0x3D2C]=0;
    for(unsigned i=0;i<101;++i)tick();
    const Word mode=Word(0x14+board);
    CHECK(ram[0x21FE]==mode&&(ram[0x21FD]&3)==unsigned(hard|(two?2:0)));
    const unsigned count=hard?15:10;
    CHECK(remaining(0)==count&&remaining(1)==(two?count:0));
    RetailObjectHeap heap;CHECK(heap.bind_existing(ram)&&heap.valid_chain());
    auto object_handle=[&](Word lo,Word hi){
        auto k=startup::find_registry_key_02103D(ram,lo,hi);
        CHECK(k.ok&&k.value!=0xFFFF);return ram[startup::record_at(k.value)+4];
    };
    std::array<Word,2> handles{object_handle(ram[8],ram[9]),0},direction{};
    if(two)handles[1]=object_handle(ram[10],ram[11]);
    std::array<Word,0x400> initial_oam{};
    std::copy_n(ram.begin()+0x2C00,initial_oam.size(),initial_oam.begin());
    bool oam_changed=false;
    // Input agent observes retail object payloads only. It never injects
    // collision/score events or teleports sprites; all motion is dispatched.
    for(unsigned i=0;i<160000&&startup::shape_sorter_mode(ram[0x21FE]);++i){
        if(i%4==0)for(unsigned p=0;p<(two?2u:1u);++p){
            const unsigned base=14*p;
            if(ram[base+0x24]==0xFFFF||ram[0x22CD+p]!=(p?0xBF5B:0xBF5D))continue;
            const auto ptr=heap.lock(handles[p]);CHECK(ptr);
            const Word bear=ram[*ptr+2],state=ram[*ptr+3];
            CHECK(bear<100);
            CHECK(heap.unlock(handles[p])!=RetailObjectHeap::ReleaseResult::Missing);
            Word desired=0;int chosen=-1,highest=-1;
            const Word goal=ram[base+0x25+ram[base+0x24]];
            for(unsigned j=0;j<4;++j){
                const unsigned b=0x40+4*j;
                if(ram[b+2]!=goal)continue;
                const auto h=object_handle(ram[b],ram[b+1]);
                const auto q=heap.lock(h);CHECK(q);
                if(ram[*q+3]&&ram[*q+2]==2&&ram[*q+6]>highest&&ram[*q+6]<190){
                    chosen=ram[*q+5];highest=ram[*q+6];
                }
                CHECK(heap.unlock(h)!=RetailObjectHeap::ReleaseResult::Missing);
            }
            if(chosen>=0&&state<3){
                const int x=ram[0x65A+16u*bear];
                if(x+3<chosen)desired=2;else if(x-3>chosen)desired=1;
            }
            if(desired!=direction[p]){
                if(direction[p])input(0x2107,0,p);
                if(desired)input(0x2105,desired,p);
                direction[p]=desired;
            }
        }
        tick();
        if(!oam_changed)oam_changed=!std::equal(initial_oam.begin(),initial_oam.end(),ram.begin()+0x2C00);
    }
    CHECK(scored[0]==count&&scored[1]==(two?count:0));
    CHECK(remaining(0)==0&&remaining(1)==0);
    CHECK(errors[0]==ram[0x31]&&errors[1]==ram[0x3F]);
    CHECK(errors[0]==(two&&!hard?4u:0u)&&errors[1]==0);
    CHECK(ram[0x21FE]==startup::shape_rating_mode(startup::shape::completion_grade_022839(two,ram[0x31],ram[0x3F])));
    CHECK(oam_changed&&heap.valid_chain()&&!router.blocked_target&&!router.external_invocations);
    result.catches=scored[0]+scored[1];result.errors=errors[0]+errors[1];
    result.native=router.native_invocations;
    std::cout<<"board "<<board<<" hard "<<hard<<" two "<<two<<" catches "<<result.catches
             <<" errors "<<result.errors<<" handlers "<<result.handlers<<" native "<<result.native
             <<" rating "<<std::hex<<ram[0x21FE]<<std::dec<<"\n";
    // Exercise rating input and the original post-game menu. For the
    // first board, replay enters a fresh activity; the others return to
    // the Learning Zone selector. The second controller is admitted on ties.
    const unsigned completed_handlers=result.handlers;
    input(0x2101,0,two&&hard?1:0);until(0x1E,8);
    CHECK(ram[0x21FA]==mode&&heap.valid_chain());
    if(board==0){
        input(0x2101);until(mode,105);
        CHECK(remaining(0)==count&&remaining(1)==(two?count:0));
        CHECK(ram[0x31]==0&&ram[0x3F]==0&&heap.valid_chain());
    }else{
        input(0x2105,0x20);input(0x2107);input(0x2101);until(0x1B,105);
        CHECK(ram[0x21FA]==mode&&heap.valid_chain());
    }
    CHECK(!router.blocked_target&&!router.external_invocations);
    result.handlers=completed_handlers; // totals cover boot through rating entry
    return result;
}
}
int main(int argc,char** argv){
    CHECK(argc==2);
    std::ifstream f(argv[1],std::ios::binary|std::ios::ate);CHECK(f);
    const auto size=f.tellg();CHECK(size>=0x10000&&size<=0x800000&&size%2==0);
    std::vector<unsigned char> bytes(static_cast<std::size_t>(size));
    f.seekg(0);CHECK(f.read(reinterpret_cast<char*>(bytes.data()),size));
    Result total{};
    for(unsigned board=0;board<4;++board)for(bool hard:{false,true})for(bool two:{false,true}){
        auto r=run(bytes,board,hard,two);
        total.catches+=r.catches;total.errors+=r.errors;total.handlers+=r.handlers;total.native+=r.native;
    }
    CHECK(total.catches==300&&total.errors==16);
    std::cout<<"16 original Shape Sorter playthroughs: "<<total.catches<<" catches, "
             <<total.errors<<" errors, "<<total.handlers<<" handlers, "<<total.native<<" native calls\n";
    std::cout<<"16 rating exits, 4 fresh replays, 12 selector returns passed\n";
}
