#include <care/activities/ShapeSorterCollision.hpp>
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <vector>
#include <algorithm>
#include <iostream>
using namespace care::activities::shape_native;
using Record=std::array<Word,8>;
struct Kernels {
    std::vector<Record> sprites,scene;
    unsigned sprite_index{},scene_index{},sprite_begins{},scene_begins{};
    bool fail=false;
    std::optional<bool> begin_sprites(Word s,Word x,Word y){assert(s<100&&!x&&!y);++sprite_begins;sprite_index=0;if(fail)return {};return !sprites.empty();}
    std::optional<bool> begin_scene(Word s,Word x,Word y){assert(s<100&&!x&&!y);++scene_begins;scene_index=0;if(fail)return {};return !scene.empty();}
    static std::optional<bool> next(std::span<Word> out,const std::vector<Record>& rs,unsigned& i){if(i==rs.size())return false;std::copy(rs[i].begin(),rs[i].end(),out.begin());++i;return true;}
    std::optional<bool> next_sprite(std::span<Word> out){return next(out,sprites,sprite_index);}
    std::optional<bool> next_scene(std::span<Word> out){return next(out,scene,scene_index);}
};
int main(){
    unsigned cases=0;
    for(unsigned ns=0;ns<=8;++ns)for(unsigned ng=0;ng<=8;++ng)
    for(unsigned is=0;is<=ns;++is)for(unsigned ig=0;ig<=ng;++ig){
        std::vector<Word> ram(0x1000);ram[0xdd1]=1;ram[0xd95]=7;
        Kernels k;for(unsigned i=0;i<ns;++i)k.sprites.push_back({0,word(100+i),200,word(i==is?0x3fa:7),0,0,0,0});
        for(unsigned i=0;i<ng;++i)k.scene.push_back({0,word(300+i),400,word(i==ig?0x3fa:9),0,0,0,0});
        const auto hit=target_collision_027F16(ram,99,k);assert(hit.ok&&ram[0xdd1]==0&&ram[0xd9f]==99&&k.sprite_begins==1);
        if(is<ns){assert((hit.receiver==std::array<Word,2>{word(100+is),200}));assert(k.scene_begins==0&&ram[0xd95]==2);}
        else if(ig<ng){assert((hit.receiver==std::array<Word,2>{word(300+ig),400}));assert(k.scene_begins==1&&ram[0xd95]==1);}
        else {assert(!hit.receiver&&k.scene_begins==1&&ram[0xd95]==0);}
        ++cases;
    }
    std::vector<Word> ram(0x1000);Kernels k;
    assert(target_collision_027F16(ram,100,k).ok&&!k.sprite_begins);
    assert(!target_collision_027F16(std::span(ram).first(0xdd1),0,k).ok);
    k.fail=true;assert(!target_collision_027F16(ram,0,k).ok);
    std::cout<<cases<<" collision enumeration and target filtering cases passed\n";
}
