#include <care/runtime/RetailNumberMatchingScene.hpp>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>
using namespace care::runtime;
using namespace care::runtime::startup;
#define CHECK(x) do {if(!(x))throw std::runtime_error(#x);}while(false)
struct TestRouter {
    unsigned timers{};
    std::optional<std::uint32_t> invoke_value(delegate::Invocation a) noexcept {
        if(a.target_word==0x026e69&&a.args.size()==4&&timers<50)return timers++;
        return {};
    }
};
int main(int argc,char** argv){
    CHECK(argc==2);std::ifstream f(argv[1],std::ios::binary|std::ios::ate);CHECK(f);
    const auto size=f.tellg();CHECK(size==0x600000||size==0x800000);
    std::vector<unsigned char> b(static_cast<std::size_t>(size));f.seekg(0);CHECK(f.read(reinterpret_cast<char*>(b.data()),size));
    std::vector<Word> r(b.size()/2);for(unsigned i=0;i<r.size();++i)r[i]=Word(b[2*i]+256u*b[2*i+1]);
    unsigned permutations=0,boards=0,comparisons=0,constructors=0,backs=0;
    for(Word n:{4,5,6,10})for(unsigned seed=0;seed<65536;++seed){
        r[0x2308]=Word(seed);CHECK(shape::init_permutation_027370(r,n));unsigned seen=0;
        for(unsigned i=0;i<n;++i){auto v=shape::next_permutation_0272F6(r);CHECK(v&&*v<n&&!(seen&(1u<<*v)));seen|=1u<<*v;}
        CHECK(seen==(1u<<n)-1);++permutations;
    }
    for(unsigned settings=0;settings<4;++settings){
        const bool two=settings&2,hard=settings&1;r[0x21fd]=Word(settings);
        for(unsigned seed=0;seed<65536;++seed){
            r[0x2308]=Word(seed);r[0x3d2c]=Word(seed);r[0x3d2d]=Word(seed*13+1);
            CHECK(number::initialize_025316(r));CHECK(r[0x18]==(hard?9:6)&&r[0x19]==(two?r[0x18]:0));
            CHECK(r[0x68]==2*(Word(r[0x3d2c]+r[0x3d2d])%5)&&r[0x69]==r[0x68]+1);
            for(unsigned p=0;p<(two?2u:1u);++p)for(Word progress:{0,3,6}){
                r[0x1a+p]=progress;CHECK(number::deal_02536E(r,p));
                std::array<unsigned,10> count{};unsigned plain=0;
                std::array<unsigned,6> cells{};unsigned k=0;
                for(unsigned row=0;row<r[8];++row)for(unsigned col=0;col<r[9];++col){
                    const unsigned a=number::cell_word({p,row,col});cells[k++]=a;
                    const Word id=r[a+1],packed=r[a];CHECK(id<(hard?10:5));++count[id];
                    if(!(packed>>8)){++plain;CHECK(progress<6&&packed==id);}
                    else {CHECK((packed>>8)==r[0x2d3ce + id]);CHECK((packed&255)<32);}
                    const auto back=number::background_frame(r,packed);CHECK(back&&*back<8);++backs;
                }
                CHECK(plain==(progress<6?3:0));CHECK(std::count(count.begin(),count.end(),2u)==3);
                CHECK(std::all_of(count.begin(),count.end(),[](auto n){return n==0||n==2;}));
                if(seed<256){
                    std::array<Word,22> o{};o[4]=Word(p);
                    for(unsigned a=0;a<6;++a)for(unsigned b=0;b<6;++b){
                        o[9]=Word(a%r[9]);o[10]=Word(a/r[9]);o[11]=Word(b%r[9]);o[12]=Word(b/r[9]);
                        CHECK(number::classify_013C04(r,o)==(a==b?number::Selection::Cancel:r[cells[a]+1]==r[cells[b]+1]?number::Selection::Match:number::Selection::Mismatch));++comparisons;
                    }
                }
                ++boards;
            }
        }
        for(unsigned seed=0;seed<64;++seed){
            std::fill_n(r.begin(),0x8000,Word(0));r[0x21fd]=Word(settings);r[0x2308]=Word(seed*1021);r[0x3d2c]=Word(seed);
            CHECK(reset_records_00DD30(r).ok);r[0xe04]=0;r[0xe05]=0;r[0xe06]=512;r[0xe07]=256;r[0xdda]=160;r[0xddb]=120;
            CHECK(number::initialize_025316(r));
            const auto mode=menu_native::read_mode(r,two?0x19:0x18);CHECK(mode&&mode->raw[3]==2&&mode->raw[4]==0x5316&&mode->count==7);
            const auto h=menu_native::decode_resource_header(r,mode->resource);CHECK(h);
            const unsigned d=h->address+h->raw[0x22]+(unsigned(h->raw[0x23])<<16);CHECK(r[d+2]==0&&r[d+3]==(two?28:14));
            TestRouter router;ShapeSorterServices svc{router,std::span<Word>(r)};
            for(unsigned i=0;i<r[d+3];++i){const unsigned record=d+5+7*i;std::vector<Word> o(r[r[record]]);CHECK(number_construct_record(r,o,r[record],Word(i+1),0x4444,record,svc));++constructors;}
            CHECK(r[0xd97]==r[d+3]);
            for(unsigned p=0;p<(two?2u:1u);++p)for(unsigned row=0;row<r[8];++row)for(unsigned col=0;col<r[9];++col){const auto a=number::cell_word({p,row,col});CHECK(r[a+2]!=r[a+3]);CHECK(shape::owned_sprite(r,r[a+2])&&shape::owned_sprite(r,r[a+3]));}
        }
    }
    std::cout<<permutations<<" full permutations, "<<boards<<" deals, "<<backs<<" card back resolutions, "<<comparisons<<" pair classifications, "<<constructors<<" original scene constructors passed\n";
}
