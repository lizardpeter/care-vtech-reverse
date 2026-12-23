// The whole game twice from reset, side by side: the cartridge's code in the
// interpreter and the native machine, on two copies of the same hardware
// model, given the same joystick input. At every call either makes, the call's
// target and all memory outside the stack must be the same.
//
//   machine_diff <care.bin> <frames> [input script | random:SEED | -] [reached.tsv | -] [records/unset_locals.tsv]
//
// Input scripts: care/machine/InputScript.hpp. Built with CARE_RUST the native
// machine is the Rust one (enhanced-rust, without its changes), and the sound
// is compared too.
#include "harness.hpp"
#include "original_machine.hpp"

#include <care/machine/InputScript.hpp>
#include <care/machine/NativeMachine.hpp>
#ifdef CARE_RUST
#include "rust_machine.hpp"
#endif

#include <ucontext.h>

#include <chrono>
#include <cstdio>
#include <cstring>
#include <deque>
#include <fstream>
#include <map>
#include <set>

namespace {
namespace dt = care::differential;
namespace cm = care::machine;
using Word = std::uint16_t;

// The original runs on its own stack and stops at each call.
struct Original {
    explicit Original(const std::vector<Word>& rom) : machine(rom), stack(16 << 20) {
        machine.on_call = [this](std::uint32_t t) { target = t; swapcontext(&self, &main); };
        getcontext(&self);
        self.uc_stack.ss_sp = stack.data();
        self.uc_stack.ss_size = stack.size();
        self.uc_link = &main;
        current = this;
        makecontext(&self, +[] { current->machine.run(); current->ended = true; }, 0);
    }
    bool next() { swapcontext(&main, &self); return !ended; }
    dt::OriginalMachine machine;
    std::vector<char> stack;
    ucontext_t self{}, main{};
    std::uint32_t target{};
    bool ended{};
    static inline Original* current{};
};
constexpr Word DmaTarget = 0x3E03;
#ifdef CARE_RUST
using Native = dt::RustMachine;
#else
using Native = cm::NativeMachine;
#endif
struct Done { bool ok; };
} // namespace

