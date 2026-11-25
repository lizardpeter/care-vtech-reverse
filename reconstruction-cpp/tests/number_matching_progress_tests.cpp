#include <care/runtime/RetailNumberMatchingScene.hpp>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>
using namespace care::runtime;
using namespace care::runtime::startup;
#define CHECK(x) do {if(!(x))throw std::runtime_error(#x);}while(false)
struct TestRouter {
    std::vector<std::array<Word,4>> effects,timers;
    std::vector<std::array<Word,3>> cancellations;
    std::optional<std::uint32_t> invoke_value(delegate::Invocation a) noexcept {
        if(a.args.size()!=4)return {};
        std::array<Word,4> args{};std::copy(a.args.begin(),a.args.end(),args.begin());
        if(a.target_word==0x0258ea){effects.push_back(args);return 4;}
        if((a.target_word==0x026e69||a.target_word==0x026d55)&&timers.size()<50){timers.push_back(args);return timers.size()-1;}
        return {};
    }
    bool invoke(delegate::Invocation a) noexcept {
        if(a.target_word!=0x026e30||a.args.size()!=3||a.args[2]>=timers.size())return false;
        if(timers[a.args[2]][0]!=a.args[0]||timers[a.args[2]][1]!=a.args[1])return false;
        cancellations.push_back({a.args[0],a.args[1],a.args[2]});return true;
    }
};
int main(int argc,char** argv){
    CHECK(argc==2);std::ifstream f(argv[1],std::ios::binary|std::ios::ate);CHECK(f);
    const auto size=f.tellg();CHECK(size==0x600000||size==0x800000);
    std::vector<unsigned char> b(static_cast<std::size_t>(size));f.seekg(0);CHECK(f.read(reinterpret_cast<char*>(b.data()),size));
    std::vector<Word> r(b.size()/2);for(unsigned i=0;i<r.size();++i)r[i]=Word(b[2*i]+256u*b[2*i+1]);
    unsigned runs=0,matches=0,mistakes=0,redeals=0,ticks=0,checks=0;
    for(unsigned settings=0;settings<4;++settings)for(unsigned seed=0;seed<64;++seed){
        const bool two=settings&2,hard=settings&1;
        std::fill_n(r.begin(),0x8000,Word(0));r[0x21fd]=Word(settings);r[0x2308]=Word(seed*1021);r[0x3d2c]=Word(seed);
        CHECK(reset_records_00DD30(r).ok);r[0xe04]=0;r[0xe05]=0;r[0xe06]=512;r[0xe07]=256;r[0xdda]=160;r[0xddb]=120;
        CHECK(number::initialize_025316(r));
        const auto mode=menu_native::read_mode(r,two?0x19:0x18);CHECK(mode);
        const auto h=menu_native::decode_resource_header(r,mode->resource);CHECK(h);
        const unsigned d=h->address+h->raw[0x22]+(unsigned(h->raw[0x23])<<16);
        TestRouter router;ShapeSorterServices svc{router,std::span<Word>(r)};
        std::array<std::array<Word,22>,2> cursors{};
        for(unsigned i=0;i<r[d+3];++i){const unsigned record=d+5+7*i;const Word desc=r[record];
            std::vector<Word> o(r[desc]);CHECK(number_construct_record(r,o,desc,Word(i+1),0x4444,record,svc));
            if(desc==0xb1c1){CHECK(o[4]<2);std::copy(o.begin(),o.end(),cursors[o[4]].begin());}
        }
        auto address=[&](unsigned p,unsigned i){return number::cell_word({p,i/r[9],i%r[9]});};
        for(unsigned p=0;p<(two?2u:1u);++p){auto& o=cursors[p];CHECK(o[4]==p&&o[19]==0xffff);
            auto select=[&](unsigned i){o[9]=Word(i%r[9]);o[10]=Word(i/r[9]);return number::apply_selection_state_013C04(r,o);};
            // Repeated deterministic selections exercise cancellation, a
            // mismatch and a match before the three-pair redeal boundary.
            while(r[0x18+p]){
                unsigned a=6,b=6,wrong=6;
                for(unsigned i=0;i<6;++i)if(r[address(p,i)]!=0xffff){a=i;break;}
                CHECK(a<6);
                for(unsigned i=a+1;i<6;++i)if(r[address(p,i)]!=0xffff){if(r[address(p,i)+1]==r[address(p,a)+1])b=i;else wrong=i;}
                CHECK(b<6);
                CHECK(select(a).result==number::Selection::First);
                CHECK(select(a).result==number::Selection::Cancel);
                CHECK(select(a).result==number::Selection::First);
                if(wrong<6){CHECK(select(wrong).result==number::Selection::Mismatch);++mistakes;}
                const auto before=r[0x18+p];auto result=select(b);
                CHECK(result.result==number::Selection::Match&&result.first==number::Cell(p,a/r[9],a%r[9]));
                CHECK(r[0x18+p]==before-1&&r[address(p,a)]==0xffff&&r[address(p,b)]==0xffff);++matches;
                // The retail 2034 animation acknowledgement is provided
                // explicitly here; this is not a live event-loop test.
                o[0x14]=1;CHECK(number::acknowledge_013EA5(r,o)==number::Ack::Deferred&&o[0x15]==1);o[0x14]=o[0x15]=0;
                const auto ack=number::acknowledge_013EA5(r,o);
                if(!r[0x18+p]){CHECK(ack==(r[0x19-p]?number::Ack::PlayerFinished:number::Ack::GameFinished)&&o[5]);break;}
                if(r[0x1a+p]%3==0){
                    CHECK(ack==number::Ack::Redeal);std::array<Word,12> sprites{};
                    for(unsigned i=0;i<6;++i){sprites[2*i]=r[address(p,i)+2];sprites[2*i+1]=r[address(p,i)+3];}
                    CHECK(number::deal_02536E(r,p)&&number_refresh_0254DE(r,p,svc));
                    CHECK(number_slide_begin_0138F7(r,o,svc));const Word slot=o[19];
                    CHECK(router.timers[slot][2]==100&&router.timers[slot][3]==1);
                    CHECK(number_slide_tick_013A33(r,o,slot,1,svc)==false);
                    unsigned n=0;for(;n<32;){auto moving=number_slide_tick_013A33(r,o,slot,0,svc);CHECK(moving);++n;if(!*moving)break;}
                    CHECK(n==(two?18:17)&&o[19]==0xffff&&o[9]==0&&o[10]==0&&o[11]==0xffff&&o[12]==0xffff);
                    CHECK(!router.cancellations.empty()&&router.cancellations.back()[2]==slot);ticks+=n;++redeals;
                    for(unsigned i=0;i<6;++i)for(unsigned k=0;k<2;++k){const Word sprite=r[address(p,i)+2+k];CHECK(sprite==sprites[2*i+k]);
                        const auto xy=number::position({p,i/r[9],i%r[9]},two);const unsigned q=shape::sprite_record(sprite);
                        CHECK(r[q+5]==xy[0]&&r[q+6]==xy[1]);++checks;
                    }
                }else{CHECK(ack==number::Ack::ContinueBoard&&o[11]==0xffff&&o[12]==0xffff&&o[3]);}
            }
            CHECK(r[0x1a+p]==(hard?9:6)&&r[0x16+p]==(hard?6:4));
        }
        CHECK(r[0x18]==0&&r[0x19]==0&&r[0xd97]==r[d+3]);
        CHECK(number::rating_013EA5(two,r[0x16],r[0x17])==(two?1:hard?0:1));++runs;
    }
    for(Word a=0;a<10;++a)for(Word b=0;b<10;++b){CHECK(number::rating_013EA5(true,a,b)==(a==b?1:a<b?2:0));CHECK(number::rating_013EA5(false,a,b)==(a<2?2:a<5?1:0));}
    std::cout<<runs<<" bounded progress runs, "<<matches<<" matches, "<<mistakes<<" mismatches, "<<redeals<<" redeals, "<<ticks<<" slide ticks, "<<checks<<" retained sprite-position checks passed\n";
}
