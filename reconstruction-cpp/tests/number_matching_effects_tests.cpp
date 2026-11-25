#include <care/runtime/RetailNumberMatchingEffects.hpp>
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
    unsigned runs=0,animations=0,acks=0,highlights=0;
    for(unsigned settings=0;settings<4;++settings)for(unsigned variant=0;variant<4;++variant)for(unsigned seed=0;seed<16;++seed){
        const bool two=settings&2;
        std::fill_n(r.begin(),0x8000,Word(0));r[0x21fd]=Word(settings);r[0x2308]=Word(seed*4093);
        assert(reset_records_00DD30(r).ok);r[0xe04]=r[0xe05]=0;r[0xe06]=512;r[0xe07]=256;r[0xdda]=160;r[0xddb]=120;
        assert(number::initialize_025316(r));
        const auto mode=menu_native::read_mode(r,two?0x19:0x18);assert(mode);
        const auto h=menu_native::decode_resource_header(r,mode->resource);assert(h);
        const unsigned d=h->address+h->raw[0x22]+(unsigned(h->raw[0x23])<<16);
        TestRouter router{r};ShapeSorterServices svc{router,std::span<Word>(r)};
        for(unsigned i=0;i<r[d+3];++i){const unsigned q=d+5+7*i;std::vector<Word> o(r[r[q]]);assert(number_construct_record(r,o,r[q],Word(i+1),0x4444,q,svc));}
        std::array<std::array<Word,5>,2> marks{};std::array<std::array<Word,11>,4> effects{};
        for(unsigned p=0;p<2;++p)assert(number_construct_effect(r,marks[p],0xba2c,Word(100+p),0x4444,Word(p),svc));
        for(unsigned i=0;i<4;++i)assert(number_construct_effect(r,effects[i],0xbbc2,Word(102+i),0x4444,Word(i),svc));
        auto fire=[&](Word sprite){router.fire(r[shape::sprite_record(sprite)+11]);};
        for(unsigned p=0;p<(two?2u:1u);++p){
            auto& mark=marks[p];const auto xy=number::position({p,0,0},two);
            assert(number_highlight_event(r,mark,0x02afee,{0x2036,Word(100+p),0x4444,Word(p),0,xy[0],xy[1]},svc));
            fire(mark[2]);assert(number_highlight_event(r,mark,0x02afce,{},svc));
            assert(number_highlight_event(r,mark,0x02afa2,{},svc));fire(mark[2]);assert(number_highlight_event(r,mark,0x02afce,{},svc)&&mark[4]==2);
            assert(number_highlight_event(r,mark,0x02afab,{},svc)&&mark[4]==0);
            assert(number_highlight_event(r,mark,0x02b022,{},svc)&&!mark[3]);++highlights;
            for(unsigned i=0;i<2;++i){
                auto& o=effects[p*2+i];const unsigned col=i,row=0;const unsigned cell=number::cell_word({p,row,col});
                const auto prior=router.events.size();
                assert(number_match_event(r,o,0x027d99,{0x2036,Word(102+p*2+i),0x4444,Word(2*variant),0,Word(col),Word(row)},svc));
                assert(number_match_event(r,o,0x027c51,{},svc));fire(o[2]);assert(number_match_event(r,o,0x027c93,{},svc)&&o[10]==2);
                assert(number_match_event(r,o,0x027c5a,{},svc)&&o[10]==0);
                unsigned n=1;while(!o[4]&&n<20){fire(o[2]);assert(number_match_event(r,o,0x027c93,{},svc));++n;}
                assert(n==12&&!o[3]&&o[4]);
                for(unsigned k:{2u,3u}){const auto q=shape::sprite_record(r[cell+k]);assert(r[q+5]==0xff80&&r[q+6]==0xff80);}
                assert(router.events.size()==prior+i);
                if(i){assert((router.events.back()==shape::Event{0x2034,r[10+2*p],r[11+2*p],0,0,0,0}));++acks;}
                ++animations;
            }
        }
        ++runs;
    }
    std::cout<<runs<<" effect scene runs, "<<highlights<<" highlight lifecycles, "<<animations<<" two-stage match animations, "<<acks<<" emitted ACKs passed\n";
}
