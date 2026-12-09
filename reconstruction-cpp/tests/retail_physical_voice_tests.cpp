#include <care/audio/RetailEffectScheduler.hpp>
#include <array>
#include <cstddef>
#include <optional>
#include <stdexcept>
#include <vector>

using namespace care::audio::retail;
#define CHECK(x) do { if (!(x)) throw std::runtime_error(#x); } while(false)

struct Fake final {
    bool allow_stop{true};
    bool allow_status{true};
    bool playing{true};
    std::vector<Word> stopped{};
    std::vector<Word> checked{};
    static bool stop(void* p, Word voice) noexcept {
        auto& f=*static_cast<Fake*>(p);
        f.stopped.push_back(voice);
        return f.allow_stop;
    }
    static std::optional<bool> active(void* p, Word voice) noexcept {
        auto& f=*static_cast<Fake*>(p);
        f.checked.push_back(voice);
        if (!f.allow_status) return std::nullopt;
        return f.playing;
    }
};

int main() {
    std::vector<Word> ram(0x10000, 0xffff); // bank 0, as the runtime provides (at least)
    Fake fake;
    State s{ram, Backend{&fake, nullptr, &Fake::stop, &Fake::active, nullptr}};
    auto fill=[&](std::size_t slot, Word id, Word descriptor, Word physical) {
        ram[0x2189+slot]=0;
        ram[0x2185+slot]=id;
        ram[0x2179+slot]=descriptor;
        ram[0x2181+slot]=physical;
        ram[0x217d+slot]=99;
    };
    CHECK(active_physical_01C774(s,0xffff).ok);
    CHECK(active_physical_01C774(s,0xffff).value==0xffff);
    CHECK(active_physical_01C774(s,0xf).value==0xffff);
    CHECK(stop_physical_01C710(s,0xffff).ok);
    CHECK(active_physical_01C774(s,123).value==0);
    CHECK(stop_physical_01C710(s,123).ok && fake.stopped.empty());
    fill(2,0x77,0x4000,0x61);
    CHECK(dispatch(0x01C774,s,std::array<Word,1>{0x77}).value==1);
    CHECK(fake.checked.back()==0x61);
    fake.allow_status=false;
    CHECK(!active_physical_01C774(s,0x77).ok);
    CHECK(ram[0x2189+2]==0);
    fake.allow_status=true;
    fake.playing=false;
    CHECK(active_physical_01C774(s,0x77).value==0);
    CHECK(ram[0x2189+2]==0xffff && ram[0x2185+2]==0xffff);
    fill(1,0x52,0xc000,0x81);
    CHECK(dispatch(0x01C710,s,std::array<Word,1>{0x52}).ok);
    CHECK(fake.stopped.back()==0x81 && ram[0x2189+1]==0xffff);
    fill(1,0x53,0x8000,0x82);
    fake.stopped.clear();
    CHECK(stop_physical_01C710(s,0x53).ok && fake.stopped.empty());
    CHECK(active_physical_01C774(s,0x53).value==0);
    CHECK(ram[0x2189+1]==0);
    // Original stop-all 0xF addresses hardware slots 1..3; slot 0 is excluded.
    fill(0,0x40,0x4000,0x66);
    fill(1,0x41,0x4000,0x67);
    fill(2,0x42,0x4000,0x68);
    fill(3,0x43,0x4000,0x69);
    fake.stopped.clear();
    CHECK(stop_physical_01C710(s,0xf).ok);
    CHECK((fake.stopped==std::vector<Word>{1,2,3}));
    CHECK(ram[0x2189]==0 && ram[0x2189+1]==0xffff &&
          ram[0x2189+3]==0xffff);
    fill(3,0x45,0x4000,0x71);
    fake.allow_stop=false;
    CHECK(!stop_physical_01C710(s,0x45).ok);
    CHECK(ram[0x2189+3]==0);
    fake.allow_stop=true;
    for (Word descriptor : std::array<Word,4>{0,0x3fff,0x8000,0xbfff}) {
        fill(3,0x46,descriptor,0x70);
        fake.stopped.clear();
        CHECK(stop_physical_01C710(s,0x46).ok && fake.stopped.empty());
    }
    for (Word descriptor : std::array<Word,4>{0x4000,0x7fff,0xc000,0xffff}) {
        fill(3,0x46,descriptor,0x70);
        fake.stopped.clear();
        CHECK(stop_physical_01C710(s,0x46).ok);
        CHECK(fake.stopped.back()==0x70);
    }
    CHECK(!dispatch(0x01C710,s,std::array<Word,2>{1,2}).ok);
    State tiny{std::span<Word>(ram).first(10),s.backend};
    CHECK(!active_physical_01C774(tiny,2).ok);
    CHECK(!stop_physical_01C710(tiny,2).ok);
}
