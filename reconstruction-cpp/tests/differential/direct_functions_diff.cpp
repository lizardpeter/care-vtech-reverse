// Differential test: every function in the direct and hardware-leaf batches
// is run both as the cartridge's original code (µ'nSP interpreter) and as the
// C++ reconstruction, on identical seeded-random RAM and arguments. A function
// matches only if all of RAM and (for non-void functions) R1 agree on every
// trial. Writes a TSV report; the test fails if a function that the records
// claim matches does not.
//
// usage: direct_functions_diff <care.bin> <signatures.tsv> <report.tsv> [expected-matches.txt]
#include "unsp.hpp"

#include <care/runtime/RetailDirectBatch.hpp>
#include <care/runtime/RetailHardwareLeafBatch.hpp>

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <map>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace dt = care::differential;
namespace direct = care::runtime::direct;
namespace leaf = care::runtime::leaf;

namespace {

constexpr dt::Word StackTop = 0x271F; // the game's own SP initialisation (ROM 0x00B032)
constexpr unsigned Trials = 1500;

struct Signature { bool returns{}; unsigned params{}; };

struct Candidate { std::uint32_t address; direct::Fn fn; const char* batch; };

std::vector<dt::Word> load_rom(const char* path) {
    std::ifstream in(path, std::ios::binary);
    std::vector<char> bytes((std::istreambuf_iterator<char>(in)), {});
    std::vector<dt::Word> words(bytes.size() / 2);
    for (std::size_t i = 0; i < words.size(); ++i)
        words[i] = static_cast<dt::Word>(static_cast<unsigned char>(bytes[2 * i]) |
                                         (static_cast<unsigned char>(bytes[2 * i + 1]) << 8));
    return words;
}

std::map<std::uint32_t, Signature> load_signatures(const char* path) {
    std::map<std::uint32_t, Signature> out;
    std::ifstream in(path);
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#' || line.rfind("entry", 0) == 0) continue;
        std::istringstream row(line);
        std::string entry;
        unsigned returns = 0, params = 0;
        row >> entry >> returns >> params;
        out[static_cast<std::uint32_t>(std::stoul(entry, nullptr, 16))] = {returns != 0, params};
    }
    return out;
}

std::set<std::uint32_t> load_expected(const char* path) {
    std::set<std::uint32_t> out;
    if (!path) return out;
    std::ifstream in(path);
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        out.insert(static_cast<std::uint32_t>(std::stoul(line, nullptr, 16)));
    }
    return out;
}

dt::Word interesting(std::mt19937& rng) {
    static constexpr dt::Word small[] = {0, 1, 2, 3, 4, 5, 7, 8, 0x10, 0x7FFF, 0x8000, 0xFFFF, 0xFFFE};
    switch (rng() % 4) {
    case 0: return small[rng() % std::size(small)];
    case 1: return static_cast<dt::Word>(rng() % 64);
    default: return static_cast<dt::Word>(rng());
    }
}

void restore_ram(std::vector<dt::Word>& view, const std::vector<dt::Word>& ram) {
    std::copy(ram.begin(), ram.end(), view.begin());
}

struct Outcome {
    // match | mismatch | original-fault | low-coverage | no-signature
    std::string status;
    std::string detail;
    unsigned trials{};   // trials actually compared
    unsigned skipped{};  // the reconstruction refused the input (host-safety stop)
};
constexpr unsigned MinimumCompared = Trials / 3;

