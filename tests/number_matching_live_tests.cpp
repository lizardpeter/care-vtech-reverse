#include <care/runtime/NativeHostSession.hpp>
#include <care/runtime/RetailNumberMatchingEffects.hpp>
#include <iostream>
#include <stdexcept>
using namespace care::runtime;
using K=host_native::Input;
using Word=host_native::Word;
#define CHECK(x) do {if(!(x))throw std::runtime_error(#x);}while(false)
static void run(const char* path,bool hard,bool two,unsigned wrongs,bool reverse=false){
    host_native::Session s;CHECK(s.open(path,two));auto& r=s.ram;
    auto fail=[&](){std::cerr<<s.error<<" mode="<<std::hex<<s.mode()<<" blocked="<<s.blocked<<" parent="<<s.router.blocked_parent<<" target="<<s.router.blocked_target<<" event="<<r[0x22c2]<<" payload="<<r[0x22c5]<<","<<r[0x22c6]<<std::dec<<"\n";throw std::runtime_error("runtime stopped");};
    auto advance=[&](unsigned n){if(!s.advance(n))fail();};
    auto until=[&](Word mode){for(unsigned i=0;i<3000&&s.mode()!=mode;++i)advance(1);CHECK(s.mode()==mode);};
    auto tap=[&](K k,unsigned p=0){if(!s.key(k,true,p)||!s.key(k,false,p))fail();};
    auto render=[&](){if(!s.refresh())fail();CHECK(s.frame.ok());};
    until(0x1D);tap(K::Down);tap(K::Confirm);until(0x1A);if(hard)tap(K::Down);tap(K::Confirm);advance(101);
    if(s.mode()==0x1C){if(two)tap(K::Down);tap(K::Confirm);until(0x1B);}
    CHECK(s.mode()==0x1B);tap(K::Right);tap(K::Confirm);advance(101);
    CHECK(s.mode()==(two?0x19:0x18)&&(r[0x21fd]&3)==unsigned(hard|(two?2:0)));render();
    RetailObjectHeap heap;CHECK(heap.bind_existing(r)&&heap.valid_chain());
    auto address=[&](unsigned p,unsigned i){return startup::number::cell_word({p,i/r[9],i%r[9]});};
    auto cursor=[&](unsigned p){const auto k=startup::find_registry_key_02103D(r,r[10+2*p],r[11+2*p]);CHECK(k.ok&&k.value!=0xffff);
        const Word h=r[startup::record_at(k.value)+4];const auto q=heap.lock(h);CHECK(q);std::array<Word,22> o{};std::copy_n(r.begin()+*q,22,o.begin());CHECK(heap.unlock(h)!=RetailObjectHeap::ReleaseResult::Missing);return o;};
    auto move=[&](unsigned p,unsigned i){const unsigned x=i%r[9],y=i/r[9];for(unsigned j=0;j<8;++j){auto o=cursor(p);CHECK(o[9]<r[9]&&o[10]<r[8]);if(o[9]==x&&o[10]==y)return;if(o[9]<x)tap(K::Right,p);else if(o[9]>x)tap(K::Left,p);else if(o[10]<y)tap(K::Down,p);else tap(K::Up,p);}throw std::runtime_error("cursor move failed");};
    unsigned matches=0,redeals=0,errors=0;
    for(unsigned order=0;order<(two?2u:1u);++order){
        const unsigned p=two&&reverse?1-order:order;
        const unsigned total=hard?9:6;CHECK(r[0x18+p]==total);
        for(unsigned step=0;step<total;++step){
            CHECK(startup::number_matching_mode(s.mode()));
            unsigned a=6,b=6,wrong=6;
            for(unsigned i=0;i<6;++i)if(r[address(p,i)]!=0xffff){a=i;break;}
            CHECK(a<6);
            for(unsigned i=a+1;i<6;++i)if(r[address(p,i)]!=0xffff){if(r[address(p,i)+1]==r[address(p,a)+1])b=i;else wrong=i;}
            CHECK(b<6);move(p,a);tap(K::Confirm,p);
            if(!step){tap(K::Confirm,p);tap(K::Confirm,p);}
            if(wrong<6&&step<wrongs&&(!two||!p)){move(p,wrong);tap(K::Confirm,p);++errors;}
            move(p,b);tap(K::Confirm,p);++matches;
            CHECK(r[0x18+p]==total-step-1&&r[0x1a+p]==step+1);
            if(!step&&!order){ // pause the actual animation, not just the idle board
                tap(K::Back);CHECK(r[0x21fb]);const auto before=cursor(p);advance(100);
                CHECK(cursor(p)[9]==before[9]&&cursor(p)[10]==before[10]);
                tap(K::Confirm);CHECK(!r[0x21fb]);
            }
            if(step+1==total){if(two&&!order){for(unsigned j=0;j<800&&!cursor(p)[5];++j)advance(1);CHECK(cursor(p)[5]);advance(200);render();}break;}
            for(unsigned j=0;j<3000;++j){auto o=cursor(p);if(o[9]!=0xffff&&o[10]!=0xffff&&o[11]==0xffff&&o[19]==0xffff)break;advance(1);}
            const auto o=cursor(p);CHECK(o[9]!=0xffff&&o[10]!=0xffff&&o[11]==0xffff&&o[19]==0xffff);
            if((step+1)%3==0){++redeals;for(unsigned i=0;i<6;++i)CHECK(r[address(p,i)]!=0xffff);render();}
        }
    }
    CHECK(r[0x18]==0&&r[0x19]==0&&r[0x16]+r[0x17]==errors);
    const Word rating=startup::shape_rating_mode(startup::number::rating_013EA5(two,r[0x16],r[0x17]));
    until(rating);render();CHECK(!s.router.external_invocations&&heap.valid_chain());
    CHECK(s.audio_ready&&!s.audio_bridge.errors&&s.audio_bridge.grouped>0);
    std::array<std::int16_t,9600> pcm{};s.mixer.render(pcm);
    CHECK(std::any_of(pcm.begin(),pcm.end(),[](auto x){return x!=0;}));
    tap(K::Confirm);until(0x1E);tap(K::Confirm);until(two?0x19:0x18);CHECK(r[0x18]==(hard?9:6));render();
    tap(K::Back);CHECK(r[0x21fb]);tap(K::Confirm);CHECK(!r[0x21fb]);tap(K::Zone);CHECK(r[0x21fb]);tap(K::Down);tap(K::Confirm);until(0x1A);render();
    CHECK(!s.router.external_invocations&&!s.router.blocked_target&&heap.valid_chain());
    std::cout<<"hard="<<hard<<" two="<<two<<" reverse="<<reverse<<" matches="<<matches<<" errors="<<errors<<" redeals="<<redeals<<" native="<<s.router.native_invocations<<" handlers="<<s.handlers<<"\n";
}
int main(int argc,char** argv){CHECK(argc>=2);if(argc==4)run(argv[1],std::stoi(argv[2]),std::stoi(argv[3]),0);else for(bool hard:{false,true})for(bool two:{false,true})for(unsigned wrongs:{0u,2u,9u}){run(argv[1],hard,two,wrongs);if(two)run(argv[1],hard,two,wrongs,true);}}
