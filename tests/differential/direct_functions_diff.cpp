// Differential test: every function in the direct, hardware-leaf, mass,
// linked and evidence batches
// is run both as the cartridge's original code (µ'nSP interpreter) and as the
// C++ reconstruction, on identical seeded-random RAM and arguments. A function
// matches only if all of RAM and (for non-void functions) R1 agree on every
// trial. Writes a TSV report; the test fails if a function that the records
// claim matches does not.
//
// usage: direct_functions_diff <care.bin> <signatures.tsv> <report.tsv> [records/functions.tsv [records/signatures.tsv]]
#include "harness.hpp"

#include <care/audio/RetailEffectScheduler.hpp>
#include <care/runtime/RetailDirectBatch.hpp>
#include <care/runtime/RetailEvidenceBatch.hpp>
#include <care/runtime/RetailExtendedBatch.hpp>
#include <care/runtime/RetailResourceDecode.hpp>
#include <care/runtime/RetailHardwareLeafBatch.hpp>
#include <care/runtime/RetailLinkedPrimitives.hpp>
#include <care/runtime/RetailMassBatch.hpp>
#include <care/runtime/RetailCameraPosition.hpp>
#include <care/runtime/RetailRawRegistry.hpp>
#include <care/runtime/RetailRootStartup.hpp>
#include <care/runtime/RetailStartupCore.hpp>
#include <care/runtime/RetailVideoStartup.hpp>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <map>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace dt = care::differential;
namespace direct = care::runtime::direct;
namespace leaf = care::runtime::leaf;
namespace mass = care::runtime::mass;
namespace linked = care::runtime::linked;
namespace evidence = care::runtime::evidence;
namespace extended = care::runtime::extended;
namespace resources = care::runtime::resources;

