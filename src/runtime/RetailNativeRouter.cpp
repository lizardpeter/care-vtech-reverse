#include <care/runtime/RetailNativeRouter.hpp>
#include <care/runtime/RetailStartupTables.hpp>
#include <care/runtime/RetailStartupCore.hpp>
#include <care/runtime/RetailVideoStartup.hpp>
#include <care/runtime/RetailRootStartup.hpp>
#include <care/runtime/RetailSceneChildStartup.hpp>
#include <care/runtime/RetailOpeningEvents.hpp>
#include <care/runtime/RetailOpeningTransition.hpp>
#include <care/runtime/RetailColorStartup.hpp>
#include <care/runtime/RetailColorMovement.hpp>
#include <care/runtime/RetailShapeSorterScene.hpp>
#include <care/runtime/RetailNumberMatchingEffects.hpp>
#include <care/runtime/RetailAlphabetGameplay.hpp>
#include <care/runtime/RetailMenuFlow.hpp>
#include <care/runtime/RetailRawRegistry.hpp>
#include <care/runtime/RetailObjectHeap.hpp>
#include <care/runtime/RetailHardwareLeafBatch.hpp>
#include <care/runtime/RetailMassBatch.hpp>
#include <care/runtime/RetailLinkedPrimitives.hpp>
#include <care/runtime/RetailEvidenceBatch.hpp>
#include <care/runtime/RetailExtendedBatch.hpp>
#include <care/runtime/RetailResourceDecode.hpp>
#include <care/runtime/RetailBulkReconstruction.hpp>

#include <algorithm>
#include <array>

