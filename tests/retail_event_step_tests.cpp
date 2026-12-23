#include <care/runtime/RetailEventStep.hpp>
#include <care/runtime/RetailObjectHeap.hpp>
#include <stdexcept>
#include <vector>
using namespace care::runtime;
using namespace care::runtime::startup;
#define CHECK(e) do {if(!(e))throw std::runtime_error(#e);}while(false)
struct Linked {
    std::span<Word> r;
    std::vector<std::uint32_t> seen;
    std::uint32_t fail{};
    explicit Linked(std::span<Word> ram):r(ram){}
    bool invoke(delegate::Invocation c) noexcept {seen.push_back(c.target_word);return c.target_word!=fail;}
    std::optional<std::uint32_t> invoke_value(delegate::Invocation c) noexcept {
        if(!invoke(c))return std::nullopt;
        CoreResult result{};
        switch(c.target_word){
        case 0x0211FF:result=next_event_0211FF(r);break;
        case 0x01C1FE:result=dequeue_01C1FE(r,c.args[0],c.args[1]);break;
        case 0x02111E:result=first_event_02111E(r,c.args[0]);break;
        case 0x0212AC:return r[record_at(r[0x1D06])+4];
        case 0x023E46:{RetailObjectHeap heap;if(!heap.bind_existing(r))return std::nullopt;
            return heap.lock(c.args[0]).value_or(0);}
        default:return std::nullopt;
        }
        if(!result.ok)return std::nullopt;
        return result.value;
    }
};
int main(){
    std::vector<Word> r(0x10000);
    r[0x1413]=0x8000;
    RetailObjectHeap heap;CHECK(heap.bind_existing(r));
    auto a=heap.allocate(10),b=heap.allocate(10);CHECK(a&&b);
    CHECK(reset_registry_020F26(r).ok);
    constexpr Word descriptor=0xBB62,slot=0xB100,main=0x1BA4,input=0x1A43;
    r[descriptor]=10;r[descriptor+1]=1;r[descriptor+4]=0x2003;r[descriptor+5]=slot;
    r[slot]=2;r[slot+1]=0x4D59;r[RegistryCount]=2;
    for(unsigned i=0;i<2;++i){auto p=record_at(i);r[p]=descriptor;r[p+2]=static_cast<Word>(i+1);r[p+4]=static_cast<Word>(i+1);}
    r[0x21D2]=main;r[0x21D1]=input;
    auto post=[&](Word q,Word key){r[q]=1;r[q+1]=0;r[q+2]=1;r[q+3]=0x2003;r[q+4]=key;r[q+5]=0;};
    post(main,0);post(input,2);
    Linked linked{r};auto step=select_event_0240CA(linked,r);
    CHECK(step.status==StepStatus::HandlerReady&&step.handle==1&&step.handler_target==0x024D59);
    CHECK(step.payload==a->payload&&r[main]==0&&r[input]==1);
    CHECK(heap.locked_payload(1)==a->payload);
    CHECK(heap.unlock(1)==RetailObjectHeap::ReleaseResult::Released);
    linked.seen.clear();step=select_event_0240CA(linked,r);
    CHECK(step.status==StepStatus::HandlerReady&&step.handle==2&&r[input]==1);
    CHECK(linked.seen.size()==3&&linked.seen[0]==0x0211FF);
    CHECK(heap.unlock(2)==RetailObjectHeap::ReleaseResult::Released);
    linked.seen.clear();step=select_event_0240CA(linked,r);
    CHECK(step.status==StepStatus::HandlerReady&&step.handle==2&&r[input]==0);
    CHECK((linked.seen==std::vector<std::uint32_t>{0x0211FF,0x01C1FE,0x01494E,0x024153,0x024202,0x01C1FE,0x02111E,0x0212AC,0x023E46}));
    CHECK(heap.unlock(2)==RetailObjectHeap::ReleaseResult::Released);
    linked.seen.clear();step=select_event_0240CA(linked,r);
    CHECK(step.status==StepStatus::Idle);
    linked.fail=0x024153;post(input,2);step=select_event_0240CA(linked,r);
    CHECK(step.status==StepStatus::Blocked&&step.blocked_target==0x024153&&r[input]==1);
    linked.fail=0x023E46;step=select_event_0240CA(linked,r);
    CHECK(step.status==StepStatus::Blocked&&step.blocked_target==0x023E46);
}
