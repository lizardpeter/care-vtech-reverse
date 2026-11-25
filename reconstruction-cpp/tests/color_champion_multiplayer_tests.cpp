#include <care/runtime/RetailObjectHeap.hpp>
#include <care/runtime/NativeHostSession.hpp>
#include <care/runtime/RetailColorRules.hpp>
#include <iostream>
#include <stdexcept>
#include <queue>
using namespace care::runtime;
using K=host_native::Input;
using Word=host_native::Word;
#define CHECK(x) do {if(!(x))throw std::runtime_error(#x);}while(false)
static void run(const char* path,bool hard,unsigned policy){
    host_native::Session s;CHECK(s.open(path,true));auto& r=s.ram;
    auto fail=[&](){std::cerr<<s.error<<" mode="<<std::hex<<s.mode()<<" blocked="<<s.blocked<<" parent="<<s.router.blocked_parent<<" target="<<s.router.blocked_target<<std::dec<<"\n";throw std::runtime_error("runtime stopped");};
    auto advance=[&](unsigned n){if(!s.advance(n))fail();};
    auto until=[&](Word mode){for(unsigned i=0;i<10000&&s.mode()!=mode;++i)advance(1);CHECK(s.mode()==mode);};
    auto tap=[&](K k,unsigned p=0){if(!s.key(k,true,p)||!s.key(k,false,p))fail();};
    until(0x1d);tap(K::Down);tap(K::Confirm);until(0x1a);if(hard)tap(K::Down);tap(K::Confirm);until(0x1c);tap(K::Down);tap(K::Confirm);until(0x1b);
    for(unsigned i=0;i<3;++i)tap(K::Right);tap(K::Confirm);until(0x13);advance(100);CHECK((r[0x21fd]&3)==(hard?3:2));
    CHECK(s.receiver(0).table==0xb97c&&s.receiver(1).table==0xb97a);
    RetailObjectHeap heap;CHECK(heap.bind_existing(r)&&heap.valid_chain());
    auto state=[&](unsigned p){auto k=startup::find_registry_key_02103D(r,r[0xf+6*p],r[0x10+6*p]);CHECK(k.ok&&k.value!=0xffff);auto h=r[startup::record_at(k.value)+4];auto ptr=heap.lock(h);CHECK(ptr);std::array<Word,26> o;std::copy_n(r.begin()+*ptr,26,o.begin());CHECK(heap.unlock(h)!=RetailObjectHeap::ReleaseResult::Missing);return o;};
    auto choose=[&](const auto& o)->int{
        menu_native::ColorPosition start{static_cast<std::int16_t>(o[5]),o[6]};
        struct Node{menu_native::ColorPosition pos;int first;};std::queue<Node> q;q.push({start,-1});std::array<bool,16> seen{};seen[4*(start.row+1)+start.col]=true;
        constexpr std::array<Word,4> dirs{1,2,0x10,0x20};
        while(!q.empty()){auto n=q.front();q.pop();if(n.pos.row>=0&&r[0x1b+4*n.pos.row+n.pos.col]==r[8])return n.first;
            for(unsigned d=0;d<4;++d){auto next=n.pos;std::array<Word,0x35> copy{};std::copy_n(r.begin(),copy.size(),copy.begin());if(start.row>=0)copy[0x27+4*start.row+start.col]=0;
                auto m=menu_native::color_move_014FE7(copy,next,dirs[d]);if(!m.valid||!m.moved)continue;unsigned ix=4*(next.row+1)+next.col;if(seen[ix])continue;seen[ix]=true;q.push({next,n.first<0?int(d):n.first});}}
        return -1;};
    unsigned moves[2]{},round=0,scores[2]{};bool observed[2]{};
    constexpr std::array<K,4> keys{K::Left,K::Right,K::Up,K::Down};
    for(unsigned i=0;i<150000&&s.mode()==0x13;++i){
        if(r[0x34]!=round){round=r[0x34];CHECK(round<=(hard?10:6));}
        if(!r[0x35]&&round&&i%20==0){for(unsigned p=0;p<2;++p){if(!(policy&(1u<<p)))continue;auto o=state(p);if(o[0]!=0x17)continue;int d=choose(o);if(d>=0){tap(keys[d],p);++moves[p];}}}
        advance(1);for(unsigned p=0;p<2;++p)if(r[0x43+p]>scores[p]){CHECK(r[0x43+p]==scores[p]+1);scores[p]=r[0x43+p];observed[p]=true;}
        if(i%4096==0){CHECK(s.refresh()&&s.frame.ok()&&heap.valid_chain());}
    }
    CHECK(startup::rating_mode(s.mode())&&round==(hard?10:6));CHECK(s.mode()==menu_native::color_feedback_mode(menu_native::color_rating_018469(r[0x21fd],r[0x43],r[0x44])));
    for(unsigned p=0;p<2;++p){if(policy&(1u<<p))CHECK(moves[p]&&observed[p]);else CHECK(!observed[p]);}
    CHECK(!s.router.blocked_target&&!s.router.external_invocations&&heap.valid_chain());CHECK(s.refresh());tap(K::Confirm);until(0x1e);tap(K::Confirm);until(0x13);advance(100);CHECK(!r[0x43]&&!r[0x44]&&heap.valid_chain());
    std::cout<<"hard="<<hard<<" policy="<<policy<<" rounds="<<round<<" scores="<<scores[0]<<","<<scores[1]<<" moves="<<moves[0]<<","<<moves[1]<<" native="<<s.router.native_invocations<<" handlers="<<s.handlers<<"\n"<<std::flush;
}
int main(int argc,char** argv){CHECK(argc==2);for(bool hard:{false,true})for(unsigned p:{0u,1u,2u,3u})run(argv[1],hard,p);}
