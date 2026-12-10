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
// usage: delegate_functions_diff <care.bin> <signatures.tsv> <report.tsv> [records/functions.tsv [records/signatures.tsv]]
#include "harness.hpp"

#include <care/runtime/RetailDelegateBatch.hpp>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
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
    unsigned register_inputs{};           // bit n-1 set: the callee takes Rn (signature)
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
            if (sig->second.reads(("r" + std::to_string(r)).c_str())) call.register_inputs |= 1u << (r - 1);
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
        // Rn is passed as args[n-1]; only the registers the callee takes count.
        for (unsigned r = 0; r < 4; ++r) {
            if (!(o.register_inputs & (1u << r))) continue;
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
    std::vector<std::vector<dt::Word>> ram_at_call; // RAM as each callee would see it
    std::span<const dt::Word> memory;
    static bool record(void* user, delegate::Invocation inv) noexcept {
        auto& self = *static_cast<Recorder*>(user);
        self.calls.push_back({inv.target_word, std::vector<dt::Word>(inv.args.begin(), inv.args.end())});
        self.ram_at_call.emplace_back(self.memory.begin(), self.memory.begin() + 0x8000);
        return true;
    }
};

struct Outcome {
    std::string status; // match | mismatch | original-fault | no-signature | insufficient
    std::string detail;
    unsigned trials{};
    std::string coverage; // branches of the original's own code, in compared trials
};

// The calls two original runs make agree in target and in every pushed word
// the callee reads.
bool same_calls(const std::vector<OriginalCall>& a, const std::vector<OriginalCall>& b) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (a[i].target != b[i].target || a[i].stack.size() != b[i].stack.size()) return false;
        for (std::size_t w = 0; w < a[i].stack.size(); ++w)
            if (a[i].stack_read[w] && a[i].stack[w] != b[i].stack[w]) return false;
    }
    return true;
}

