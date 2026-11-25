#pragma once
#include <care/activities/ShapeSorterDispatch.hpp>
#include <care/activities/ShapeSorterSpriteCollision.hpp>
#include <care/runtime/RetailOpeningTransition.hpp>
#include <care/runtime/RetailDelegateBatch.hpp>

namespace care::runtime::startup {
namespace shape = care::activities::shape_native;
inline constexpr Word shape_rating_mode(Word grade) noexcept {
    return grade==3?0x26:grade==2?0x21:grade==1?0x23:0x22;
}
struct ShapeFrame {std::uint32_t sequence{},header{};Word count{};};
inline std::optional<ShapeFrame> shape_frame(std::span<const Word> r,Word index,
                                              Word animation,Word frame) noexcept {
    using namespace menu_native;
    if(index>=100||!near_room(r,0xd94)||!shape::owned_sprite(r,index))return {};
    const unsigned p=shape::sprite_record(index);
    const auto g=far(r[p],r[p+1]);
    if(!g||*g<0x8000||!room(r,*g,3)||animation>=r[*g+2]||
       !room(r,*g+4+2u*animation))return {};
    const auto s=*g+r[*g+4+2u*animation];
    if(!room(r,s,2)||frame>=r[s+1]||!room(r,s+2u+frame))return {};
    const auto h=s+r[s+2u+frame];
    if(!room(r,h,11))return {};
    return ShapeFrame{s,h,r[s+1]};
}

// Native services for the admitted Shape Sorter sprite families. The router
// owns timers, effects, and seven-word event queuing; the original bus
// contains sprite records, ROM frame geometry and PPU staging data.
template<class RouterLike>
struct ShapeSorterServices {
    RouterLike& router;
    std::span<Word> ram;
    bool post(const shape::Event& e) noexcept {return router.invoke({0x01C278,e});}
    bool effect(Word id,Word gain,Word pan,Word flags) noexcept {
        const std::array<Word,4> args{id,gain,pan,flags};
        return router.invoke_value({0x0258EA,args}).has_value();
    }
    bool rating(Word grade,Word delay) noexcept {
        if(grade>3)return false;
        return post({0x2003,ram[0x2209],ram[0x220a],shape_rating_mode(grade),0x0804,delay,0});
    }
    std::optional<Word> timer(Word low,Word high,Word delay,Word recurring) noexcept {
        const std::array<Word,4> args{low,high,delay,recurring};
        const auto t=router.invoke_value({0x026D55,args});
        if(!t||*t>=50)return {};
        return Word(*t);
    }
    bool cancel_timer(Word low,Word high,Word slot) noexcept {
        const std::array<Word,3> args{low,high,slot};return router.invoke({0x026E30,args});
    }
    std::optional<Word> sprite_timer(unsigned p,Word delay,Word animation) noexcept {
        if(!delay)return {};
        const std::array<Word,4> args{ram[p+2],ram[p+3],delay,animation};
        const auto t=router.invoke_value({0x026E69,args});
        if(!t||*t>=50)return {};
        return Word(*t);
    }
    bool position(Word i,Word x,Word y) noexcept {
        if(i>=100||!shape::owned_sprite(ram,i))return false;
        const unsigned p=shape::sprite_record(i);
        if(ram[p+4]&0x8000)return false; // camera-follow branch is separate
        ram[p+5]=x;ram[p+6]=y;return true;
    }
    bool transfer(Word i) noexcept {return transfer_sprite_00DE9C(ram,i);}
    bool set_frame(Word i,Word a,Word f) noexcept {return sprite_animation_00EF45(ram,i,a,f);}
    std::optional<Word> create(Word g,Word lo,Word hi,Word x,Word y) noexcept {
        auto i=allocate_sprite_00F062(ram,g,lo,hi,x,y);if(!i)return {};
        ram[shape::sprite_record(*i)+4]|=0x2000; // 00ECB1
        return i;
    }
    // F23F resolves the currently displayed frame before setting the
    // requested pending animation. The first scheduled delay is ONE;
    // do not replace the displayed frame early or advance it immediately.
    bool start(Word i,Word a,Word f) noexcept {
        if(!near_room(ram,0x3d21)||!shape_frame(ram,i,a,f))return false;
        const unsigned p=shape::sprite_record(i);
        const auto current=shape_frame(ram,i,ram[p+7],ram[p+8]);
        if(!current)return false;
        ram[p+12]=Word(current->sequence>>16);ram[p+13]=Word(current->sequence);
        ram[p+14]=ram[0xd9b]=Word(current->header>>16);
        ram[p+15]=ram[0xd9c]=Word(current->header);
        const auto slot=sprite_timer(p,1,a);if(!slot)return false;
        ram[p+11]=*slot;ram[p+9]=a;ram[p+10]=f;ram[p+4]|=0x400;return true;
    }
    bool stop(Word i) noexcept {
        if(i>=100||!shape::owned_sprite(ram,i))return false;
        const unsigned p=shape::sprite_record(i);
        const std::array<Word,3> args{ram[p+2],ram[p+3],ram[p+11]};
        if(!router.invoke({0x026E30,args})||
           !remove_opening_events(ram,0x1ba4,ram[p+2],ram[p+3],0x103))return false;
        ram[p+9]=ram[p+10]=ram[p+11]=0xffff;return true;
    }
    // F330, admitted frames: normal positioning, nonzero delay, no 0104
    // frame event and either no sound or the retail C011 miss effect.
    // Original terminal frames leave the scheduled slot until F525.
    std::optional<bool> advance(Word i,Word extra_cue=0xffff) noexcept {
        if(i>=100||!shape::owned_sprite(ram,i))return {};
        const unsigned p=shape::sprite_record(i);
        const Word a=ram[p+9],f=ram[p+10];
        if(a==0xffff||f==0xffff){ram[p+11]=0xffff;return false;}
        const auto q=shape_frame(ram,i,a,f);if(!q)return {};
        const auto h=q->header;const Word next=ram[h+5],cue=ram[h+3];
        if(!ram[h]||ram[h+6]!=0xffff||(ram[p+4]&0x8000)||
           (cue!=0xffff&&cue!=0xc011&&cue!=extra_cue)||(next!=0xffff&&next>=q->count))return {};
        ram[p+7]=a;ram[p+8]=f;
        ram[p+12]=Word(q->sequence>>16);ram[p+13]=Word(q->sequence);
        ram[p+14]=ram[0xd9b]=Word(h>>16);ram[p+15]=ram[0xd9c]=Word(h);
        if(ram[p+4]&0x400)ram[p+4]&=0xfbff;
        else {ram[p+5]=Word(ram[p+5]+ram[h+1]);ram[p+6]=Word(ram[p+6]+ram[h+2]);}
        if(!transfer(i))return {};
        if(cue!=0xffff){
            const std::array<Word,4> args{cue,ram[h+4],0x7f,2};
            const auto sound=router.invoke_value({0x0258EA,args});
            if(!sound||*sound>0xffff||
               !post({0x105,ram[p+2],ram[p+3],Word(*sound),0,0,0}))return {};
        }
        const auto slot=sprite_timer(p,ram[h],a);if(!slot)return {};
        ram[p+11]=*slot;
        if(next==0xffff){ram[p+9]=ram[p+10]=0xffff;return false;}
        ram[p+10]=next;return true;
    }
    shape::Collision collision(Word i) noexcept {return shape::target_collision_live(ram,i);}
};

// B27E: original input registration and animation-driven horizontal movement.
// The host only posts normalized input events; it does not move the bear.
template<class RouterLike>
bool shape_bear_event(RouterLike& router,std::span<Word> r,std::span<Word> o,
                      std::uint32_t target,Word a,Word b) noexcept {
    if(o.size()!=8||o[2]>=100||(o[5]>1&&o[5]!=0xFFFF))return false;
    ShapeSorterServices svc{router,r};
    const Word player=o[5];const unsigned p=shape::sprite_record(o[2]);
    auto input=[&](){
        if(player==0xFFFF)return true;
        const std::array<Word,4> args{o[0],o[1],Word(player?0xBF5B:0xBF5D),0x3C};
        return router.invoke({player?0x0242F1u:0x0242AEu,args});
    };
    auto start=[&](Word animation){
        if(o[6]&&!svc.stop(o[2]))return false;
        o[6]=1;return svc.start(o[2],animation,0);
    };
    switch(target){
    case 0x020678: // 00EC5C(FFFF), disable prior sprite camera focus
        r[0xD98]=0;
        while(r[0xD98]<100&&!(r[shape::sprite_record(r[0xD98])+4]&0x8000))++r[0xD98];
        if(r[0xD98]<100)r[shape::sprite_record(r[0xD98])+4]&=0x7FFF;
        if(player==0&&!svc.effect((r[0x21FD]&2)?0x213F:0x213D,0x7F,0x2F,0x8002))return false;
        return input();
    case 0x020704:{
        const std::array<Word,4> zero{};
        if(!router.invoke({0x0242AE,zero})||!router.invoke({0x0242F1,zero}))return false;
        o[7]=1;return true;}
    case 0x020723:
        if(!input())return false;
        if(o[6]&&o[7]>1&&!svc.advance(o[2]).has_value())return false;
        o[7]=0;return true;
    case 0x020779:
        return o[7]||o[3]==5||svc.effect(((r[0x3D2C]+r[0x3D2D])&1)?0x2135:0x2139,0x7F,0x1F,0x8001);
    case 0x020974:return svc.effect((r[0x21FD]&2)?0x2166:0x2165,0x7F,0x2F,0x8001);
    case 0x020990:return o[3]==1||o[3]==2||svc.effect(0xC004,0x46,0x3F,1);
    case 0x0208EB:
        if(o[3]==5)return true;
        if(a&1){if(o[3]==1)return true;o[3]=1;return start(player?3:9);}
        if(a&2){if(o[3]==2)return true;o[3]=2;return start(player?4:10);}
        return true;
    case 0x0208E1:
        if(o[3]!=1&&o[3]!=2)return true;
        o[3]=0;return start(player?1:7);
    case 0x0209AB:
        if(b)return true;
        if(a==5){if(!svc.effect(0xC019,0x46,0x3F,1))return false;o[3]=5;return start(player?3:10);}
        if(a==3){o[3]=3;return start(player?0:6);}
        if(a==4){o[3]=4;return start(player?2:8);}
        return true;
    case 0x0207A6:{
        if(!o[6])return true;
        if(o[7]){++o[7];return true;}
        if(player<2){
            Word x=r[p+5],y=r[p+6];r[0xD9D]=x;r[0xD9E]=y;
            if(o[3]==5){
                if(!o[4]){
                    std::copy_n(r.begin()+0xDD6,4,r.begin()+0x140E);
                    if(x<Word(r[0x140E]+32)||x>Word(r[0x1410]-32)){
                        if(!svc.stop(o[2])||!svc.start(o[2],player?0:6,0))return false;
                        o[4]=1;return true;
                    }
                }
            }else{
                if(o[3]==1&&static_cast<std::int16_t>(x)<64)x=64;
                else if(o[3]==2&&static_cast<std::int16_t>(x)>256)x=256;
                if(!svc.position(o[2],x,y))return false;
                const Word catcher=r[0x1C+player];if(catcher>=100)return false;
                const unsigned cp=shape::sprite_record(catcher);
                r[0xD9D]=r[cp+5];r[0xD9E]=r[cp+6];
                if(!svc.position(catcher,x,r[cp+6])||!svc.transfer(catcher))return false;
            }
        }
        const auto active=svc.advance(o[2]);if(!active)return false;
        if(!*active){
            if(!svc.stop(o[2]))return false;
            if(o[3]==3||o[3]==4){o[3]=0;return svc.start(o[2],player?1:7,0);}
            o[6]=0;
        }
        return true;}
    default:return false;
    }
}

// B7DD pause/exit modal; raw 028194 pushes group 0F, owner key,
// x=0 and y=-16. Its original screen-relative six-sprite artwork is
// allocated on the same live sprite bus as the activity.
template<class Services>
bool shape_modal_construct(std::span<Word> o,Word lo,Word hi,Word next,Services& svc) noexcept {
    if(o.size()!=10||(next!=0x1b&&next!=0x1a))return false;
    o[0]=lo;o[1]=hi;o[8]=next;o[6]=0xffff;
    std::fill_n(o.begin()+2,4,Word{0});o[7]=0;
    auto i=svc.create(0xf,lo,hi,0,0xfff0);if(!i)return false;
    o[6]=*i;return svc.set_frame(*i,0,0)&&svc.transfer(*i);
}
// 02950A / 029580. The modal is created before the broadcast pause and
// targeted 2013 activation events; do not replace the original queue.
template<class RouterLike>
bool shape_open_modal(RouterLike& router,std::span<Word> r,Word next) noexcept {
    if(r[0x21fb]||r[0x21fc])return true;
    if(next!=0x1b&&next!=0x1a)return false;
    if(next==0x1b){const std::array<Word,1> stop{15};if(!router.invoke({0x025B3F,stop}))return false;}
    const std::array<Word,3> args{0xb7dd,next,0};
    const auto key=router.invoke_value({0x0212CC,args});if(!key||!*key)return false;
    r[0x21fb]=Word(*key);r[0x21fc]=Word(*key>>16);
    ShapeSorterServices svc{router,r};
    return svc.post({0x2014,0,0,0,0,0,0})&&svc.post({0x2013,r[0x21fb],r[0x21fc],0,0,0,0});
}
// Raw 0281F2..028349. Pause/resume and exit are real queued events.
// All sprite, input registration and heap actions are the existing services.
template<class RouterLike>
bool shape_modal_event(RouterLike& router,std::span<Word> r,std::span<Word> o,
                       std::uint32_t target,Word a) noexcept {
    if(o.size()!=10||o[0]!=r[0x21fb]||o[1]!=r[0x21fc]||o[6]>=100||o[7]>1||
       (o[8]!=0x1b&&o[8]!=0x1a))return false;
    ShapeSorterServices svc{router,r};
    auto cue=[&](Word id){return svc.effect(id,0x7f,0x2f,0x8002);};
    auto sound=[&](Word id){return svc.effect(id,0x46,0x3f,1);};
    auto close=[&](bool leave){
        if(leave){
            if(o[8]==0x1a)r[0x21ff]=Word((r[0x21ff]&0xfff3)+4);
            if(!svc.post({0x2003,r[0x2209],r[0x220a],o[8],0x2008,0,0}))return false;
        }else if(!svc.post({0x2015,0,0,0,0,0,0}))return false;
        // 021338 removes the current object; don't dereference o afterwards.
        if(!release_opening_object(router,r,r[0x21fb],r[0x21fc]))return false;
        r[0x21fb]=r[0x21fc]=0;return true;
    };
    switch(target){
    case 0x0281f2:{
        o[9]=1;const std::array<Word,4> first{o[0],o[1],0xbf65,0};
        if(!router.invoke({0x0242ae,first}))return false;
        if((r[0x21fd]&2)&&(r[0x21ff]&0xc)==4){const std::array<Word,4> second{o[0],o[1],0xbf63,0};if(!router.invoke({0x0242f1,second}))return false;}
        return true;}
    case 0x028223:return sound(0xc01c)&&close(o[7]!=0);
    case 0x02827e:return cue(0x200b);
    case 0x028291:return close(false);
    case 0x0282ae:o[9]=1;return true;
    case 0x0282b7:{
        if(!o[9])return true;
        const Word old=o[7];
        if(a&0x10)o[7]=0;else if(a&0x20)o[7]=1;
        o[9]=0;
        if(old==o[7])return sound(0xc004);
        return sound(0xc01b)&&cue(o[7]?0x2007:0x2006)&&svc.set_frame(o[6],0,o[7])&&svc.transfer(o[6]);}
    case 0x028349:return sound(0xc004);
    default:return false;
    }
}

enum class ShapeConstruct {Failed,Created,QueuedRemoval,Unhandled};
// 0224CC/02311C/02053C/02A01A/02A160/02AE6F/02B046.
// The ROM type-code jump tables BE65 and BDB4 supply index 0/1/2;
// Ghidra's switch recovery drops the assignments for cases 1 and 2.
template<class Services>
ShapeConstruct shape_construct_record(std::span<Word> r,std::span<Word> o,
        Word descriptor,Word low,Word high,std::uint32_t record,Services& svc) noexcept {
    using C=ShapeConstruct;
    if(!near_room(r,0x21fd)||record<0x8000||!menu_native::room(r,record,7)||
       r[record]!=descriptor||(r[record+1]!=0x4643&&r[record+1]!=0x4443)||
       !menu_native::room(r,descriptor)||o.size()!=r[descriptor])return C::Failed;
    const Word type=r[record+2],x=r[record+3],y=r[record+4],a=r[record+5],f=r[record+6];
    const bool hard=r[0x21fd]&1,two=r[0x21fd]&2;
    auto remove=[&](){return svc.post(shape::Event{0x101,low,high,low,high,0,0})?C::QueuedRemoval:C::Failed;};
    auto create=[&](Word group,Word anim,Word frame,Word& dst){
        auto i=svc.create(group,low,high,x,y);if(!i)return false;
        dst=*i;return svc.set_frame(*i,anim,frame)&&svc.transfer(*i);
    };
    auto selected_shape=[&](unsigned player,unsigned index)->std::optional<Word>{
        if(player>1||index>=r[0x50]||index>=3)return {};
        const Word shape=r[14*player+0x25+index];if(shape>=6)return {};
        return shape;
    };
    switch(descriptor){
    case 0xb97e: {
        if(o.size()!=8||(type!=0x440&&type!=0x43c))return C::Failed;
        o[0]=low;o[1]=high;o[6]=type==0x43c;
        if(o[6]&&!two){o[2]=0xffff;return remove();}
        const auto sh=selected_shape(o[6],r[14*o[6]+0x24]);if(!sh)return C::Failed;
        if(!create(0x37,r[0xb9ba+*sh],0,o[2]))return C::Failed;
        r[0x1c+o[6]]=o[2];o[5]=o[7]=o[3]=0;break;
    }
    case 0xb8e1:
        if(o.size()!=0x23||type!=0xffff)return C::Failed;
        r[0x10]=low;r[0x11]=high;o[1]=0xffff;o[0x1a]=o[0x1b]=1;
        if(!create(0x3c,a,0,o[0]))return C::Failed;
        o[0x22]=0;break;
    case 0xbeea:
        if(o.size()!=3||(type!=0x43f&&type!=0x442))return C::Failed;
        o[1]=type==0x442;r[0xc+2*o[1]]=low;r[0xd+2*o[1]]=high;
        if(!create(0x3b,a,0,o[0]))return C::Failed;
        r[0x1e + o[1]]=o[0];o[2]=0;break;
    case 0xbf02:
        if(o.size()!=3||type!=0xffff)return C::Failed;
        o[0]=low;o[1]=high;o[2]=0xffff;
        if(!create(0x39,a,f,o[2]))return C::Failed;
        r[0x20]=o[2];break;
    case 0xb27e:
        if(o.size()!=8||(type!=0x441&&type!=0x43d&&type!=0x446&&type!=0x43e))return C::Failed;
        o[0]=low;o[1]=high;o[5]=type==0x441?0:type==0x43d?1:0xffff;
        if((type==0x43d||type==0x43e)&&!two){o[2]=0xffff;return remove();}
        if(o[5]!=0xffff){r[8+2*o[5]]=low;r[9+2*o[5]]=high;}
        if(!create(0x38,a,f,o[2])||!svc.start(o[2],a,f))return C::Failed;
        o[6]=1;o[7]=o[4]=o[3]=0;break;
    case 0xbef6: {
        if(o.size()!=6)return C::Failed;
        o[0]=low;o[1]=high;o[2]=0xffff;
        const bool p2=type>=0x436&&type<=0x438;
        if(!p2&&(type<0x443||type>0x445))return C::Failed;
        if(p2&&!two)return remove();
        o[4]=p2;o[5]=Word(type-(p2?0x436:0x443));
        if(o[5]==2&&!hard)return remove();
        const auto sh=selected_shape(o[4],o[5]);if(!sh)return C::Failed;
        if(!create(0x3a,r[0xb9c0+*sh],0,o[2]))return C::Failed;
        o[3]=0;break;
    }
    case 0xbde5: {
        if(o.size()!=5)return C::Failed;
        o[0]=low;o[1]=high;o[2]=0xffff;
        const bool p2=type>=0x439&&type<=0x43b;
        if(!p2&&(type<0x447||type>0x449))return C::Failed;
        if(p2&&!two)return remove();
        o[3]=p2;o[4]=Word(type-(p2?0x439:0x447));
        if(o[4]==2&&!hard)return remove();
        const unsigned key=0x28+14*o[3]+2*o[4];r[key]=low;r[key+1]=high;
        auto i=svc.create(0x3d,low,high,x,y);if(!i)return C::Failed;o[2]=*i;
        if(!svc.set_frame(*i,0,0)||!svc.start(*i,0,1)||!svc.transfer(*i))return C::Failed;
        break;
    }
    default:return C::Unhandled;
    }
    return C::Created;
}

// Top-level BAB8 and BE45 objects. Raw 027E0D..027E16 pushes -128
// twice for the hidden falling sprite; do not place it in the playfield.
template<class Services>
ShapeConstruct shape_construct_spawn(std::span<Word> r,std::span<Word> o,
        Word descriptor,Word low,Word high,Word a,Word b,Services& svc) noexcept {
    using C=ShapeConstruct;
    if(!near_room(r,0x21fd)||!menu_native::room(r,descriptor)||o.size()!=r[descriptor])return C::Failed;
    if(descriptor==0xb7dd)return !b&&shape_modal_construct(o,low,high,a,svc)?C::Created:C::Failed;
    if(descriptor==0xbab8){
        if(o.size()!=8||a>=4||b)return C::Failed;
        o[1]=0xffff;o[0]=a;
        const unsigned p=shape::slot_base(a);r[p]=low;r[p+1]=high;r[p+2]=0xffff;
        auto i=svc.create(0x3a,low,high,0xff80,0xff80);if(!i)return C::Failed;
        o[1]=*i;o[3]=o[7]=0;return C::Created;
    }
    if(descriptor==0xbe45){
        if(o.size()!=15||a!=0x101||b)return C::Failed;
        o[0]=low;o[1]=high;o[2]=0xffff;o[3]=o[4]=1;
        o[5]=0;o[6]=0x28;o[7]=o[8]=0x40;o[9]=o[10]=o[11]=0;
        o[12]=0x28;o[13]=o[14]=0x40;return C::Created;
    }
    return C::Unhandled;
}
} // namespace care::runtime::startup
