#include <care/runtime/RetailEventQueue.hpp>

#include <array>
#include <cstdint>
#include <deque>
#include <random>
#include <stdexcept>
#include <vector>
using namespace care::runtime;
#define CHECK(x) do { if (!(x)) throw std::runtime_error("event queue: " #x); } while(false)

static bool equal(const RetailEventFrame& a, const RetailEventFrame& b) noexcept {
    return a.event_id == b.event_id &&
           a.routing_context == b.routing_context && a.payload == b.payload;
}
struct Spy {
    std::vector<std::uint32_t> calls;
    bool accept{true};
    static bool invoke(void* ctx, std::uint32_t target,
                       std::uint16_t, RetailObjectHeap&,
                       std::span<const std::uint16_t>) noexcept {
        auto& spy = *static_cast<Spy*>(ctx);
        spy.calls.push_back(target);
        return spy.accept;
    }
};
int main() {
    RetailEventQueue queue;
    static_assert(RetailEventQueue::Capacity == 50);
    static_assert(RetailEventQueue::StorageWords == 353);
    CHECK(queue.empty() && queue.valid());
    auto frame = retail_event_frame(0x2010, {0xABCD,0x1234},{1,2,3,4});
    CHECK(retail_01C137_enqueue(queue, frame)==RetailEventQueue::PushResult::Enqueued);
    constexpr std::array<std::uint16_t,7> expected{0x2010,0xABCD,0x1234,1,2,3,4};
    for(std::size_t i=0;i<7;i++) CHECK(queue.raw_words()[3+i]==expected[i]);
    CHECK(equal(*queue.front(),frame));
    CHECK(equal(*queue.pop(),frame) && queue.valid());
    for(unsigned i=0;i<50;i++) CHECK(
        retail_01C278_post(queue,retail_event_frame(static_cast<std::uint16_t>(i+1)))
            ==RetailEventQueue::PushResult::Enqueued);
    CHECK(queue.full() && queue.valid());
    CHECK(queue.push(frame)==RetailEventQueue::PushResult::Full);
    for(unsigned i=0;i<29;i++) CHECK(queue.pop()->event_id == i+1);
    for(unsigned i=50;i<79;i++) CHECK(
        queue.push(retail_event_frame(static_cast<std::uint16_t>(i+1)))
            ==RetailEventQueue::PushResult::Enqueued);
    CHECK(queue.full() && queue.valid());
    for(unsigned i=29;i<79;i++) CHECK(queue.pop()->event_id == i+1);
    CHECK(queue.empty() && queue.valid());
    (void)queue.push(frame);
    const auto stale = queue.raw_words()[3];
    retail_01BD54_clear(queue);
    CHECK(queue.empty() && queue.raw_words()[3]==stale && queue.valid());

    // 25k deterministic operations against independent std::deque oracle.
    std::deque<RetailEventFrame> oracle;
    std::mt19937 rng(0xCAFE9218);
    for(unsigned step=0;step<25000;step++){
        auto op=rng()%6;
        if(op<=2){
            auto next=retail_event_frame(static_cast<std::uint16_t>(rng()),
                {static_cast<std::uint16_t>(rng()%7),
                 static_cast<std::uint16_t>(rng()%3)},
                {static_cast<std::uint16_t>(rng()),1,2,3});
            const auto outcome=queue.push(next);
            CHECK((outcome==RetailEventQueue::PushResult::Enqueued)==(oracle.size()<50));
            if(oracle.size()<50)oracle.push_back(next);
        }else if(op==3){
            const auto popped=queue.pop();
            CHECK(popped.has_value()==!oracle.empty());
            if(popped){CHECK(equal(*popped,oracle.front()));oracle.pop_front();}
        }else if(op==4){
            const auto low=static_cast<std::uint16_t>(rng()%7);
            const auto high=static_cast<std::uint16_t>(rng()%3);
            std::size_t removed=0;
            for(auto it=oracle.begin();it!=oracle.end();){
                if(it->routing_context[0]==low && it->routing_context[1]==high){
                    ++removed;it=oracle.erase(it);
                }else ++it;
            }
            CHECK(retail_01BD5E_remove_context(queue,low,high)==removed);
        }else{
            CHECK(queue.front().has_value()==!oracle.empty());
            if(!oracle.empty())CHECK(equal(*queue.front(),oracle.front()));
        }
        CHECK(queue.valid() && queue.size()==oracle.size());
    }
    while(!oracle.empty()){
        CHECK(equal(*queue.pop(),oracle.front()));oracle.pop_front();
    }
    // No matching context must leave physical indices and slot data intact.
    (void)queue.push(frame);
    const auto before = queue.raw_words();
    CHECK(retail_01BD5E_remove_context(queue, 0xEEEE, 0xDDDD) == 0);
    CHECK(queue.raw_words() == before);
    retail_01BD3D_clear(queue);
    CHECK(queue.valid() && queue.empty());

    // Actual linked queue -> registry -> descriptor handler -> locked heap.
    Spy spy;
    RetailObjectServices objects({&spy,&Spy::invoke});
    RetailQueuedObjectRuntime engine(objects);
    ClassDescriptor klass{};
    klass.descriptor_word=0xB900;
    klass.instance_words=10;
    klass.handler_count=1;
    klass.constructor_target_word=0x23000;
    klass.destructor_target_word=0x23001;
    klass.handlers={{0x2010,0xC010,0x23010,false}};
    auto a=objects.create(klass);
    auto b=objects.create(klass);
    CHECK(a.ok() && b.ok());
    const auto key_a=objects.find(a.handle)->creation_key;
    const auto key_b=objects.find(b.handle)->creation_key;
    auto routed=[](std::uint32_t key){
        return retail_event_frame(0x2010,
            {static_cast<std::uint16_t>(key),
             static_cast<std::uint16_t>(key>>16)}, {7,8,9,10});
    };
    CHECK(engine.post(routed(key_a))==RetailEventQueue::PushResult::Enqueued);
    CHECK(engine.post(routed(key_b))==RetailEventQueue::PushResult::Enqueued);
    CHECK(engine.post_input(routed(key_a))==RetailEventQueue::PushResult::Enqueued);
    CHECK(engine.post(routed(key_a))==RetailEventQueue::PushResult::Enqueued);
    CHECK(retail_021338_release(engine,key_a).ok());
    CHECK(engine.main_queue().size()==1 && engine.input_queue().empty());
    CHECK(engine.main_queue().front()->routing_context[0]==key_b);
    auto report=engine.drain();
    CHECK(report.ok() && report.frames_processed==1 && report.handlers_called==1);
    CHECK(spy.calls.back()==0x23010 && engine.main_queue().empty());
    CHECK(engine.post(routed(key_b))==RetailEventQueue::PushResult::Enqueued);
    spy.accept=false;
    report=engine.drain();
    CHECK(!report.ok() && report.frames_processed==0 && engine.main_queue().size()==1);
    CHECK(!engine.release_by_key(key_b).ok() && engine.main_queue().size()==1);
    spy.accept=true;
    report=engine.drain();
    CHECK(report.ok() && engine.main_queue().empty());
    CHECK(engine.release_by_key(key_b).ok() && objects.registry_valid());
}
