// Differential test for the delegate batch: functions whose original body is a
// sequence of calls to other routines. The original runs in the interpreter
// with every CALL intercepted (recorded, not executed; R1..R4 come back
// random, as an unknown callee would leave them). At each call the callee is
// profiled on a copy of the machine to see which pushed words it reads. The
// C++ version records its invocations through the delegate callback. A
// function matches only if, on every trial, both call the same targets in the
// same order, every input the callee reads (pushed words, or R1..Rn for a
// callee that takes registers) is passed with the same value, and the
// original writes no RAM besides its own stack frame.
//
// usage: delegate_functions_diff <care.bin> <signatures.tsv> <report.tsv> [records/functions.tsv]
#include "harness.hpp"

#include <care/runtime/RetailDelegateBatch.hpp>

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <random>
#include <string>
#include <vector>

namespace dt = care::differential;
namespace delegate = care::runtime::delegate;

namespace {

constexpr unsigned Trials = 600;

struct Call {
    std::uint32_t target{};
    std::vector<dt::Word> args;
    bool operator==(const Call&) const = default;
};

std::string describe(const std::vector<Call>& calls) {
    std::string out;
    for (const auto& c : calls) {
        char head[32];
        std::snprintf(head, sizeof head, "%s%06X(", out.empty() ? "" : " ", c.target);
        out += head;
        for (std::size_t i = 0; i < c.args.size(); ++i) {
            char a[8];
            std::snprintf(a, sizeof a, "%s%X", i ? "," : "", c.args[i]);
            out += a;
        }
        out += ")";
    }
    return out.empty() ? "(none)" : out;
}

// One call the original makes, with the inputs its callee really uses: run
// the callee on a copy of the machine (same RAM and registers) and log which
// of the words pushed for this call it reads. Register saves the callee never
// reads are not arguments; a value it does read must be passed.
struct OriginalCall {
    std::uint32_t target{};
    std::vector<dt::Word> stack;          // pushed words, [sp+1]..
    std::vector<bool> stack_read;         // which of them the callee reads
    std::array<dt::Word, 4> registers{};  // R1..R4 at the call
    unsigned register_inputs{};           // highest Rn the callee takes (signature)
};

OriginalCall observe(std::uint32_t target, const dt::Unsp& cpu, const dt::Bus& bus,
                     const std::map<std::uint32_t, dt::Signature>& sigs) {
    OriginalCall call{target};
    const unsigned pushed = cpu.pending_arguments();
    for (unsigned i = 0; i < pushed; ++i) call.stack.push_back(cpu.stack_word(i));
    call.stack_read.assign(pushed, false);
    for (unsigned r = 0; r < 4; ++r) call.registers[r] = cpu.r[dt::Unsp::R1 + r];
    if (const auto sig = sigs.find(target); sig != sigs.end())
        for (unsigned r = 1; r <= 4; ++r)
            if (sig->second.reads(("r" + std::to_string(r)).c_str())) call.register_inputs = r;
    if (!pushed) return call;
    dt::Bus copy = bus;
    std::vector<std::uint32_t> reads;
    copy.read_log = &reads;
    dt::Unsp profile(copy);
    const dt::Word sp = cpu.r[dt::Unsp::SP];
    (void)profile.call(target, {}, sp, 200'000, {cpu.r[1], cpu.r[2], cpu.r[3], cpu.r[4]});
    for (const auto a : reads)
        if (a > sp && a <= static_cast<std::uint32_t>(sp) + pushed) call.stack_read[a - sp - 1] = true;
    return call;
}

// Does the reconstruction's invocation pass what the original's callee uses?
std::string compare_call(const OriginalCall& o, const std::vector<dt::Word>& args) {
    char text[96];
    bool any_stack = false;
    for (std::size_t i = 0; i < o.stack.size(); ++i) {
        if (!o.stack_read[i]) continue;
        any_stack = true;
        if (i >= args.size()) {
            std::snprintf(text, sizeof text, "%06X: argument %zu (%04X) not passed", o.target, i, o.stack[i]);
            return text;
        }
        if (args[i] != o.stack[i]) {
            std::snprintf(text, sizeof text, "%06X: argument %zu is %04X, original %04X", o.target, i, args[i], o.stack[i]);
            return text;
        }
    }
    if (!any_stack) {
        for (unsigned r = 0; r < o.register_inputs; ++r) {
            if (r >= args.size()) {
                std::snprintf(text, sizeof text, "%06X: register R%u (%04X) not passed", o.target, r + 1, o.registers[r]);
                return text;
            }
            if (args[r] != o.registers[r]) {
                std::snprintf(text, sizeof text, "%06X: R%u is %04X, original %04X", o.target, r + 1, args[r], o.registers[r]);
                return text;
            }
        }
    }
    return {};
}

struct Recorder {
    std::vector<Call> calls;
    static bool record(void* user, delegate::Invocation inv) noexcept {
        auto& self = *static_cast<Recorder*>(user);
        self.calls.push_back({inv.target_word, std::vector<dt::Word>(inv.args.begin(), inv.args.end())});
        return true;
    }
};

struct Outcome {
    std::string status; // match | mismatch | original-fault | no-signature
    std::string detail;
    unsigned trials{};
};

Outcome run(std::uint32_t address, delegate::Function fn, const dt::Signature& sig,
            const std::map<std::uint32_t, dt::Signature>& sigs, const std::vector<dt::Word>& rom) {
    std::mt19937 rng(address * 2246822519u);
    dt::Bus bus;
    bus.rom = rom;
    Outcome out{"match", "", 0};
    for (unsigned t = 0; t < Trials; ++t) {
        const std::vector<dt::Word> ram = dt::trial_ram(rng, t);
        delegate::Args args{};
        for (unsigned i = 0; i < sig.params && i < args.size(); ++i) args[i] = dt::argument(rng);
        std::array<dt::Word, 4> registers{};
        for (auto& r : registers) r = dt::interesting(rng);

        // Original, with every call intercepted.
        bus.ram = ram;
        dt::Unsp cpu(bus);
        cpu.caller_ds = ram[dt::Bus::DataSegmentRegister] & 0x3F; // the runtime keeps DS there
        std::vector<OriginalCall> original_calls;
        std::mt19937 callee_rng(t);
        cpu.on_call = [&](std::uint32_t target, dt::Unsp& c) {
            original_calls.push_back(observe(target, c, bus, sigs));
            for (unsigned r = 1; r <= 4; ++r) c.r[r] = static_cast<dt::Word>(callee_rng());
            return true;
        };
        const auto original = cpu.call(address, std::span(args.data(), std::min<std::size_t>(sig.params, args.size())),
                                       dt::StackTop, 200'000, registers);
        if (!original.ok) {
            out = {"original-fault", original.fault, t};
            return out;
        }

        // Reconstruction.
        Recorder recorder;
        delegate::State state{&recorder, &Recorder::record};
        const auto native = fn(state, args);
        if (!native.all_targets_executed) {
            out = {"mismatch", "trial " + std::to_string(t) + ": reconstruction stopped", t};
            return out;
        }

        std::vector<Call> original_targets;
        for (const auto& o : original_calls) original_targets.push_back({o.target, o.stack});
        bool same_targets = recorder.calls.size() == original_calls.size();
        for (std::size_t i = 0; same_targets && i < original_calls.size(); ++i)
            same_targets = recorder.calls[i].target == original_calls[i].target;
        if (!same_targets) {
            out = {"mismatch", "trial " + std::to_string(t) + ": calls: original " + describe(original_targets) +
                                   " | reconstruction " + describe(recorder.calls), t};
            return out;
        }
        for (std::size_t i = 0; i < original_calls.size(); ++i) {
            const auto problem = compare_call(original_calls[i], recorder.calls[i].args);
            if (!problem.empty()) {
                out = {"mismatch", "trial " + std::to_string(t) + ": " + problem, t};
                return out;
            }
        }
        // A delegate has no RAM effects of its own; the original must not either.
        for (std::uint32_t a = 0; a < 0x8000; ++a) {
            if (a > cpu.lowest_sp && a <= dt::StackTop) continue;
            if (bus.ram[a] != ram[a]) {
                char text[96];
                std::snprintf(text, sizeof text, "trial %u: original writes [%04X] itself", t, a);
                out = {"mismatch", text, t};
                return out;
            }
        }
        ++out.trials;
    }
    return out;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: %s <care.bin> <signatures.tsv> <report.tsv> [records/functions.tsv]\n", argv[0]);
        return 2;
    }
    const auto rom = dt::load_rom(argv[1]);
    if (rom.size() < 0x300000) {
        std::fprintf(stderr, "cartridge image too small: %s\n", argv[1]);
        return 2;
    }
    const auto sigs = dt::load_signatures(argv[2]);
    const auto expected = dt::load_expected(argc > 4 ? argv[4] : nullptr);

    std::ofstream report(argv[3]);
    report << "# generated by delegate_functions_diff (" << Trials << " seeded trials per function)\n";
    report << "address\tstatus\tcompared\tdetail\n";
    std::map<std::string, unsigned> totals;
    int failures = 0;
    for (const auto& e : delegate::functions()) {
        Outcome o;
        const auto sig = sigs.find(e.original_word_address);
        if (sig == sigs.end()) o = {"no-signature", "", 0};
        else o = run(e.original_word_address, e.implementation, sig->second, sigs, rom);
        ++totals[o.status];
        char address[16];
        std::snprintf(address, sizeof address, "0x%06X", e.original_word_address);
        report << address << '\t' << o.status << '\t' << o.trials << '\t' << o.detail << '\n';
        if (expected.count(e.original_word_address) && o.status != "match") {
            std::fprintf(stderr, "REGRESSION %s %s: %s\n", address, o.status.c_str(), o.detail.c_str());
            ++failures;
        }
    }
    for (const auto& [status, n] : totals) std::printf("%-15s %u\n", status.c_str(), n);
    return failures ? 1 : 0;
}
