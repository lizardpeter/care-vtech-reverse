#include <care/runtime/RetailMenuSession.hpp>
#include <iostream>
#include <stdexcept>
#define CHECK(x) do { if(!(x)) throw std::runtime_error(#x); } while(false)
namespace mn=care::runtime::menu_native;
int main(int argc,char** argv){
    CHECK(argc==2);mn::MenuSession s;CHECK(s.open(argv[1]));
    s.automatic_color=true;
    // All four feedback modes must render actual sprite-backed scenes.
    for(mn::Word mode:{0x21,0x22,0x23,0x26}){
        s.state.last_activity=0x13;
        CHECK(s.enter(mode)&&s.kind==mn::SceneKind::FeedbackPreview&&s.frame.ok());
        CHECK(s.sprites&&s.sprites->serialized>0);
        CHECK(s.confirm()&&s.mode==0x1E);
        CHECK(s.selection==0&&s.confirm()&&s.mode==0x1B);
    }
    for(mn::Word flags:{0,1,2,3}){
        s.state.settings=flags;
        CHECK(s.enter(0x13)&&s.confirm()&&s.timeline.running());
        using Stage=mn::ColorTimeline::Stage;
        const auto total=flags&1?10u:6u;
        for(unsigned round=0;round<total;++round){
            CHECK(s.timeline.stage==Stage::Reveal);
            CHECK(s.tick(16*mn::ColorTiming::reveal));
            CHECK(s.timeline.stage==Stage::MusicWait);
            auto before=s.frame.pixels;
            CHECK(s.direction(0x20)&&s.frame.pixels==before);
            CHECK(s.tick(s.timeline.remaining)&&s.timeline.movement_allowed());
            CHECK(s.direction(0x20));
            if(flags&2)CHECK(s.color_direction(3,0x20));
            CHECK(s.confirm()&&s.color.rounds==round); // cannot force settlement
            CHECK(s.tick(mn::ColorTiming::cutoff)&&!s.timeline.movement_allowed());
            before=s.frame.pixels;CHECK(s.direction(2)&&s.frame.pixels==before);
            CHECK(s.tick(mn::ColorTiming::judgement-mn::ColorTiming::cutoff));
            CHECK(s.color.rounds==round+1);
            CHECK(s.tick(mn::ColorTiming::settle(flags&2)-mn::ColorTiming::judgement));
        }
        CHECK(s.kind==mn::SceneKind::FeedbackPreview&&mn::color_feedback_screen(s.mode));
        CHECK(s.confirm()&&s.mode==0x1E);
        CHECK(s.direction(0x20)&&s.selection==1);
        CHECK(s.confirm()&&s.mode==0x13&&s.color.phase==mn::ColorRoundState::Phase::Idle);
    }
    std::cout<<"Timed scene entry, feedback previews and replay/return routes passed\n";
}
