#include <care/runtime/RetailMenuSession.hpp>
#include <iostream>
#include <stdexcept>
namespace mn=care::runtime::menu_native;
#define CHECK(x) do{if(!(x))throw std::runtime_error(#x);}while(false)
int main(int argc,char** argv){
    CHECK(argc==2);mn::MenuSession s;CHECK(s.open(argv[1]));
    constexpr std::array<mn::Word,6> branches{0x8291,0x82AF,0x82D3,0x82F2,0x8315,0x833A};
    CHECK(std::equal(branches.begin(),branches.end(),s.rom.begin()+0xBD46));
    const auto bg=mn::plan_background(s.rom,0x13);CHECK(bg);
    for(unsigned i=0;i<6;++i){const auto at=bg->palette+mn::color_palette_index(i);
        CHECK(std::equal(mn::ColorTriplets[i].begin(),mn::ColorTriplets[i].end(),s.rom.begin()+at));}
    for(unsigned seed=0;seed<65536;++seed)for(unsigned n:{2,4,6,7,12}){
        mn::RandomPermutation r{static_cast<mn::Word>(seed)};CHECK(r.init(n));unsigned seen=0;
        for(unsigned j=0;j<n;++j){const auto v=r.next();CHECK(v&&*v<n&&!(seen&(1u<<*v)));seen|=1u<<*v;}
        CHECK(seen==(1u<<n)-1&&!r.next());
    }
    std::vector<mn::Word> ram(0x3000,0);
    constexpr std::array<unsigned,6> target_pair{0xE1,0xE7,0xE5,0xEB,0xE9,0xE3};
    for(unsigned c=0;c<6;++c){CHECK(mn::color_target_palette_027453(ram,c));
        for(unsigned p=0x2BE1;p<=0x2BEB;p+=2){CHECK(ram[p]==s.rom[bg->palette+target_pair[c]]);CHECK(ram[p+1]==s.rom[bg->palette+target_pair[c]+1]);}}
    for(unsigned seed=0;seed<65536;++seed)for(mn::Word flags:{0,1}){
        mn::RandomPermutation r{static_cast<mn::Word>(seed)};ram[8]=0xFFFF;
        for(int rep=0;rep<2;++rep){const auto old=ram[8];CHECK(mn::generate_color_round(ram,flags,r));CHECK(ram[8]!=old);
            std::array<unsigned,6> counts{};
            for(unsigned cell=0;cell<12;++cell){const auto c=ram[0x1B+cell];CHECK(c<(flags?6:4));++counts[c];
                CHECK(std::equal(mn::ColorTriplets[c].begin(),mn::ColorTriplets[c].end(),ram.begin()+0x2B00+mn::color_palette_index(cell)));}
            for(unsigned j=0;j<6;++j)CHECK(counts[j]==(flags?2u:j<4?3u:0u));
        }
    }
    // Every grid origin and direction, including the top row entry and wrap.
    for(int row=-1;row<3;++row)for(unsigned col=0;col<4;++col)for(mn::Word d:{1,2,0x10,0x20}){
        std::fill_n(ram.begin()+0x27,12,mn::Word{0});mn::ColorPosition p{row,col};if(row>=0)ram[0x27+4*row+col]=0xF;
        const auto result=mn::color_move_014FE7(ram,p,d);CHECK(result.valid);
        if(row==-1&&(d==1||d==2)){CHECK(!result.moved);continue;}
        CHECK(result.moved);CHECK(p.row==(d==0x10?(row<=0?2:row-1):d==0x20?(row==2?0:row+1):row));
        CHECK(p.col==(d==1?(col+3)%4:d==2?(col+1)%4:col));
        CHECK(ram[0x27+4*p.row+p.col]==0xF);CHECK(std::count(ram.begin()+0x27,ram.begin()+0x33,0xF)==1);
    }
    std::fill_n(ram.begin()+0x27,12,mn::Word{0});mn::ColorPosition a{0,0},b{0,1};ram[0x27]=ram[0x28]=0xF;
    CHECK(!mn::color_move_014FE7(ram,a,2).moved&&a.col==0);CHECK(mn::color_move_014FE7(ram,b,2).moved);CHECK(mn::color_move_014FE7(ram,a,2).moved);
    for(unsigned flags=0;flags<4;++flags)for(unsigned p1=0;p1<=10;++p1)for(unsigned p2=0;p2<=10;++p2){
        unsigned expected{};if(flags&2){const unsigned t=flags&1?4:3;expected=p1<t&&p2<t?3:p1<p2?0:p1==p2?1:2;}
        else expected=flags&1?(p1<5?0:p1<8?1:2):(p1<3?0:p1<5?1:2);
        CHECK(mn::color_rating_018469(flags,p1,p2)==expected);
    }
    // Actual ROM: full session in each settings combination. Place player
    // one on a matching tile using only the recovered direction operation.
    for(mn::Word flags:{0,1,2,3}){
        s.state.settings=flags;CHECK(s.enter(0x13));const auto initial=s.frame.pixels;
        CHECK(s.confirm());const unsigned total=flags&1?10:6;
        for(unsigned round=0;round<total;++round){
            for(unsigned step=0;step<16;++step){CHECK(s.tick(1));CHECK(s.color.reveal==step+1);}
            CHECK(s.color.phase==mn::ColorSession::Phase::Move&&s.frame.pixels!=initial);
            const auto target=s.color.words[8];unsigned cell=0;while(cell<12&&s.color.words[0x1B+cell]!=target)++cell;CHECK(cell<12);
            for(unsigned i=0;i<=cell/4;++i)CHECK(s.direction(0x20));
            for(unsigned i=0;i<cell%4;++i)CHECK(s.direction(2));
            CHECK(s.color.players[0].row==int(cell/4)&&s.color.players[0].col==cell%4);
            if(flags&2){CHECK(s.color_direction(3,0x20));}
            CHECK(s.confirm());CHECK(s.color.rounds==round+1&&s.color.words[0x43]==round+1);
            CHECK(s.ram[0x43]==round+1);CHECK(!s.color.settle()); // no double scoring
            if(round+1<total)CHECK(s.confirm());
        }
        CHECK(s.color.phase==mn::ColorSession::Phase::Finished&&s.color.feedback()==0x21);
        CHECK(s.back()&&s.mode==0x1B&&s.color.phase==mn::ColorSession::Phase::Idle);
    }
    std::cout<<"327680 permutations, 262144 generated rounds, grid/occupancy, all feedback thresholds, 32 rendered rounds across all settings passed\n";
}
