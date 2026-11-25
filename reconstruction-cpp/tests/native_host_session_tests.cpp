#include <care/runtime/NativeHostSession.hpp>
#include <care/runtime/RetailShapeSorterScene.hpp>
#include <algorithm>
#include <iostream>
#include <stdexcept>
using namespace care::runtime;
using K=host_native::Input;
using Word=host_native::Word;
#define CHECK(x) do{if(!(x))throw std::runtime_error(#x);}while(false)
static void run(const char* path,unsigned board,bool hard,bool two){
    host_native::Session s;CHECK(s.open(path,two));
    auto& r=s.ram;
    auto advance=[&](unsigned n){if(!s.advance(n))throw std::runtime_error(s.error+" @ "+std::to_string(s.blocked));};
    auto until=[&](Word mode){for(unsigned i=0;i<3000&&s.mode()!=mode;++i)advance(1);CHECK(s.mode()==mode);};
    auto tap=[&](K k,unsigned p=0){CHECK(s.key(k,true,p)&&s.key(k,false,p));};
    std::array<std::uint32_t,host_native::width*host_native::height> pixels{};
    auto render=[&](){CHECK(s.refresh()&&host_native::frame_bgrx(s.frame.pixels,pixels));CHECK(std::count_if(pixels.begin(),pixels.end(),[](auto x){return x!=0;})>100);};
    until(0x1D);render();tap(K::Down);tap(K::Confirm);until(0x1A);if(hard)tap(K::Down);tap(K::Confirm);advance(101);
    if(s.mode()==0x1C){if(two)tap(K::Down);tap(K::Confirm);until(0x1B);}
    CHECK(s.mode()==0x1B);render();
    const auto m=menu_native::read_mode(r,0x1B);CHECK(m);
    const auto c=menu_native::read_config(r,m->spawns[0].arg0,m->spawns[0].arg1);CHECK(c);
    unsigned choice=4;
    for(unsigned i=0;i<c->count;++i)if(c->choices[i].count==4&&startup::shape_sorter_mode(c->choices[i].targets[0]))choice=i;
    CHECK(choice<4);for(unsigned i=0;i<choice;++i)tap(K::Right);
    // Logical counter fixture selects a specific original board. No gameplay state is written.
    r[0x3D2C]=Word(board);r[0x3D2D]=0;tap(K::Confirm);r[0x3D2C]=0;advance(101);
    CHECK(s.mode()==0x14+board&&(r[0x21FD]&3)==unsigned(hard|(two?2:0)));render();
    const auto initial=pixels;
    RetailObjectHeap heap;CHECK(heap.bind_existing(r)&&heap.valid_chain());
    auto player_handle=[&](unsigned p){auto k=startup::find_registry_key_02103D(r,r[8+2*p],r[9+2*p]);CHECK(k.ok&&k.value!=0xffff);return r[startup::record_at(k.value)+4];};
    auto sprite_x=[&](unsigned p){auto h=player_handle(p);auto q=heap.lock(h);CHECK(q);Word sprite=r[*q+2];CHECK(sprite<100);CHECK(heap.unlock(h)!=RetailObjectHeap::ReleaseResult::Missing);return r[0x65A+16u*sprite];};
    for(unsigned p=0;p<(two?2u:1u);++p){
        CHECK(s.shape_receiver(p));const Word before=sprite_x(p);const auto calls=s.inputs;
        const K first=before>=160?K::Left:K::Right,second=before>=160?K::Right:K::Left;
        CHECK(s.key(first,true,p));CHECK(s.inputs==calls+1);
        for(unsigned i=0;i<20;++i)CHECK(s.key(first,true,p));CHECK(s.inputs==calls+1);
        advance(48);CHECK(sprite_x(p)!=before);render();CHECK(pixels!=initial);
        CHECK(s.key(second,true,p));CHECK(s.inputs==calls+3);
        CHECK(s.key(second,false,p));CHECK(s.inputs==calls+5);
        CHECK(s.release_all());CHECK(s.inputs==calls+6&&s.controls[p].sent==0&&s.controls[p].count==0);
        advance(16);const Word stopped=sprite_x(p);advance(48);CHECK(sprite_x(p)==stopped);
        CHECK(s.key(first,false,p));CHECK(s.inputs==calls+6);
    }
    // Back opens the retail modal; default choice resumes, Down+Enter exits.
    const Word original_mode=s.mode();const auto original_registry=r[startup::RegistryCount];
    const auto original_sprites=r[0xD97];
    CHECK(s.key(K::Right,true));advance(16);tap(K::Back);
    CHECK(r[0x21FB]&&r[0x22CD]==0xBF65&&r[startup::RegistryCount]==original_registry+1&&r[0xD97]==original_sprites+1);
    render();const auto paused=pixels;const Word x=sprite_x(0);const auto score= startup::shape::remaining(r,0);
    advance(240);CHECK(sprite_x(0)==x&&startup::shape::remaining(r,0)==score);
    CHECK(s.key(K::Right,false));tap(K::Down);render();CHECK(pixels!=paused);tap(K::Help);tap(K::Up);
    tap(K::Confirm);CHECK(!r[0x21FB]&&!r[0x21FC]&&s.mode()==original_mode&&s.shape_receiver(0));
    CHECK(r[startup::RegistryCount]==original_registry&&r[0xD97]==original_sprites&&heap.valid_chain());
    advance(64);CHECK(sprite_x(0)==x);
    tap(K::Zone);CHECK(r[0x21FB]&&r[0x22CD]==0xBF65);tap(K::Back);
    CHECK(!r[0x21FB]&&s.shape_receiver(0)&&s.mode()==original_mode&&heap.valid_chain());
    CHECK(s.audio_ready&&s.audio_bridge.errors==0&&s.audio_bridge.grouped>0);
    std::array<std::int16_t,9600> pcm{};s.mixer.render(pcm);
    CHECK(std::any_of(pcm.begin(),pcm.end(),[](auto x){return x!=0;}));
    CHECK(!s.failed&&!s.router.external_invocations&&heap.valid_chain());
    if(board&1){tap(K::Zone);tap(K::Down);tap(K::Confirm);until(0x1A);CHECK((r[0x21FF]&0xc)==4);}
    else {tap(K::Back);tap(K::Down);tap(K::Confirm);until(0x1B);}
    render();
    CHECK(!r[0x21FB]&&!r[0x21FC]&&heap.valid_chain()&&!s.router.external_invocations);
    std::cout<<"Board "<<board<<" hard "<<hard<<" players "<<(two?2:1)<<": held keys, key repeat, overlap, focus release, modal resume/exit, live pixels and PCM passed; "<<s.handlers<<" handlers\n";
}
int main(int argc,char** argv){CHECK(argc==2);for(unsigned b=0;b<4;++b)for(bool hard:{false,true})for(bool two:{false,true})run(argv[1],b,hard,two);}
