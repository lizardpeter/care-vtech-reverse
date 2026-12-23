#include <care/activities/ShapeSorterSpriteCollision.hpp>
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>
using namespace care::activities::shape_native;
static unsigned frame(std::span<const Word> r,unsigned group,unsigned animation,unsigned f){
    const unsigned g=far_words(r[0xadf5+2*group],r[0xadf6+2*group]);
    assert(animation<r[g+2]);
    const unsigned s=g+r[g+4+2*animation];assert(f<r[s+1]);
    return s+r[s+2+f];
}
static void sprite(std::span<Word> r,unsigned i,unsigned h,Word x,Word y,Word low,Word high,bool visible=true){
    const unsigned p=sprite_record(i);
    r[p+2]=low;r[p+3]=high;r[p+4]=visible?0x2800:0x2000;r[p+5]=x;r[p+6]=y;
    r[p+14]=word(h>>16);r[p+15]=word(h);
}
int main(int argc,char** argv){
    assert(argc==2);
    std::ifstream f(argv[1],std::ios::binary);assert(f);
    std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(f)),{});
    std::vector<Word> ram(bytes.size()/2);
    for(unsigned i=0;i<ram.size();++i)ram[i]=word(bytes[2*i]+256u*bytes[2*i+1]);
    assert(ram.size()>=0x300000);
    std::fill_n(ram.begin(),0x4000,Word(0));
    for(unsigned m=0x14;m<=0x17;++m){
        const auto h=far_words(ram[0xada7+2*m],ram[0xada8+2*m]);
        for(unsigned off:{0x28,0x2a}) {
            const auto q=h+far_words(ram[h+off+1],ram[h+off]);
            assert(ram[q]==0);
        }
    }
    unsigned checked=0,hits=0,empty=0;
    const unsigned target=frame(ram,0x37,2,0);
    for(unsigned a=0;a<8;++a){
        const unsigned g=far_words(ram[0xadf5+2*0x3a],ram[0xadf6+2*0x3a]);
        const unsigned s=g+ram[g+4+2*a];
        for(unsigned fr=0;fr<ram[s+1];++fr){
            const unsigned h=frame(ram,0x3a,a,fr);
            for(unsigned x=134;x<=166;++x)for(unsigned y=80;y<=112;++y){
                sprite(ram,0,h,word(x),word(y),0x1111,0x2222);
                sprite(ram,1,target,150,100,0x1234,0x5678);
                const auto result=target_collision_live(ram,0);
                assert(result.ok);
                const bool has=a!=2&&a!=3;
                // Independent literal offsets from the six retail falling
                // animation families, and target's [-11,-12,10,-9] box.
                constexpr int offsets[8][4]={{-5,3,4,5},{-5,1,4,4},{0,0,0,0},{0,0,0,0},
                    {-5,0,4,3},{-6,2,5,5},{-6,2,5,5},{-5,2,4,5}};
                const auto& o=offsets[a];
                const bool expected=has&&int(x)+o[0]<=160&&int(x)+o[2]>139&&
                    int(y)+o[1]<=91&&int(y)+o[3]>88;
                assert(bool(result.receiver)==expected);
                if(expected){
                    assert((result.receiver==std::array<Word,2>{0x1234,0x5678}));
                    assert(ram[0xdc1]==0x3fa&&ram[0xdd1]==0&&(ram[sprite_record(1)+4]&0x200));
                    assert(ram[0xdc2]==std::max(139,int(x)+o[0])&&ram[0xdc3]==std::max(88,int(y)+o[1]));
                    assert(ram[0xdc4]==std::min(160,int(x)+o[2])&&ram[0xdc5]==std::min(91,int(y)+o[3]));
                    ++hits;
                }
                if(!has)++empty;
                ++checked;
            }
        }
    }
    // Non-target typed collision precedes the target; invisible and
    // unowned sprites cannot be caught; owner routing is two words.
    sprite(ram,0,frame(ram,0x3a,0,0),150,86,1,2);
    sprite(ram,1,frame(ram,0x3a,1,0),150,88,3,4);
    sprite(ram,2,target,150,100,5,6);
    sprite(ram,3,target,150,100,7,8,false);
    assert((target_collision_live(ram,0).receiver==std::array<Word,2>{5,6}));
    ram[sprite_record(2)+2]=ram[sprite_record(2)+3]=0;
    assert(target_collision_live(ram,0).ok&&!target_collision_live(ram,0).receiver);
    ram[0x2053]=1;assert(!target_collision_live(ram,0).ok);
    ram[0x2053]=0;ram[sprite_record(0)+14]=0xffff;assert(!target_collision_live(ram,0).ok);
    std::cout<<checked<<" original-frame positions, "<<hits<<" target hits, "<<empty<<" empty-frame cases passed\n";
}
