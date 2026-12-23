#include <care/runtime/RetailFriendMatchingScene.hpp>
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
    std::vector<unsigned char> b((std::istreambuf_iterator<char>(f)),{});std::vector<Word> r(b.size()/2);
    for(unsigned i=0;i<r.size();++i)r[i]=Word(b[2*i]+256u*b[2*i+1]);
    assert(r.size()>=0x300000);
    unsigned permutations=0,deals=0,contacts=0,banks=0,objects=0;
    for(Word n:{4,5,6,9,10,15,26})for(unsigned seed=0;seed<65536;++seed){
        r[0x2308]=Word(seed);assert(shape::init_permutation_027370(r,n));unsigned seen=0;
        for(unsigned j=0;j<n;++j){auto v=shape::next_permutation_0272F6(r);assert(v&&*v<n&&!(seen&(1u<<*v)));seen|=1u<<*v;}
        assert(seen==(1u<<n)-1);++permutations;
    }
    for(unsigned setting=0;setting<3;++setting)for(unsigned seed=0;seed<65536;++seed){
        r[0x21fd]=setting==2;r[0x3d0b]=setting==1?15:0;r[0x2308]=Word(seed);assert(friend_matching::deal_0219AF(r));
        const unsigned n=r[0x2a];assert(n==(setting==2?15:9));std::uint64_t seen=0;unsigned numeric=0,letter=0,picture=0;
        for(unsigned i=0;i<=n;++i){const unsigned v=r[8+i];assert(v>=1&&v<=61&&!(seen&(1ull<<v)));seen|=1ull<<v;
            if(i<n){if(v<10)++numeric;else if(v<36)++letter;else ++picture;}}
        assert(numeric==(setting==2?5:3));assert(letter==(setting==2?5:setting==0?6:0));assert(picture==(setting==2?5:setting==1?6:0));
        assert(r[8+n]>=(setting==0?10:36));++deals;
    }
    for(unsigned setting=0;setting<3;++setting)for(unsigned seed=0;seed<64;++seed){
        std::fill_n(r.begin(),0x8000,Word(0));r[0x21fe]=0xa;r[0x21fd]=setting==2;r[0x3d0b]=setting==1?15:0;r[0x2308]=Word(seed*997);r[0x3d2c]=Word(seed);
        assert(reset_records_00DD30(r).ok);r[0xe04]=0;r[0xe05]=0;r[0xe06]=512;r[0xe07]=400;r[0xdda]=160;r[0xddb]=120;
        std::array<Word,7> root{};assert(friend_matching::initialize_021825(r,root,1,0x4444));
        assert(root[5]==1&&r[0x30]==1&&r[0x28]==0&&r[0x24]==0xffff);TestRouter router{r};ShapeSorterServices svc{router,std::span<Word>(r)};
        std::array<Word,3> pointer{};assert(friend_construct_pointer(r,pointer,2,0x4444,svc));++objects;
        r[0x2e]=0xff7c;r[0x2f]=0xffb2;std::array<Word,5> actor{};assert(friend_construct_actor(r,actor,3,0x4444,svc));++objects;
        r[0x2e]=180;r[0x2f]=87;std::array<Word,10> bonus{};assert(friend_construct_bonus(r,bonus,4,0x4444,svc));++objects;
        const unsigned t=0x2d463+2*(seed&1);assert(bonus[2]==r[t]&&bonus[3]==r[t+1]&&bonus[4]==bonus[2]&&bonus[5]==bonus[3]);
        unsigned nextkey=5;
        const unsigned n=r[0x2a];
        for(unsigned j=0;j<n;j+=3){
            auto bank=friend_matching::bank_021B9E(r);assert(bank);++banks;
            std::array<Word,6> sprites{};
            for(unsigned i=0;i<6;++i){const auto a=(*bank)[i];assert(a.id==r[8+j+i/2]);r[0x2e]=a.x;r[0x2f]=a.y;
                std::array<Word,8> o{};assert(friend_construct_icon(r,o,Word(nextkey),0x4444,a.id,a.arg,svc));sprites[i]=o[5];
                assert(r[0x18+2*i]==nextkey++);++objects;}
            for(unsigned i=0;i<6;++i){
                const Word id=r[8+r[0x28]],wrong=Word((id+1)%62);auto reject=friend_matching::match_progress_01F783(r,wrong);assert(reject&&!reject->correct);
                r[0x2e]=Word(80+64*(i%4));r[0x2f]=142;
                std::array<Word,16> parent{};std::array<Word,8> child{};const Word parentkey=Word(nextkey++);
                const Word childkey=Word(nextkey++);assert(friend_construct_falling(r,parent,parentkey,0x4444,id,Word(1|((i%4)<<8)),svc,[&](Word cid,Word arg){return friend_construct_icon(r,child,childkey,0x4444,cid,arg,svc);}));objects+=2;
                assert(parent[11]==id&&r[0x24+i%4]==parent[8]&&router.events.back()==(shape::Event{0x200e,parentkey,0x4444,childkey,0x4444,child[5],0}));
                auto m=friend_matching::match_progress_01F783(r,id);assert(m&&m->correct&&m->slot==i&&m->notification==(i==5?(j+3==n?2:1):0));contacts+=2;
                // The original contact/removal handlers are not integrated here.
                // Release the temporary test owners to exercise the next pair.
                assert(release_opening_sprite(router,r,child[5]));assert(release_opening_sprite(router,r,parent[8]));--r[0x2b];r[0x24+i%4]=0xffff;
            }
            for(auto s:sprites)assert(release_opening_sprite(router,r,s));
        }
        assert(r[0x28]==n&&r[0x29]==0&&!friend_matching::bank_021B9E(r));
    }
    std::cout<<permutations<<" full permutations, "<<deals<<" deals, "<<banks<<" display banks, "<<contacts<<" scalar contacts, "<<objects<<" cartridge sprite constructions passed\n";
}