Outcome run(std::uint32_t address, delegate::Function fn, const dt::Signature& sig,
            const std::map<std::uint32_t, dt::Signature>& sigs, const std::vector<dt::Word>& rom) {
    std::mt19937 rng(address * 2246822519u);
    // The near view a delegate reads: RAM, then cartridge bank 0 from 0x8000.
    std::vector<dt::Word> view(rom.begin(), rom.begin() + 0x10000);
    Outcome out{"match", "", 0};
    unsigned skipped = 0;
    dt::Steering steering(address * 2654435761u + 1);
    dt::Coverage compared;
    unsigned last_new = 0;
    const unsigned arity = sig.register_inputs() ? 4u : std::min<unsigned>(sig.params, delegate::Args{}.size());
    for (unsigned t = 0;; ++t) {
        if (t >= Trials && (!steering.open() || t - std::max(last_new, Trials) >= dt::SteeredPatience ||
                            t >= Trials + dt::SteeredTrialsMax))
            break;
        dt::Input input;
        if (t < Trials) {
            input.ram = dt::trial_ram(rng, t);
            for (unsigned i = 0; i < sig.params && i < delegate::Args{}.size(); ++i) input.args[i] = dt::argument(rng);
            for (auto& r : input.registers) r = dt::interesting(rng);
            // A delegate that takes registers gets them as args[0..3], as the
            // router passes them.
            if (sig.register_inputs())
                for (unsigned r = 0; r < 4; ++r) {
                    if (!sig.reads(("r" + std::to_string(r + 1)).c_str())) continue;
                    input.args[r] = dt::argument(rng);
                }
        } else {
            input = steering.mutate(arity);
        }
        const std::vector<dt::Word>& ram = input.ram;
        delegate::Args args{};
        std::copy_n(input.args.begin(), args.size(), args.begin());
        std::array<dt::Word, 4> registers = input.registers;
        if (sig.register_inputs())
            for (unsigned r = 0; r < 4; ++r)
                if (sig.reads(("r" + std::to_string(r + 1)).c_str())) registers[r] = args[r];

        // Original, with every call intercepted, from two different stacks.
        struct Run {
            dt::Bus bus;
            std::vector<OriginalCall> calls;
            std::vector<std::vector<dt::Word>> ram_at_call;
            dt::Unsp::CallResult result;
            std::uint32_t lowest_sp{};
        };
        dt::Coverage reached;
        std::vector<std::uint32_t> reads;
        auto original_run = [&](std::uint32_t stack_top) {
            Run run;
            run.bus.shared_rom = &rom;
            run.bus.ram = ram;
            dt::Unsp cpu(run.bus);
            cpu.caller_ds = ram[dt::Bus::DataSegmentRegister] & 0x3F; // the runtime keeps DS there
            std::mt19937 callee_rng(t);
            cpu.on_call = [&](std::uint32_t target, dt::Unsp& c) {
                run.calls.push_back(observe(target, c, run.bus, sigs));
                run.ram_at_call.push_back(run.bus.ram);
                for (unsigned r = 1; r <= 4; ++r) c.r[r] = static_cast<dt::Word>(callee_rng());
                return true;
            };
            if (stack_top == dt::StackTop) {
                cpu.branch_log = &reached.branches;
                cpu.indirect_log = &reached.indirect;
                cpu.compare_log = &reached.compares;
                cpu.compare_pairs = &input.compares;
                run.bus.read_log = &reads;
            }
            run.result = cpu.call(address, std::span(args.data(), std::min<std::size_t>(sig.params, args.size())),
                                  stack_top, 200'000, registers);
            run.bus.read_log = nullptr;
            run.lowest_sp = cpu.lowest_sp;
            return run;
        };
        const Run original = original_run(dt::StackTop);
        input.reads = dt::ram_reads(reads, static_cast<dt::Word>(original.lowest_sp), dt::StackTop);
        // Only a run that returned normally says anything about the function's
        // own code (a clobbered return address runs whatever it points to).
        if (original.result.ok && !original.result.return_clobbered && !original.result.stack_written &&
            steering.explored(input, reached))
            last_new = t;
        if (!original.result.ok) {
            out = {"original-fault", original.result.fault, t};
            return out;
        }
        // An object pointer reaching the caller's stack makes the calls depend
        // on what the stack holds; the native runtime has no such stack.
        const Run alternate = original_run(dt::AlternateStackTop);
        if (!alternate.result.ok || original.result.stack_written || original.result.return_clobbered ||
            !same_calls(original.calls, alternate.calls)) {
            ++skipped;
            continue;
        }
        const auto& original_calls = original.calls;

        // Reconstruction.
        std::copy(ram.begin(), ram.begin() + 0x8000, view.begin());
        Recorder recorder;
        recorder.memory = view;
        delegate::State state{&recorder, &Recorder::record, view};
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
        // RAM outside the original's stack frame must agree at every call (what
        // the callee would see) and at the end.
        auto ram_differs = [&](const std::vector<dt::Word>& want, std::span<const dt::Word> got,
                               const char* when) -> bool {
            for (std::uint32_t a = 0; a < 0x8000; ++a) {
                if (a > original.lowest_sp && a <= dt::StackTop) continue;
                if (want[a] == got[a]) continue;
                char text[128];
                std::snprintf(text, sizeof text, "trial %u: %s: [%04X] original %04X reconstruction %04X (was %04X)",
                              t, when, a, want[a], got[a], ram[a]);
                out = {"mismatch", text, t};
                return true;
            }
            return false;
        };
        for (std::size_t i = 0; i < original_calls.size(); ++i) {
            char when[32];
            std::snprintf(when, sizeof when, "at call %zu", i);
            if (ram_differs(original.ram_at_call[i], recorder.ram_at_call[i], when)) return out;
        }
        if (ram_differs(original.bus.ram, std::span<const dt::Word>(view.data(), 0x8000), "after return")) return out;
        ++out.trials;
        compared.merge(reached);
    }
    {
        const auto [one_way, branches] = compared.one_way();
        if (std::getenv("CARE_DIFF_BRANCHES"))
            std::fprintf(stderr, "%06X explored %zu, corpus %zu, dictionary %zu, trials %u\n", address,
                         steering.explored().size(), steering.corpus_size(), steering.dictionary_size(), out.trials);
        if (std::getenv("CARE_DIFF_BRANCHES"))
            for (const auto& [a, bits] : compared.branches)
                std::fprintf(stderr, "%06X branch %06X %s\n", address, a, bits == 3 ? "both" : bits == 1 ? "taken only" : "not-taken only");
        out.coverage = std::to_string(branches - one_way) + "/" + std::to_string(branches) + " branches both ways";
        if (!compared.indirect.empty()) out.coverage += ", " + std::to_string(compared.indirect.size()) + " jump targets";
    }
    if (out.trials * 3 < Trials) {
        out = {"insufficient", std::to_string(skipped) + " of " + std::to_string(Trials) + " trials depend on the stack", out.trials};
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
    auto sigs = dt::load_signatures(argv[2]);
    dt::apply_signature_overrides(sigs, argc > 5 ? argv[5] : nullptr);
    const auto expected = dt::load_expected(argc > 4 ? argv[4] : nullptr);

    std::ofstream report(argv[3]);
    report << "# generated by delegate_functions_diff (" << Trials << " seeded trials per function)\n";
    report << "address\tstatus\tcompared\tcoverage\tdetail\n";
    std::map<std::string, unsigned> totals;
    int failures = 0;
    // CARE_DIFF_ONLY=0x01233A runs one function (for investigating a mismatch).
    const char* only = std::getenv("CARE_DIFF_ONLY");
    const std::uint32_t only_word = only ? static_cast<std::uint32_t>(std::stoul(only, nullptr, 16)) : 0;
    for (const auto& e : delegate::functions()) {
        if (only && e.original_word_address != only_word) continue;
        Outcome o;
        const auto sig = sigs.find(e.original_word_address);
        if (sig == sigs.end()) o = {"no-signature", "", 0};
        else o = run(e.original_word_address, e.implementation, sig->second, sigs, rom);
        ++totals[o.status];
        char address[16];
        std::snprintf(address, sizeof address, "0x%06X", e.original_word_address);
        report << address << '\t' << o.status << '\t' << o.trials << '\t' << o.coverage << '\t' << o.detail << '\n';
        if (expected.count(e.original_word_address) && o.status != "match") {
            std::fprintf(stderr, "REGRESSION %s %s: %s\n", address, o.status.c_str(), o.detail.c_str());
            ++failures;
        }
    }
    for (const auto& [status, n] : totals) std::printf("%-15s %u\n", status.c_str(), n);
    return failures ? 1 : 0;
}
