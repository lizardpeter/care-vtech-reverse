#pragma once
#include <care/audio/AudioImageLayout.hpp>
#include <care/audio/VoiceSfxBank.hpp>
#include <care/audio/ImaAdpcm.hpp>
#include <care/audio/SunplusInstrumentObject.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace care::audio {
// Original A239/A31B/A46E event and sample layout, decoded to native PCM.
// Envelope curves and physical voice stealing are provisional host mixing
// policies. No original instruction execution or external codec/synth.
inline constexpr unsigned PcmRate=48000;
inline constexpr std::uint64_t beat_sample(std::uint64_t ticks) noexcept {
    // 0x00A382 sets beat base 0x160; SPG beat input 281250/4 Hz.
    return ticks*PcmRate*0x160u*4u/281250u;
}
struct PcmSample {
    std::vector<std::int16_t> attack,loop;
    unsigned rate{},root{};
};
struct PcmNote {
    std::uint64_t start{},end{};
    unsigned instrument{},note{},pan{},volume{};
    bool drum{};
};
struct PcmTrack {std::vector<PcmNote> notes;std::uint64_t length{};};
class RetailPcmBank {
    std::span<const std::uint8_t> image_{};
    static constexpr unsigned table=0x80C19,programs=0x80BEB,zones=0x80BFA;
    std::optional<unsigned> word(std::size_t a) const noexcept {
        if(a>=image_.size()/2)return {};
        return unsigned(image_[2*a])|(unsigned(image_[2*a+1])<<8);
    }
    static void pcm8(std::span<const std::uint8_t> b,std::vector<std::int16_t>& out){
        for(auto v:b){if(v==0xFF)break;out.push_back(static_cast<std::int16_t>((int(v)-128)*256));}
    }
    static void pcm16(std::span<const std::uint8_t> b,std::vector<std::int16_t>& out){
        for(std::size_t i=0;i+1<b.size();i+=2){const unsigned v=b[i]|(unsigned(b[i+1])<<8);if(v==0xFFFF)break;out.push_back(static_cast<std::int16_t>(int(v)-32768));}
    }
public:
    std::array<PcmSample,47> instruments;
    std::array<PcmSample,298> voices;
    std::array<PcmTrack,27> tracks;
    std::optional<unsigned> resolve(unsigned i)const noexcept {
        for(unsigned n=0;n<47;++n){if(i>=47)return {};auto seg=word(table+2*i),off=word(table+2*i+1);if(!seg||!off)return {};if(*seg!=0xFFFF)return i;i=*off;}return {};
    }
    std::optional<unsigned> zone(unsigned program,unsigned note)const noexcept {
        if(program>=14||note>127)return {};
        auto begin=word(programs+program),end=word(programs+program+1);
        if(!begin||!end||*begin>=*end||*end>31)return {};
        for(unsigned i=*begin;i<*end;++i){const auto z=word(zones+i);if(!z)return {};if(note<=(*z&255)||i+1==*end)return resolve(i);}
        return {};
    }
    std::optional<std::vector<unsigned>> effect(unsigned id) const {
        std::vector<unsigned> out;
        if((id&0xC000)==0xC000){if((id&0x3FFF)>=voices.size())return {};return std::vector<unsigned>{id&0x3FFF};}
        if((id&0xE000)!=0x2000||(id&0x1FFF)>=397)return {};
        const auto off=word(0x80000+(id&0x1FFF));if(!off||*off<397)return {};
        for(unsigned i=0;i<64;++i){const auto w=word(0x80000+*off+i);if(!w)return {};if(*w==0xFFFF)return out.empty()?std::nullopt:std::optional{out};if((*w&0xC000)!=0xC000||(*w&0x3FFF)>=voices.size())return {};out.push_back(*w&0x3FFF);}
        return {};
    }
    bool load(std::span<const std::uint8_t> image){
        if(image.size()!=0x600000&&image.size()!=0x800000)return false;
        image_=image;
        const auto high=image.subspan(0x400000,0x200000);
        const auto pointers=parse_sequence_voice_pointer_table(image.first(0x400000));
        if(!pointers||!validate_retail_voice_sfx_bank(high,*pointers))return false;
        for(unsigned i=0;i<voices.size();++i){auto v=locate_voice_sfx_object(high,*pointers,static_cast<std::uint16_t>(i));if(!v)return false;voices[i]={decode_voice_ima(v->payload),{},v->header.sample_rate,60};}
        for(unsigned i=0;i<instruments.size();++i){
            auto r=resolve(i);if(!r)return false;if(*r!=i)continue;
            const auto seg=word(table+2*i),off=word(table+2*i+1);if(!seg||!off||*seg<0x20||*seg>0x2F)return false;
            const std::size_t pos=(std::size_t(*seg)*65536+*off)*2;
            if(pos>image.size()-40)return false;
            const auto b=image.subspan(pos);const bool tone=std::equal(b.begin(),b.begin()+12,"SP_ToneMaker");
            if(!tone&&!has_sunplus_instrument_signature(b))return false;
            const unsigned rate=instrument_read_le_u32(b,16),loop=instrument_read_le_u32(b,24),env=instrument_read_le_u32(b,28),flags=instrument_read_le_u32(b,32);
            if(rate<8000||rate>48000||loop<20||loop>env||env>b.size()/2)return false;
            auto& sample=instruments[i];sample={};sample.rate=rate;sample.root=(flags>>8)&127;
            const auto attack=b.subspan(40,loop*2-40);
            const auto tail=b.subspan(loop*2,(env-loop)*2);
            if(flags&0x40){
                // Original A46E skips the initial word and sets ADPCM;
                // the loop uses PCM16. Initial predictor follows existing
                // voice decoder; hardware-state comparison is pending.
                if(attack.size()<4)return false;
                auto a=attack.subspan(2);std::size_t n=0;while(n+1<a.size()&&(a[n]!=0xFF||a[n+1]!=0xFF))n+=2;
                sample.attack=decode_voice_ima(a.first(n));pcm16(tail,sample.loop);
            }else{pcm8(attack,sample.attack);pcm8(tail,sample.loop);}
            if(sample.attack.empty())return false;
            if(i>=31)sample.loop.clear();
        }
        // A239 schedules simultaneous notes until the 0x4xxx beat wait.
        // 0x28xx metadata is consumed without modifying the 0x160 base.
        // A31B uses channel 9's direct percussion index.
        for(unsigned i=0;i<tracks.size();++i){
            const auto data=sequence_bytes(high,*pointers,static_cast<std::uint16_t>(i));if(!data)return false;
            auto& track=tracks[i];track={};std::array<unsigned,16> program{};std::uint64_t tick=0;bool ended=false;
            auto at=[&](std::size_t p){return unsigned((*data)[p])|(unsigned((*data)[p+1])<<8);};
            for(std::size_t p=0;p+1<data->size();){
                const unsigned cmd=at(p);p+=2;
                if(cmd&0x8000){
                    if(p+4>data->size())return false;
                    const unsigned note=at(p),volume=at(p+2);p+=4;
                    const unsigned ch=cmd&15,key=note&127;
                    const bool drum=ch==9;auto ins=drum?resolve(31+key):zone(program[ch],key);if(!ins)return false;
                    const auto duration=(cmd&0x7FF0)>>4;
                    track.notes.push_back({beat_sample(tick),beat_sample(tick+std::max(1u,duration)),*ins,key,(note>>8)&127,((volume>>8)&127)*(volume&127)/127,drum});
                }else if((cmd&0xF000)==0){if((cmd>>8)>=16||(cmd&127)>=14)return false;program[cmd>>8]=cmd&127;}
                else if((cmd&0xF000)==0x4000)tick+=cmd&0x3FFF;
                else if(cmd==0x2000){ended=p==data->size();break;}
                else if((cmd&0xF800)!=0x2800)return false;
            }
            if(!ended||track.notes.empty()||!tick)return false;
            track.length=beat_sample(tick);
        }
        return true;
    }
};
class RetailPcmMixer {
    struct Voice {const PcmSample* sample{};double pos{},step{};std::uint64_t end{};float left{},right{};bool drum{};};
    const RetailPcmBank* bank_{};
    const PcmTrack* track_{};
    std::array<Voice,12> notes_{};
    // Direct Cxxx effects and grouped 2xxx announcements are separate
    // original dispatch paths (0258EA). One latest-wins lane per path is
    // a host policy, not a reconstruction of physical voice arbitration.
    struct EffectLane {std::vector<unsigned> samples;Voice voice{};unsigned index{};float gain{0.65f};};
    std::array<EffectLane,2> effect_lanes_{};
    std::uint64_t time_{};std::size_t cursor_{};
    bool paused_{},repeat_{};
    float music_gain_{1.0f};
    static float read(Voice& v){
        if(!v.sample)return 0;
        const auto& a=v.sample->attack;const auto& l=v.sample->loop;
        auto p=static_cast<std::size_t>(v.pos);float s=0;
        if(p<a.size())s=a[p];else if(!v.drum&&!l.empty()){s=l[(p-a.size())%l.size()];}else{v={};return 0;}
        v.pos+=v.step;return s;
    }
    void trigger(const PcmNote& n){
        auto* v=&notes_[0];for(auto& candidate:notes_){if(!candidate.sample){v=&candidate;break;}if(candidate.end<v->end)v=&candidate;}
        const auto& s=bank_->instruments[n.instrument];
        const double pitch=n.drum?1:std::exp2((double(n.note)-s.root)/12.0);
        const float gain=float(n.volume)/127*0.15f;
        *v={&s,0,pitch*s.rate/PcmRate,n.end,gain*std::min(1.0f,float(127-n.pan)/63),gain*std::min(1.0f,float(n.pan)/63),n.drum};
    }
public:
    explicit RetailPcmMixer(const RetailPcmBank& bank):bank_(&bank){}
    bool music(unsigned index,bool loop=true){if(index>=bank_->tracks.size())return false;track_=&bank_->tracks[index];time_=cursor_=0;notes_={};paused_=false;repeat_=loop;return true;}
    void stop_music(){track_=nullptr;notes_={};time_=cursor_=0;paused_=false;}
    void pause(bool p){paused_=p;}
    bool effect(unsigned id,unsigned volume=127){
        if(volume>127)return false;
        auto e=bank_->effect(id);if(!e)return false;
        auto& lane=effect_lanes_[(id&0xE000)==0x2000];
        lane={std::move(*e),{},0,0.65f*float(volume)/127};return true;
    }
    bool effect_active(bool grouped)const noexcept {
        const auto& lane=effect_lanes_[grouped];return lane.voice.sample||lane.index<lane.samples.size();
    }
    void stop_effect(){effect_lanes_={};}
    void stop_effect_lane(bool grouped){effect_lanes_[grouped]={};}
    void music_volume(unsigned volume) noexcept {music_gain_=float(std::min(volume,127u))/127.0f;}
    std::uint64_t music_position()const noexcept{return time_;}
    void render(std::span<std::int16_t> pcm){
        for(std::size_t i=0;i+1<pcm.size();i+=2){float left=0,right=0;
            if(track_&&!paused_){
                if(time_>=track_->length){if(repeat_){time_=cursor_=0;notes_={};}else stop_music();}
                if(track_){while(cursor_<track_->notes.size()&&track_->notes[cursor_].start<=time_)trigger(track_->notes[cursor_++]);
                    for(auto& v:notes_)if(v.sample){if(time_>=v.end&&!v.drum){v={};continue;}const float s=read(v);left+=s*v.left*music_gain_;right+=s*v.right*music_gain_;}++time_;}
            }
            for(auto& lane:effect_lanes_){
                if(!lane.voice.sample&&lane.index<lane.samples.size()){
                    const auto& s=bank_->voices[lane.samples[lane.index++]];
                    lane.voice={&s,0,double(s.rate)/PcmRate,0,lane.gain,lane.gain,true};
                }
                const float e=read(lane.voice);left+=e*lane.voice.left;right+=e*lane.voice.right;
            }
            pcm[i]=static_cast<std::int16_t>(std::clamp(left,-32768.0f,32767.0f));pcm[i+1]=static_cast<std::int16_t>(std::clamp(right,-32768.0f,32767.0f));
        }
    }
};
} // namespace care::audio
