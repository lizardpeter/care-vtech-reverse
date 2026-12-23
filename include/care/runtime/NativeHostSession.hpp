#pragma once
#include <care/runtime/RetailBootProbe.hpp>
#include <care/runtime/RetailEventStep.hpp>
#include <care/runtime/RetailNativeRouter.hpp>
#include <care/runtime/RetailRootStartup.hpp>
#include <care/runtime/RetailSystemRom.hpp>
#include <care/graphics/RetailBoundRenderer.hpp>
#include <care/graphics/Rgb555.hpp>
#include <care/audio/NativeRuntimeAudio.hpp>
#include <array>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <vector>

namespace care::runtime::host_native {
using Word=delegate::Word;
enum class Input { Up,Down,Left,Right,Confirm,Back,Help,Zone };
inline constexpr Word direction(Input i) noexcept {
    switch(i){case Input::Up:return 0x10;case Input::Down:return 0x20;
    case Input::Left:return 1;case Input::Right:return 2;default:return 0;}
}
inline constexpr Word event(Input i) noexcept {
    switch(i){case Input::Confirm:return 0x2101;case Input::Back:return 0x2102;
    case Input::Help:return 0x2103;case Input::Zone:return 0x2104;default:return 0;}
}
// A single original event-loop session for native frontends. The memory
// backing the router, renderer, audio bank and observer stays stable for
// the entire lifetime. No direct-entry MenuSession or gameplay substitutes.
struct Session {
    std::vector<Word> ram=std::vector<Word>(0x400000);
    std::vector<std::uint8_t> bytes=std::vector<std::uint8_t>(0x800000);
    std::array<Word,256> object{};
    direct::State memory{object,ram};
    care::audio::retail::State audio{ram,{},true};
    native::Router router{memory};
    graphics::SpgLogicalFrameResult frame;
    care::audio::RetailPcmBank bank;
    care::audio::RetailPcmMixer mixer{bank};
    care::audio::NativeRuntimeAudio audio_bridge{mixer};
    bool audio_ready{},opened{},failed{};
    std::uint32_t blocked{},blocked_parent{};
    std::string error;
    std::uint64_t quanta{},handlers{},inputs{};
    struct Receiver {Word mode{},table{},lo{},hi{};bool operator==(const Receiver&)const=default;};
    struct Controls {
        std::array<Word,4> held{};unsigned count{};
        Word sent{};Receiver owner{};
    };
    std::array<Controls,2> controls{};
    Session()=default;
    Session(const Session&)=delete;
    Session& operator=(const Session&)=delete;
    bool fail(const char* why,std::uint32_t address=0,std::uint32_t parent=0){
        if(!failed){failed=true;error=why;blocked=address;blocked_parent=parent;}
        return false;
    }
    std::string diagnostic_report() const {
        std::ostringstream out;
        out<<"status="<<(failed?"failed":opened?"open":"not-open")<<"\nerror="<<error
           <<"\nmode=0x"<<std::hex<<unsigned(mode())<<"\nblocked_target=0x"<<blocked
           <<"\nblocked_parent=0x"<<blocked_parent<<"\nrouter_target=0x"<<router.blocked_target
           <<"\nrouter_parent=0x"<<router.blocked_parent<<std::dec
           <<"\nquanta="<<quanta<<"\nhandlers="<<handlers<<"\ninputs="<<inputs
           <<"\nnative_invocations="<<router.native_invocations
           <<"\nexternal_invocations="<<router.external_invocations
           <<"\naudio_ready="<<audio_ready<<"\n";
        return out.str();
    }
    void disable_audio() noexcept {audio_ready=false;router.audio_observer=nullptr;router.audio_observer_context=nullptr;}
    Word mode()const noexcept{return ram[0x21FE];}
    Receiver receiver(unsigned p)const noexcept {
        return {mode(),ram[0x22CD+p],ram[0x22C9+2*p],ram[0x22CA+2*p]};
    }
    bool shape_receiver(unsigned p)const noexcept {
        return p<2&&startup::shape_sorter_mode(mode())&&receiver(p).table==(p?0xBF5B:0xBF5D);
    }
    bool held_receiver(unsigned p)const noexcept {return shape_receiver(p)||(p<2&&startup::alphabet_mode(mode())&&receiver(p).table==(p?0xBF5F:0xBF61));}
    bool accepts(unsigned p,Word e)const noexcept {
        if(p>1||failed||!opened)return false;
        const auto rec=receiver(p);
        if((startup::alphabet_mode(mode())&&rec.table==(p?0xBF5F:0xBF61))||shape_receiver(p)||(startup::number_matching_mode(mode())&&rec.table==(p?0xB693:0xB695))||((startup::shape_sorter_mode(mode())||startup::number_matching_mode(mode())||startup::alphabet_mode(mode()))&&rec.table==(p?0xBF63:0xBF65)))return true;
        if(startup::rating_mode(mode())&&rec.table==(p?0xB57F:0xB581))
            return e==0x2101||e==0x2102||e==0x2104;
        if(mode()==0x13&&rec.table==(p?0xBF63:0xBF65))return true;
        if(mode()==0x13&&rec.table==(p?0xB97A:0xB97C))return e!=0x2101;
        if(p)return false;
        return startup::generic_menu_mode(mode())&&rec.table==0xB3A6;
    }
    bool drain(){
        if(failed)return false;
        for(unsigned i=0;i<512;++i){
            const auto step=startup::dispatch_event_0240CA(router,ram);
            if(audio_ready&&!audio_bridge.sync(ram))disable_audio();
            if(step.status==startup::StepStatus::Idle)return true;
            if(step.status!=startup::StepStatus::HandlerExecuted)
                return fail("Native event dispatch stopped",step.blocked_target,router.blocked_parent);
            ++handlers;
        }
        return fail("Native event drain budget exhausted",0x0240CA);
    }
    bool open(const std::filesystem::path& path,bool second=false,bool decode_audio=true){
        if(opened||failed)return false; // observer and span owners are single-session
        std::ifstream in(path,std::ios::binary|std::ios::ate);
        if(!in)return fail("Cannot open cartridge");
        const auto size=in.tellg();
        if(size!=0x600000&&size!=0x800000)return fail("Expected assembled 6 or 8 MiB cartridge");
        in.seekg(0);
        if(!in.read(reinterpret_cast<char*>(bytes.data()),size))return fail("Cartridge read failed");
        for(std::size_t i=0x8000;i<static_cast<std::size_t>(size)/2;++i)
            ram[i]=Word(bytes[2*i]|(unsigned(bytes[2*i+1])<<8));
        if(!startup::GameCompatibleSystemRom::install(ram))return fail("System ROM compatibility profile failed");
        router.audio_effects=&audio;router.native_startup_tables=true;
        router.game_compatible_sysrom=true;router.logical_video_waits=true;
        router.color_gravity=2;router.host_second_controller=second;
        audio_ready=decode_audio&&bank.load(std::span<const std::uint8_t>(bytes).first(static_cast<std::size_t>(size)));
        if(audio_ready)audio_bridge.attach(router);
        const auto result=boot::probe_02B9A5<true>(router,ram);
        if(!result.reached_event_loop)return fail("Native startup stopped",result.blocked_target,result.blocked_parent);
        opened=true;return drain()&&refresh();
    }
    bool post(unsigned p,Word e,Word bits=0){
        if(!router.post_menu_input(e,bits,p))return fail("Native input rejected",router.blocked_target,router.blocked_parent);
        ++inputs;return drain();
    }
    // Latest still-held direction wins. Release the old direction before
    // pressing a replacement. Never release into a different receiver.
    bool reconcile(unsigned p){
        auto& c=controls[p];const auto rec=receiver(p);
        if(c.owner!=rec){c.sent=0;c.owner=rec;}
        if(!held_receiver(p)){c.sent=0;return true;}
        const Word desired=c.count?c.held[c.count-1]:0;
        if(c.sent==desired)return true;
        if(c.sent){c.sent=0;if(!post(p,0x2107))return false;}
        if(receiver(p)!=rec)return true;
        if(desired){if(!post(p,0x2105,desired))return false;c.sent=desired;}
        return true;
    }
    bool key(Input key,bool down,unsigned p=0){
        if(p>1||!opened||failed)return false;
        const Word d=direction(key);
        if(!d){
            const Word e=event(key);if(!down||!e||!accepts(p,e))return true;
            // Release active movement before modal takeover. Held keys remain
            // tracked and can be re-applied when the original receiver returns.
            if(held_receiver(p)&&(e==0x2102||e==0x2104))for(unsigned i=0;i<2;++i){
                if(held_receiver(i)&&controls[i].sent){controls[i].sent=0;if(!post(i,0x2107))return false;}
            }
            return post(p,e);
        }
        auto& c=controls[p];
        unsigned found=0;while(found<c.count&&c.held[found]!=d)++found;
        if(down){
            if(found<c.count)return true; // host repeats never double-press
            if(c.count==c.held.size())return fail("Direction state overflow");
            c.held[c.count++]=d;
            if(held_receiver(p))return reconcile(p);
            // Menu and Color Champion use original discrete press/release.
            if(!accepts(p,0x2105))return true;
            const auto before=receiver(p);
            if(!post(p,0x2105,d))return false;
            return receiver(p)!=before||!accepts(p,0x2107)||post(p,0x2107);
        }
        if(found==c.count)return true;
        for(unsigned i=found+1;i<c.count;++i)c.held[i-1]=c.held[i];
        --c.count;
        return reconcile(p);
    }
    bool release_all(){
        for(unsigned p=0;p<2;++p){controls[p].count=0;if(!reconcile(p))return false;}
        return true;
    }
    bool advance(unsigned count){
        if(!opened||failed)return false;
        for(unsigned i=0;i<count;++i){
            if(!router.advance_opening_clock(quanta%4==0))return fail("Native clock stopped",router.blocked_target,router.blocked_parent);
            ++quanta;
            if(!drain()||!reconcile(0)||!reconcile(1))return false;
        }
        return true;
    }
    bool refresh(){
        for(unsigned i=0;i<0x8000;++i){bytes[2*i]=std::uint8_t(ram[i]);bytes[2*i+1]=std::uint8_t(ram[i]>>8);}
        const auto binding=graphics::retail::bind_frame(ram);
        if(!binding.ok())return fail("PPU binding failed",unsigned(binding.error));
        frame=graphics::retail::render_bound_frame(binding,bytes);
        if(!frame.ok())return fail("PPU scanline render failed",frame.failed_scanline);
        return true;
    }
    std::string title()const{
        std::ostringstream s;s<<"Care Bears - Original native runtime [mode 0x"<<std::hex<<unsigned(mode())<<std::dec;
        if(mode()==0x13)s<<" round "<<ram[0x34]<<'/'<<ram[0x33]<<(ram[0x35]?" waiting":" MOVE")<<" score "<<ram[0x43];
        if(startup::shape_sorter_mode(mode())){s<<" Shape Sorter remaining "<<unsigned(ram[0x2E]+ram[0x2F]+ram[0x30]);if(ram[0x21FD]&2)s<<" / "<<unsigned(ram[0x3C]+ram[0x3D]+ram[0x3E]);}
        if(startup::alphabet_mode(mode())){s<<" Alphabet Adventure score "<<ram[0x8a]<<" remaining "<<ram[0x88];if(ram[0x21FD]&2)s<<" / "<<ram[0x89];}
        if(startup::number_matching_mode(mode())){s<<" Number Matching remaining "<<ram[0x18];if(ram[0x21FD]&2)s<<" / "<<ram[0x19];}
        s<<']';if(failed)s<<" [stopped]";return s.str();
    }
};
inline constexpr unsigned width=320,height=240;
inline bool frame_bgrx(std::span<const Word> frame,std::span<std::uint32_t> out) noexcept {
    if(frame.size()<width*height||out.size()!=width*height)return false;
    for(unsigned i=0;i<width*height;++i){const auto c=graphics::decode_spg_palette_word(frame[i]);out[i]=c.transparent?0:graphics::rgb888_packed(c.rgb);}
    return true;
}
} // namespace care::runtime::host_native
