#include <care/runtime/RetailShapeSorterScene.hpp>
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
    assert(argc==2);
    std::ifstream f(argv[1],std::ios::binary);assert(f);
    std::vector<unsigned char> b((std::istreambuf_iterator<char>(f)),{});
    std::vector<Word> r(b.size()/2);
    for(unsigned i=0;i<r.size();++i)r[i]=Word(b[2*i]+256u*b[2*i+1]);
    assert(r.size()>=0x300000);
    unsigned constructed=0,removed=0,frames=0,contacts=0;
    for(Word mode=0x14;mode<=0x17;++mode)for(Word settings=0;settings<4;++settings){
        std::fill_n(r.begin(),0x8000,Word(0));
        r[0x21fe]=mode;r[0x21fd]=settings;r[0x2308]=0x3210;
        assert(reset_records_00DD30(r).ok);
        r[0xe04]=0;r[0xe05]=0;r[0xe06]=512;r[0xe07]=256;r[0xdda]=160;r[0xddb]=120;
        assert(shape::initialize_from_ram_02B4B5(r));
        TestRouter router{r};ShapeSorterServices svc{router,std::span<Word>(r)};
        const unsigned h=shape::far_words(r[0xada7+2*mode],r[0xada8+2*mode]);
        const unsigned data=h+shape::far_words(r[h+0x23],r[h+0x22]);
        const unsigned streamed=r[data+2],q=data+3+7*streamed,count=r[q];
        assert(streamed+count==22);
        std::array<std::vector<Word>,22> objects;
        std::array<unsigned,22> records{};
        unsigned n=0;
        for(unsigned i=0;i<count;++i)records[n++]=q+2+7*i;
        for(unsigned i=0;i<streamed;++i)records[n++]=data+3+7*i;
        unsigned target_index=100,coordinator_index=100;
        for(unsigned i=0;i<n;++i){
            const unsigned record=records[i];const Word d=r[record],key=Word(i+1);
            objects[i].resize(r[d],0);
            auto result=shape_construct_record(r,objects[i],d,key,0x4444,record,svc);
            assert(result==ShapeConstruct::Created||result==ShapeConstruct::QueuedRemoval);
            if(result==ShapeConstruct::Created)++constructed;else ++removed;
            if(d==0xb97e&&r[record+2]==0x440)target_index=i;
            if(d==0xb8e1)coordinator_index=i;
        }
        assert(target_index<22&&coordinator_index<22);
        assert(r[0x10]==coordinator_index+1&&r[0x1c]==objects[target_index][2]);
        assert(r[0xd97]==constructed+removed-(constructed+removed)+n-router.events.size());
        std::array<Word,8> falling{};
        assert(shape_construct_spawn(r,falling,0xbab8,0x7777,0x8888,0,0,svc)==ShapeConstruct::Created);
        assert(r[shape::sprite_record(falling[1])+5]==0xff80);
        std::array<Word,15> scroll{};
        assert(shape_construct_spawn(r,scroll,0xbe45,0x9999,0x8888,0x101,0,svc)==ShapeConstruct::Created);
        assert(scroll[3]==1&&scroll[4]==1&&scroll[6]==40&&scroll[13]==64);
        const Word target_shape=r[0x25+r[0x24]],target_sprite=objects[target_index][2];
        r[0x42]=target_shape;r[0x43]=3;
        const Word x=r[shape::sprite_record(target_sprite)+5],y=r[shape::sprite_record(target_sprite)+6];
        assert(shape::spawn_027F77(r,falling,r,{0x201e,0x7777,0x8888,0,0,x,0},svc));
        const unsigned p=shape::sprite_record(falling[1]);
        assert(r[p+9]==r[0xb9c0+target_shape]&&r[p+10]==0&&r[p+6]==40);
        router.fire(r[p+11]);
        assert(svc.advance(falling[1])==true);++frames;
        bool caught=false;
        for(int offset=-20;offset<=-5;++offset){
            assert(svc.position(falling[1],x,Word(y+offset))&&svc.transfer(falling[1]));
            const auto hit=svc.collision(falling[1]);assert(hit.ok);
            if(hit.receiver&&(*hit.receiver)[0]==target_index+1){caught=true;++contacts;}
        }
        assert(caught);
        // Actual miss sequence includes sound C011 and six frame updates.
        assert(svc.stop(falling[1])&&svc.start(falling[1],3,0));
        const unsigned before=router.effects.size();
        for(unsigned frame=0;frame<6;++frame){
            router.fire(r[p+11]);const auto active=svc.advance(falling[1]);
            assert(active&&*active==(frame<5));++frames;
        }
        assert(router.effects.size()==before+1&&router.effects.back()[0]==0xc011);
        assert(svc.stop(falling[1]));
        assert(r[p+9]==0xffff&&r[p+10]==0xffff&&r[p+11]==0xffff);
        assert(svc.rating(2,4000));
        assert(router.events.back()[0]==0x2003&&router.events.back()[3]==0x21);
    }
    std::cout<<constructed<<" scene constructors, "<<removed<<" removal branches, "<<frames<<" sprite frame advances, "<<contacts<<" real-geometry target contacts passed\n";
}