namespace {

constexpr unsigned Trials = 1500;
using dt::Signature;
using dt::interesting;

// Each batch has its own State/Result types; all of these take RAM (the
// whole word space, as NativeHostSession gives it) and up to eight arguments.
struct NativeResult { bool ok{}; std::uint32_t value{}; };
using NativeCall = std::function<NativeResult(std::span<dt::Word> ram, const std::array<dt::Word, 8>& args)>;
struct Candidate { std::uint32_t address; NativeCall call; const char* batch; };

std::array<dt::Word, 4> first4(const std::array<dt::Word, 8>& a) { return {a[0], a[1], a[2], a[3]}; }

void restore_ram(std::vector<dt::Word>& view, const std::vector<dt::Word>& ram) {
    std::copy(ram.begin(), ram.end(), view.begin());
}

struct Outcome {
    // match | mismatch | original-fault | low-coverage | mixed-abi | no-signature
    std::string status;
    std::string detail;
    unsigned trials{};   // trials actually compared
    unsigned skipped{};  // refused by the reconstruction, or the outcome depends on where the stack is
    unsigned refused{};  // of those, refused by the reconstruction
    std::string coverage; // branches of the original's own code, in compared trials
};
constexpr unsigned MinimumCompared = Trials / 3;

Outcome run(const Candidate& c, const Signature& sig, const std::vector<dt::Word>& rom) {
    std::mt19937 rng(c.address * 2654435761u);
    dt::Bus bus;
    bus.shared_rom = &rom;
    Outcome out{"match", "", 0};
    const bool register_abi = sig.register_inputs();
    if (register_abi && sig.params) return {"mixed-abi", "stack and register arguments: " + sig.registers, 0};
    // Same view NativeHostSession gives the runtime: the whole word space,
    // RAM/registers then the cartridge image.
    std::vector<dt::Word> native_ram = rom;
    native_ram.resize(std::max<std::size_t>(native_ram.size(), 0x400000));
    dt::Steering steering(c.address * 2246822519u + 1);
    dt::Coverage compared;
    unsigned last_new = 0;
    for (unsigned t = 0;; ++t) {
        if (t >= Trials && (!steering.open() || t - std::max(last_new, Trials) >= dt::SteeredPatience ||
                            t >= Trials + dt::SteeredTrialsMax))
            break;
        // The C++ entry points take the original stack arguments unchanged, as
        // the router passes them (object pointers among them). A routine that
        // takes its arguments in registers gets R1..R4 as a[0..3]. Every
        // original call starts with random R1..R4, so a routine that depends
        // on a register Ghidra did not report shows up as a mismatch.
        dt::Input input;
        if (t < Trials) {
            input.ram = dt::trial_ram(rng, t);
            for (unsigned i = 0; i < sig.params && i < input.args.size(); ++i) input.args[i] = dt::argument(rng);
            for (auto& r : input.registers) r = interesting(rng);
            if (register_abi) std::copy(input.registers.begin(), input.registers.end(), input.args.begin());
        } else {
            input = steering.mutate(register_abi ? 4 : std::min(sig.params, 8u));
        }
        const std::vector<dt::Word>& ram = input.ram;
        std::array<dt::Word, 8> stack_args{};
        std::array<dt::Word, 4> registers = input.registers;
        if (register_abi) std::copy_n(input.args.begin(), 4, registers.begin());
        else stack_args = input.args;
        const std::array<dt::Word, 8> args = register_abi
            ? std::array<dt::Word, 8>{registers[0], registers[1], registers[2], registers[3]}
            : stack_args;
        bus.ram = ram;
        bus.ignored_writes = 0;
        dt::Unsp cpu(bus);
        cpu.caller_ds = ram[dt::Bus::DataSegmentRegister] & 0x3F; // the runtime keeps DS there
        if (std::getenv("CARE_DIFF_TRACE"))
            cpu.on_call = [t](std::uint32_t target, dt::Unsp& u) {
                std::fprintf(stderr, "t%u call %06X r1..r4 %04X %04X %04X %04X stack %04X %04X %04X %04X\n", t, target,
                             u.r[1], u.r[2], u.r[3], u.r[4], u.stack_word(0), u.stack_word(1), u.stack_word(2), u.stack_word(3));
                return false;
            };
        dt::Coverage reached;
        std::vector<std::uint32_t> reads;
        cpu.branch_log = &reached.branches;
        cpu.indirect_log = &reached.indirect;
        cpu.compare_log = &reached.compares;
        cpu.compare_pairs = &input.compares;
        bus.read_log = &reads;
        const auto original = cpu.call(c.address, std::span(stack_args.data(), std::min<std::size_t>(sig.params, stack_args.size())),
                                       dt::StackTop, 2'000'000, registers);
        bus.read_log = nullptr;
        input.reads = dt::ram_reads(reads, cpu.lowest_sp, dt::StackTop);
        // Only a run that returned normally says anything about the function's
        // own code (a clobbered return address runs whatever it points to).
        if (original.ok && !original.return_clobbered && !original.stack_written && steering.explored(input, reached))
            last_new = t;
        // An input that makes the original overwrite its own return address or
        // its stack through a pointer, or walk random links forever, is outside
        // what can be compared (the reconstruction has no stack).
        if (original.return_clobbered || original.stack_written || (!original.ok && original.step_limit)) {
            ++out.skipped;
            continue;
        }
        if (!original.ok) {
            out.status = "original-fault";
            out.detail = original.fault;
            out.trials = t;
            return out;
        }

        // Run the original again with the caller's stack somewhere else. If
        // the outcome outside the two frames differs, it depends on the stack
        // (a copy or pointer reaching the live frame): not comparable.
        dt::Bus other;
        other.shared_rom = &rom;
        other.ram = ram;
        dt::Unsp cpu_b(other);
        cpu_b.caller_ds = cpu.caller_ds;
        const auto original_b = cpu_b.call(c.address, std::span(stack_args.data(), std::min<std::size_t>(sig.params, stack_args.size())),
                                           dt::AlternateStackTop, 2'000'000, registers);
        const auto in_frame_a = [&](std::uint32_t a) { return a > cpu.lowest_sp && a <= dt::StackTop; };
        const auto in_frame_b = [&](std::uint32_t a) { return a > cpu_b.lowest_sp && a <= dt::AlternateStackTop; };
        // Only a returned value is compared; a void routine's R1/R2 are junk.
        bool stack_dependent = !original_b.ok || original_b.return_clobbered ||
                               (sig.returns && original_b.r1 != original.r1) ||
                               (sig.returns && sig.wide && original_b.r2 != original.r2);
        for (std::uint32_t a = 0; !stack_dependent && a < 0x8000; ++a)
            if (!in_frame_a(a) && !in_frame_b(a) && bus.ram[a] != other.ram[a]) stack_dependent = true;
        if (stack_dependent) {
            ++out.skipped;
            continue;
        }

        restore_ram(native_ram, ram);
        const auto native = c.call(native_ram, args);
        char arg_text[96];
        std::snprintf(arg_text, sizeof arg_text, " args %X,%X,%X,%X,%X,%X", args[0], args[1], args[2], args[3], args[4], args[5]);
        // A refusal is the reconstruction's host-safety stop (the live runtime
        // halts with a report instead of running on). It is not compared, but
        // it does not count as coverage either.
        if (!native.ok) {
            ++out.skipped;
            ++out.refused;
            continue;
        }

        // Every address is compared with an original run whose stack frame
        // is not there: run A outside frame A, run B inside it.
        for (std::uint32_t a = 0; a < 0x8000; ++a) {
            const dt::Word expected = in_frame_a(a) ? other.ram[a] : bus.ram[a];
            if (expected != native_ram[a]) {
                char text[160];
                std::snprintf(text, sizeof text, "trial %u: [%04X] original %04X native %04X (was %04X)",
                              t, a, expected, native_ram[a], ram[a]);
                out.status = "mismatch";
                out.detail = std::string(text) + arg_text;
                // With CARE_DIFF_ONLY, list every differing word (up to 24).
                if (std::getenv("CARE_DIFF_ONLY")) {
                    unsigned listed = 0;
                    for (std::uint32_t b = a; b < 0x8000 && listed < 24; ++b) {
                        const dt::Word e = in_frame_a(b) ? other.ram[b] : bus.ram[b];
                        if (e == native_ram[b]) continue;
                        std::fprintf(stderr, "  [%04X] original %04X native %04X was %04X\n", b, e, native_ram[b], ram[b]);
                        ++listed;
                    }
                    if (const char* dump = std::getenv("CARE_DIFF_DUMP")) {
                        const auto from = static_cast<std::uint32_t>(std::strtoul(dump, nullptr, 16));
                        for (std::uint32_t b = from; b < from + 0x40 && b < 0x8000; ++b)
                            std::fprintf(stderr, "%s%04X:%04X", (b - from) % 8 ? " " : "\n", b, ram[b]);
                        std::fprintf(stderr, "\n");
                    }
                }
                out.trials = t;
                return out;
            }
        }
        const std::uint32_t original_value = sig.wide ? (std::uint32_t{original.r2} << 16 | original.r1) : original.r1;
        const std::uint32_t native_value = sig.wide ? native.value : (native.value & 0xFFFF);
        if (sig.returns && original_value != native_value) {
            char text[160];
            std::snprintf(text, sizeof text, "trial %u: return original %X native %X", t, original_value, native_value);
            out.status = "mismatch";
            out.detail = std::string(text) + arg_text;
            out.trials = t;
            return out;
        }
        ++out.trials;
        compared.merge(reached);
    }
    {
        const auto [one_way, branches] = compared.one_way();
        if (std::getenv("CARE_DIFF_BRANCHES")) {
            for (const auto& [a, bits] : compared.branches)
                if (bits != 3)
                    std::fprintf(stderr, "%06X branch %06X compared %s; explored %u\n", c.address, a,
                                 bits == 1 ? "taken only" : "not-taken only", steering.explored().branches.count(a) ? steering.explored().branches.at(a) : 0u);
            for (const auto& [a, bits] : steering.explored().branches)
                if (!compared.branches.count(a)) std::fprintf(stderr, "%06X branch %06X never compared\n", c.address, a);
        }
        out.coverage = std::to_string(branches - one_way) + "/" + std::to_string(branches) + " branches both ways";
        if (!compared.indirect.empty()) out.coverage += ", " + std::to_string(compared.indirect.size()) + " jump targets";
    }
    // The cartridge ignores writes to its own space; the reconstruction must
    // never have made one (checked once per function, it is 4M words).
    for (std::uint32_t a = 0x8000; a < native_ram.size(); ++a) {
        if (native_ram[a] != (a < rom.size() ? rom[a] : 0)) {
            char text[96];
            std::snprintf(text, sizeof text, "native wrote cartridge space [%06X]", a);
            out.status = "mismatch";
            out.detail = text;
            return out;
        }
    }
    if (out.trials < MinimumCompared) {
        out.status = "low-coverage";
        out.detail = std::to_string(out.refused) + " refused by the reconstruction, " +
                     std::to_string(out.skipped - out.refused) + " not comparable";
    }
    return out;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: %s <care.bin> <signatures.tsv> <report.tsv> [records/functions.tsv [records/signatures.tsv]]\n", argv[0]);
        return 2;
    }
    const auto rom = dt::load_rom(argv[1]);
    if (rom.size() < 0x300000) {
        std::fprintf(stderr, "cartridge image too small: %s\n", argv[1]);
        return 2;
    }
    auto signatures = dt::load_signatures(argv[2]);
    dt::apply_signature_overrides(signatures, argc > 5 ? argv[5] : nullptr);
    const auto expected = dt::load_expected(argc > 4 ? argv[4] : nullptr);

