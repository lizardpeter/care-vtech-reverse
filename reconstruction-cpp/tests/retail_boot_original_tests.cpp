#include <care/runtime/RetailBootProbe.hpp>
#include <care/runtime/RetailEventStep.hpp>
#include <care/runtime/RetailNativeRouter.hpp>
#include <care/runtime/RetailSystemRom.hpp>
#include <care/runtime/RetailVideoStartup.hpp>
#include <care/runtime/RetailRawRegistry.hpp>
#include <care/runtime/RetailRootStartup.hpp>
#include <care/runtime/RetailColorStartup.hpp>
#include <care/runtime/RetailColorMovement.hpp>
#include <care/runtime/RetailSceneChildStartup.hpp>
#include <care/runtime/RetailObjectHeap.hpp>
#include <care/runtime/RetailMenuSprites.hpp>
#include <array>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>
using namespace care::runtime;
using Word=delegate::Word;
#define CHECK(x) do{if(!(x))throw std::runtime_error(#x);}while(false)
int main(int argc,char** argv){
    CHECK(argc==2);
    std::ifstream in(argv[1],std::ios::binary|std::ios::ate);
    CHECK(in);const auto size=in.tellg();CHECK(size==0x600000||size==0x800000);
    std::vector<unsigned char> bytes(static_cast<std::size_t>(size));
    in.seekg(0);CHECK(in.read(reinterpret_cast<char*>(bytes.data()),size));
    std::vector<Word> ram(0x400000);
    for(std::size_t i=0x8000;i<bytes.size()/2;++i)ram[i]=static_cast<Word>(bytes[2*i]|(unsigned(bytes[2*i+1])<<8));
    // Original interrupt-control instructions lost in Ghidra's pseudocode.
    CHECK(ram[0x25C3D]==0xF143&&ram[0x25C3F]==0xF140);
    CHECK(ram[0x20F66]==0x92C5&&ram[0x20F67]==0x9440&&ram[0x20F6E]==0x984A&&ram[0x20F70]==0xD490&&ram[0x20F71]==0xF042&&ram[0x20F72]==0xBA83);
    CHECK(ram[0x25C41]==0xF141&&ram[0x25C43]==0xF142&&ram[0x25C9F]==0xF140);
    CHECK(startup::GameCompatibleSystemRom::install(ram));
    CHECK(startup::GameCompatibleSystemRom::compatible(ram));
    auto logical_ram=ram;
    std::array<Word,256> object{};
    direct::State memory{object,ram};care::audio::retail::State audio{ram,{},true};
    native::Router router{memory};router.audio_effects=&audio;router.native_startup_tables=true;router.game_compatible_sysrom=true;
    const auto result=boot::probe_02B9A5<true>(router,ram);
    // The root constructor is not optional: its far call was lost in Ghidra.
    CHECK(result.completed_calls>=10&&result.completed_nested_calls>=17);
    CHECK(router.native_invocations>=126&&router.external_invocations==0);
    CHECK(result.blocked_target==0x00D9C8);
    CHECK(result.blocked_parent==0x00C021&&!result.reached_event_loop);
    CHECK(router.interrupts.accepted==startup::InterruptMask::Both&&ram[0x220B]==0x11);
    CHECK(ram[0x001A]==0&&ram[0x0009]==0xFFFF&&ram[0x0008]==0);
    CHECK(ram[0x0013]==0&&ram[0x0014]==0x31&&ram[0x0015]==0&&ram[0x0016]==0x31);
    CHECK(ram[0x2900]==0&&ram[0x29FF]==0);
    CHECK(ram[0x2C00]==0&&ram[0x2C01]==0x0100&&ram[0x2C02]==0x0100&&ram[0x2C03]==0x000C);
    CHECK(ram[0x2EFF]==0x000C);
    CHECK(ram[0x0944]==0x1298&&ram[0x1298]==0x9A90);
    CHECK(ram[0x1109]==0x0F08&&ram[0x0F08]==0xFFFF);
    CHECK(ram[0x1108]==0x1118&&ram[0x1118]==0x9A90);
    CHECK(ram[0x2B00]==0x7FFF&&ram[0x2BFF]==0x7FFF);
    CHECK(ram[0x2814]==0x0E08&&ram[0x2815]==0x1008&&ram[0x281A]==0x1108&&ram[0x281B]==0x1308);
    CHECK(ram[0x2816]==0&&ram[0x2817]==0&&ram[0x2818]==0x0053&&ram[0x2819]==0x000E);
    CHECK((ram[0x3D20]&0x0006)==0&&ram[0x3D0B]==(ram[0x3D0C]&0xFFBF));
    CHECK(ram[0x2178]==1&&ram[0x2207]==0x31&&ram[0x2208]==0);
    CHECK(ram[0x80C77]==0x0BEB&&ram[0x80C78]==8&&ram[0x80C79]==0x0BFA&&ram[0x80C7A]==8);
    CHECK(ram[0x80C7B]==0x0C19&&ram[0x80C7C]==8&&ram[0x80C7D]==0x0C57&&ram[0x80C7E]==8);
    CHECK(ram[0x20B4]==0&&ram[0x20B5]==1&&ram[0x20C2]==0x001F);
    CHECK(ram[0x20C4]==0&&ram[0x20C5]==0&&ram[0x20C6]==0x3C47&&ram[0x20C7]==0x486C);
    CHECK(ram[0x20CE]==0&&ram[0x20D2]==0&&ram[0x20D3]==0x2D34);
    CHECK(ram[0x20E4]==0xFFFF&&ram[0x20E5]==0x0012&&ram[0x20E6]==0xFFFF&&ram[0x20E7]==0x0013);
    CHECK(ram[0x2123]==0x0022&&ram[0x2124]==0x6FB8&&ram[0x2131]==0x0022&&ram[0x2132]==0xDD7F);
    CHECK(ram[0x20B1]==0x000D&&ram[0x20B2]==0&&ram[0x20B3]==0);
    CHECK(ram[0x3E00]==0xCE12&&ram[0x3E01]==7&&ram[0x3E02]==0&&ram[0x3E03]==0x04B1);
    CHECK(ram[0x3D2F]==0);
    CHECK(ram[0x1D05]==17&&ram[0x1D11]==0xBB62&&ram[0x1D12]==0);
    CHECK(ram[0x1D13]==0x8801&&ram[0x1D14]==0x02ED);
    CHECK(ram[0x1D15]>0&&ram[0x1D15]<256&&startup::valid_registry(ram));
    CHECK(ram[0x1F0D]==0xAC11&&ram[0x1F0E]==0x02F1&&ram[0x1F0F]==17);
    // Identities are 1-based with bit (identity - 1) in the map, and 0x023CC1
    // starts at bit 0 (the cartridge's own code in the differential harness):
    // the 17 boot objects take identities 1..17.
    CHECK(ram[0x1412]==16&&ram[0x1A23]==0xFFFF&&ram[0x1A24]==0x8000);
    CHECK(ram[0xBB78]==2&&ram[0xBB79]==0x4D27&&ram[0x2131A]==0x9A92);
    CHECK(ram[0x2209]==0x8801&&ram[0x220A]==0x02ED);
    CHECK(ram[0x21FD]==4&&ram[0x2720]==0x8004&&ram[0x2721]==2&&ram[0x27B6]==0x8006);
    CHECK(ram[0x1423]==0x8001&&ram[0x142A]==8&&ram[0x142B]==8&&ram[0x142E]==0x8003);
    CHECK(ram[0x2199]==0x8003&&ram[0x219A]==0x7FF0&&ram[0x225E]==40);
    CHECK(ram[0x2233]==0x23&&ram[0x2234]==0x7FBF&&ram[0x2235]==0x23&&ram[0x2236]==0x7FBF);
    CHECK(ram[0x2820]==0x4000&&ram[0x2821]==0x4000&&ram[0x2822]==0x4000);
    CHECK(ram[0x2049]==1&&ram[0x204A]==0&&ram[0x2025]==16&&ram[0x2026]==32);
    CHECK(ram[0x0DF2]==512&&ram[0x0DF3]==256&&ram[0x0DF4]==352&&ram[0x0DF5]==272);
    CHECK(ram[0x0DF6]==0xFF70&&ram[0x0DF7]==143&&ram[0x0DF8]==0xFF98&&ram[0x0DF9]==103);
    CHECK(ram[0x0DFC]==16&&ram[0x0DFD]==16&&ram[0x0DFE]==16&&ram[0x0DFF]==16);
    CHECK(ram[0x22DB]==1&&ram[0x22DC]==1&&ram[0x22DD]==1&&ram[0x22DE]==1);
    CHECK(ram[0x0DD8]==319&&ram[0x0DD9]==239&&ram[0x0DDA]==160&&ram[0x0DDB]==129);
    CHECK(ram[0x0DDC]==160&&ram[0x0DDD]==129&&ram[0x22D4]==0);
    CHECK(ram[0x0DDE]==0&&ram[0x0DDF]==0&&ram[0x0DE0]==511&&ram[0x0DE1]==255);
    CHECK(ram[0x0DEE]==0&&ram[0x0DEF]==0&&ram[0x0DF0]==351&&ram[0x0DF1]==271);
    CHECK(ram[0x0E00]==16&&ram[0x0E01]==25&&ram[0x0E02]==303&&ram[0x0E03]==232);
    CHECK(ram[0x0E04]==0&&ram[0x0E05]==0&&ram[0x0E06]==414&&ram[0x0E07]==375);
    CHECK(ram[0x203F]==0x81A1&&ram[0x2040]==4&&ram[0x204F]==0x81A2&&ram[0x2050]==4);
    CHECK(ram[0x204B]==0xA790&&ram[0x204D]==5&&ram[0x2041]==0xA794&&ram[0x2043]==5);
    CHECK(ram[0x204C]==0xC3A3&&ram[0x204E]==4&&ram[0x2042]==0xC3A3&&ram[0x2044]==4);
    CHECK(ram[0x2020]==10&&ram[0x2030]==2&&ram[0x2812]==0x0C52);
    CHECK(ram[0x1D16]==0xBC6B&&ram[0x1D17]==0&&ram[0x1D18]==0xAC02&&ram[0x1D19]==0x02F1&&ram[0x1D1A]==2);
    CHECK(ram[0x1D06]==17&&ram[0x1F05]==16&&ram[0x1F06]==5);
    CHECK(ram[0x142F]==2&&ram[0x1431]==0xAC02&&ram[0x1432]==0x02F1&&ram[0x1433]==0);
    CHECK(ram[0x655]==7&&ram[0x656]==0xC19B&&ram[0x657]==0xAC02&&ram[0x658]==0x02F1);
    CHECK(ram[0x659]==0x2864&&ram[0x65A]==24&&ram[0x65B]==72);
    CHECK(ram[0x65C]==26&&ram[0x65D]==0&&ram[0x65E]==26&&ram[0x65F]==0);
    CHECK(ram[0x661]==7&&ram[0x662]==0xC838&&ram[0x663]==7&&ram[0x664]==0xC844);
    CHECK(ram[0x0D96]==160&&ram[0x0D97]==16&&ram[0x0D98]==151);
    CHECK(ram[0x0D9B]==7&&ram[0x0D9C]==0xCE0E&&ram[0x0C95]==1&&ram[0x0C9E]==1&&ram[0x0C9F]==2);
    CHECK((ram[0x22D5]&1)==1&&ram[0x22D3]==0);
    // Every child must have returned and unlocked; the root still waits.
    RetailObjectHeap heap;CHECK(heap.bind_existing(ram)&&heap.valid_chain());
    CHECK(heap.locked_payload(1)==0x1425);
    unsigned frame_entries=0;
    for(unsigned i=0;i<16;++i){
        const unsigned rec=0x48131+7*i,reg=startup::record_at(i+1),sprite=0x655+16*i;
        CHECK(ram[reg]==0xBC6B&&startup::key_at(ram,i+1)==0x02F1AC02u+i&&ram[reg+4]==i+2);
        CHECK(!heap.locked_payload(i+2));
        const auto payload=heap.lock(i+2);CHECK(payload);
        CHECK(ram[*payload]==0xAC02+i&&ram[*payload+1]==0x02F1&&ram[*payload+2]==i&&ram[*payload+3]==ram[rec+5]&&!ram[*payload+4]);
        CHECK(heap.unlock(i+2)!=RetailObjectHeap::ReleaseResult::Missing);
        const auto frame=menu_native::resolve_sprite_frame(ram,0x4B,ram[rec+5],ram[rec+6]);CHECK(frame);
        CHECK(ram[sprite+2]==0xAC02+i&&ram[sprite+3]==0x02F1&&ram[sprite+4]==0x2864);
        CHECK(ram[sprite+5]==ram[rec+3]&&ram[sprite+6]==ram[rec+4]&&ram[sprite+7]==ram[rec+5]&&ram[sprite+8]==ram[rec+6]);
        for(unsigned j=0;j<10;++j){
            const unsigned p=0x255+4*(10*i+j);CHECK(ram[0xC95+10*i+j]==i+1);
            if(j>=frame->count){CHECK(ram[p]==0);continue;}
            const unsigned src=frame->source+4*j;
            CHECK(ram[p]==ram[src]&&ram[p+1]==static_cast<Word>(ram[rec+3]+ram[src+1]-160)&&ram[p+2]==static_cast<Word>(129-ram[rec+4]-ram[src+2])&&ram[p+3]==ram[src+3]);
            ++frame_entries;
        }
    }
    CHECK(frame_entries==36&&ram[0xC95+160]==0&&ram[0x2085]==0);
    // Exercise the nonempty priority insertion with different priorities,
    // and verify the original strict edge tests and screen-space branch.
    auto synthetic=ram;
    std::fill_n(synthetic.begin()+0x255,0x400,Word{0});
    std::fill_n(synthetic.begin()+0x655,1600,Word{0});
    std::fill_n(synthetic.begin()+0xC95,256,Word{0});
    synthetic[0xD96]=synthetic[0xD97]=0;
    synthetic[0x7C19C]=100;
    CHECK(startup::allocate_sprite_00F062(synthetic,0x4B,1,1,24,72)==0);
    synthetic[0x659]|=0x2000;CHECK(startup::sprite_animation_00EF45(synthetic,0,26,0));
    CHECK(startup::transfer_sprite_00DE9C(synthetic,0));
    const std::array<Word,4> first{5,0xFF7A,56,0x1F00};
    CHECK(std::equal(first.begin(),first.end(),synthetic.begin()+0x255));
    synthetic[0x7C19C]=50;
    CHECK(startup::allocate_sprite_00F062(synthetic,0x4B,2,1,24,72)==1);
    CHECK(synthetic[0xC95]==2&&synthetic[0xC9E]==2&&synthetic[0xC9F]==1);
    CHECK(std::equal(first.begin(),first.end(),synthetic.begin()+0x27D));
    synthetic[0x7C19C]=100;
    CHECK(startup::allocate_sprite_00F062(synthetic,0x4B,3,1,24,72)==2);
    CHECK(synthetic[0xC95+20]==3&&synthetic[0xD96]==30);
    synthetic[0xE04]=26;CHECK(startup::transfer_sprite_00DE9C(synthetic,0));
    CHECK(!synthetic[0x27D]&&!(synthetic[0x659]&0x800));
    synthetic[0x659]|=0x1000;CHECK(startup::transfer_sprite_00DE9C(synthetic,0));
    CHECK(synthetic[0x27D]==5&&synthetic[0x27E]==26&&synthetic[0x27F]==static_cast<Word>(-73));
    synthetic[0xD96]=250;
    const auto before=synthetic;CHECK(!startup::allocate_sprite_00F062(synthetic,0x4B,4,1,24,72)&&synthetic==before);
    unsigned empty_pages=0,extended=0,initial_cameras=0;
    for(unsigned mode=0;mode<39;++mode){
        const auto address=menu_native::far(ram[0xADA7+2*mode],ram[0xADA8+2*mode]);CHECK(address);
        const auto header=menu_native::decode_resource_header(ram,*address);CHECK(header);
        const auto map=startup::scan_maps_00C1FD(ram,*header);CHECK(map);
        CHECK(map->count[0]==1&&map->count[1]<=1&&map->width>=header->width&&map->height>=header->height);
        empty_pages+=!map->count[1];extended+=map->width>header->width||map->height>header->height;
        CHECK(startup::camera_prefix_0141D4(ram,*header,*map));++initial_cameras;
        CHECK(ram[0x0DD8]==header->raw[2]+319&&ram[0x0DD9]==header->raw[3]+239);
        const auto entry=startup::scene_entry_00C3C6(ram,*header,*map);CHECK(entry);
        if(mode==0){CHECK(entry->first_record==0x48131&&entry->immediate_count==16&&entry->selected==0xFFFF&&entry->streamed_count==0);CHECK(ram[entry->first_record]==0xBC6B);}

    }
    CHECK(empty_pages==11&&extended==8&&initial_cameras==39);
    auto malformed=menu_native::decode_resource_header(ram,0x48000);CHECK(malformed);
    malformed->raw[0x27]=0xFFFF;
    const auto count_before=ram[0x2049],rows_before=ram[0x2025];
    CHECK(!startup::scan_maps_00C1FD(ram,*malformed));
    CHECK(ram[0x2049]==count_before&&ram[0x2025]==rows_before);
    // Populated valid saved records are explicitly unsupported; a corrupt
    // checksum takes the original cold-reset path instead.
    CHECK(!startup::cold_settings_0294D8(ram).ok);
    ram[0x27B6]^=1;CHECK(startup::cold_settings_0294D8(ram).ok);
    CHECK(ram[0x27B6]==0x8006);
    // The explicit logical clock admits the finite original startup waits.
    std::array<Word,256> logical_object{};
    direct::State logical_memory{logical_object,logical_ram};
    care::audio::retail::State logical_audio{logical_ram,{},true};
    native::Router logical{logical_memory};logical.audio_effects=&logical_audio;
    logical.native_startup_tables=true;logical.game_compatible_sysrom=true;logical.logical_video_waits=true;logical.color_gravity=2;
    const auto booted=boot::probe_02B9A5<true>(logical,logical_ram);
    auto& l=logical_ram;
    CHECK(booted.reached_event_loop&&booted.completed_calls==11&&booted.blocked_target==0x0240CA);
    CHECK(logical.native_invocations==138&&!logical.external_invocations&&!logical.blocked_target);
    CHECK(l[0x1D05]==18&&startup::valid_registry(l)&&l[0x1408]==1);
    CHECK(l[0x1D11]==0xB99C&&startup::key_at(l,0)==0x02E67012&&l[0x1D15]==19);
    RetailObjectHeap live;CHECK(live.bind_existing(l)&&live.valid_chain());
    for(unsigned i=1;i<=19;++i)CHECK(!live.locked_payload(i));
    const auto root=live.lock(1);CHECK(root&&l[*root]==1&&l[*root+1]==18);
    const auto list=live.lock(18);CHECK(list&&l[*list]==0x7012&&l[*list+1]==0x02E6);
    CHECK(live.unlock(18)!=RetailObjectHeap::ReleaseResult::Missing);
    CHECK(live.unlock(1)!=RetailObjectHeap::ReleaseResult::Missing);
    CHECK(std::equal(l.begin()+0x5A794,l.begin()+0x5A994,l.begin()+0xE08));
    CHECK(std::equal(l.begin()+0x4C3A3,l.begin()+0x4C5A3,l.begin()+0x1108));
    CHECK(l[0x2813]==10&&l[0x2819]==2&&l[0x2B00]==0x7FFF&&l[0x2BFF]==0x7FFF);
    CHECK(l[0x1BA4]==1&&l[0x1BA7]==0x100);
    const auto entered=startup::dispatch_event_0240CA(logical,l);
    CHECK(entered.status==startup::StepStatus::HandlerExecuted&&entered.handler_target==0x025005);
    CHECK(l[0x1408]==11&&!live.locked_payload(1)&&l[0x1BA4]==1&&l[0x1BA7]==0x201A);
    CHECK(std::equal(l.begin()+0x255,l.begin()+0x655,l.begin()+0x2C00));
    for(unsigned i=0;i<256;++i){
        const Word c=l[0x4802C+i];Word expected=c&0x8000;
        for(unsigned shift:{0u,5u,10u}){const unsigned channel=(c>>shift)&31u;expected|=static_cast<Word>((channel+(channel!=31))<<shift);}
        CHECK(l[0x2B00+i]==expected);
    }
    // Dispatch the actual 201A broadcast to all 16 animation children and
    // the intro object, without injecting a replacement animation timeline.
    for(unsigned i=0;i<17;++i){
        const auto step=startup::dispatch_event_0240CA(logical,l);
        if(step.status!=startup::StepStatus::HandlerExecuted)std::cerr<<"broadcast "<<i<<" blocked "<<std::hex<<step.blocked_target<<" parent "<<logical.blocked_parent<<"\n";
        CHECK(step.status==startup::StepStatus::HandlerExecuted);
        CHECK(step.handler_target==(i==0?0x028A45u:0x02974Du));
    }
    CHECK(l[0x1F12]==17&&l[0x22CD]==0xB581);
    CHECK(l[0x1F13+5]==0xAC02&&l[0x1F14+5]==0x02F1&&l[0x1F16+5]==1&&l[0x1F17+5]==26);
    CHECK(l[0x1F13]==0x7012&&l[0x1F14]==0x02E6&&l[0x1F16]==1000&&l[0x1F17]==0xFFFF);
    unsigned executed=18;
    auto drain=[&](){
        for(unsigned j=0;j<512;++j){
            auto step=startup::dispatch_event_0240CA(logical,l);
            if(step.status!=startup::StepStatus::HandlerExecuted){
                if(step.status!=startup::StepStatus::Idle)std::cerr<<"drain blocked "<<std::hex<<step.blocked_target<<" handler "<<step.handler_target<<" parent "<<logical.blocked_parent<<" event "<<l[0x22C2]<<" arg "<<l[0x22C5]<<std::dec<<"\n";return step;
            }
            ++executed;
        }
        throw std::runtime_error("drain limit");
    };
    CHECK(drain().status==startup::StepStatus::Idle);
    // First video quantum fires all animation timers. Static animations
    // stop and looping ones retain their next frame and own scheduler slot.
    CHECK(logical.advance_opening_clock(true));
    CHECK(drain().status==startup::StepStatus::Idle);
    CHECK(l[0x65F]==1&&l[0x65D]==0&&l[0x659]==0x2864);
    CHECK(l[0x655+16+9]==0xFFFF&&l[0x655+16+10]==0xFFFF&&l[0x655+16+11]==0xFFFF);
    CHECK(std::equal(l.begin()+0x255,l.begin()+0x655,l.begin()+0x2C00));
    for(unsigned i=1;i<8;++i){CHECK(logical.advance_opening_clock(true));CHECK(drain().status==startup::StepStatus::Idle);}
    CHECK(l[0x655+16*3+8]==1&&l[0x65D]==0);
    CHECK(logical.advance_opening_clock(true));CHECK(drain().status==startup::StepStatus::Idle);
    CHECK(l[0x65D]==1&&l[0x65F]==2);
    for(unsigned i=9;i<999;++i){
        CHECK(logical.advance_opening_clock(i%4==0));CHECK(drain().status==startup::StepStatus::Idle);
    }
    CHECK(logical.advance_opening_clock(false));
    const auto frontier=drain();
    CHECK(frontier.status==startup::StepStatus::Idle);
    CHECK(l[0x1D05]==1&&l[0xD96]==0&&l[0xD97]==0&&l[0x1D11]==0xBB62&&live.valid_chain());
    CHECK(l[0x1A23]==0x8000&&l[0x1A24]==0&&l[0x22D4]==0xF0); // identity 1 (bit 0)
    CHECK(l[0x2B00]==0x7FFF&&l[0x2BFF]==0x7FFF);
    CHECK(std::all_of(l.begin()+0x255,l.begin()+0x651,[](Word w){return w==0;}));
    CHECK(!live.locked_payload(1));
    const auto root_after=live.lock(1);CHECK(root_after&&l[*root_after+3]==29&&l[*root_after+4]==1&&l[*root_after]==0&&l[*root_after+2]==0);
    CHECK(live.unlock(1)!=RetailObjectHeap::ReleaseResult::Missing);
    CHECK(logical.advance_opening_clock(false));
    const auto next_mode=drain();CHECK(next_mode.status==startup::StepStatus::Idle&&!logical.blocked_target);
    CHECK(l[0x21FE]==0x1D&&l[0x1D05]==25&&startup::valid_registry(l)&&live.valid_chain());
    CHECK(l[0xD96]==230&&l[0xD97]==23&&l[0x1D11]==0xB4D4);
    CHECK(l[0x2199]==0x8003&&l[0x219A]==0x7FF0);
    CHECK(std::equal(l.begin()+0x255,l.begin()+0x655,l.begin()+0x2C00));
    for(unsigned i=0;i<256;++i){const Word c=l[0x4B426+i];Word expected=c&0x8000;
        for(unsigned shift:{0u,5u,10u}){const unsigned channel=(c>>shift)&31u;expected|=static_cast<Word>((channel+(channel!=31))<<shift);}
        if(i!=0x91&&i!=0x92)CHECK(l[0x2B00+i]==expected);}
    const Word mh=l[0x1D15];
    auto selection=[&](){const auto ptr=live.lock(mh);CHECK(ptr);const Word n=l[*ptr+4];CHECK(live.unlock(mh)!=RetailObjectHeap::ReleaseResult::Missing);return n;};
    CHECK(selection()==0&&l[0x22CD]==0xB3A6&&l[0x22CF]==240);
    CHECK(l[0x2B91]==0x7FEC&&l[0x2B92]==0x7E00);
    CHECK(l[0x65A+16*21]==56&&l[0x65B+16*21]==92&&l[0x65A+16*22]==264&&l[0x65B+16*22]==92);
    CHECK(!logical.post_menu_input(0x2105,0x80));
    CHECK(logical.post_menu_input(0x2105,0x20));CHECK(drain().status==startup::StepStatus::Idle);
    CHECK(selection()==1&&l[0x65A+16*21]==84&&l[0x65B+16*21]==128&&l[0x65A+16*22]==236&&l[0x65B+16*22]==128);
    CHECK(l[0x2BB1]==0x7FEC&&l[0x2BB2]==0x7E00);
    CHECK(logical.post_menu_input(0x2105,0x20));CHECK(drain().status==startup::StepStatus::Idle);CHECK(selection()==1);
    CHECK(logical.post_menu_input(0x2107));CHECK(drain().status==startup::StepStatus::Idle);
    CHECK(logical.post_menu_input(0x2105,0x20));CHECK(drain().status==startup::StepStatus::Idle);CHECK(selection()==2);
    CHECK(logical.post_menu_input(0x2107));CHECK(drain().status==startup::StepStatus::Idle);
    CHECK(logical.post_menu_input(0x2105,0x20));CHECK(drain().status==startup::StepStatus::Idle);CHECK(selection()==2);
    CHECK(logical.post_menu_input(0x2107));CHECK(drain().status==startup::StepStatus::Idle);
    CHECK(logical.post_menu_input(0x2105,0x10));CHECK(drain().status==startup::StepStatus::Idle);CHECK(selection()==1);
    CHECK(logical.post_menu_input(0x2103));CHECK(drain().status==startup::StepStatus::Idle);
    CHECK(logical.post_menu_input(0x2101));CHECK(drain().status==startup::StepStatus::Idle);
    const auto rp=live.lock(1);CHECK(rp&&l[*rp+3]==0x1A&&l[*rp+2]==1&&l[*rp+5]==4&&l[*rp+6]==4);CHECK(live.unlock(1)!=RetailObjectHeap::ReleaseResult::Missing);
    CHECK(l[0x22CD]==0&&(l[0x21FF]&0xC)==4);
    CHECK(!logical.post_menu_input(0x2101));
    auto advance=[&](unsigned n){for(unsigned i=0;i<n;++i){CHECK(logical.advance_opening_clock(i%4==0));CHECK(drain().status==startup::StepStatus::Idle);}};
    advance(99);CHECK(l[0x21FE]==0x1D);
    advance(1);CHECK(l[0x1D05]==1&&l[0xD96]==0&&l[0xD97]==0&&l[0x2199]==0xFFFF&&live.valid_chain());
    advance(1);CHECK(l[0x21FE]==0x1A&&l[0x1D05]==17&&l[0xD96]==150&&l[0xD97]==15&&l[0x2199]==0x8006);
    CHECK(l[0x22CD]==0xB3A6&&live.valid_chain());
    CHECK(logical.post_menu_input(0x2101));CHECK(drain().status==startup::StepStatus::Idle);
    const Word expected_mode=(l[0x3D0B]&0x20)?0x1C:0x1B;
    const auto zone_root=live.lock(1);CHECK(zone_root&&l[*zone_root+3]==expected_mode);CHECK(live.unlock(1)!=RetailObjectHeap::ReleaseResult::Missing);
    advance(101);CHECK(l[0x21FE]==expected_mode&&l[0x22CD]==0xB3A6&&live.valid_chain());
    if(expected_mode==0x1C){CHECK(logical.post_menu_input(0x2101));CHECK(drain().status==startup::StepStatus::Idle);advance(101);}
    CHECK(l[0x21FE]==0x1B&&l[0x1D05]==25&&l[0xD97]==23&&live.valid_chain());
    CHECK(logical.post_menu_input(0x2105,2));CHECK(drain().status==startup::StepStatus::Idle);
    CHECK(logical.post_menu_input(0x2107));CHECK(drain().status==startup::StepStatus::Idle);
    CHECK(logical.post_menu_input(0x2105,2));CHECK(drain().status==startup::StepStatus::Idle);
    CHECK(logical.post_menu_input(0x2107));CHECK(drain().status==startup::StepStatus::Idle);
    CHECK(logical.post_menu_input(0x2105,2));CHECK(drain().status==startup::StepStatus::Idle);
    CHECK(logical.post_menu_input(0x2101));CHECK(drain().status==startup::StepStatus::Idle);
    const auto activity_root=live.lock(1);CHECK(activity_root&&l[*activity_root+3]==0x13);CHECK(live.unlock(1)!=RetailObjectHeap::ReleaseResult::Missing);

    advance(100);
    CHECK(logical.advance_opening_clock(true));
    const auto color_step=drain();
    CHECK(color_step.status==startup::StepStatus::Idle&&l[0x21FE]==0x13&&l[0x1D05]==9&&live.valid_chain());
    CHECK(l[0x33]==6&&l[0x34]==0&&l[0x35]==1&&l[0x43]==0&&l[0x44]==0);
    CHECK(l[0x140A]==1&&l[0x140B]==1&&l[0x22CD]==0xB97C&&l[0xD97]==6&&l[0xD96]==42);
    const auto game=startup::find_registry_key_02103D(l,l[0xD],l[0xE]);CHECK(game.ok&&game.value!=0xFFFF);
    const Word game_handle=l[startup::record_at(game.value)+4];
    auto inspect_game=[&](unsigned reveals){const auto g=live.lock(game_handle);CHECK(g&&l[*g+13]==reveals&&l[*g+14]==1);CHECK(live.unlock(game_handle)!=RetailObjectHeap::ReleaseResult::Missing);};
    inspect_game(0);
    std::array<unsigned,4> counts{};
    CHECK(l[8]<4);for(unsigned i=0;i<12;++i){CHECK(l[0x1B+i]<4);++counts[l[0x1B+i]];}
    CHECK((counts==std::array<unsigned,4>{3,3,3,3}));
    // Verify every reveal against the original periodic scheduler, board
    // coordinates and palette. These quanta are logical, not real time.
    for(unsigned i=1;i<=16;++i){
        advance(35);inspect_game(i);CHECK(l[0xDEB]==i*9&&l[0x2817]==l[0xDEB]-l[0xDE7]);
        CHECK(l[0x35]==1&&l[0x34]==0&&live.valid_chain());
        for(unsigned c=0;c<12;++c){const auto p=0x2B00+menu_native::color_palette_index(c);const auto& palette=menu_native::ColorTriplets[l[0x1B+c]];CHECK(std::equal(palette.begin(),palette.end(),l.begin()+p));}
    }
    CHECK(l[0x2199]>=0x8013&&l[0x2199]<=0x801A&&l[0x2199]!=0x8017&&l[0x219A]==0x3F);
    const auto g=live.lock(game_handle);CHECK(g&&l[*g+4]==0xFFFF&&l[*g+2]<50&&l[*g+15]==l[0x2199]);CHECK(live.unlock(game_handle)!=RetailObjectHeap::ReleaseResult::Missing);
    CHECK(!logical.blocked_target);
    const auto timer_game=live.lock(game_handle);CHECK(timer_game);const Word waitslot=l[*timer_game+2];CHECK(waitslot<50);CHECK(live.unlock(game_handle)!=RetailObjectHeap::ReleaseResult::Missing);
    const unsigned activation_wait=l[0x1F13+5u*waitslot+3];CHECK(activation_wait>=1250&&activation_wait<=2125);
    advance(activation_wait-1);CHECK(l[0x35]==1&&l[0x34]==0);
    CHECK(logical.advance_opening_clock(true));const auto activation=drain();
    CHECK(activation.status==startup::StepStatus::Idle&&!logical.blocked_target);
    CHECK(l[0x35]==0&&l[0x34]==1&&l[0x2232]&0x400);
    const auto target_id=startup::find_registry_key_02103D(l,l[9],l[0xA]);CHECK(target_id.ok&&target_id.value!=0xFFFF);
    const auto target_obj=live.lock(l[startup::record_at(target_id.value)+4]);CHECK(target_obj&&l[*target_obj]==l[8]);
    CHECK(live.unlock(l[startup::record_at(target_id.value)+4])!=RetailObjectHeap::ReleaseResult::Missing);
    const auto player_id=startup::find_registry_key_02103D(l,l[0xF],l[0x10]);CHECK(player_id.ok&&player_id.value!=0xFFFF);
    const Word ph=l[startup::record_at(player_id.value)+4];
    auto player_state=[&](){const auto ptr=live.lock(ph);CHECK(ptr);std::array<Word,26> o{};std::copy_n(l.begin()+*ptr,26,o.begin());CHECK(live.unlock(ph)!=RetailObjectHeap::ReleaseResult::Missing);return o;};
    const auto before_jump=player_state();CHECK(before_jump[5]==0xFFFF);

    // Up enters the bottom row via the original wrap; down enters row zero.
    const Word direction=l[0x27]==0xF?0x10:0x20;
    CHECK(logical.post_menu_input(0x2105,direction));CHECK(drain().status==startup::StepStatus::Idle);
    const auto jumping=player_state();CHECK(jumping[0]==0x1D&&jumping[5]<3&&jumping[15]==0x100);
    CHECK(l[0x27+4*jumping[5]+jumping[6]]==0xF);
    advance(320);const auto landed=player_state();CHECK(landed[0]==0x17&&landed[15]==0x101);
    const unsigned sprite=0x655+16u*landed[11];CHECK(l[sprite+5]==jumping[21]&&l[sprite+6]==jumping[22]);
    CHECK(logical.post_menu_input(0x2107));CHECK(drain().status==startup::StepStatus::Idle);
    // Continue until round one locks and the original scoring event fires.
    advance(1030);CHECK(l[0x35]==0);advance(450);CHECK(l[0x35]==1);
    const auto before_score=player_state();const bool correct=before_score[5]<3&&l[0x1B+4*before_score[5]+before_score[6]]==l[8];
    CHECK(correct);advance(300);CHECK(l[0x43]==1);
    const auto after_score=player_state();CHECK(after_score[0]==(correct?0x1C:0x19)||(!correct&&after_score[0]==0x1B));
    // Advance through the hide/reveal cycle and next target selection.
    const Word old_target=l[8];
    for(unsigned i=0;i<4000&&l[0x34]<2;++i){CHECK(logical.advance_opening_clock(i%4==0));CHECK(drain().status==startup::StepStatus::Idle);}
    CHECK(l[0x34]==2&&l[0x35]==0&&l[8]!=old_target&&l[0x43]==unsigned(correct)&&live.valid_chain());
    // Round two deliberately leaves player zero off-board; the original
    // timer must not credit that player. Continue all six normal rounds.
    unsigned current_round=2;Word last_target=l[8];
    for(unsigned i=0;i<40000;++i){
        const auto rp=live.lock(1);CHECK(rp);const Word next_mode=l[*rp+3],pending=l[*rp+2];CHECK(live.unlock(1)!=RetailObjectHeap::ReleaseResult::Missing);
        if(pending==1&&next_mode==0x22){CHECK(l[0x34]==6&&l[0x43]==1);break;}
        CHECK(logical.advance_opening_clock(i%4==0));CHECK(drain().status==startup::StepStatus::Idle);
        if(l[0x34]>current_round){CHECK(l[0x34]==current_round+1&&l[8]!=last_target);current_round=l[0x34];last_target=l[8];}
        CHECK(l[0x43]==1);
    }
    const auto feedback=live.lock(1);CHECK(feedback&&l[*feedback+2]==1&&l[*feedback+3]==0x22&&l[*feedback+5]==4&&l[*feedback+6]==8);CHECK(live.unlock(1)!=RetailObjectHeap::ReleaseResult::Missing);
    CHECK(current_round==6&&l[0x34]==6&&l[0x43]==1&&l[0x35]==1&&live.valid_chain());
    // The feedback transition must destroy all color owners and release the
    // top-level spawn list before reaching the still-unimplemented scene.
    for(unsigned i=0;i<1500&&l[0x1D05]!=1;++i){CHECK(logical.advance_opening_clock(i%4==0));CHECK(drain().status==startup::StepStatus::Idle);}
    CHECK(l[0x1D05]==1&&l[0xD96]==0&&l[0xD97]==0&&live.valid_chain());
    CHECK(l[0x21FA]==0x13);
    // The rating scene follows the original root timer, streamed table,
    // single-player conditional destruction and B99C 7000-unit timer.
    advance(1);
    CHECK(l[0x21FE]==0x22&&l[0x1D05]==11&&l[0xD97]==9&&l[0xD96]==90&&l[0x2085]&&live.valid_chain());
    CHECK(l[0x2199]==0x800E&&l[0x22CD]==0xB581);
    const auto table=live.lock(l[0x2085]);CHECK(table&&l[*table]==5&&l[*table+1]==0xBCE8&&l[*table+2]==4);
    for(unsigned i=0;i<5;++i)CHECK(l[*table+3+3*i]==2&&!l[*table+4+3*i]&&!l[*table+5+3*i]);
    CHECK(live.unlock(l[0x2085])!=RetailObjectHeap::ReleaseResult::Missing);
    CHECK(l[0x2086]==0&&l[0x2087]==4);
    advance(1749);CHECK(l[0x21FE]==0x22);
    advance(1);CHECK(l[0x1D05]==1&&!l[0x2085]&&!l[0xD97]&&live.valid_chain());
    advance(1);CHECK(l[0x21FE]==0x1E&&l[0x22CD]==0xB3A6&&live.valid_chain());
    CHECK(l[0xD97]==14&&l[0x1D05]==16&&l[0x21FA]==0x13);
    CHECK(logical.post_menu_input(0x2101));CHECK(drain().status==startup::StepStatus::Idle);
    advance(101);CHECK(l[0x21FE]==0x13&&l[0x34]==0&&l[0x43]==0&&l[0x44]==0&&live.valid_chain());
    // Complete the replay with no player input, then use the original
    // rating confirm event and select the return-to-selector choice.
    auto until_mode=[&](Word mode,unsigned budget){
        for(unsigned i=0;i<budget&&l[0x21FE]!=mode;++i){CHECK(logical.advance_opening_clock(i%4==0));CHECK(drain().status==startup::StepStatus::Idle);}
        CHECK(l[0x21FE]==mode&&live.valid_chain()&&!logical.blocked_target);
    };
    until_mode(0x22,50000);CHECK(l[0x34]==6&&l[0x43]==0);
    CHECK(logical.post_menu_input(0x2101));CHECK(drain().status==startup::StepStatus::Idle);
    until_mode(0x1E,5);
    CHECK(logical.post_menu_input(0x2105,0x20));CHECK(drain().status==startup::StepStatus::Idle);
    CHECK(logical.post_menu_input(0x2107));CHECK(drain().status==startup::StepStatus::Idle);
    CHECK(logical.post_menu_input(0x2101));CHECK(drain().status==startup::StepStatus::Idle);
    until_mode(0x1B,102);CHECK(l[0x21FA]==0x13&&l[0x22CD]==0xB3A6);
    CHECK(logical.post_menu_input(0x2102));CHECK(drain().status==startup::StepStatus::Idle);
    until_mode(0x1D,5);
    CHECK(logical.post_menu_input(0x2101));CHECK(drain().status==startup::StepStatus::Idle);
    until_mode(0x1A,102);
    CHECK(logical.post_menu_input(0x2105,0x20));CHECK(drain().status==startup::StepStatus::Idle);
    CHECK(logical.post_menu_input(0x2107));CHECK(drain().status==startup::StepStatus::Idle);
    CHECK(logical.post_menu_input(0x2101));CHECK(drain().status==startup::StepStatus::Idle);
    advance(101);if(l[0x21FE]==0x1C){CHECK(logical.post_menu_input(0x2101));CHECK(drain().status==startup::StepStatus::Idle);advance(101);}
    CHECK(l[0x21FE]==0x1B&&(l[0x21FD]&1)&&live.valid_chain());
    for(unsigned i=0;i<3;++i){CHECK(logical.post_menu_input(0x2105,2));CHECK(drain().status==startup::StepStatus::Idle);CHECK(logical.post_menu_input(0x2107));CHECK(drain().status==startup::StepStatus::Idle);}
    CHECK(logical.post_menu_input(0x2101));CHECK(drain().status==startup::StepStatus::Idle);
    until_mode(0x13,102);CHECK(l[0x33]==10&&l[0x34]==0&&l[0x43]==0&&l[0x44]==0);
    for(unsigned i=0;i<4000&&l[0x34]==0;++i){CHECK(logical.advance_opening_clock(i%4==0));CHECK(drain().status==startup::StepStatus::Idle);}
    CHECK(l[0x34]==1&&l[0x35]==0&&l[8]<6);
    std::array<unsigned,6> hard_counts{};for(unsigned i=0;i<12;++i){CHECK(l[0x1B+i]<6);++hard_counts[l[0x1B+i]];}
    CHECK((hard_counts==std::array<unsigned,6>{2,2,2,2,2,2}));
    until_mode(0x22,100000);CHECK(l[0x34]==10&&l[0x43]==0&&live.valid_chain());
    CHECK(logical.external_invocations==0);
    std::cout<<"Opening-to-Color-Champion: "<<executed<<" completed handlers, "<<logical.native_invocations<<" native calls, "<<l[0x1408]<<" logical video counts, frontier 0x"<<std::hex<<logical.blocked_target<<std::dec<<"\n";
    std::cout<<"Original interrupt opcodes verified; native startup calls "<<router.native_invocations
             <<", external calls "<<router.external_invocations<<", constructor frontier 0x"<<std::hex<<result.blocked_target
             <<", registry entries "<<std::dec<<ram[0x1D05]<<"\n";
}