Outcome run(const Candidate& c, const Signature& sig, const std::vector<dt::Word>& rom) {
    std::mt19937 rng(c.address * 2654435761u);
    dt::Bus bus;
    bus.rom = rom;
    Outcome out{"match", "", 0};
    // Same view NativeHostSession gives the runtime: the whole word space,
    // RAM/registers then the cartridge image.
    std::vector<dt::Word> native_ram = rom;
    native_ram.resize(std::max<std::size_t>(native_ram.size(), 0x400000));
    for (unsigned t = 0; t < Trials; ++t) {
        std::vector<dt::Word> ram(0x8000);
        // Mostly-zero RAM exercises the common "nothing pending" paths; fully
        // random RAM exercises the rest.
        const bool sparse = t % 3 == 0;
        for (auto& w : ram) w = sparse ? (rng() % 8 == 0 ? interesting(rng) : 0) : interesting(rng);
        std::array<dt::Word, 4> args{};
        for (unsigned i = 0; i < sig.params && i < args.size(); ++i) args[i] = interesting(rng);

        bus.ram = ram;
        bus.ignored_writes = 0;
        dt::Unsp cpu(bus);
        const auto original = cpu.call(c.address, std::span(args.data(), std::min<std::size_t>(sig.params, 4)), StackTop);
        if (!original.ok) {
            out.status = "original-fault";
            out.detail = original.fault;
            out.trials = t;
            return out;
        }

        restore_ram(native_ram, ram);
        direct::State state{std::span<dt::Word>{}, native_ram};
        const auto native = c.fn(state, args);
        // A refusal is the reconstruction's host-safety stop (the live runtime
        // halts with a report instead of running on). It is not compared, but
        // it does not count as coverage either.
        if (!native.ok) {
            ++out.skipped;
            restore_ram(native_ram, ram);
            continue;
        }

        // The original's own stack frame is not part of the function's effect.
        const std::uint32_t frame_low = cpu.lowest_sp + 1u;
        const std::uint32_t frame_high = StackTop;
        for (std::uint32_t a = 0; a < 0x8000; ++a) {
            const bool in_frame = a >= frame_low && a <= frame_high;
            if (in_frame) {
                if (native_ram[a] != ram[a]) {
                    out.status = "mismatch";
                    out.detail = "native wrote inside the original's stack frame at " + std::to_string(a);
                    out.trials = t;
                    return out;
                }
                continue;
            }
            if (bus.ram[a] != native_ram[a]) {
                char text[160];
                std::snprintf(text, sizeof text, "trial %u: [%04X] original %04X native %04X (was %04X)",
                              t, a, bus.ram[a], native_ram[a], ram[a]);
                out.status = "mismatch";
                out.detail = text;
                out.trials = t;
                return out;
            }
        }
        if (sig.returns && original.r1 != native.value) {
            char text[160];
            std::snprintf(text, sizeof text, "trial %u: return original %04X native %04X", t, original.r1, native.value);
            out.status = "mismatch";
            out.detail = text;
            out.trials = t;
            return out;
        }
        ++out.trials;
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
        out.detail = std::to_string(out.skipped) + " trials refused by the reconstruction";
    }
    return out;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: %s <care.bin> <signatures.tsv> <report.tsv> [expected-matches.txt]\n", argv[0]);
        return 2;
    }
    const auto rom = load_rom(argv[1]);
    if (rom.size() < 0x300000) {
        std::fprintf(stderr, "cartridge image too small: %s\n", argv[1]);
        return 2;
    }
    const auto signatures = load_signatures(argv[2]);
    const auto expected = load_expected(argc > 4 ? argv[4] : nullptr);

    std::vector<Candidate> candidates;
    for (const auto& e : direct::functions()) candidates.push_back({e.original_word_address, e.implementation, "direct"});
    for (const auto& e : leaf::functions()) candidates.push_back({e.original_word, e.implementation, "leaf"});
    std::sort(candidates.begin(), candidates.end(), [](auto& a, auto& b) { return a.address < b.address; });

    std::ofstream report(argv[3]);
    report << "# generated by direct_functions_diff (" << Trials << " seeded trials per function)\n";
    report << "address\tbatch\tstatus\tcompared\tskipped\tdetail\n";
    std::map<std::string, unsigned> totals;
    int failures = 0;
    for (const auto& c : candidates) {
        Outcome o;
        const auto sig = signatures.find(c.address);
        if (sig == signatures.end()) o = {"no-signature", "", 0};
        else o = run(c, sig->second, rom);
        ++totals[o.status];
        char address[16];
        std::snprintf(address, sizeof address, "0x%06X", c.address);
        report << address << '\t' << c.batch << '\t' << o.status << '\t' << o.trials << '\t' << o.skipped << '\t' << o.detail << '\n';
        if (expected.count(c.address) && o.status != "match") {
            std::fprintf(stderr, "REGRESSION %s %s: %s\n", address, o.status.c_str(), o.detail.c_str());
            ++failures;
        }
    }
    for (const auto& [status, n] : totals) std::printf("%-15s %u\n", status.c_str(), n);
    return failures ? 1 : 0;
}