    std::vector<Candidate> candidates;
    for (const auto& e : direct::functions())
        candidates.push_back({e.original_word_address, [f = e.implementation](std::span<dt::Word> ram, const std::array<dt::Word, 8>& a) {
            direct::State st{{}, ram}; const auto r = f(st, first4(a)); return NativeResult{r.ok, r.value}; }, "direct"});
    for (const auto& e : leaf::functions())
        candidates.push_back({e.original_word, [f = e.implementation](std::span<dt::Word> ram, const std::array<dt::Word, 8>& a) {
            leaf::State st{{}, ram}; const auto r = f(st, first4(a)); return NativeResult{r.ok, r.value}; }, "leaf"});
    for (const auto& e : mass::functions())
        candidates.push_back({e.original_word, [f = e.implementation](std::span<dt::Word> ram, const std::array<dt::Word, 8>& a) {
            mass::State st{ram}; const auto r = f(st, first4(a)); return NativeResult{r.ok, r.value}; }, "mass"});
    for (const auto& e : linked::functions())
        candidates.push_back({e.word, [f = e.function](std::span<dt::Word> ram, const std::array<dt::Word, 8>& a) {
            linked::State st{ram}; const auto r = f(st, first4(a)); return NativeResult{r.ok, r.value}; }, "linked"});
    // The router calls evidence functions with Session::object (a detached
    // scratch array) and the original arguments; the harness does the same.
    for (const auto& e : evidence::functions())
        candidates.push_back({e.original_word, [f = e.implementation](std::span<dt::Word> ram, const std::array<dt::Word, 8>& a) {
            std::array<dt::Word, 256> scratch{};
            evidence::State st{scratch, ram}; const auto r = f(st, first4(a)); return NativeResult{r.ok, r.value}; }, "evidence"});
    for (const auto& e : extended::functions())
        candidates.push_back({e.original_word, [f = e.implementation](std::span<dt::Word> ram, const std::array<dt::Word, 8>& a) {
            std::array<dt::Word, 256> scratch{};
            extended::State st{scratch, ram}; const auto r = f(st, a); return NativeResult{r.ok, r.value}; }, "extended"});
    for (const auto& e : resources::functions())
        candidates.push_back({e.original_word, [f = e.implementation](std::span<dt::Word> ram, const std::array<dt::Word, 8>& a) {
            std::array<dt::Word, 256> scratch{};
            resources::State st{scratch, ram}; const auto r = f(st, a); return NativeResult{r.ok, r.value}; }, "resources"});
    // The audio routines the router sends through the effect scheduler, in
    // the native-register mode the session uses. The argument count comes
    // from the signature table; the scheduler refuses a count it does not take.
    for (const std::uint32_t word : {0x00A572u, 0x00A5A2u, 0x00A5B6u, 0x00A77Fu, 0x01C442u, 0x01C496u,
                                     0x01C4FDu, 0x01C578u, 0x01C68Au, 0x01C709u, 0x01C710u, 0x01C774u,
                                     0x0258C6u, 0x0258EAu, 0x025A33u, 0x025B1Fu, 0x025B3Fu}) {
        const auto sig = signatures.find(word);
        const unsigned arity = sig == signatures.end() ? 0 : std::min(sig->second.params, 8u);
        candidates.push_back({word, [word, arity](std::span<dt::Word> ram, const std::array<dt::Word, 8>& a) {
            care::audio::retail::State st{ram, {}, true};
            const auto r = care::audio::retail::dispatch(word, st, std::span<const dt::Word>(a.data(), arity));
            return NativeResult{r.ok, r.value}; }, "audio"});
    }
    // The router's own startup layer (care::runtime::startup), which it runs
    // ahead of the batches for these targets.
    {
        namespace su = care::runtime::startup;
        using Ram = std::span<dt::Word>;
        using A = std::array<dt::Word, 8>;
        auto add = [&](std::uint32_t word, auto call) {
            candidates.push_back({word, [call](Ram ram, const A& a) {
                const su::CoreResult r = call(ram, a);
                return NativeResult{r.ok, r.value}; }, "startup"});
        };
        add(0x023CAD, [](Ram r, const A&) { return su::clear_aux_023CAD(r); });
        add(0x01BD3D, [](Ram r, const A& a) { return su::clear_queue_01BD3D(r, a[0]); });
        add(0x0294D8, [](Ram r, const A&) { return su::cold_settings_0294D8(r); });
        add(0x00AB7D, [](Ram r, const A&) { return su::controller_defaults_00AB7D(r); });
        add(0x01C1FE, [](Ram r, const A& a) { return su::dequeue_01C1FE(r, a[0], a[1]); });
        add(0x01750B, [](Ram r, const A& a) { return su::fill_01750B(r, a[0], a[1], a[2]); });
        add(0x02103D, [](Ram r, const A& a) { return su::find_registry_key_02103D(r, a[0], a[1]); });
        add(0x02111E, [](Ram r, const A& a) { return su::first_event_02111E(r, a[0]); });
        add(0x0211FF, [](Ram r, const A&) { return su::next_event_0211FF(r); });
        add(0x014568, [](Ram r, const A& a) { return su::position_camera_014568(r, a[0], a[1]); });
        add(0x023CC1, [](Ram r, const A&) { return su::reserve_identity_023CC1(r); });
        add(0x00DD30, [](Ram r, const A&) { return su::reset_records_00DD30(r); });
        add(0x020F26, [](Ram r, const A&) { return su::reset_registry_020F26(r); });
        add(0x015E7E, [](Ram r, const A&) { return su::service_quantum_015E7E(r); });
    }
    std::sort(candidates.begin(), candidates.end(), [](auto& a, auto& b) { return a.address < b.address; });
    // CARE_DIFF_ONLY=0x01670C runs one function (for investigating a mismatch).
    if (const char* only = std::getenv("CARE_DIFF_ONLY")) {
        const auto want = static_cast<std::uint32_t>(std::stoul(only, nullptr, 16));
        std::erase_if(candidates, [&](const Candidate& c) { return c.address != want; });
    }

