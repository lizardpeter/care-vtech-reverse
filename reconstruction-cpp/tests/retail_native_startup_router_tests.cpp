#include <care/runtime/RetailNativeRouter.hpp>
#include <care/runtime/RetailEventStep.hpp>
#include <care/runtime/RetailObjectHeap.hpp>
#include <array>
#include <stdexcept>
#include <vector>
using namespace care::runtime;
using Word=delegate::Word;
#define CHECK(e) do {if(!(e))throw std::runtime_error(#e);}while(false)
int main(){
    std::vector<Word> ram(0x400000);
    std::array<Word,256> unrelated_object{};
    unrelated_object.fill(0xAABB);
    direct::State memory{unrelated_object,ram};
    native::Router router{memory};
    router.native_startup_tables=true;
    using Mask=startup::InterruptMask;
    CHECK(!router.interrupts.accepted);
    CHECK(router.invoke({0x025C9F,{}}));
    CHECK(router.interrupts.accepted==Mask::Off&&ram[0x220B]==0);
    const std::array<Word,1> both{0x11},off{0},invalid{0x12};
    CHECK(router.invoke_value({0x025C91,both})==0);
    CHECK(router.interrupts.irq_enabled()&&router.interrupts.fiq_enabled());
    CHECK(router.invoke_value({0x025C91,off})==0x11);
    CHECK(router.interrupts.accepted==Mask::Off);
    CHECK(router.invoke({0x025C91,both}));
    CHECK(router.invoke({0x025C58,{}})&&ram[0x220B]==0x10&&router.interrupts.accepted==Mask::Fiq);
    CHECK(router.invoke_value({0x025C45,{}})==0&&router.invoke_value({0x025C49,{}})==0x10);
    CHECK(router.invoke({0x025C4D,{}})&&router.interrupts.accepted==Mask::Both);
    CHECK(router.invoke({0x025C70,{}})&&router.interrupts.accepted==Mask::Irq);
    CHECK(router.invoke({0x025C65,{}})&&router.interrupts.accepted==Mask::Both);
    CHECK(router.invoke({0x025C7D,{}})&&router.interrupts.accepted==Mask::Off);
    CHECK(router.invoke({0x025C84,{}})&&router.interrupts.accepted==Mask::Both);
    CHECK(router.invoke_value({0x025C8E,{}})==0x11);
    ram[0x220B]=0x12;CHECK(router.invoke({0x025C33,{}})&&router.interrupts.accepted==Mask::Both);
    CHECK(router.invoke_value({0x025C91,invalid})==0x12&&router.interrupts.accepted==Mask::Off);
    CHECK(!router.invoke({0x025C91,{}})&&!router.invoke({0x025C33,both}));
    for(unsigned raw=0;raw<65536;++raw){
        startup::InterruptControl model{Mask::Both};
        model.apply_025C33(static_cast<Word>(raw));
        const auto expected=raw==0?Mask::Off:raw==1?Mask::Irq:raw==0x10?Mask::Fiq:Mask::Both;
        CHECK(model.accepted==expected);
    }
    CHECK(router.invoke({0x023D42,{}}));
    CHECK(router.invoke({0x020F26,{}}));
    constexpr Word main=0x1BA4,input=0x1A43;
    const std::array<Word,1> main_args{main},input_args{input};
    CHECK(router.invoke({0x01BD3D,main_args}));
    CHECK(router.invoke({0x01BD3D,input_args}));
    CHECK(unrelated_object[0]==0xAABB&&ram[main]==0&&ram[input]==0);
    CHECK(!router.invoke({0x01BD3D,{}}));
    // Identities start at 0 on the cartridge: the first reservation returns 1.
    CHECK(router.invoke_value({0x023CC1,{}}).value()==1);
    CHECK(router.invoke_value({0x023CC1,{}}).value()==2);
    const std::array<Word,1> words{10};
    CHECK(router.invoke_value({0x023DC4,words}).value()==1);
    CHECK(router.invoke_value({0x023DC4,words}).value()==2);
    CHECK(ram[0x1423]==1&&ram[0x142F]==2);
    CHECK(router.invoke_value({0x023FE6,{}}).value()==1);
    constexpr Word descriptor=0xBB62,slot=0xB100;
    ram[descriptor]=10;ram[descriptor+1]=1;
    ram[descriptor+4]=0x2003;ram[descriptor+5]=slot;
    ram[slot]=2;ram[slot+1]=0x4D59;
    ram[startup::RegistryCount]=2;
    for(unsigned i=0;i<2;++i){
        const auto p=startup::record_at(i);ram[p]=descriptor;
        ram[p+2]=static_cast<Word>(i+1);ram[p+4]=static_cast<Word>(i+1);
    }
    ram[0x21D2]=main;ram[0x21D1]=input;
    const std::array<Word,7> event{0x2003,0,0,10,20,30,40};
    CHECK(router.invoke({0x01C278,event}));
    CHECK(ram[main]==1);
    auto step=startup::select_event_0240CA(router,ram);
    CHECK(step.status==startup::StepStatus::HandlerReady&&step.handle==1);
    CHECK(step.handler_target==0x024D59&&step.payload==0x1425);
    CHECK(ram[0x1423]==0x8001&&ram[0x1D0A]==10&&ram[0x1D0D]==40);
    const std::array<Word,1> first{1},second{2};
    CHECK(router.invoke({0x023E69,first}));
    CHECK(ram[0x1423]==1);
    step=startup::select_event_0240CA(router,ram);
    CHECK(step.status==startup::StepStatus::HandlerReady&&step.handle==2);
    CHECK(step.payload==0x1431&&ram[0x142F]==0x8002);
    CHECK(router.invoke({0x023E69,second}));
    CHECK(router.invoke_value({0x0211FF,{}}).value()==0);
    CHECK(router.invoke({0x023EC3,first}));
    CHECK(ram[0x1423]==2);
    CHECK(router.invoke({0x023EC3,second}));
    CHECK(ram[0x1423]==0&&ram[0x1424]==0&&ram[0x1413]==0x8000);
    CHECK(router.external_invocations==0);
    router.native_startup_tables=false;
    CHECK(!router.invoke_value({0x023DC4,words}));
    CHECK(!router.invoke_value({0x0211FF,{}}));
}
