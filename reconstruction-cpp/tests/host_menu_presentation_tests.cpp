#include <care/runtime/HostMenuPresentation.hpp>
#include <iostream>
#include <stdexcept>
#define CHECK(x) do{if(!(x))throw std::runtime_error(#x);}while(false)
namespace mn=care::runtime::menu_native;
int main(int argc,char** argv){
    std::vector<mn::Word> frame(320*256);std::vector<std::uint32_t> pixels(320*240);
    for(unsigned v=0;v<65536;++v)frame[v]=static_cast<mn::Word>(v);
    CHECK(mn::host_frame_bgrx(frame,pixels));
    for(unsigned v=0;v<65536;++v){
        const auto r=(v>>10)&31,g=(v>>5)&31,b=v&31;
        const auto e=[](unsigned n){return (n<<3)|(n>>2);};
        CHECK(pixels[v]==((v&0x8000)?0u:(e(r)<<16)|(e(g)<<8)|e(b)));
    }
    CHECK(!mn::host_frame_bgrx(std::span(frame).first(10),pixels));
    CHECK(!mn::host_frame_bgrx(frame,std::span(pixels).first(10)));
    if(argc==2){
        mn::MenuSession s;s.automatic_color=true;CHECK(s.open(std::filesystem::path(argv[1])));
        using K=mn::HostMenuKey;auto key=[&](K k){CHECK(mn::dispatch_host_key(s,k));};
        key(K::Down);key(K::Confirm);key(K::Confirm);CHECK(s.mode==0x1B);
        for(int i=0;i<3;++i)key(K::Right);
        CHECK(s.selection==3);key(K::Confirm);CHECK(s.mode==0x13);key(K::Confirm);
        CHECK(s.tick(16*mn::ColorTiming::reveal)&&s.tick(s.timeline.remaining));
        CHECK(mn::host_menu_title(s).find("MOVE")!=std::string::npos);
        key(K::Down);CHECK(s.color.jumps[0].active);
        CHECK(mn::host_frame_bgrx(s.frame.pixels,pixels));
        for(unsigned round=0;round<6;++round){
            if(round){CHECK(s.tick(16*mn::ColorTiming::reveal)&&s.tick(s.timeline.remaining));}
            CHECK(s.tick(mn::ColorTiming::cutoff)&&s.tick(mn::ColorTiming::judgement-mn::ColorTiming::cutoff));
            CHECK(s.tick(mn::ColorTiming::settle(false)-mn::ColorTiming::judgement));
        }
        CHECK(s.kind==mn::SceneKind::FeedbackPreview);key(K::Confirm);key(K::Down);key(K::Confirm);CHECK(s.mode==0x13);
    }
    std::cout<<"65536 RGB555 conversions, bounds and optional real-ROM host input loop passed\n";
}