int main(int argc, char** argv) {
    if (argc < 3) { std::fprintf(stderr, "usage: %s <care.bin> <frames> [input script]\n", argv[0]); return 2; }
    const auto rom = dt::load_rom(argv[1]);
    const std::uint64_t frames = std::stoull(argv[2]);
    const auto script = argc <= 3 || !std::strcmp(argv[3], "-") ? std::vector<cm::ScriptedInput>{} : cm::input_script(argv[3], frames);
    std::map<std::uint32_t, std::uint64_t> reached; // function -> calls
    std::set<Word> modes;
    std::size_t scripted = 0;

    Original original(rom);
    if (argc > 5) {
        std::ifstream list(argv[5]);
        if (!list) { std::fprintf(stderr, "cannot read %s\n", argv[5]); return 2; }
        for (std::string line; std::getline(list, line);)
            if (line.rfind("0x", 0) == 0) original.machine.clear_locals.insert(static_cast<std::uint32_t>(std::stoul(line, nullptr, 16)));
    }
    Native native(rom);
#ifdef CARE_RUST
    original.machine.chip().record_audio = true;
    std::uint64_t sounded = 0, samples = 0;
#endif
    std::deque<std::uint32_t> recent;
    const auto began = std::chrono::steady_clock::now();
    auto trace = [&] {
        std::fprintf(stderr, "frame %llu, call %llu; last calls:", static_cast<unsigned long long>(native.chip().frames()),
                     static_cast<unsigned long long>(native.calls()));
        for (const auto t : recent) std::fprintf(stderr, " %06X", t);
        std::fprintf(stderr, "\n");
    };
    native.on_call = [&](std::uint32_t target) {
        if (!original.next()) {
            std::fprintf(stderr, "the original stopped: %s\n", original.machine.bus().fault.value_or("?").c_str());
            trace();
            throw Done{false};
        }
        bool same = original.target == target;
        if (!same) std::fprintf(stderr, "original calls %06X, native %06X\n", original.target, target);
        // Below 0x2720 lies the stack: as deep as either has gone (a native frame
        // reserves all it may push at once).
        const unsigned low = std::min<unsigned>(original.machine.cpu().lowest_sp, native.lowest_sp()) - 0x40;
        const Word *a = original.machine.memory().data(), *b = native.memory().data();
        // The target of the last DMA may be a local, which the native code keeps
        // at another stack address. What it transferred is compared all the same.
        native.memory()[DmaTarget] = a[DmaTarget];
        if (std::memcmp(a, b, low * 2) || std::memcmp(a + 0x2720, b + 0x2720, (0x8000 - 0x2720) * 2)) {
            unsigned shown = 0;
            for (unsigned i = 0; i < 0x8000 && shown < 12; ++i)
                if ((i < low || i >= 0x2720) && a[i] != b[i]) { std::fprintf(stderr, "[%04X] original %04X native %04X\n", i, a[i], b[i]); ++shown; }
            same = false;
        }
#ifdef CARE_RUST
        if (const auto f = native.chip().frames(); f != sounded) {
            sounded = f;
            auto& heard = original.machine.chip().audio;
            const auto played = native.take_audio();
            if (!std::equal(heard.begin(), heard.end(), played.begin(), played.end())) {
                std::fprintf(stderr, "the sound differs\n");
                same = false;
            }
            samples += heard.size();
            heard.clear();
        }
#endif
        if (!same) { std::fprintf(stderr, "before calling %06X, ", target); trace(); throw Done{false}; }
        recent.push_back(target);
        ++reached[target];
        modes.insert(native.memory()[0x21FE]);
        if (recent.size() > 24) recent.pop_front();
        const auto frame = native.chip().frames();
        while (scripted < script.size() && script[scripted].frame <= frame) {
            native.chip().set_pad(script[scripted].player, script[scripted].pad);
            original.machine.chip().set_pad(script[scripted].player, script[scripted].pad);
            ++scripted;
        }
        if (frame >= frames) throw Done{true};
    };
    native.on_interrupt = [&](std::uint32_t handler) { ++reached[handler]; };
    reached[native.memory()[cm::ResetVector]] = 1;
    bool ok = false;
    try { native.run(); }
    catch (const Done& d) { ok = d.ok; }
    catch (const cm::Stopped& s) { std::fprintf(stderr, "native stopped: %s\n", s.what()); trace(); }
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
    std::printf("%s: %llu frames, %llu calls, %llu original instructions (%.1f per call), stack from %04X, %.1f s\n", ok ? "identical" : "DIFFERENT",
                static_cast<unsigned long long>(native.chip().frames()), static_cast<unsigned long long>(native.calls()),
                static_cast<unsigned long long>(original.machine.cpu().steps),
                static_cast<double>(original.machine.cpu().steps) / static_cast<double>(std::max<std::uint64_t>(native.calls(), 1)),
                static_cast<unsigned>(std::min(original.machine.cpu().lowest_sp, native.lowest_sp())), seconds);
#ifdef CARE_RUST
    std::printf("%llu sound samples the same\n", static_cast<unsigned long long>(samples));
#endif
    std::printf("%zu functions reached; modes", reached.size());
    for (const auto m : modes) std::printf(" %02X", static_cast<unsigned>(m));
    std::printf("\n");
    bool any = false;
    for (const auto f : original.machine.clear_locals)
        if (reached.count(f)) { std::printf("%s %06X", any ? "" : "with an unset local:", static_cast<unsigned>(f)); any = true; }
    if (any) std::printf("\n");
    if (argc > 4 && std::strcmp(argv[4], "-")) {
        std::ofstream out(argv[4]);
        out << "# generated by machine_diff (" << frames << " frames, " << (argc > 3 ? argv[3] : "-") << ")\naddress\tstatus\tcalls\n";
        for (const auto& [f, n] : reached) { char line[40]; std::snprintf(line, sizeof line, "0x%06X\t%s\t%llu\n", static_cast<unsigned>(f), ok ? "match" : "different", static_cast<unsigned long long>(n)); out << line; }
    }
    return ok ? 0 : 1;
}
