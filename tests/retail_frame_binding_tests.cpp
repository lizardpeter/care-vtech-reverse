#include <care/graphics/RetailFrameBinding.hpp>
#include <stdexcept>
#include <vector>
namespace rb=care::graphics::retail;
#define CHECK(x) do{if(!(x))throw std::runtime_error(#x);}while(false)
int main(){
    std::vector<rb::Word> r(0x8000,0);
    CHECK(rb::bind_frame(r).error==rb::BindError::NoEnabledLayer);
    CHECK(rb::bind_frame(std::span<const rb::Word>(r).first(0x2FFF)).error==rb::BindError::ShortRam);
    r[0x2810]=3;r[0x2811]=5;r[0x2813]=8;r[0x2814]=0x1000;r[0x2815]=0x1800;
    r[0x2820]=0x4567;r[0x2821]=0x1234;r[0x2822]=0x8901;r[0x282A]=3;
    r[0x2819]=0xE;r[0x281A]=0x2000;r[0x281B]=0xFFFF;r[0x2842]=1;
    for(unsigned attrs=0;attrs<=0xFFFF;++attrs){
        r[0x2812]=static_cast<rb::Word>(attrs);
        const auto f=rb::bind_frame(r);CHECK(f.ok());
        const unsigned n=(512u/(8u<<((attrs>>4)&3)))*(256u/(8u<<((attrs>>6)&3)));
        CHECK(f.pages[0].map.size()==n&&f.pages[0].extra.size()==(n+1)/2);
        CHECK(f.pages[0].map.data()==r.data()+0x1000&&f.pages[0].extra.data()==r.data()+0x1800);
        CHECK(f.pages[0].x==3&&f.pages[0].y==5&&f.pages[0].segment==0x4567&&f.pages[0].blend==3);
        CHECK(f.pages[1].map.size()==1&&f.pages[1].extra.empty()&&f.pages[1].segment==0x1234);
        CHECK(f.palette.data()==r.data()+0x2B00&&f.sprites.data()==r.data()+0x2C00);
        CHECK(f.sprite_segment==0x8901&&f.sprite_control==1&&f.blend==3);
    }
    r[0x2813]=0x18;CHECK(rb::bind_frame(r).error==rb::BindError::UnsupportedRowScroll);
    r[0x2813]=8;r[0x2814]=0x2800;CHECK(rb::bind_frame(r).error==rb::BindError::MapRange);
    r[0x2813]=0xA;r[0x2814]=0x1000;r[0x2815]=0xFFFF;CHECK(rb::bind_frame(r).ok());
    r[0x2813]=8;CHECK(rb::bind_frame(r).failed_page==1);
    r[0x2813]=0;r[0x281A]=0xFFFF;CHECK(rb::bind_frame(r).failed_page==2);
    r[0x2819]=0;CHECK(rb::bind_frame(r).ok()); // sprites only
}
