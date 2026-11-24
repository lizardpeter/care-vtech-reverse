#include <care/runtime/RetailEventStep.hpp>
#include <care/runtime/RetailNativeRouter.hpp>
#include <care/runtime/RetailObjectHeap.hpp>
#include <stdexcept>
#include <vector>
using namespace care::runtime;
using namespace care::runtime::startup;
#define CHECK(e) do{if(!(e))throw std::runtime_error(#e);}while(false)
int main(){
    // Isolated initialized-root fixture, not a claim of completed cold boot.
    std::vector<Word> r(0x10000);std::array<Word,256> scratch{};
    direct::State memory{scratch,r};native::Router router{memory};router.native_startup_tables=true;
    r[0x1413]=0x8000;RetailObjectHeap heap;CHECK(heap.bind_existing(r));
    const auto root=heap.allocate(10);CHECK(root);
    CHECK(reset_registry_020F26(r).ok);
    // Retail descriptor BB62, including all four actual handler slots.
    constexpr std::array<Word,24> desc{10,4,0xBB78,0xBB76,0x2003,0xBB74,0x102,0xBB72,1,0xBB70,0x100,0xBB6E,2,0x5005,2,0x4DE6,2,0x4DC9,2,0x4D59,2,0x4D54,2,0x4D27};
    std::copy(desc.begin(),desc.end(),r.begin()+0xBB62);
    r[RegistryCount]=1;r[RegistryBase]=0xBB62;r[RegistryBase+2]=0xCC02;r[RegistryBase+3]=0x3D;r[RegistryBase+4]=root->handle;
    r[0x2209]=0xCC02;r[0x220A]=0x3D;r[0x21D2]=0x1BA4;r[0x21D1]=0x1A43;
    CHECK(router.invoke({0x026D30,{}}));
    auto post=[&](Word event,Word a,Word b,Word c,Word d){
        const std::array<Word,7> frame{event,0xCC02,0x3D,a,b,c,d};
        CHECK(router.invoke({0x01C278,frame}));
    };
    post(0x102,0,0,0,0);auto s=dispatch_event_0240CA(router,r);
    CHECK(s.status==StepStatus::HandlerExecuted&&s.handler_target==0x024DC9);
    CHECK(!heap.locked_payload(root->handle)&&r[root->payload+2]==0&&r[root->payload+7]==0);
    CHECK(r[0x1F13]==0xCC02&&r[0x1F14]==0x3D&&r[0x1F16]==1);
    r[0x22F0]=r[0x22EB]=1;
    post(0x2003,4,0x0800,12,0);s=dispatch_event_0240CA(router,r);
    CHECK(s.status==StepStatus::HandlerExecuted&&s.handler_target==0x024D59);
    CHECK(r[root->payload+2]==1&&r[root->payload+3]==4&&r[root->payload+5]==1&&r[root->payload+6]==8&&r[root->payload+7]==1);
    CHECK(r[0x1F18]==0xCC02&&r[0x1F19]==0x3D&&r[0x1F1B]==3&&r[0x22F0]==0&&r[0x22EB]==0);
    CHECK(!heap.locked_payload(root->handle));
    post(1,7,0,0,0);s=dispatch_event_0240CA(router,r);
    CHECK(s.status==StepStatus::HandlerExecuted&&s.handler_target==0x024DE6&&!heap.locked_payload(root->handle));
    post(1,1,0,0,0);s=dispatch_event_0240CA(router,r);
    CHECK(s.status==StepStatus::Blocked&&s.blocked_target==0x024E10&&router.blocked_parent==0x024DE6);
    CHECK(heap.locked_payload(root->handle)==root->payload);
    post(0x102,0,0,0,0);CHECK(dispatch_event_0240CA(router,r).status==StepStatus::Blocked&&r[0x1BA4]==1);
    CHECK(router.external_invocations==0);
}
