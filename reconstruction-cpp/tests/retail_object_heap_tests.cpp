#include <care/runtime/RetailObjectHeap.hpp>
#include <algorithm>
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cstdint>
#include <vector>
using care::runtime::RetailObjectHeap;
int main() {
    RetailObjectHeap heap;
    assert(heap.valid_chain());
    assert(heap.read_word(0x1413)==0x8000);
    assert(heap.read_word(0x1423)==0);
    assert(heap.free_word_count()==0x5fe);
    assert(heap.free_block_count()==1);
    assert(heap.largest_free_block()==0x5fe);

    const auto a=heap.allocate(10);
    assert(a && a->handle==1 && a->header==0x1423 && a->payload==0x1425);
    assert(heap.read_word(0x1423)==1);
    assert(heap.read_word(0x1424)==0x142f);
    assert(heap.free_word_count()==0x5fe - 12);
    const auto b=heap.allocate(20);
    assert(b && b->handle==2 && b->header==0x142f);
    assert(heap.read_word(0x1430)==0x1445);
    assert(heap.write_payload(1,0,0xabcd));
    assert(heap.write_payload(1,9,0xcafe));
    assert(!heap.write_payload(1,10,0xffff));
    assert(heap.read_word(0x1425)==0xabcd);
    assert(!heap.locked_payload(1));
    assert(heap.lock(1)==0x1425);
    assert(heap.locked_payload(1)==0x1425);
    assert(heap.locked_between(a->header,b->header));
    assert(heap.erase(1)==RetailObjectHeap::ReleaseResult::Deferred);
    assert(heap.locked_payload(1));
    assert(heap.unlock(1)==RetailObjectHeap::ReleaseResult::Released);
    // Original 0x23EF3 compacts unlocked object B into A's old address.
    assert(heap.read_word(a->header)==2);
    assert(heap.lock(2)==a->payload);
    assert(heap.unlock(2)==RetailObjectHeap::ReleaseResult::Released);
    const auto hole=heap.allocate(8);
    assert(hole && hole->handle==1 &&
        hole->header==static_cast<std::uint16_t>(a->header+22));
    assert(heap.valid_chain());
    const auto frees=heap.next_two_free(RetailObjectHeap::HeapBegin);
    assert(frees.first>=RetailObjectHeap::HeapBegin);
    assert(heap.erase(b->handle)==RetailObjectHeap::ReleaseResult::Released);
    assert(heap.erase(hole->handle)==RetailObjectHeap::ReleaseResult::Released);
    assert(heap.valid_chain());
    assert(heap.free_block_count()==1);
    assert(heap.free_word_count()==0x5fe);
    assert(heap.largest_free_block()==0x5fe);
    assert(heap.erase(0)==RetailObjectHeap::ReleaseResult::Missing);
    assert(heap.erase(0xffff)==RetailObjectHeap::ReleaseResult::Missing);
    assert(!heap.release_handle(256));
    assert(RetailObjectHeap::shift_right_02bae4(0x8000,0)==0x8000);
    assert(RetailObjectHeap::shift_right_02bae4(0x8000,15)==1);
    assert(RetailObjectHeap::shift_right_02bae4(0x8000,17)==0);
    heap.reset();
    for (int i=1;i<=255;++i) assert(heap.reserve_handle()==i);
    assert(heap.reserve_handle()==0);
    assert(heap.release_handle(37));
    assert(heap.reserve_handle()==37);

    RetailObjectHeap bounds;
    assert(!bounds.allocate(0));
    assert(!bounds.allocate(0x5ff));
    const auto full=bounds.allocate(0x5fe);
    assert(full && full->handle==1);
    assert(!bounds.allocate(1));
    assert(bounds.valid_chain());
    assert(bounds.erase(full->handle)==RetailObjectHeap::ReleaseResult::Released);
    assert(bounds.largest_free_block()==0x5fe);

    // A locked record pins its absolute payload address across compaction.
    RetailObjectHeap pinned;
    const auto pinned_a=pinned.allocate(16);
    const auto pinned_b=pinned.allocate(16);
    const auto pinned_c=pinned.allocate(16);
    assert(pinned_a && pinned_b && pinned_c);
    assert(pinned.lock(pinned_b->handle)==pinned_b->payload);
    assert(pinned.erase(pinned_a->handle)==RetailObjectHeap::ReleaseResult::Released);
    assert(pinned.locked_payload(pinned_b->handle)==pinned_b->payload);
    assert(pinned.erase(pinned_c->handle)==RetailObjectHeap::ReleaseResult::Released);
    assert(pinned.locked_payload(pinned_b->handle)==pinned_b->payload);
    assert(pinned.valid_chain());
    assert(pinned.unlock(pinned_b->handle)==RetailObjectHeap::ReleaseResult::Released);
    assert(pinned.erase(pinned_b->handle)==RetailObjectHeap::ReleaseResult::Released);
    assert(pinned.valid_chain() && pinned.largest_free_block()==0x5fe);

    // Repeatable 3000-step property regression against moving compactor.
    RetailObjectHeap randomized;
    std::vector<std::pair<std::uint16_t,std::uint16_t>> live;
    std::uint32_t rng=0x235dc4;
    auto draw=[&] {rng=rng*1664525u+1013904223u;return rng;};
    for (int iteration=0;iteration<3000;++iteration) {
        if (live.empty() || ((draw()%3)==0 && live.size()<120)) {
            const auto obj=randomized.allocate(
                static_cast<std::uint16_t>(1+draw()%40));
            if (obj) {
                const auto tag=static_cast<std::uint16_t>(draw());
                assert(randomized.write_payload(obj->handle,0,tag));
                live.emplace_back(obj->handle,tag);
            }
        } else {
            const auto i=draw()%live.size();
            const auto handle=live[i].first;
            if ((draw()&3)==0) {
                const auto p=randomized.lock(handle);
                assert(p && randomized.read_word(*p)==live[i].second);
                assert(randomized.unlock(handle)==RetailObjectHeap::ReleaseResult::Released);
            } else {
                assert(randomized.erase(handle)==RetailObjectHeap::ReleaseResult::Released);
                live.erase(live.begin()+i);
            }
        }
        assert(randomized.valid_chain());
        for (const auto& [handle,tag]:live) {
            const auto p=randomized.lock(handle);
            assert(p && randomized.read_word(*p)==tag);
            assert(randomized.unlock(handle)==RetailObjectHeap::ReleaseResult::Released);
        }
    }
    for (const auto& [handle,tag]:live) {
        (void)tag;
        assert(randomized.erase(handle)==RetailObjectHeap::ReleaseResult::Released);
    }
    assert(randomized.valid_chain());
    assert(randomized.largest_free_block()==0x5fe);
}