    std::ofstream report(argv[3]);
    report << "# generated by direct_functions_diff (" << Trials << " seeded trials per function)\n";
    report << "address\tbatch\tstatus\tcompared\tskipped\tcoverage\tdetail\n";
    std::map<std::string, unsigned> totals;
    int failures = 0;
    for (const auto& c : candidates) {
        Outcome o;
        const auto sig = signatures.find(c.address);
        if (sig == signatures.end()) o = {"no-signature", "", 0};
        else {
            const auto started = std::chrono::steady_clock::now();
            o = run(c, sig->second, rom);
            if (std::getenv("CARE_DIFF_TIMING"))
                std::fprintf(stderr, "%06X %.1fs %u compared, %s\n", c.address,
                             std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count(),
                             o.trials, o.coverage.c_str());
        }
        ++totals[o.status];
        char address[16];
        std::snprintf(address, sizeof address, "0x%06X", c.address);
        report << address << '\t' << c.batch << '\t' << o.status << '\t' << o.trials << '\t' << o.skipped << '\t' << o.coverage << '\t' << o.detail << '\n';
        if (expected.count(c.address) && o.status != "match") {
            std::fprintf(stderr, "REGRESSION %s %s: %s\n", address, o.status.c_str(), o.detail.c_str());
            ++failures;
        }
    }
    for (const auto& [status, n] : totals) std::printf("%-15s %u\n", status.c_str(), n);
    return failures ? 1 : 0;
}