namespace care::runtime::native {
namespace {
[[nodiscard]] bool route_callback(void* user, delegate::Invocation request) noexcept {
    return static_cast<Router*>(user)->invoke(request);
}
}

bool Router::invoke_event_handler(std::uint32_t target, delegate::Word handle,
                                  std::span<const delegate::Word> a) noexcept {
    using namespace startup;
    auto r=memory.ram;
    if(blocked_target||!native_startup_tables||a.size()!=5||!valid_registry(r)||
       !near_room(r,0x22F0)||r[0x1D06]>=r[RegistryCount])return false;
    const auto record=record_at(r[0x1D06]);
    const auto h=handler_for(r,r[0x1D06],r[0x22C2]);
    if(r[record+4]!=handle||!h.ok||!h.slot||h.slot!=r[0x21D0]||
       ((std::uint32_t(r[h.slot])<<16)|r[h.slot+1])!=target)return false;
    RetailObjectHeap heap;
    if(!heap.bind_existing(r)||heap.locked_payload(handle)!=a[0])return false;
    if(!std::equal(a.begin()+1,a.end(),r.begin()+0x22C5))return false;
    if(alphabet_mode(r[0x21FE])&&logical_video_waits&&(alphabet_scene_dtor(r[record])||r[record]==0xB7DD)){
        const Word desc=r[record],lo=r[record+2],hi=r[record+3];
        auto stop=[&](std::uint32_t next){blocked_parent=target;blocked_target=next;return false;};
        const auto object=heap.locked_words(handle,r[desc]);if(!object)return stop(target);auto o=*object;
        ShapeSorterServices svc{*this,r};
        bool ok=false;
        auto register_player=[&](){const unsigned p=o[0];if(p>1)return false;const std::array<Word,4> input{lo,hi,Word(p?0xBF5F:0xBF61),0x3c};return invoke({p?0x0242F1u:0x0242AEu,input});};
        auto advance_sprite=[&](Word sprite,Word& active){if(!active)return true;const auto next=svc.advance(sprite);if(!next)return false;if(!*next){active=0;return svc.stop(sprite);}return true;};
        switch(target){
        case 0x022EBF:case 0x0190B7:case 0x0292DE:case 0x0298FA:case 0x01A900:
            ok=(!(a[1]==lo&&a[2]==hi)||shape_forget_stream_00CEA0(r,lo,hi))&&release_opening_object(*this,r,lo,hi);break;
        case 0x019062:
            r[0xD98]=0;while(r[0xD98]<100&&!(r[shape::sprite_record(r[0xD98])+4]&0x8000))++r[0xD98];
            if(r[0xD98]<100)r[shape::sprite_record(r[0xD98])+4]&=0x7fff;
            o[14]=1;ok=(o[0]||svc.effect((r[0x21FD]&2)?0x212D:0x212B,0x7F,0x2F,0x8002))&&register_player();break;
        case 0x0190FB:{const std::array<Word,4> zero{};o[15]=1;ok=invoke({0x0242AE,zero})&&invoke({0x0242F1,zero});break;}
        case 0x01911A:ok=register_player();o[14]=1;if(ok&&o[2]&&o[15]>1)ok=svc.advance(r[0x1e + 5*o[0]],0xc01d).has_value();o[15]=0;break;
        case 0x01916F:ok=o[15]||svc.effect(shape::counter_parity(r)?0x2135:0x2139,0x7f,0x1f,0x8001);break;
        case 0x01971F:ok=svc.effect((r[0x21fd]&2)?0x2163:0x2162,0x7f,0x2f,0x8002);break;
        case 0x019578:ok=alphabet_launch(r,o,svc);break;
        case 0x01967A:ok=alphabet_direction(r,o,a[1],svc);break;
        case 0x019633:ok=alphabet_release(r,o,svc);break;
        case 0x019194:ok=alphabet_player_tick(r,o,svc);break;
        case 0x019443:ok=alphabet_player_contact(r,o,a[1],a[2],a[3],svc,color_gravity);break;
        case 0x02950A:case 0x029580:ok=shape_open_modal(*this,r,target==0x02950A?0x1B:0x1A);break;
        case 0x01A8EF:ok=svc.start(o[0],o[1],0);break;
        case 0x01A96E:ok=alphabet_lane_tick(r,o,svc);break;
        case 0x01ABEE:ok=alphabet_retarget(r,o);break;
        case 0x01A94B:o[8]=1;ok=true;break;
        case 0x01A954:ok=o[8]<=1||svc.advance(o[0]).has_value();o[8]=0;break;
        case 0x0290AE:ok=alphabet_child_tick(r,o,svc);break;
        case 0x0290DC:ok=alphabet_child_contact(r,o,a[1],a[2],svc);break;
        case 0x029310:ok=alphabet_goal_contact(r,a[1],a[2],svc);break;
        case 0x01FF33:{r[0x140a]=r[0x140b]=1;auto t=svc.timer(lo,hi,5000,1);if(t){o[0]=*t;ok=true;}break;}
        case 0x01FF68:ok=a[2]||a[1]!=o[0]||svc.post({0x2034,0,0,Word((r[0x21fd]&2)?shape::counter_parity(r):0),0,shape::counter_parity(r),0});break;
        case 0x01FF9F:ok=alphabet_score(r,a[1],svc);break;
        case 0x022EAD:ok=svc.start(o[2],o[3],0);break;
        case 0x022F2C:if(o[9]){if(o[4])++o[9];ok=true;}else ok=advance_sprite(o[2],o[4]);break;
        case 0x022EF1:o[9]=1;ok=true;break;
        case 0x022EFA:ok=o[9]<=1||advance_sprite(o[2],o[4]);o[9]=0;break;
        case 0x022F5F:{
            // Original launch-count/idle indicator handler. The switch at
            // BF4C is indexed by the stable one-based original indicator ID.
            if(a[2]||a[1]!=o[5]||!o[6]){ok=true;break;}
            if(o[5]>1||o[6]>5||o[7]<1||o[7]>5||!shape::owned_sprite(r,o[2]))break;
            const unsigned p=o[5],left=r[0x88+p],z=shape::sprite_record(o[2]);
            auto animate=[&](Word anim){if(o[4]&&!svc.stop(o[2]))return false;o[4]=1;return svc.start(o[2],anim,0);};
            if(a[3]==0xffff&&a[4]==0xffff){
                Word x=r[z+5],y=r[z+6],anim=p?2:15;
                const Word home=!(r[0x21fd]&2)?156:p?180:102;
                switch(o[6]){
                case 1:if(left==4){o[7]=3;y=home;anim=p?1:10;}else if(left<=2)o[7]=left<=1?5:4;else {ok=true;break;}break;
                case 2:if(left==3){o[7]=4;y=home;anim=p?5:11;}else if(left<=2)o[7]=5;else {ok=true;break;}break;
                case 3:if(left>4)x=0;break;
                case 4:if(left>4)x=16;break;
                case 5:x=32;break;
                }
                if(ok)break;
                if(left<o[6]){o[6]=0;ok=release_opening_object(*this,r,lo,hi);break;}
                o[8]=0;ok=svc.position(o[2],x,y)&&animate(anim);
            }else if(!o[9]){
                if(!o[8]){o[8]=1;ok=true;break;}
                if(a[4]||a[3]>1)break;
                const auto ptr=menu_native::far(r[0x2d595+2*a[3]],r[0x2d596+2*a[3]]);
                ok=ptr&&menu_native::room(r,*ptr+2*(o[7]-1)+p)&&animate(r[*ptr+2*(o[7]-1)+p]);
            }else ok=true;
            break;}

        default:if(desc==0xB7DD)ok=shape_modal_event(*this,r,o,target,a[1]);break;
        }
        if(!ok)return stop(target);++native_invocations;return true;
    }
    if(number_matching_mode(r[0x21FE])&&logical_video_waits&&(number_scene_dtor(r[record])||r[record]==0xB7DD)){
        const Word desc=r[record],lo=r[record+2],hi=r[record+3];
        auto stop=[&](std::uint32_t next){blocked_parent=target;blocked_target=next;return false;};
        const auto object=heap.locked_words(handle,r[desc]);if(!object)return stop(target);auto o=*object;
        ShapeSorterServices svc{*this,r};const shape::Event frame{r[0x22C2],r[0x22C3],r[0x22C4],a[1],a[2],a[3],a[4]};
        bool ok=false;
        if(target==0x0137EB||target==0x029A7A||target==0x02AD56||target==0x02AB54||target==0x02672E)ok=release_opening_object(*this,r,lo,hi);
        else if(desc==0xB1C1)ok=number_cursor_event(*this,r,o,target,frame);
        else if(desc==0xBA2C)ok=number_highlight_event(r,o,target,frame,svc);
        else if(desc==0xBBC2)ok=number_match_event(r,o,target,frame,svc);
        else if(desc==0xB7DD)ok=shape_modal_event(*this,r,o,target,a[1]);
        else if(desc==0xBC1B&&target==0x02675F){if(!o[8])ok=true;else{auto active=svc.advance(o[2]);if(active){ok=*active||svc.stop(o[2]);if(!*active)o[8]=0;}}}
        if(!ok)return stop(target);++native_invocations;return true;
    }
    if((shape_sorter_mode(r[0x21FE])||number_matching_mode(r[0x21FE])||alphabet_mode(r[0x21FE]))&&logical_video_waits&&(shape_scene_dtor(r[record])||r[record]==0xBE45||r[record]==0xB7DD)){
        const Word desc=r[record],lo=r[record+2],hi=r[record+3];
        auto stop=[&](std::uint32_t next){blocked_parent=target;blocked_target=next;return false;};
        const auto object=heap.locked_words(handle,r[desc]);if(!object)return stop(target);auto o=*object;
        ShapeSorterServices svc{*this,r};
        const shape::Event frame{r[0x22C2],r[0x22C3],r[0x22C4],a[1],a[2],a[3],a[4]};
        const auto result=shape::dispatch(desc,target,r,o,r,frame,svc);
        if(result==shape::Dispatch::Failed)return stop(target);
        if(result==shape::Dispatch::Completed){++native_invocations;return true;}
        if(target==0x0225AA||target==0x02A263||target==0x02A122||target==0x0206D2||target==0x023207||target==0x02AF3E||target==0x02B105){
            if((target==0x0225AA||target==0x02A263||target==0x02A122||target==0x0206D2)&&a[1]==lo&&a[2]==hi&&!shape_forget_stream_00CEA0(r,lo,hi))return stop(0x00CEA0);
            if(!release_opening_object(*this,r,lo,hi))return stop(0x021338);
        }else if(desc==0xB7DD){
            if(!shape_modal_event(*this,r,o,target,a[1]))return stop(target);
        }else if(desc==0xB27E){
            if(target==0x02950A||target==0x029580){if(!shape_open_modal(*this,r,target==0x02950A?0x1B:0x1A))return stop(target);}
            else if(!shape_bear_event(*this,r,o,target,a[1],a[2]))return stop(target);
        }else if(desc==0xBDE5&&target==0x02A154){
            if(!svc.advance(o[2]).has_value())return stop(0x00F330);
        }else if(desc==0xBE45){
            if(target==0x028DE3){r[0x140A]=1;}
            else if(target==0x028E30){
                if(o[3]!=1||o[4]!=1||o[9]||o[10])return stop(target);
                Word x=Word(r[0xDE2]+1),y=Word(r[0xDE3]+1);
                if(x>o[5]+o[7])x=o[5];if(y>o[6]+o[8])y=o[6];
                if(!color_page_position_01441F(r,0,x,y))return stop(0x01441F);
            }else return stop(target);
            const std::array<Word,4> timer{o[0],o[1],4,0};
            const auto slot=invoke_value({0x026E69,timer});if(!slot||*slot>=50)return stop(0x026E69);o[2]=Word(*slot);
        }else return stop(target);
        ++native_invocations;return true;
    }
    if(r[0x21FE]==0x13&&logical_video_waits){
        const Word desc=r[record];
        auto stop=[&](std::uint32_t next){blocked_parent=target;blocked_target=next;return false;};
        if(desc==0xB7DD){
            const auto object=heap.locked_words(handle,10);if(!object||!shape_modal_event(*this,r,*object,target,a[1]))return stop(target);
            ++native_invocations;return true;
        }
        if(desc==0xB3A8){
            const auto object=heap.locked_words(handle,26);if(!object)return stop(target);auto o=*object;
            if(target==0x014DF4){if(!release_opening_object(*this,r,o[12],o[13]))return stop(0x021338);}
            else if(target==0x014E02){
                if(o[11]>=100||o[4]>3||o[0]!=0x17||o[1]!=1)return stop(0x015115);
                const Word animation=std::array<Word,4>{0x20,0xD,3,Word((r[0x21FD]&2)?0x14:8)}[o[4]];
                if(!sprite_animation_00EF45(r,o[11],animation,0)||!start_opening_animation_00F23F(*this,r,o[11],animation))return stop(0x00F23F);
                o[1]=0;
                if(o[4]==0||(o[4]==3&&(r[0x21FD]&2))){const std::array<Word,4> input{o[12],o[13],Word(o[4]?0xB97A:0xB97C),0};
                    if(!invoke({o[4]?0x0242F1u:0x0242AEu,input}))return stop(0x0242AE);}
            }else if(target==0x02950A||target==0x029580){
                if(!shape_open_modal(*this,r,target==0x02950A?0x1B:0x1A))return stop(target);
            }else if(target==0x015557||target==0x015588){
                if(!color_player_modal(*this,r,o,target==0x015588))return stop(target);
            }else if(target==0x0153B7&&a[1]==2&&a[2]==0&&a[3]==0xE&&a[4]==0){
                if(!o[2]){
                    o[8]=0;
                    const Word delay=static_cast<Word>(0x514+(static_cast<Word>(r[0x3D2C]+r[0x3D2D])%0x258));
                    const std::array<Word,4> timer{o[12],o[13],delay,1};
                    const auto slot=invoke_value({0x026D55,timer});if(!slot||*slot>=50)return stop(0x026D55);
                    o[9]=static_cast<Word>(*slot);
                    if(!color_npc_01530E(*this,r,o,color_gravity))return stop(0x01530E);
                }
            }else if(target==0x0153B7&&a[2]==0&&a[4]==0){
                if(a[1]==2){if(!o[2]&&o[9]!=0xFFFF){const std::array<Word,3> cancel{o[12],o[13],o[9]};if(!invoke({0x026E30,cancel}))return stop(0x026E30);o[9]=0xFFFF;}}
                else if(a[1]==3||a[1]==5||a[1]==6){if(!color_round_player_event(*this,r,o,a[1],color_gravity))return stop(0x0153B7);}
                else return stop(target);
            }else if(target==0x01530E&&a[2]==0&&a[1]==o[10]&&o[10]!=0xFFFF){
                if(!o[14]){if(!color_round_voice_015612(*this,r,1))return stop(0x015612);o[10]=0xFFFF;}
            }else if(target==0x01530E&&a[2]==0&&a[1]==o[9]){
                if(!color_npc_01530E(*this,r,o,color_gravity))return stop(0x01530E);
            }else if(target==0x014E43){
                if(!color_player_tick_014E43(*this,r,o))return stop(0x014E43);
            }else if(target==0x014F51){
                if(o[0]<0x19){
                    Word direction=0xFFFF;switch(a[1]){case 1:direction=0;break;case 0x20:direction=1;break;case 2:direction=2;break;case 0x10:direction=3;break;}
                    if(direction!=0xFFFF){o[7]=direction;bool moved=false;
                        if(!r[0x35]){const auto m=color_try_move_014FE7(r,o,color_gravity);if(!m)return stop(0x014FE7);moved=*m;}
                        if(moved||o[0]!=0x18){o[0]=moved?0x1D:0x18;if(!color_player_animation_015115(*this,r,o))return stop(0x015115);}
                    }
                }
            }else if(target==0x0150FF){if(o[0]<0x19&&o[0]!=0x17){o[0]=0x17;if(!color_player_animation_015115(*this,r,o))return stop(0x015115);}}
            else if(target==0x0155FE){const std::array<Word,4> cue{0x2164,0x7F,0x4F,0x8001};if(!invoke_value({0x0258EA,cue}))return stop(0x0258EA);
            }else return stop(target);
            ++native_invocations;return true;
        }
        if(desc==0xBC2F||desc==0xBE15){
            const auto object=heap.locked_words(handle,4);if(!object)return stop(target);auto o=*object;
            if(o[1]>=100)return stop(target);
            if((desc==0xBC2F&&target==0x02B1A6)||(desc==0xBE15&&target==0x027435)){
                if(!release_opening_object(*this,r,o[2],o[3]))return stop(0x021338);
            }else if(desc==0xBC2F&&target==0x02B1B9){
                if(a[1]>r[0x33])return stop(target);
                o[0]=a[1];if(!sprite_animation_00EF45(r,o[1],r[0x21FD]&1,o[0])||!transfer_sprite_00DE9C(r,o[1]))return stop(0x02B1C9);
            }else if(desc==0xBE15&&target==0x027443){
                if(a[1]!=10&&a[1]>=6)return stop(target);
                o[0]=a[1];if(!menu_native::color_target_palette_027453(r,o[0])||!sprite_animation_00EF45(r,o[1],o[0]==10?1:0,o[0]==10?0:o[0])||!transfer_sprite_00DE9C(r,o[1]))return stop(0x027453);
            }else return stop(target);
            ++native_invocations;return true;
        }
        if(desc==0xBE45){
            const auto object=heap.locked_words(handle,15);if(!object)return stop(target);auto o=*object;
            if(target==0x028DE3){r[0x140A]=1;}
            else if(target==0x028E30){
                if(o[3]!=1||o[4]!=1||o[9]||o[10])return stop(target);
                Word x=static_cast<Word>(r[0xDE2]+1),y=static_cast<Word>(r[0xDE3]+1);
                if(x>=o[5]+o[7])x=o[5];if(y>=o[6]+o[8])y=o[6];
                if(!color_page_position_01441F(r,0,x,y))return stop(0x01441F);
            }else return stop(target);
            const std::array<Word,4> timer{o[0],o[1],4,0};const auto slot=invoke_value({0x026E69,timer});
            if(!slot||*slot>=50)return stop(0x026E69);o[2]=static_cast<Word>(*slot);++native_invocations;return true;
        }
        if(desc==0xB9D8){
            const auto object=heap.locked_words(handle,19);if(!object)return stop(target);auto o=*object;
            if(target==0x0184E5||target==0x018643){
                if(!color_round_modal(*this,o,target==0x018643))return stop(target);
            }else if(target==0x017F5A&&o[18]){ // retail pause gate
            }else if(target==0x017F34){
                r[0x140B]=1;if(!color_round_begin_0181DE(r))return stop(0x0181DE);
                o[14]=1;o[13]=0;
                const std::array<Word,4> timer{o[16],o[17],0x8C,1};const auto slot=invoke_value({0x026D55,timer});
                if(!slot||*slot>=50)return stop(0x026D55);o[4]=static_cast<Word>(*slot);
                const Word cue=((r[0x3D2C]+r[0x3D2D])&1)?0xC017:0xC018;
                const std::array<Word,4> reveal{cue,0x46,0x3F,1},prompt{0x2138,0x7F,0x4F,0x8001};
                if(!invoke_value({0x0258EA,reveal})||!invoke_value({0x0258EA,prompt}))return stop(0x0258EA);
            }else if(target==0x017F5A&&a[2]==0&&a[1]==o[4]&&(o[14]==1||o[14]==2)&&o[13]<16&&!o[18]){
                const bool reveal=o[14]==1;
                if(!color_page_position_01441F(r,1,r[0xDEA],static_cast<Word>(r[0xDEB]+(reveal?9:-9))))return stop(0x01441F);
                if(!reveal){if(r[0x42]>4)return stop(0x017F5A);for(unsigned i=0;i<r[0x42];++i){const Word sprite=r[0x3E + i];if(sprite>=100)return stop(0x00ED0F);r[0x65B+16u*sprite]+=9;if(!transfer_sprite_00DE9C(r,sprite))return stop(0x00ED0F);}}
                if(++o[13]==16){
                    const std::array<Word,3> cancel{o[16],o[17],o[4]};if(!invoke({0x026E30,cancel}))return stop(0x026E30);o[4]=0xFFFF;
                    if(!reveal){
                        for(unsigned i=0;i<r[0x42];++i){const std::array<Word,7> reset{0x2034,r[0x36+2*i],r[0x37+2*i],6,0,0,0};if(!invoke({0x01C278,reset}))return stop(0x01C278);}
                        if(!color_round_begin_0181DE(r))return stop(0x0181DE);
                        o[14]=1;o[13]=0;
                        const std::array<Word,4> timer{o[16],o[17],0x8C,1};const auto slot=invoke_value({0x026D55,timer});if(!slot||*slot>=50)return stop(0x026D55);o[4]=static_cast<Word>(*slot);
                        const std::array<Word,4> cue{Word((r[0x3D2C]+r[0x3D2D])&1?0xC017:0xC018),0x46,0x3F,1};if(!invoke_value({0x0258EA,cue}))return stop(0x0258EA);
                        for(unsigned i=0;i<4;++i){const std::array<Word,7> slide{0x2034,r[0xF+2*i],r[0x10+2*i],5,0,0,0};if(!invoke({0x01C278,slide}))return stop(0x01C278);}
                        ++native_invocations;return true;
                    }
                    menu_native::RandomPermutation rng{};rng.seed=r[0x2308];if(!rng.init(7))return stop(0x018406);
                    std::optional<Word> song;for(unsigned i=0;i<7;++i){song=rng.next();if(!song)return stop(0x018406);}
                    r[0x2308]=rng.seed;o[15]=r[0xBD4C+*song];
                    if(r[0x2199]!=0xFFFF){if(!invoke({0x01C954,{}}))return stop(0x01C954);}
                    if(!start_opening_music_01C7D1(r,o[15],0x2D,0x3F))return stop(0x01C7D1);
                    const Word delay=static_cast<Word>(0x1388+(static_cast<Word>(r[0x3D2C]+r[0x3D2D])%0xDAC));
                    const std::array<Word,4> timer{o[16],o[17],delay,0};const auto slot=invoke_value({0x026D55,timer});
                    if(!slot||*slot>=50)return stop(0x026D55);o[2]=static_cast<Word>(*slot);
                }
            }else if(target==0x017F5A&&a[2]==0&&a[1]==o[2]&&o[2]!=0xFFFF&&o[13]==16&&!o[18]){
                o[2]=0xFFFF;
                const std::array<Word,1> pause{o[15]};if(!invoke({0x01C968,pause}))return stop(0x01C968);
                const std::array<Word,7> target_event{0x200F,r[9],r[0xA],r[8],0,0,0};
                if(!invoke({0x01C278,target_event})||r[8]>=6)return stop(0x01C278);
                constexpr std::array<Word,6> cues{0x2042,0x2041,0x203E,0x203F,0x2040,0x203D};
                const std::array<Word,4> cue{cues[r[8]],0x7F,0x4F,0x8001};if(!invoke_value({0x0258EA,cue}))return stop(0x018438);
                const std::array<Word,4> resume{o[16],o[17],900,0};const auto rt=invoke_value({0x026D55,resume});
                if(!rt||*rt>=50)return stop(0x026D55);o[5]=static_cast<Word>(*rt);
                for(unsigned i=1;i<=3;++i){const std::array<Word,7> npc{0x2034,r[0xF+2*i],r[0x10+2*i],2,0,0xE,0};if(!invoke({0x01C278,npc}))return stop(0x01C278);}
                r[0x35]=0;++r[0x34];
                const std::array<Word,7> score{0x2034,r[0xB],r[0xC],r[0x34],0,0,0};if(!invoke({0x01C278,score}))return stop(0x01C278);
                const std::array<Word,4> deadline{o[16],o[17],3000,0};const auto dt=invoke_value({0x026D55,deadline});
                if(!dt||*dt>=50)return stop(0x026D55);o[1]=static_cast<Word>(*dt);
            }else if(target==0x017F5A&&a[2]==0&&a[1]==o[1]&&o[1]!=0xFFFF&&!o[18]){
                o[1]=0xFFFF;
                const std::array<Word,4> score_timer{o[16],o[17],0x1518,0},lock_timer{o[16],o[17],0x1068,0};
                const auto st=invoke_value({0x026D55,score_timer}),lt=invoke_value({0x026D55,lock_timer});if(!st||!lt||*st>=50||*lt>=50)return stop(0x026D55);o[3]=static_cast<Word>(*st);o[6]=static_cast<Word>(*lt);
                const std::array<Word,4> cue{0xC01F,0x46,0x3F,1};if(!invoke_value({0x0258EA,cue}))return stop(0x0258EA);
            }else if(target==0x017F5A&&a[2]==0&&a[1]==o[6]&&o[6]!=0xFFFF&&!o[18]){
                o[6]=0xFFFF;r[0x35]=1;
            }else if(target==0x017F5A&&a[2]==0&&a[1]==o[3]&&o[3]!=0xFFFF&&!o[18]){
                o[3]=0xFFFF;
                for(unsigned i=1;i<4;++i){const std::array<Word,7> cancel{0x2034,r[0xF+2*i],r[0x10+2*i],2,0,0xA,0};if(!invoke({0x01C278,cancel}))return stop(0x01C278);}
                r[0x42]=0;
                for(unsigned i=0;i<4;++i){const std::array<Word,7> score{0x2034,r[0xF+2*i],r[0x10+2*i],3,0,0,0};if(!invoke({0x01C278,score}))return stop(0x01C278);}
                const std::array<Word,4> timer{o[16],o[17],Word((r[0x21FD]&2)?0x16A8:0xA8C),0};const auto slot=invoke_value({0x026D55,timer});if(!slot||*slot>=50)return stop(0x026D55);o[0]=static_cast<Word>(*slot);
            }else if(target==0x017F5A&&a[2]==0&&a[1]==o[0]&&o[0]!=0xFFFF&&!o[18]){
                o[0]=0xFFFF;if(r[0x34]==r[0x33]){
                    const auto category=menu_native::color_rating_018469(r[0x21FD],r[0x43],r[0x44]);
                    const std::array<Word,7> next{0x2003,r[0x2209],r[0x220A],menu_native::color_feedback_mode(category),0x0804,0x05DC,0};
                    if(!invoke({0x01C278,next}))return stop(0x0295B9);
                    ++native_invocations;return true;
                }
                o[14]=2;o[13]=0;
                const std::array<Word,4> timer{o[16],o[17],0x8C,1};const auto slot=invoke_value({0x026D55,timer});if(!slot||*slot>=50)return stop(0x026D55);o[4]=static_cast<Word>(*slot);
                const std::array<Word,7> blank{0x200F,r[9],r[0xA],10,0,0,0};if(!invoke({0x01C278,blank}))return stop(0x01C278);
            }else if(target==0x017F5A&&a[2]==0&&a[1]==o[5]&&o[5]!=0xFFFF&&!o[18]){
                const std::array<Word,1> resume{o[15]};if(!invoke({0x01C97B,resume}))return stop(0x01C97B);o[5]=0xFFFF;
            }else return stop(target);
            ++native_invocations;return true;
        }
    }
    if(r[record]==0xB4D4&&generic_menu_mode(r[0x21FE])&&logical_video_waits){
        auto object=heap.locked_words(handle,15);
        auto stop=[&](std::uint32_t next){blocked_parent=target;blocked_target=next;return false;};
        if(!object)return stop(target);
        auto o=*object;
        const auto config=menu_native::read_config(r,o[7],o[8]);
        const Word mode=r[0x21FE];
        if(!config||(config->count!=o[6]&&!(o[6]==1&&(mode==0x11||mode==0x1C)))||(target!=0x01877B&&o[4]>=o[6])||o[6]>4)return stop(target);
        auto sound=[&](Word id,bool direct){
            const std::array<Word,4> args{id,Word(direct?0x46:0x7F),Word(direct?0x3F:0x2F),Word(direct?1:0x8002)};
            return invoke_value({0x0258EA,args}).has_value();
        };
        auto palette=[&](Word index,bool selected){
            const unsigned p=0x2B91+0x20*index;
            auto rgb=[](unsigned red,unsigned green,unsigned blue){return static_cast<Word>(((red&0xF8)*128+(green&0xF8)*4+(blue>>3))&0x7FFF);};
            r[p]=selected?rgb(255,255,100):rgb(196,218,255);
            r[p+1]=selected?rgb(250,130,0):rgb(54,105,174);
        };
        if(target==0x01877B){
            menu_native::MenuFlowState flow{r[0x21FD],r[0x21FF]};
            auto selected=menu_native::initial_menu_selection(mode,*config,flow);
            Word prompt=0xFFFF;
            if(mode==0x1D)prompt=0x2002;
            else if(mode==0x1B){selected=static_cast<Word>((r[0x21FF]>>7)&3);prompt=0x2004;}
            else if(mode==0x1A||mode==0x0F)prompt=0x200A;
            else if(mode==0x10)prompt=0x2003;
            else if(mode==0x11||mode==0x1C){
                prompt=0x2010;
                if(!host_second_controller&&(r[0x22B8]&3)!=3){r[0x2BB1]=0x56FA;r[0x2BB2]=0x6B9E;selected=0;o[6]=1;}
            }else if(mode==0x20)prompt=0x214A;
            if(!selected||*selected>=o[6])return stop(target);
            o[4]=*selected;
            if(mode==0x1B){const std::array<Word,7> chosen{0x2034,0,0,o[4],0,1,0};if(!invoke({0x01C278,chosen}))return stop(0x01C278);}
            if(prompt!=0xFFFF&&!sound(prompt,false))return stop(0x0258EA);
            const auto& d=config->choices[o[4]].display;
            for(unsigned i=0;i<2;++i){
                const std::array<Word,4> data{Word(0x8000+i),d[2*i],d[2*i+1],0x42};
                const std::array<Word,3> args{0xBB92,0,0};
                menu_stack_record=data;
                const auto key=invoke_value({0x0212CC,args});menu_stack_record={};
                if(!key||!*key)return stop(0x0212CC);
                o[9+2*i]=static_cast<Word>(*key);o[10+2*i]=static_cast<Word>(*key>>16);
            }
            if(o[5]&2)palette(o[4],true);
            o[2]=1;
            const std::array<Word,4> input{o[0],o[1],0xB3A6,0x3C};
            if(!invoke({0x0242AE,input}))return stop(0x0242AE);
        }else if(target==0x018B53){if(!menu_native::release_018B53(o))return stop(target);}
        else if(target==0x018B5C){
            const auto result=menu_native::direction_018B5C(o,a[1]&0xFF);
            if(!result.ok)return stop(target);
            if(result.accepted){
                if(!sound(result.sound,true))return stop(0x0258EA);
                if(result.changed){
                    if(o[5]&2)palette(result.old_index,false);
                    const auto& d=config->choices[o[4]].display;
                    for(unsigned i=0;i<2;++i){const std::array<Word,7> move{0x2034,0,0,Word(4+i),0,d[2*i],d[2*i+1]};
                        if(!invoke({0x01C278,move}))return stop(0x01C278);}
                    for(unsigned i=0;i<2;++i){const std::array<Word,7> notify{0x2034,0,0,Word(i?o[4]:result.old_index),0,Word(i),0};
                        if(!invoke({0x01C278,notify}))return stop(0x01C278);}
                    Word prompt=0xFFFF;
                    switch(mode){
                    case 0x1D:prompt=0x2003+o[4];break;
                    case 0x0F:case 0x1A:prompt=o[4]?0x200F:0x200D;break;
                    case 0x10:prompt=o[4]?0x2006:0x2015;break;
                    case 0x11:case 0x1C:prompt=o[4]?0x2014:0x2013;break;
                    case 0x20:prompt=o[4]?0x201A:0x2019;break;
                    case 0x1B:{prompt=0x2033+o[4];const Word animation=std::array<Word,4>{2,0x3B,0x4F,Word((r[0x3D0B]&15)==14?10:8)}[o[4]];
                        const std::array<Word,7> notify{0x2034,0,0,6,0,animation,0};if(!invoke({0x01C278,notify}))return stop(0x01C278);break;}
                    }
                    if(prompt!=0xFFFF&&!sound(prompt,false))return stop(0x0258EA);
                    if(o[5]&2)palette(o[4],true);
                }
            }
        }else if(target==0x018973){
            if(!o[13]&&!o[14]){
                // 0189D9..0189DE uses the sum of the two hardware counters.
                unsigned selector=0;
                const auto& choice=config->choices[o[4]];
                if(choice.count>1){
                    if(mode!=0x1B||!std::all_of(choice.targets.begin(),choice.targets.begin()+choice.count,shape_sorter_mode))return stop(0x02BB0B);
                    const auto n=shape::counter_modulo(r,Word(choice.count));if(!n)return stop(0x02BB0B);selector=*n;
                }
                // All nine B4D4 modes share the original confirmation handler.
                if(!generic_menu_mode(mode))return stop(target);
                menu_native::MenuFlowState flow{r[0x21FD],r[0x21FF],0xFFFF,bool(host_second_controller||(r[0x3D0B]&0x20))};
                // Raw 18B21..18B3C: index ONE returns to the selector; index ZERO replays.
                const auto selected=mode==0x1E?menu_native::MenuTransition{r[0x21FA]==0x13||shape_sorter_mode(r[0x21FA])||number_matching_mode(r[0x21FA])||alphabet_mode(r[0x21FA]),Word(o[4]?0x1B:r[0x21FA])}:menu_native::confirm_menu(mode,*config,o[4],flow,selector);
                if(!selected.ok)return stop(target);
                if(!sound(0xC01C,true))return stop(0x0258EA);
                if(mode==0x0F||mode==0x1A||mode==0x11||mode==0x1C||mode==0x20){
                    if(!update_single_settings_01610D(r,flow.settings))return stop(0x01610D);
                }
                if(mode==0x1A)flow.cursor_flags&=0xFC7F;
                if(mode==0x1B){r[0x21FA]=selected.mode;}
                if(mode==0x1B)flow.cursor_flags=static_cast<Word>((flow.cursor_flags&0xFE7F)|(o[4]<<7));
                r[0x21FF]=flow.cursor_flags;
                const std::array<Word,7> next{0x2003,r[0x2209],r[0x220A],selected.mode,Word(mode==0x1D?0x0404:mode==0x1E&&!o[4]?0x1000:0),0x190,0};
                if(!invoke({0x01C278,next}))return stop(0x01C278);
            }
        }else if(target==0x018E4E){if(!o[13]&&!o[14]&&config->help!=0xFFFF&&!sound(config->help,false))return stop(0x0258EA);}
        else if(target==0x018941){if(!o[13]&&!o[14]&&(mode==0x1D||mode==0x1B)&&!sound(mode==0x1D?0x2002:0x2004,false))return stop(0x0258EA);}
        else if(target==0x018DE7){if(o[13]||o[14])return stop(target);if(config->back!=0xFFFF){const std::array<Word,7> next{0x2003,r[0x2209],r[0x220A],config->back,0,0,0};if(!invoke({0x01C278,next}))return stop(0x01C278);}}
        else if(target==0x018E8C){if(o[13]||o[14])return stop(target);r[0x21FF]=static_cast<Word>((r[0x21FF]&0xFFF3)|4);if(config->zone==0xFFFF){if(!sound(0xC004,true))return stop(0x0258EA);}else{const std::array<Word,7> next{0x2003,r[0x2209],r[0x220A],config->zone,0,0,0};if(!invoke({0x01C278,next}))return stop(0x01C278);}}
        else return stop(target);
        ++native_invocations;return true;
    }
    if(r[record]==0xBB92&&generic_menu_mode(r[0x21FE])&&logical_video_waits){
        auto object=heap.locked_words(handle,6);
        auto stop=[&](std::uint32_t next){blocked_parent=target;blocked_target=next;return false;};
        if(!object)return stop(target);
        auto o=*object;
        if(target==0x026C4D){
            if(o[3]==0xFFFF||o[3]==4||o[3]==5){
                if(!start_opening_animation_00F23F(*this,r,o[2],o[4]))return stop(0x00F23F);
                o[5]=1;
            }
        }else if(target==0x026D0D){
            if(!advance_opening_animation_00F330(*this,r,o[2],o[5]))return stop(0x00F330);
        }else if(target==0x026C78){
            if(a[1]==o[3]&&a[2]==0&&(o[3]==4||o[3]==5)){
                const unsigned p=0x655+16u*o[2];r[p+5]=a[3];r[p+6]=a[4];
                if(!transfer_sprite_00DE9C(r,o[2]))return stop(0x00DFF9);
            }else if(a[1]==o[3]&&a[2]==0){
                const unsigned p=0x655+16u*o[2];
                if(o[3]==6){if(!sprite_animation_00EF45(r,o[2],a[3],0)||!transfer_sprite_00DE9C(r,o[2]))return stop(0x00DFF9);}
                else if(o[3]<=3){
                    if(o[5]){const std::array<Word,3> cancel{o[0],o[1],r[p+11]};if(!invoke({0x026E30,cancel})||!remove_opening_events(r,0x1BA4,o[0],o[1],0x103))return stop(0x00F525);
                        r[p+9]=r[p+10]=r[p+11]=0xFFFF;o[5]=0;}
                    if(a[3]||a[4]){if(!start_opening_animation_00F23F(*this,r,o[2],o[4]))return stop(0x00F23F);o[5]=1;}
                }else return stop(target);
            }
        }else if(target==0x026CEF){if(r[0x2085]||!release_opening_object(*this,r,o[0],o[1]))return stop(0x021338);}
        else return stop(target);
        ++native_invocations;return true;
    }
    // BC1B is also the original new-game scene actor, not only a
    // Number Matching celebration. Dispatch it through its live owner.
    if(r[0x21FE]==0x1F&&r[record]==0xBC1B&&logical_video_waits){
        auto stop=[&](std::uint32_t next){blocked_parent=target;blocked_target=next;return false;};
        auto object=heap.locked_words(handle,9);if(!object)return stop(target);
        auto o=*object;ShapeSorterServices svc{*this,r};
        if(target==0x02672E){
            if(!release_opening_object(*this,r,o[0],o[1]))return stop(0x021338);
        }else if(target==0x026711){
            if(!svc.start(o[2],o[4],o[7]))return stop(0x00F23F);
            o[8]=1;
        }else if(target==0x02675F){
            if(o[8]){
                // 046D has a distinct scroll/timer phase. Do not silently
                // substitute the ordinary animation terminal branch.
                if(o[5]==0x46D&&o[6]==1){
                    // 014543 page one reads the current viewport coordinates.
                    // At the bottom of the scroll the original switches to
                    // animation one immediately; positive-Y movement still
                    // needs the raw 026E69 timer arguments.
                    if(static_cast<std::int16_t>(r[0xDE3])>0)return stop(0x026E69);
                    o[3]=0xffff;
                    if(!svc.start(o[2],1,0))return stop(0x00F23F);
                    ++o[6];++native_invocations;return true;
                }
                const auto active=svc.advance(o[2]);if(!active)return stop(0x00F330);
                if(!*active){
                    o[8]=0;if(!svc.stop(o[2]))return stop(0x00F525);
                    if(o[5]==0x46D){
                        ++o[6];
                        if(o[6]==1)return stop(0x026E69);
                        if(o[6]==3&&!svc.post({0x2039,0,0,0,0,0,0}))return stop(0x01C278);
                    }else if(o[5]!=0x8002){
                        if(!update_single_settings_01610D(r,Word(r[0x21FD]|0x100)))return stop(0x01610D);
                        if(!svc.post({0x2039,0,0,0,0,0,0}))return stop(0x01C278);
                    }
                }
            }
        }else return stop(target);
        ++native_invocations;return true;
    }
    if(r[record]!=0xBB62){
        auto object=heap.locked_words(handle,5);
        auto stop=[&](std::uint32_t next){blocked_parent=target;blocked_target=next;return false;};
        if(!object||!logical_video_waits||(r[0x21FE]&&!rating_mode(r[0x21FE])&&r[0x21FE]!=0x1F))return stop(target);
        auto o=*object;
        if(r[record]==0xBC6B){
            if(target==0x02974D){
                if(!start_opening_animation_00F23F(*this,r,o[2],o[3]))return stop(0x00F23F);
                o[4]=1;
            }else if(target==0x02979A){
                if(!advance_opening_animation_00F330(*this,r,o[2],o[4]))return stop(0x00F330);
            }else if(target==0x029768){
                // 029768 -> 00CEA0: mark the streamed record consumed on targeted destruction.
                if(r[0x2085]&&a[1]==o[0]&&a[2]==o[1]){
                    const Word list=r[0x2085];const auto ptr=heap.lock(list);if(!ptr||!near_room(r,*ptr,3))return stop(0x00CEA0);
                    const Word n=r[*ptr];if(!near_room(r,*ptr,3+3u*n))return stop(0x00CEA0);
                    for(unsigned i=0;i<n;++i){const unsigned p=*ptr+3+3*i;if(r[p+1]==o[0]&&r[p+2]==o[1]){r[p]=2;r[p+1]=r[p+2]=0;break;}}
                    if(heap.unlock(list)==RetailObjectHeap::ReleaseResult::Missing)return stop(0x00CEA0);
                }
                if(!release_opening_object(*this,r,o[0],o[1]))return stop(0x021338);
            }else return stop(target);
        }else if(r[record]==0xB99C){
            auto transition=[&](){
                const bool new_game=r[0x21FE]==0x1F;
                if(new_game&&!update_single_settings_01610D(r,Word(r[0x21FD]|0x100)))return false;
                const std::array<Word,7> next{0x2003,r[0x2209],r[0x220A],Word(new_game?5:r[0x21FE]?0x1E:29),Word(r[0x21FE]?0:0x2020),0,0};
                return invoke({0x01C278,next});
            };
            if(target==0x028A45){
                const Word mode=r[0x21FE];
                const Word cue=mode==0?0x2000:mode==0x21?Word((r[0x21FD]&2)?0x2174:0x2172):mode==0x22?Word((r[0x21FD]&2)?0x2175:0x2173):mode==0x23?0x2171:0x218C;
                const std::array<Word,4> effect{cue,0x7F,0x2F,0x8002};
                if(!invoke_value({0x0258EA,effect}))return stop(0x0258EA);
                const std::array<Word,4> input{o[0],o[1],0xB581,0};
                if(!invoke({0x0242AE,input}))return stop(0x0242AE);
                if((r[0x21FD]&2)&&(mode==0x21||mode==0x23||mode==0x26)){
                    const std::array<Word,4> second{o[0],o[1],0xB57F,0};
                    if(!invoke({0x0242F1,second}))return stop(0x0242F1);
                }
                if(o[2]){
                    const std::array<Word,4> timer{o[0],o[1],o[2],0};
                    const auto slot=invoke_value({0x026D55,timer});
                    if(!slot||*slot>=50)return stop(0x026D55);
                    o[3]=static_cast<Word>(*slot);
                }
            }else if(target==0x028B41){
                if(a[2]==0&&a[1]==o[3]&&!transition())return stop(0x01C278);
            }else if(target==0x028AF7){if(!transition())return stop(0x01C278);}
            else if(target==0x028B62&&rating_mode(r[0x21FE])){
                r[0x21FF]=static_cast<Word>((r[0x21FF]&0xFFF3)|4);
                const std::array<Word,7> next{0x2003,r[0x2209],r[0x220A],0x1A,0,0,0};if(!invoke({0x01C278,next}))return stop(0x01C278);
            }else if(target==0x028B7F){o[4]=1;}
            else return stop(target);
        }else return stop(target);
        ++native_invocations;return true;
    }
    auto object=heap.locked_words(handle,10);
    if(!object)return false;
    auto o=*object;
    if(!std::equal(a.begin()+1,a.end(),r.begin()+0x22C5))return false;
    auto stop=[&](std::uint32_t next){blocked_parent=target;blocked_target=next;return false;};
    auto schedule=[&](Word delay){
        const std::array<Word,4> args{r[0x2209],r[0x220A],delay,0};
        const auto result=invoke_value({0x026D55,args});
        if(!result||*result>0xFFFF)return false;
        o[7]=static_cast<Word>(*result);return true;
    };
    switch(target){
    case 0x024DC9:
        if(!schedule(1))return stop(0x026D55);
        o[2]=0;break;
    case 0x024D59: {
        o[3]=a[1];o[5]=std::max<Word>(1,a[2]&0xFF);o[6]=std::max<Word>(1,a[2]>>8);
        if(!a[3]){
            if(!logical_video_waits||!leave_opening_024E10(*this,r,o))return stop(0x024E10);
        }else{
            if(!schedule(a[3]))return stop(0x026D55);
            o[2]=1;
        }
        const std::array<Word,4> zero{};
        if(!invoke({0x0242AE,zero}))return stop(0x0242AE);
        if(!invoke({0x0242F1,zero}))return stop(0x0242F1);
        r[0x22F0]=0;r[0x22EB]=0;break;
    }
    case 0x024DE6:
        if(a[2]==0&&a[1]==o[7]){
            if(!logical_video_waits)return stop(o[2]==0?0x024EBD:0x024E10);
            if(o[2]){if(!leave_opening_024E10(*this,r,o))return stop(0x024E10);break;}
            if(o[0]||r[RegistryCount]!=1||r[0xD96]||r[0xD97])return stop(0x024EBD);
            // 024EBD's next table row, reached by the actual 102 -> timer
            // event, not by direct entry into the menu frontend.
            using namespace menu_native;
            const auto mode=read_mode_index(r,o[4]);
            if(!mode||!admitted_scene_mode(mode->raw[0])||!mode->raw[0])return stop(0x024EBD);
            const bool shapes=shape_sorter_mode(mode->raw[0]),numbers=number_matching_mode(mode->raw[0]),letters=alphabet_mode(mode->raw[0]);
            if((letters?(mode->raw[3]!=2||mode->raw[4]!=0xAD74):numbers?(mode->raw[3]!=2||mode->raw[4]!=0x5316):shapes?(mode->raw[3]!=2||mode->raw[4]!=0xB4B5):(mode->raw[3]||mode->raw[4]))||
               (rating_mode(mode->raw[0])?(mode->count!=1||mode->spawns[0].descriptor!=0xB99C||mode->spawns[0].arg0!=0x1B58):mode->raw[0]==0x13?(mode->count!=2||mode->spawns[0].descriptor!=0xBE45||mode->spawns[1].descriptor!=0xB9D8):
               letters?(mode->count!=2||mode->spawns[0].descriptor!=0xBE45||mode->spawns[1].descriptor!=0xBD1F):numbers?(mode->count!=7||mode->spawns[0].descriptor!=0xBE45||mode->spawns[0].arg0!=0x101||mode->spawns[0].arg1):shapes?(mode->count!=5||mode->spawns[0].descriptor!=0xBE45||mode->spawns[0].arg0!=0x101||mode->spawns[0].arg1):(mode->count!=1||mode->spawns[0].descriptor!=0xB4D4||mode->spawns[0].arg0!=2)))return stop(0x024EBD);
            if(shapes)for(unsigned i=1;i<5;++i)if(mode->spawns[i].descriptor!=0xBAB8||mode->spawns[i].arg0!=i-1||mode->spawns[i].arg1)return stop(0x024EBD);
            if(numbers)for(unsigned i=1;i<7;++i)if(mode->spawns[i].descriptor!=(i<3?0xBA2C:0xBBC2)||mode->spawns[i].arg0!=(i<3?i-1:i-3)||mode->spawns[i].arg1)return stop(0x024EBD);
            const auto header=decode_resource_header(r,mode->resource);if(!header)return stop(0x00C021);
            // Previous modes zero and 1A skip the music restart in 024EBD.
            if((r[0x21FD]&4)&&o[8]&&o[8]!=0x1A&&mode->raw[5]!=0xFFFF){if(!start_opening_music_01C7D1(r,mode->raw[5],mode->raw[6]))return stop(0x01C7D1);}
            r[0x21FE]=o[8]=mode->raw[0];o[9]=mode->raw[5];
            if(shapes&&!shape::initialize_from_ram_02B4B5(r))return stop(0x02B4B5);
            if(letters&&!alphabet::initialize_02AD74(r))return stop(0x02AD74);
            if(numbers&&!number::initialize_025316(r))return stop(0x025316);
            if(!apply_resource_geometry_00C021(r,o[8],*header))return stop(0x00C021);
            for(unsigned i=0;i<3;++i){const auto& p=header->segment_inputs[i];
                const auto base=std::uint32_t(p[0])|(std::uint32_t(p[1])<<16);
                if(base>0x3FFFFFu)return stop(0x00C021);
                r[0x2820+i]=static_cast<Word>(base>>6);}
            const auto map=scan_maps_00C1FD(r,*header);if(!map)return stop(0x00C1FD);
            if(!camera_prefix_0141D4(r,*header,*map))return stop(0x014568);
            const auto entry=scene_entry_00C3C6(r,*header,*map);
            if(!entry||entry->immediate_count>(numbers?28:23)||entry->selected!=0xFFFF||(entry->streamed_count&&!rating_mode(o[8])&&!shapes&&!letters))return stop(0x00C3C6);
            for(unsigned i=0;i<entry->immediate_count;++i){const unsigned pos=entry->first_record+7*i;
                const std::array<Word,3> args{r[pos],4,static_cast<Word>(pos+1)};
                if(!invoke({0x0212CC,args}))return stop(0x0212CC);}
            r[0x2085]=0;
            // 00C021 allocates the original 3+3*n streamed object table after
            // immediate children. Fixed camera: require every record in range.
            if(entry->streamed_count){
                const unsigned n=entry->streamed_count,first=entry->first_record-2-7*n;
                if(n>(letters?12u:shapes?9u:8u)||!room(r,first,7*n))return stop(0x00CEE3);
                const std::array<Word,1> size{Word(3+3*n)};
                const auto h=invoke_value({0x023DC4,size});if(!h||!*h||*h>255)return stop(0x023DC4);
                r[0x2085]=Word(*h);const auto ptr=heap.lock(Word(*h));if(!ptr||!near_room(r,*ptr,3+3*n))return stop(0x023E46);
                r[*ptr]=Word(n);r[*ptr+1]=Word(first);r[*ptr+2]=Word(first>>16);
                std::fill_n(r.begin()+*ptr+3,3*n,Word{0});r[0x2086]=0;r[0x2087]=Word(n-1);
                for(unsigned i=0;i<n;++i){const unsigned p=first+7*i;
                    if((letters?!alphabet_scene_ctor(r[p]):shapes?!shape_scene_ctor(r[p]):r[p]!=0xBC6B)||r[p+1]!=0x4443||r[p+3]<r[0xDEE]||r[p+3]>r[0xDF0]||r[p+4]<r[0xDEF]||r[p+4]>r[0xDF1])return stop(0x00CAD3);
                    const std::array<Word,3> args{r[p],Word(p>>16),Word(p+1)};
                    const auto key=invoke_value({0x0212CC,args});if(!key||!*key)return stop(0x0212CC);
                    r[*ptr+3+3*i]=1;r[*ptr+4+3*i]=Word(*key);r[*ptr+5+3*i]=Word(*key>>16);
                }
                if(heap.unlock(Word(*h))==RetailObjectHeap::ReleaseResult::Missing)return stop(0x023E69);
            }
            r[0x2088]=r[0xDEE];r[0x2089]=r[0xDEF];
            if(!finish_opening_pages_00C809(r))return stop(0x00C809);
            const std::array<Word,7> loaded{0x100,0,0,o[8],0,0,0};
            if(!invoke({0x01C278,loaded}))return stop(0x01C278);
            o[0]=static_cast<Word>(mode->count);const std::array<Word,1> size{static_cast<Word>(2*mode->count)};
            const auto list=invoke_value({0x023DC4,size});if(!list||!*list||*list>255)return stop(0x023DC4);
            o[1]=static_cast<Word>(*list);
            const std::array<Word,1> lh{o[1]};const auto lp=invoke_value({0x023E46,lh});
            if(!lp||!*lp||!near_room(r,*lp,2*mode->count))return stop(0x023E46);
            for(unsigned i=0;i<mode->count;++i){
                const auto& m=mode->spawns[i];const std::array<Word,3> spawn{m.descriptor,m.arg0,m.arg1};
                const auto key=invoke_value({0x0212CC,spawn});if(!key||!*key)return stop(0x0212CC);
                r[*lp+2*i]=static_cast<Word>(*key);r[*lp+2*i+1]=static_cast<Word>(*key>>16);
            }
            if(!invoke({0x023E69,lh}))return stop(0x023E69);
        }
        break;
    case 0x025005: {
        if(!logical_video_waits||!fade_in_00D7BF(r,a[1],o[5]))return stop(0x00D7BF);
        const std::array<Word,7> entered{0x201A,0,0,0,0,0,0};
        if(!invoke({0x01C278,entered}))return stop(0x01C278);
        break;
    }
    default:return stop(target);
    }
    ++native_invocations;return true;
}

// Host input boundary: normalized 024A1C outputs, not UART or GPIO emulation.
// The original registered target and 01C278 queue still control dispatch.
bool Router::post_menu_input(delegate::Word event,delegate::Word bits,unsigned player) noexcept {
    auto r=memory.ram;
    if(!logical_video_waits||blocked_target||!startup::near_room(r,0x22D1))return false;
    const bool shapes=startup::shape_sorter_mode(r[0x21FE]),numbers=startup::number_matching_mode(r[0x21FE]),letters=startup::alphabet_mode(r[0x21FE]);
    if(player>1||(player&&!shapes&&!numbers&&!letters&&r[0x21FE]!=0x13&&!startup::rating_mode(r[0x21FE])))return false;
    const bool shape_input=(shapes||numbers||letters)&&(r[0x22CD+player]==(letters?(player?0xBF5F:0xBF61):numbers?(player?0xB693:0xB695):(player?0xBF5B:0xBF5D))||r[0x22CD+player]==(player?0xBF63:0xBF65));
    const bool color=r[0x21FE]==0x13&&r[0x22CD+player]==(player?0xB97A:0xB97C);
    const bool color_modal=r[0x21FE]==0x13&&r[0x22CD+player]==(player?0xBF63:0xBF65);
    const bool rating=startup::rating_mode(r[0x21FE])&&r[0x22CD+player]==(player?0xB57F:0xB581);
    if(rating&&event!=0x2101&&event!=0x2102&&event!=0x2104)return false;
    if(player&&!shape_input&&!rating&&!color&&!color_modal)return false;
    if(!shape_input&&!color&&!color_modal&&!rating&&(!startup::generic_menu_mode(r[0x21FE])||r[0x22CD]!=0xB3A6))return false;
    if(color&&event==0x2101)return false;
    if(event!=0x2105&&event!=0x2107&&event!=0x2101&&event!=0x2103&&event!=0x2102&&event!=0x2104)return false;
    if(event==0x2105){if(bits!=0x10&&bits!=0x20&&bits!=1&&bits!=2)return false;}
    else if(bits)return false;
    const std::array<delegate::Word,7> frame{event,r[0x22C9+2*player],r[0x22CA+2*player],bits,0,0,0};
    return invoke({0x01C278,frame});
}

bool Router::advance_opening_clock(bool video) noexcept {
    auto r=memory.ram;
    if(!logical_video_waits||!native_startup_tables||blocked_target||!startup::near_room(r,0x3D21)||!startup::admitted_scene_mode(r[0x21FE]))return false;
    if(video)++r[0x1408];
    if(!startup::opening_scheduler_026EE0(r))return false;
    ++native_invocations;return true;
}

bool Router::invoke(delegate::Invocation request) noexcept {
    const bool ok=invoke_impl(request,nullptr);
    if(ok&&audio_observer&&request.target_word==0x01C954)audio_observer(audio_observer_context,request.target_word,request.args,0);
    return ok;
}

std::optional<std::uint32_t> Router::invoke_value(
    delegate::Invocation request) noexcept {
    // Only corpus-backed original result signatures with a known native
    // argument mapping are admitted. In particular, a void function's
    // host-side completion status is not an original return register.
    if(!native_startup_tables){
        switch(request.target_word){
        case 0x01C1FE:case 0x02103D:case 0x02111E:case 0x0211FF:case 0x0212AC:case 0x0212CC:
        case 0x023CC1:case 0x023D5C:case 0x023DC4:case 0x023E46:
        case 0x023E9B:case 0x023FBF:case 0x023FE6:case 0x024001:
            return std::nullopt;
        default:break;
        }
    }
    struct Signature {std::uint32_t address;std::size_t arity;};
    static constexpr std::array signatures{
        Signature{0x00A655,0},Signature{0x00A77F,1},Signature{0x00A7B1,0},
        Signature{0x00ACB3,0},
        Signature{0x01A60E,2},Signature{0x01A68C,0},
        Signature{0x01C1FE,2},Signature{0x01C578,4},Signature{0x01C709,0},Signature{0x01C774,1},
        Signature{0x01C8E0,1},Signature{0x01C904,3},
        Signature{0x01C93E,1},Signature{0x01C98E,0},
        Signature{0x02103D,2},Signature{0x02111E,1},Signature{0x0211FF,0},Signature{0x0212AC,0},Signature{0x0212CC,3},
        Signature{0x023CC1,0},Signature{0x023D5C,0},Signature{0x023DC4,1},Signature{0x023E46,1},
        Signature{0x023E9B,1},Signature{0x023FBF,0},Signature{0x023FE6,0},
        Signature{0x024001,0},Signature{0x0255B0,3},Signature{0x0258EA,4},Signature{0x025B1F,1},
        Signature{0x025C45,0},Signature{0x025C49,0},Signature{0x025C8E,0},Signature{0x025C91,1},
        Signature{0x026D55,4},
        Signature{0x026DF6,3},Signature{0x026E62,0},Signature{0x026E69,4},
        Signature{0x02A4EB,0},Signature{0x02B8A3,0},
    };
    const auto it=std::lower_bound(signatures.begin(),signatures.end(),
        request.target_word,[](const Signature& item,std::uint32_t word){
            return item.address<word;
        });
    if(it==signatures.end()||it->address!=request.target_word){
        const auto entries=bulk::functions();
        const auto generated=std::lower_bound(entries.begin(),entries.end(),request.target_word,
            [](const bulk::Entry& item,std::uint32_t word){return item.original_word<word;});
        if(generated==entries.end()||generated->original_word!=request.target_word||
           !generated->returns_value||generated->arity!=request.args.size())return std::nullopt;
    }else if(it->arity!=request.args.size())return std::nullopt;
    std::uint32_t value{};
    if(!invoke_impl(request,&value))return std::nullopt;
    return value;
}

bool Router::invoke_impl(delegate::Invocation request,
                         std::uint32_t* value) noexcept {
    if(logical_video_waits&&native_startup_tables&&request.args.empty()&&!value){
        auto r=memory.ram;
        if(request.target_word==0x01494E){
            if((r[0x21FE]==0x13||startup::shape_sorter_mode(r[0x21FE])||startup::number_matching_mode(r[0x21FE])||startup::alphabet_mode(r[0x21FE]))&&r[0x22D4]!=0xF0&&!startup::sync_color_pages(r))return false;
            if(!startup::opening_idle_video_01494E(r))return false;
            ++native_invocations;return true;
        }
        if(request.target_word==0x024153||request.target_word==0x024202){
            // Explicit neutral host input policy, not a UART/GPIO reconstruction.
            if(!startup::near_room(r,0x3D22)||!startup::admitted_scene_mode(r[0x21FE])||r[0x22B7]||r[0x22B8]||(r[0x3D22]&8))return false;
            if(request.target_word==0x024153){
                std::fill_n(r.begin()+0x21E0,11,startup::Word{0});
            }
            ++native_invocations;return true;
        }
    }
    auto native = direct::functions();
    const auto target = request.target_word;
    // 25C33 is not a no-op: Ghidra omits four interrupt-control
    // instructions. The source-level host mask is kept outside RAM.
    if(target==0x025C33||target==0x025C91||target==0x025C45||target==0x025C49||
       target==0x025C8E||target==0x025C4D||target==0x025C58||target==0x025C65||
       target==0x025C70||target==0x025C7D||target==0x025C84){
        if(!startup::near_room(memory.ram,0x220B)||request.args.size()!=(target==0x025C91?1u:0u))return false;
        auto& raw=memory.ram[0x220B];
        if(const auto result=interrupts.query(target,raw)){
            if(value)*value=*result;
        }else if(target==0x025C91){
            const auto old=interrupts.exchange_025C91(raw,request.args[0]);
            if(value)*value=old;
        }else{
            if(value)return false;
            if(target==0x025C33)interrupts.apply_025C33(raw);
            else if(!interrupts.modify(target,raw))return false;
        }
        ++native_invocations;return true;
    }
    if(native_startup_tables){
        using namespace startup;
        auto r=memory.ram;
        CoreResult result{};
        switch(target){
        case 0x01750B:
            if(value||request.args.size()!=3)return false;
            result=fill_01750B(r,request.args[0],request.args[1],request.args[2]);break;
        case 0x01BD3D:
            if(value||request.args.size()!=1)return false;
            result=clear_queue_01BD3D(r,request.args[0]);break;
        case 0x023CAD:
            if(value||!request.args.empty())return false;
            result=clear_aux_023CAD(r);break;
        case 0x020F26:
            if(value||!request.args.empty())return false;
            result=reset_registry_020F26(r);break;
        case 0x00DD30:
            if(value||!request.args.empty())return false;
            result=reset_records_00DD30(r);break;
        case 0x01C1FE:
            if(request.args.size()!=2)return false;
            result=dequeue_01C1FE(r,request.args[0],request.args[1]);break;
        case 0x023CC1:
            if(!request.args.empty())return false;
            result=reserve_identity_023CC1(r);break;
        case 0x02103D:
            if(request.args.size()!=2)return false;
            result=find_registry_key_02103D(r,request.args[0],request.args[1]);break;
        case 0x02111E:
            if(request.args.size()!=1)return false;
            result=first_event_02111E(r,request.args[0]);break;
        case 0x0211FF:
            if(!request.args.empty())return false;
            result=next_event_0211FF(r);break;
        case 0x0212AC:
            if(!request.args.empty()||!valid_registry(r))return false;
            result={true,r[0x1D06]<r[RegistryCount]?r[record_at(r[0x1D06])+4]:Word{0}};break;
        case 0x0212CC: {
            // Admit the root and its sixteen original opening-scene children.
            if(request.args.size()!=3||!valid_registry(r))return false;
            const Word descriptor=request.args[0];
            const bool root=descriptor==0xBB62&&request.args[1]==0&&request.args[2]==0&&r[RegistryCount]==0;
            bool child=descriptor==0xBC6B&&request.args[1]==4&&request.args[2]>=0x8132&&request.args[2]<=0x819B&&(request.args[2]-0x8132)%7==0&&r[RegistryCount]==1+(request.args[2]-0x8132)/7&&r[RegistryBase]==0xBB62;
            bool intro=descriptor==0xB99C&&request.args[1]==0xFA0&&request.args[2]==0&&r[RegistryCount]==17&&r[RegistryBase]==0xBB62;
            bool new_game_child=false;
            if(rating_mode(r[0x21FE])||r[0x21FE]==0x1F){
                const auto m=menu_native::read_mode(r,r[0x21FE]);if(!m)return false;
                const auto h=menu_native::decode_resource_header(r,m->resource);if(!h)return false;
                const auto data=h->address+std::uint32_t(h->raw[0x22])+(std::uint32_t(h->raw[0x23])<<16);
                if(!menu_native::room(r,data,3))return false;
                const unsigned n=r[data+2],q=data+3+7*n;if(!menu_native::room(r,q,2))return false;
                const unsigned count=r[q],arg=0x40000u+request.args[2];
                auto in_records=[&](unsigned first,unsigned number){return arg>first&&arg<first+7*number&&(arg-first-1)%7==0&&menu_native::room(r,arg-1,7)&&r[arg-1]==descriptor;};
                child=rating_mode(r[0x21FE])&&descriptor==0xBC6B&&request.args[1]==4&&(in_records(q+2,count)||in_records(data+3,n));
                new_game_child=r[0x21FE]==0x1F&&descriptor==0xBC1B&&request.args[1]==4&&!n&&in_records(q+2,count);
                intro=descriptor==0xB99C&&m->count==1&&m->spawns[0].descriptor==descriptor&&request.args[1]==m->spawns[0].arg0&&!request.args[2]&&r[RegistryCount]==1+n+count;
            }
            bool menu_child=false,menu=false;
            if(generic_menu_mode(r[0x21FE])&&(descriptor==0xBB92||descriptor==0xB4D4)){
                const auto m=menu_native::read_mode(r,r[0x21FE]);
                if(!m)return false;
                const auto h=menu_native::decode_resource_header(r,m->resource);if(!h)return false;
                const auto data=h->address+std::uint32_t(h->raw[0x22])+(std::uint32_t(h->raw[0x23])<<16);
                if(!menu_native::room(r,data,5)||r[data+2]||r[data+4]!=0xFFFF)return false;
                const unsigned count=r[data+3],first=data+5;
                if(!menu_native::room(r,first,7u*count)||count>23)return false;
                const unsigned arg=0x40000u+request.args[2];
                menu_child=descriptor==0xBB92&&request.args[1]==4&&arg>=first+1&&arg<first+7*count&&(arg-first-1)%7==0&&
                    r[arg-1]==descriptor&&r[RegistryCount]==1+(arg-first-1)/7&&r[RegistryBase]==0xBB62;
                menu=descriptor==0xB4D4&&m->count==1&&m->spawns[0].descriptor==descriptor&&request.args[1]==m->spawns[0].arg0&&
                    request.args[2]==m->spawns[0].arg1&&r[RegistryCount]==count+1&&r[RegistryBase]==0xBB62;
            }
            const bool marker=descriptor==0xBB92&&generic_menu_mode(r[0x21FE])&&!request.args[1]&&!request.args[2]&&menu_stack_record.size()==4;
            const bool numbers=number_matching_mode(r[0x21FE]),letters=alphabet_mode(r[0x21FE]);
            const bool alphabet_child=letters&&descriptor==0xBE35&&!request.args[1]&&!request.args[2]&&menu_stack_record.size()==3;
            const bool number_finish=numbers&&descriptor==0xBC1B&&!request.args[1]&&!request.args[2]&&menu_stack_record.size()==5;
            const bool shape_modal=(shape_sorter_mode(r[0x21FE])||numbers||letters||r[0x21FE]==0x13)&&descriptor==0xB7DD&&!r[0x21FB]&&!r[0x21FC]&&!request.args[2]&&(request.args[1]==0x1B||request.args[1]==0x1A);
            bool shape_record=false,shape_spawn=false;
            std::uint32_t shape_constructor=0;
            if(shape_sorter_mode(r[0x21FE])||numbers||letters){
                const auto m=menu_native::read_mode(r,r[0x21FE]);if(!m)return false;
                const auto h=menu_native::decode_resource_header(r,m->resource);if(!h)return false;
                const auto data=h->address+std::uint32_t(h->raw[0x22])+(std::uint32_t(h->raw[0x23])<<16);
                if(!menu_native::room(r,data,3))return false;
                const unsigned n=r[data+2],q=data+3+7*n;if(!menu_native::room(r,q,2))return false;
                const unsigned count=r[q],arg=0x40000u+request.args[2];
                auto in_records=[&](unsigned first,unsigned number){return arg>first&&arg<first+7*number&&(arg-first-1)%7==0&&menu_native::room(r,arg-1,7)&&r[arg-1]==descriptor;};
                shape_constructor=letters?alphabet_scene_ctor(descriptor):numbers?number_scene_ctor(descriptor):shape_scene_ctor(descriptor);
                shape_record=shape_constructor&&request.args[1]==4&&(in_records(q+2,count)||in_records(data+3,n));
                if(letters&&!shape_record){
                    const unsigned first=1+n+count+24;
                    if(r[RegistryCount]>=first&&r[RegistryCount]<first+m->count){const auto& spawn=m->spawns[r[RegistryCount]-first];
                        if(spawn.descriptor==descriptor&&spawn.arg0==request.args[1]&&spawn.arg1==request.args[2]){shape_spawn=true;shape_constructor=descriptor==0xBE45?0x028D44:0x01FF22;}}
                    if(alphabet_child)shape_constructor=0x029057;
                }
                if(!letters&&!shape_record&&m->count==(numbers?7:5)&&r[RegistryCount]>=1+n+count&&r[RegistryCount]<1+n+count+m->count){
                    const auto& spawn=m->spawns[r[RegistryCount]-1-n-count];
                    shape_spawn=spawn.descriptor==descriptor&&spawn.arg0==request.args[1]&&spawn.arg1==request.args[2]&&(descriptor==0xBE45||(numbers?(descriptor==0xBA2C||descriptor==0xBBC2):descriptor==0xBAB8));
                    if(shape_spawn)shape_constructor=descriptor==0xBE45?0x028D44:descriptor==0xBA2C?0x02AF60:descriptor==0xBBC2?0x027BF4:0x027DE7;
                }
            }
            const bool color=r[0x21FE]==0x13;
            const bool color_player=color&&descriptor==0xB3A8&&request.args[1]==4&&request.args[2]>=0xA434&&request.args[2]<=0xA450&&(request.args[2]-0xA434)%7==0&&r[RegistryCount]==1+(request.args[2]-0xA434)/7;
            const bool color_scroll=color&&descriptor==0xBE45&&request.args[1]==0x101&&!request.args[2]&&r[RegistryCount]==6;
            const bool color_game=color&&descriptor==0xB9D8&&!request.args[1]&&!request.args[2]&&r[RegistryCount]==7;
            const bool color_display=color&&!request.args[2]&&((descriptor==0xBC2F&&!request.args[1]&&r[RegistryCount]==8)||(descriptor==0xBE15&&request.args[1]==10&&r[RegistryCount]==9));
            if((!root&&!child&&!new_game_child&&!intro&&!menu_child&&!menu&&!marker&&!color_player&&!color_scroll&&!color_game&&!color_display&&!shape_record&&!shape_spawn&&!shape_modal&&!number_finish&&!alphabet_child)||!near_room(r,descriptor,4)||
               r[descriptor]==0||r[descriptor]>0x100||r[descriptor+1]>32)return false;
            const auto identity=invoke_value(delegate::Invocation{0x023CC1,{}});
            if(!identity||*identity==0||*identity>0xFFFF)return false;
            const auto allocation=invoke_value(delegate::Invocation{0x023DC4,
                std::span<const Word>(&r[descriptor],1)});
            if(!allocation||*allocation==0||*allocation>0x00FF)return false;
            // Raw 020F66..020F72 pushes descriptor low, zero high, shift 10.
            // Ghidra's 0x0F73 is the return PC, NOT an operand.
            const std::uint32_t key=(std::uint32_t(descriptor)<<10)|static_cast<Word>(*identity);
            const Word key_low=static_cast<Word>(key);
            const Word key_high=static_cast<Word>(key>>16);
            const unsigned count=r[RegistryCount];
            if(count>=RegistryCapacity||!near_room(r,record_at(count),5))return false;
            unsigned insertion=0;
            while(insertion<count&&key_at(r,insertion)<key)++insertion;
            for(unsigned i=count;i>insertion;--i)
                std::copy_n(r.begin()+record_at(i-1),5,r.begin()+record_at(i));
            const auto record=record_at(insertion);
            r[record]=descriptor;r[record+1]=0;r[record+2]=key_low;
            r[record+3]=key_high;r[record+4]=static_cast<Word>(*allocation);
            r[RegistryCount]=static_cast<Word>(count+1);
            if(r[0x1D06]>=insertion)++r[0x1D06]; // raw 021002..02100C
            r[0x1F05]=static_cast<Word>(insertion);
            r[0x1F06]=count?5:0;
            r[0x1F07]=0;r[0x1F09]=descriptor;r[0x1F0B]=descriptor;r[0x1F0C]=0;
            r[0x1F0D]=key_low;r[0x1F0E]=key_high;
            r[0x1F0F]=static_cast<Word>(*allocation);r[0x1F10]=0;
            // Descriptor[2] is a near pointer to a two-word far constructor,
            // not a 32-bit pair with descriptor[3] (the destructor).
            const Word slot=r[descriptor+2];
            if(slot){
                const auto ctor=menu_native::target(r,slot);
                if(!ctor){blocked_parent=0x0212CC;blocked_target=0x02131A;return false;}
                const std::array<Word,1> handle{static_cast<Word>(*allocation)};
                const auto existing=invoke_value({0x023E9B,handle});
                if(!existing)return false;
                const auto locked=*existing?existing:invoke_value({0x023E46,handle});
                if(!locked||!*locked||*locked>0xFFFF)return false;
                if(*ctor!=((number_finish||new_game_child)?0x0265E9u:shape_modal?0x028194u:(shape_record||shape_spawn||alphabet_child)?shape_constructor:root?0x024D27u:child?0x02964Cu:intro?0x028A27u:(menu_child||marker)?0x026AD5u:color_player?0x014C58u:color_scroll?0x028D44u:color_game?0x017DF8u:color_display?(descriptor==0xBC2F?0x02B123u:0x0273E7u):0x0186EEu)){blocked_parent=0x0212CC;blocked_target=*ctor;return false;}
                RetailObjectHeap heap;
                if(!heap.bind_existing(r))return false;
                auto object=heap.locked_words(handle[0],r[descriptor]);
                if(!object)return false;
                if(shape_record||shape_spawn||shape_modal||number_finish||alphabet_child){
                    blocked_parent=*ctor;blocked_target=*ctor;
                    ShapeSorterServices svc{*this,r};
                    const auto result=alphabet_child?(alphabet_construct_child(r,*object,key_low,key_high,menu_stack_record[1],menu_stack_record[0],menu_stack_record[2],svc)?ShapeConstruct::Created:ShapeConstruct::Failed):
                        letters&&shape_record&&descriptor==0xB8A1?(alphabet_construct_lane(r,*object,key_low,key_high,0x40000u+request.args[2]-1,svc,[&](unsigned slot,unsigned lane,Word x)->std::optional<std::array<Word,2>>{
                            const std::array<Word,3> data{Word(slot),Word(lane),x},args{0xBE35,0,0};
                            menu_stack_record=data;const auto key=invoke_value({0x0212CC,args});menu_stack_record={};
                            if(!key||!*key)return {};return std::array<Word,2>{Word(*key),Word(*key>>16)};
                        })?ShapeConstruct::Created:ShapeConstruct::Failed):
                        letters&&shape_record?alphabet_construct_record(r,*object,descriptor,key_low,key_high,0x40000u+request.args[2]-1,svc):
                        letters&&shape_spawn&&descriptor==0xBD1F?((*object)[0]=0xffff,r[8]=key_low,r[9]=key_high,ShapeConstruct::Created):
                        number_finish?(number_finish_construct(*object,key_low,key_high,menu_stack_record,svc)?ShapeConstruct::Created:ShapeConstruct::Failed):
                        numbers&&shape_record?(number_construct_record(r,*object,descriptor,key_low,key_high,0x40000u+request.args[2]-1,svc)?ShapeConstruct::Created:ShapeConstruct::Failed):
                        numbers&&shape_spawn&&descriptor!=0xBE45?(number_construct_effect(r,*object,descriptor,key_low,key_high,request.args[1],svc)?ShapeConstruct::Created:ShapeConstruct::Failed):
                        shape_record?shape_construct_record(r,*object,descriptor,key_low,key_high,0x40000u+request.args[2]-1,svc):
                        shape_construct_spawn(r,*object,descriptor,key_low,key_high,request.args[1],request.args[2],svc);
                    if(result!=ShapeConstruct::Created&&result!=ShapeConstruct::QueuedRemoval)return false;
                    if(!invoke({0x023E69,handle}))return false;
                    blocked_parent=blocked_target=0;
                }else if(new_game_child){
                    ShapeSorterServices svc{*this,r};
                    blocked_parent=*ctor;blocked_target=*ctor;
                    if(!adventure_new_game_child_0265E9(r,*object,key_low,key_high,0x40000u+request.args[2],svc)||!invoke({0x023E69,handle}))return false;
                    blocked_parent=blocked_target=0;
                }else if(child){
                    blocked_parent=0x02964C;blocked_target=0x00F062;
                    const unsigned arg=0x40000u+request.args[2];
                    if(r[arg+1]>=0x465&&r[arg+1]<=0x46C&&!(r[0x21FD]&2)){
                        (*object)[0]=key_low;(*object)[1]=key_high;(*object)[2]=0xFFFF;
                        const std::array<Word,7> gone{0x101,key_low,key_high,key_low,key_high,0,0};
                        if(!invoke({0x01C278,gone}))return false;
                    }else if(!scene_child_02964C(r,*object,key_low,key_high,arg))return false;
                    if(!invoke({0x023E69,handle})){blocked_target=0x023E69;return false;}
                    blocked_parent=blocked_target=0;
                }else if(menu_child||menu||marker){
                    if(marker){if(!menu_marker_026AD5(r,*object,key_low,key_high,menu_stack_record))return false;}
                    else if(menu_child){if(!main_menu_child_026AD5(r,*object,key_low,key_high,0x40000u+request.args[2]))return false;}
                    else{const auto config=menu_native::read_config(r,request.args[1],request.args[2]);
                        if(!config||!menu_native::construct_0186EE(*object,key_low,key_high,request.args[1],request.args[2],*config))return false;}
                    if(!invoke({0x023E69,handle}))return false;
                    blocked_parent=blocked_target=0;
                }else if(color_player||color_scroll||color_game||color_display){
                    blocked_parent=*ctor;blocked_target=*ctor;
                    if(color_player){if(!color_player_014C58(*this,r,*object,key_low,key_high,0x40000u+request.args[2]))return false;}
                    else if(color_scroll){if(!color_scroll_028D44(*object,key_low,key_high))return false;}
                    else if(color_display){if(!color_display_construct(r,*object,descriptor,key_low,key_high,request.args[1]))return false;}
                    else {
                        const Word seed=static_cast<Word>(r[0x3D2C]+r[0x3D2D]);
                        if(!menu_native::color_champion_init_prefix(r,*object,key_low,key_high,r[0x21FD],seed%6))return false;
                        const std::array<Word,3> score{0xBC2F,0,0},target{0xBE15,10,0};
                        blocked_target=0x0212CC;if(!invoke({0x0212CC,score})||!invoke({0x0212CC,target}))return false;
                    }
                    if(!invoke({0x023E69,handle}))return false;
                    blocked_parent=blocked_target=0;
                }else if(intro){
                    if(object->size()!=5)return false;
                    (*object)[0]=key_low;(*object)[1]=key_high;(*object)[2]=request.args[1];(*object)[3]=0xFFFF;(*object)[4]=0;
                    if(!invoke({0x023E69,handle})){blocked_parent=0x0212CC;blocked_target=0x023E69;return false;}
                    blocked_parent=blocked_target=0;
                }else{
                    const auto prefix=root_constructor_prefix_024D27(r,*object,key_low,key_high);
                    blocked_parent=prefix.parent;blocked_target=prefix.target;
                    if(prefix.valid&&prefix.target==0x0212CC&&prefix.entry.immediate_count==16&&
                       prefix.entry.first_record==0x48131&&prefix.entry.selected==0xFFFF&&!prefix.entry.streamed_count){
                        for(unsigned i=0;i<prefix.entry.immediate_count;++i){
                            const unsigned pos=prefix.entry.first_record+7u*i;
                            const std::array<Word,3> args{r[pos],4,static_cast<Word>(pos+1)};
                            blocked_parent=0x00C021;blocked_target=0x0212CC;
                            if(!invoke({0x0212CC,args}))return false;
                        }
                        // The next original step waits for hardware 1408 to
                        // change before committing the page state.
                        r[0x2085]=0;r[0x2088]=r[0xDEE];r[0x2089]=r[0xDEF];
                        blocked_parent=0x00C021;blocked_target=0x00D9C8;
                        if(!logical_video_waits)return false;
                        blocked_target=0x00C809;
                        if(!finish_opening_pages_00C809(r))return false;
                        const std::array<Word,7> loaded{0x100,0,0,prefix.mode,0,0,0};
                        blocked_target=0x01C278;if(!invoke({0x01C278,loaded}))return false;
                        // 024EBD counts the top-level spawn triples and stores
                        // the returned keys in a separate two-word allocation.
                        const auto mode=menu_native::read_mode_index(r,0);
                        blocked_parent=0x024EBD;blocked_target=0x0212CC;
                        if(!mode||mode->count!=1||mode->spawns[0].descriptor!=0xB99C||mode->spawns[0].arg0!=0xFA0||mode->spawns[0].arg1)return false;
                        (*object)[0]=1;
                        const std::array<Word,1> size{2};
                        blocked_target=0x023DC4;const auto list=invoke_value({0x023DC4,size});
                        if(!list||!*list||*list>255)return false;
                        (*object)[1]=static_cast<Word>(*list);
                        const std::array<Word,1> lh{static_cast<Word>(*list)};
                        blocked_target=0x023E46;const auto lp=invoke_value({0x023E46,lh});
                        if(!lp||!*lp||!near_room(r,*lp,2))return false;
                        const std::array<Word,3> spawn{0xB99C,0xFA0,0};
                        blocked_target=0x0212CC;const auto spawned=invoke_value({0x0212CC,spawn});
                        if(!spawned||!*spawned)return false;
                        r[*lp]=static_cast<Word>(*spawned);r[*lp+1]=static_cast<Word>(*spawned>>16);
                        if(!invoke({0x023E69,lh})||!invoke({0x023E69,handle})){blocked_parent=0x024EBD;blocked_target=0x023E69;return false;}
                        blocked_parent=blocked_target=0;
                    }else return false;
                }
            }
            if(!valid_registry(r))return false;
            if(value)*value=key;
            ++native_invocations;return true;
        }
        case 0x00AB7D:
            if(value||!request.args.empty())return false;
            result=controller_defaults_00AB7D(r);break;
        case 0x0156BC: {
            if(value||request.args.size()!=2||!game_compatible_sysrom)return false;
            const auto video=initialize_video_0156BC(r,request.args[0],request.args[1]);
            if(!video.ok)return false;
            ++native_invocations;return true;
        }
        case 0x015980:
            if(value||!request.args.empty()||!game_compatible_sysrom)return false;
            result=initialize_video_015980(r);break;
        case 0x0157B5:
            if(value||!request.args.empty())return false;
            result=finish_video_startup_0157B5(r);break;
        case 0x01C478:
            if(value||request.args.size()!=1||!game_compatible_sysrom)return false;
            result=initialize_video_bank_01C478(r,request.args[0]);break;
        default:goto after_startup_core;
        }
        if(result.ok){
            ++native_invocations;
            if(value)*value=result.value;
        }
        return result.ok;
    }
after_startup_core:
    // The object allocator and its native callers now operate on exactly
    // the same logical words, rather than a private heap snapshot.
    if(native_startup_tables){
        const bool one=target==0x023DC4||target==0x023E46||target==0x023E9B||
                       target==0x023E69||target==0x023EC3;
        const bool zero=target==0x023D5C||target==0x023EF3||target==0x023FBF||
                        target==0x023FE6||target==0x024001;
        if(one||zero){
            if(request.args.size()!=(one?1u:0u))return false;
            const bool is_void=target==0x023E69||target==0x023EC3||target==0x023EF3;
            if(value&&is_void)return false;
            RetailObjectHeap heap;
            if(!heap.bind_existing(memory.ram))return false;
            std::uint32_t returned=0;
            switch(target){
            case 0x023D5C:returned=heap.reserve_handle();break;
            case 0x023DC4:{
                const auto allocated=heap.allocate(request.args[0]);
                returned=allocated?allocated->handle:0;break;
            }
            case 0x023E46:returned=heap.lock(request.args[0]).value_or(0);break;
            case 0x023E9B:returned=heap.locked_payload(request.args[0]).value_or(0);break;
            case 0x023E69:
                if(heap.unlock(request.args[0])==RetailObjectHeap::ReleaseResult::Missing)return false;
                // Original invokes compaction on unlock, even without deferred release.
                (void)heap.compact_free();break;
            case 0x023EC3:
                if(heap.erase(request.args[0])==RetailObjectHeap::ReleaseResult::Missing)return false;
                break;
            case 0x023EF3:(void)heap.compact_free();break;
            case 0x023FBF:returned=heap.free_word_count();break;
            case 0x023FE6:returned=heap.free_block_count();break;
            case 0x024001:returned=heap.largest_free_block();break;
            default:return false;
            }
            ++native_invocations;
            if(value)*value=returned;
            return true;
        }
    }
    if(native_startup_tables&&(target==0x0287E3||target==0x0287F0)){
        if(value||!request.args.empty())return false;
        const auto result=target==0x0287E3
            ?startup::apply_startup_pairs_0287E3(memory.ram)
            :startup::apply_startup_blocks_0287F0(memory.ram);
        if(result.ok)++native_invocations;
        return result.ok;
    }
    auto found = std::lower_bound(native.begin(),native.end(),target,
        [](const direct::Entry& entry, std::uint32_t target_word) noexcept {
            return entry.original_word_address < target_word;
        });
    if (found != native.end() && found->original_word_address == target) {
        if (request.args.size() > direct::Args{}.size()) return false;
        direct::Args copied{};
        std::copy(request.args.begin(),request.args.end(),copied.begin());
        const auto result = found->implementation(memory,copied);
        if(result.ok){
            // 25C9F begins with F140 before the visible MMIO writes.
            if(target==0x025C9F)interrupts.accepted=startup::InterruptMask::Off;
            ++native_invocations;
            if(value)*value=result.value;
        }
        return result.ok;
    }
    // Use the real original-address sound scheduler when a playback backend
    // is connected. Unsupported playback operations fail, never silently pass.
    if (audio_effects &&
        (target == 0x01C442 || target == 0x01C496 || target == 0x01C68A ||
         target == 0x025A33 || target == 0x01C4FD || target == 0x01C578 ||
         target == 0x00A572 || target == 0x00A5B6 || target == 0x00A77F ||
         target == 0x01C710 || target == 0x01C774 ||
         target == 0x0258EA || target == 0x025B1F ||
         target == 0x025B3F || target == 0x01C709 ||
         target == 0x0258C6)) {
        const auto result = care::audio::retail::dispatch(
            target, *audio_effects, request.args);
        if(result.ok){
            ++native_invocations;
            if(audio_observer)audio_observer(audio_observer_context,target,request.args,result.value);
            if(value)*value=result.value;
        }
        return result.ok;
    }
    auto leaves=leaf::functions();
    auto entry=std::lower_bound(leaves.begin(),leaves.end(),target,
        [](const leaf::Entry& e,std::uint32_t addr)noexcept{
            return e.original_word<addr;
        });
    if(entry!=leaves.end()&&entry->original_word==target){
        if(request.args.size()>leaf::Args{}.size())return false;
        leaf::Args copied{};
        std::copy(request.args.begin(),request.args.end(),copied.begin());
        auto result=entry->implementation(memory,copied);
        if(result.ok){
            ++native_invocations;
            if(value)*value=result.value;
        }
        return result.ok;
    }
    auto mass_entries=mass::functions();
    auto mass_entry=std::lower_bound(mass_entries.begin(),mass_entries.end(),target,
        [](const mass::Entry& e,std::uint32_t addr) noexcept {return e.original_word<addr;});
    if(mass_entry!=mass_entries.end()&&mass_entry->original_word==target){
        if(request.args.size()>mass::Args{}.size())return false;
        mass::Args arguments{};
        std::copy(request.args.begin(),request.args.end(),arguments.begin());
        mass::State state{memory.ram};
        const auto result=mass_entry->implementation(state,arguments);
        if(result.ok){
            ++native_invocations;
            if(value)*value=result.value;
        }
        return result.ok;
    }
    auto simple_entries=bulk::functions();
    auto simple_entry=std::lower_bound(simple_entries.begin(),simple_entries.end(),target,
        [](const bulk::Entry& e,std::uint32_t addr) noexcept {return e.original_word<addr;});
    if(simple_entry!=simple_entries.end()&&simple_entry->original_word==target){
        if(request.args.size()>bulk::Args{}.size()||
           request.args.size()!=simple_entry->arity)return false;
        bulk::Args arguments{};
        std::copy(request.args.begin(),request.args.end(),arguments.begin());
        bulk::State state{memory.object,memory.ram};
        const auto result=simple_entry->implementation(state,arguments);
        if(result.ok){
            ++native_invocations;
            if(value)*value=result.value;
        }
        return result.ok;
    }
    // Last-chance dedicated linked primitives; keep existing native batches
    // ahead of this path to avoid changing shared original-address precedence.
    const auto linked_entries=linked::functions();
    const auto linked_it=std::lower_bound(linked_entries.begin(),linked_entries.end(),target,
        [](const linked::Entry& e,std::uint32_t addr) noexcept {return e.word<addr;});
    if(linked_it!=linked_entries.end()&&linked_it->word==target){
        if(request.args.size()>linked::Args{}.size())return false;
        linked::Args arguments{};
        std::copy(request.args.begin(),request.args.end(),arguments.begin());
        linked::State state{memory.ram};
        const auto result=linked_it->function(state,arguments);
        if(result.ok){
            ++native_invocations;
            if(value)*value=result.value;
        }
        return result.ok;
    }
    // Source-backed functions not already covered by earlier native batches.
    const auto evidence_entries=evidence::functions();
    const auto evidence_it=std::lower_bound(evidence_entries.begin(),evidence_entries.end(),target,
        [](const evidence::Entry& e,std::uint32_t addr) noexcept {return e.original_word<addr;});
    if(evidence_it!=evidence_entries.end()&&evidence_it->original_word==target){
        if(request.args.size()!=evidence_it->arity)return false;
        evidence::Args a{};
        std::copy(request.args.begin(),request.args.end(),a.begin());
        evidence::State state{memory.object,memory.ram};
        const auto result=evidence_it->implementation(state,a);
        if(result.ok){
            ++native_invocations;
            if(value)*value=result.value;
        }
        return result.ok;
    }
    // Dedicated ABI for original functions taking up to eight words.
    // Exact arity is enforced; no truncation to the older four-word router.
    const auto extended_entries=extended::functions();
    const auto extended_it=std::lower_bound(
        extended_entries.begin(),extended_entries.end(),target,
        [](const extended::Entry& e,std::uint32_t addr) noexcept {
            return e.original_word<addr;
        });
    if(extended_it!=extended_entries.end()&&extended_it->original_word==target){
        if(request.args.size()!=extended_it->arity)return false;
        extended::Args args{};
        std::copy(request.args.begin(),request.args.end(),args.begin());
        extended::State state{memory.object,memory.ram};
        const auto result=extended_it->implementation(state,args);
        if(result.ok){
            ++native_invocations;
            if(value)*value=result.value;
        }
        return result.ok;
    }
    const auto banks=resources::functions();
    const auto bank=std::lower_bound(banks.begin(),banks.end(),target,
        [](const resources::Entry& e,std::uint32_t word) noexcept {
            return e.original_word<word;
        });
    if(bank!=banks.end()&&bank->original_word==target){
        if(request.args.size()!=bank->arity)return false;
        resources::Args words{};
        std::copy(request.args.begin(),request.args.end(),words.begin());
        resources::State state{memory.object,memory.ram};
        const auto result=bank->implementation(state,words);
        if(result.ok){
            ++native_invocations;
            if(value)*value=result.value;
        }
        return result.ok;
    }
    // Routines that read and write RAM around their calls (the delegate
    // batch). They have no return value, so a value request is refused.
    if(!value){
        const auto routines=delegate::functions();
        const auto routine=std::lower_bound(routines.begin(),routines.end(),target,
            [](const delegate::Entry& e,std::uint32_t word) noexcept {
                return e.original_word_address<word;
            });
        if(routine!=routines.end()&&routine->original_word_address==target){
            if(request.args.size()>delegate::Args{}.size())return false;
            delegate::Args words{};
            std::copy(request.args.begin(),request.args.end(),words.begin());
            auto state=callback_state();
            const auto result=routine->implementation(state,words);
            if(result.all_targets_executed)++native_invocations;
            return result.all_targets_executed;
        }
    }
    if (value || !external_handler) return false;
    if (!external_handler(external_context,request)) return false;
    ++external_invocations;
    return true;
}

delegate::State Router::callback_state() noexcept {
    return delegate::State{this,&route_callback,memory.ram};
}

delegate::Result Router::run_delegate(std::uint32_t original_word,delegate::Args args) noexcept {
    const auto entries=delegate::functions();
    const auto found=std::lower_bound(entries.begin(),entries.end(),original_word,
        [](const delegate::Entry& entry,std::uint32_t target) noexcept {
            return entry.original_word_address<target;
        });
    if(found==entries.end() || found->original_word_address!=original_word)
        return {false,0,original_word};
    auto state=callback_state();
    return found->implementation(state,args);
}

} // namespace care::runtime::native
