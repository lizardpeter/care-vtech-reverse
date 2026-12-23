#pragma once
// Shared pieces of the differential tests: the cartridge image, the generated
// Ghidra signature table, seeded test values, and the expected-matches list.
#include "unsp.hpp"

#include <care/runtime/RetailSystemRom.hpp>

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <map>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace care::differential {

inline constexpr Word StackTop = 0x271F; // the game's own SP initialisation (ROM 0x00B032)
// A second stack position: an outcome that changes with it depends on the
// caller's stack contents and cannot be compared.
inline constexpr Word AlternateStackTop = 0x26CF; // inside the game's stack area, below run A's frame

struct Signature {
    bool returns{};
    unsigned params{};
    std::string registers; // "-" or e.g. "r1,r2"
    bool wide{};           // 32-bit return in R1:R2 (Ghidra undefined4/long/...)
    // Arguments in R1..R4 (Ghidra in_r1..in_r4). DS/SB inputs are not arguments.
    [[nodiscard]] bool register_inputs() const { return registers.find('r') != std::string::npos; }
    [[nodiscard]] bool reads(const char* reg) const { return registers.find(reg) != std::string::npos; }
};

// The assembled cartridge as the runtime sees it: the 4M-word space with the
// CSB3 system-ROM window (0x300000..) filled by the same title-specific
// compatibility profile NativeHostSession installs, so the original and the
// reconstruction run against identical hardware.
inline std::vector<Word> load_rom(const char* path) {
    std::ifstream in(path, std::ios::binary);
    std::vector<char> bytes((std::istreambuf_iterator<char>(in)), {});
    std::vector<Word> words(bytes.size() / 2);
    for (std::size_t i = 0; i < words.size(); ++i)
        words[i] = static_cast<Word>(static_cast<unsigned char>(bytes[2 * i]) |
                                     (static_cast<unsigned char>(bytes[2 * i + 1]) << 8));
    words.resize(std::max<std::size_t>(words.size(), 0x400000));
    (void)care::runtime::startup::GameCompatibleSystemRom::install(words);
    return words;
}

inline std::map<std::uint32_t, Signature> load_signatures(const char* path) {
    std::map<std::uint32_t, Signature> out;
    std::ifstream in(path);
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#' || line.rfind("entry", 0) == 0) continue;
        std::istringstream row(line);
        std::string entry, registers, type;
        unsigned returns = 0, params = 0;
        row >> entry >> returns >> params >> registers;
        std::getline(row >> std::ws, type);
        const bool wide = type == "undefined4" || type == "long" || type == "ulong" || type == "dword";
        out[static_cast<std::uint32_t>(std::stoul(entry, nullptr, 16))] = {returns != 0, params, registers, wide};
    }
    return out;
}

// records/signatures.tsv: authored corrections (with evidence) applied over the
// generated signatures, for routines whose stack arguments Ghidra lost.
inline void apply_signature_overrides(std::map<std::uint32_t, Signature>& sigs, const char* path) {
    if (!path) return;
    std::ifstream in(path);
    std::string line;
    while (std::getline(in, line)) {
        if (line.rfind("0x", 0) != 0) continue;
        std::istringstream row(line);
        std::string entry, registers;
        unsigned returns = 0, params = 0;
        row >> entry >> returns >> params >> registers;
        auto& sig = sigs[static_cast<std::uint32_t>(std::stoul(entry, nullptr, 16))];
        sig.returns = returns != 0;
        sig.params = params;
        sig.registers = registers;
    }
}

// Functions records/functions.tsv claims as `matches` (or higher): the
// differential tests must prove every one of them. Those with "(machine)" as
// evidence need the whole machine running, and are proven by machine_diff.
inline std::set<std::uint32_t> load_expected(const char* path) {
    std::set<std::uint32_t> out;
    if (!path) return out;
    std::ifstream in(path);
    std::string line;
    while (std::getline(in, line)) {
        if (line.rfind("0x", 0) != 0) continue;
        std::istringstream row(line);
        std::string address, status, evidence;
        std::getline(row, address, '\t');
        std::getline(row, status, '\t');
        std::getline(row, evidence, '\t');
        if (evidence.find("(machine)") != std::string::npos) continue;
        if (status == "matches" || status == "integrated")
            out.insert(static_cast<std::uint32_t>(std::stoul(address, nullptr, 16)));
    }
    return out;
}

// Boundary values a quarter of the time, small values a quarter, else random.
inline Word interesting(std::mt19937& rng) {
    static constexpr Word small[] = {0, 1, 2, 3, 4, 5, 7, 8, 0x10, 0x7FFF, 0x8000, 0xFFFF, 0xFFFE};
    switch (rng() % 4) {
    case 0: return small[rng() % std::size(small)];
    case 1: return static_cast<Word>(rng() % 64);
    default: return static_cast<Word>(rng());
    }
}

// RAM for one trial: a third mostly-zero (the common "nothing pending" paths),
// the rest random.
inline std::vector<Word> trial_ram(std::mt19937& rng, unsigned trial) {
    std::vector<Word> ram(0x8000);
    const bool sparse = trial % 3 == 0;
    for (auto& w : ram) w = sparse ? (rng() % 8 == 0 ? interesting(rng) : 0) : interesting(rng);
    return ram;
}

// An argument that is a RAM object pointer half of the time.
inline Word argument(std::mt19937& rng) {
    return rng() % 2 ? static_cast<Word>(0x0100 + rng() % (0x2500 - 0x0100)) : interesting(rng);
}

// Coverage of an original function's own branches, and inputs that reach it.
// After the random trials, more trials are made by mutating inputs that
// reached new coverage: words the original read are set to small values (or
// nudged by one), arguments likewise. They stop once nothing new has been
// reached for a while. Only compared trials count as verified coverage.
struct Coverage {
    std::map<std::uint32_t, std::uint8_t> branches; // bit 0 taken, bit 1 not taken
    std::set<std::uint64_t> indirect;
    std::set<Word> compares; // values the code compares against (a mutation dictionary)
    [[nodiscard]] std::size_t size() const {
        std::size_t n = indirect.size();
        for (const auto& [_, bits] : branches) n += (bits & 1) + ((bits >> 1) & 1);
        return n;
    }
    bool merge(const Coverage& other) {
        const auto before = size();
        for (const auto& [a, bits] : other.branches) branches[a] |= bits;
        indirect.insert(other.indirect.begin(), other.indirect.end());
        compares.insert(other.compares.begin(), other.compares.end());
        return size() != before;
    }
    // Branches seen going only one way, of all seen.
    [[nodiscard]] std::pair<std::size_t, std::size_t> one_way() const {
        std::size_t n = 0;
        for (const auto& [_, bits] : branches) n += bits != 3;
        return {n, branches.size()};
    }
};

struct Input {
    std::vector<Word> ram;
    std::array<Word, 8> args{};
    std::array<Word, 9> more{}; // lifted functions: arguments 8.. and BP
    std::array<Word, 4> registers{};
    std::vector<std::uint32_t> reads; // RAM words the original read
    std::vector<std::tuple<std::uint32_t, Word, Word>> compares; // its compares: address, value, operand
};

inline constexpr unsigned SteeredTrialsMax = 12000;
inline constexpr unsigned SteeredPatience = 2000;

class Steering {
public:
    explicit Steering(std::uint32_t seed) : rng_(seed) {}
    // Record a run; returns whether it reached anything new.
    bool explored(const Input& input, const Coverage& run) {
        for (const Word v : run.compares)
            for (const Word d : {Word(v - 1), v, Word(v + 1)})
                if (dictionary_set_.insert(d).second) dictionary_.push_back(d);
        for (const auto& [a, bits] : run.branches) {
            frontier_.try_emplace(a, corpus_.size());
            for (unsigned dir = 1; dir <= 2; ++dir)
                if (bits & dir) {
                    auto& way = ways_[a * 4 + dir];
                    if (way.hits++ == 0) way.input = corpus_.size();
                }
        }
        if (!explored_.merge(run)) {
            // Not new, but keep it if it reaches a branch no kept input does.
            if (std::any_of(ways_.begin(), ways_.end(), [&](const auto& w) { return w.second.input == corpus_.size() && w.second.hits == 1; }) || std::any_of(frontier_.begin(), frontier_.end(),
                    [&](const auto& f) { return f.second == corpus_.size(); }))
                corpus_.push_back(input);
            return false;
        }
        corpus_.push_back(input);
        return true;
    }
    [[nodiscard]] bool has_corpus() const { return !corpus_.empty(); }
    // Worth more trials: a branch still goes one way, or a jump table may
    // have targets not yet reached.
    [[nodiscard]] bool open() const {
        return !corpus_.empty() && (explored_.one_way().first > 0 || !explored_.indirect.empty());
    }
    // A branch direction compared only a few times proves little about the
    // code behind it: more trials through it are wanted.
    static constexpr unsigned WantedHits = 24;
    [[nodiscard]] bool thin() const {
        return std::any_of(ways_.begin(), ways_.end(), [](const auto& w) { return w.second.hits < WantedHits; });
    }
    // An input that goes a rarely taken way, with a few other words changed.
    [[nodiscard]] Input revisit(unsigned params) {
        std::vector<std::size_t> rare;
        for (const auto& [_, w] : ways_)
            if (w.hits < WantedHits && w.input < corpus_.size()) rare.push_back(w.input);
        if (rare.empty()) return mutate(params);
        Input in = corpus_[rare[rng_() % rare.size()]];
        for (unsigned n = 1 + rng_() % 3; n-- > 0;) {
            const bool arg = params && (in.reads.empty() || rng_() % 4 == 0);
            if (!arg && in.reads.empty()) break;
            const unsigned k = arg ? rng_() % params : 0;
            Word& w = !arg ? in.ram[in.reads[rng_() % in.reads.size()]] : k < 8 ? in.args[k] : in.more[k - 8];
            w = rng_() % 2 ? interesting(rng_) : static_cast<Word>(rng_());
        }
        in.reads.clear();
        in.compares.clear();
        return in;
    }
    [[nodiscard]] const Coverage& explored() const { return explored_; }
    [[nodiscard]] std::size_t corpus_size() const { return corpus_.size(); }
    [[nodiscard]] std::size_t dictionary_size() const { return dictionary_.size(); }
    [[nodiscard]] Input mutate(unsigned params) {
        // Mostly start from an input that reaches a branch still going one
        // way: flipping it is the coverage that is missing.
        std::vector<std::pair<std::uint32_t, std::size_t>> open; // branch, input reaching it
        for (const auto& [a, bits] : explored_.branches)
            if (bits != 3)
                if (const auto f = frontier_.find(a); f != frontier_.end() && f->second < corpus_.size())
                    open.emplace_back(a, f->second);
        std::uint32_t target = 0;
        std::size_t base = rng_() % corpus_.size();
        if (!open.empty() && rng_() % 4 != 0) std::tie(target, base) = open[rng_() % open.size()];
        Input in = corpus_[base];
        // Input-to-state: a compare's value that is also an input word (an
        // argument or a RAM word read) is set to what it was compared with,
        // or one either side, which flips that compare.
        // The compare deciding a branch is just before it (a CMP with an
        // immediate word is two words long): prefer those for the target.
        std::vector<std::tuple<std::uint32_t, Word, Word>> near;
        for (const auto& c : in.compares)
            if (target && std::get<0>(c) < target && std::get<0>(c) + 3 >= target) near.push_back(c);
        const auto& compares = near.empty() ? in.compares : near;
        if (!compares.empty() && rng_() % 2 == 0) {
            // The value may be a masked field of the input word (flags & 0x7FFF,
            // a low byte): match under a mask and keep the other bits.
            static constexpr Word masks[] = {0xFFFF, 0x7FFF, 0x3FFF, 0x0FFF, 0x00FF, 0x003F, 0x000F};
            auto [at, value, operand] = compares[rng_() % compares.size()];
            (void)at;
            if (rng_() % 2) std::swap(value, operand); // either side may be the input
            std::vector<std::pair<Word*, Word>> sources;
            auto consider = [&](Word* w) {
                for (const Word m : masks)
                    if ((value & ~m) == 0 && (*w & m) == value) { sources.emplace_back(w, m); break; }
            };
            for (unsigned i = 0; i < params; ++i) consider(i < 8 ? &in.args[i] : &in.more[i - 8]);
            for (const auto a : in.reads) consider(&in.ram[a]);
            if (!sources.empty()) {
                const Word pick[] = {operand, Word(operand + 1), Word(operand - 1)};
                const auto [w, m] = sources[rng_() % sources.size()];
                *w = static_cast<Word>((*w & ~m) | (pick[rng_() % 3] & m));
                in.reads.clear();
                in.compares.clear();
                return in;
            }
        }
        // The value may be an input word plus a constant (m[p] - 0x65): move a
        // word by the distance between the two sides.
        if (!compares.empty() && (params || !in.reads.empty()) && rng_() % 3 == 0) {
            auto [at, value, operand] = compares[rng_() % compares.size()];
            (void)at;
            const Word by = static_cast<Word>(operand - value + (rng_() % 3) - 1 - (rng_() % 2 ? rng_() % 8 : 0));
            const bool arg = params && (in.reads.empty() || rng_() % 4 == 0);
            const unsigned k = arg ? rng_() % params : 0;
            Word& w = !arg ? in.ram[in.reads[rng_() % in.reads.size()]] : k < 8 ? in.args[k] : in.more[k - 8];
            w = static_cast<Word>(w + by);
            in.reads.clear();
            in.compares.clear();
            return in;
        }
        const unsigned changes = 1 + rng_() % 4;
        for (unsigned i = 0; i < changes; ++i) {
            if (!params && in.reads.empty()) break; // nothing it takes can change
            const bool arg = params && (in.reads.empty() || rng_() % 4 == 0);
            Word* w;
            if (arg) { const unsigned n = rng_() % params; w = n < 8 ? &in.args[n] : &in.more[n - 8]; }
            else {
                const auto a = in.reads[rng_() % in.reads.size()];
                w = &in.ram[a];
            }
            switch (rng_() % (dictionary_.empty() ? 5 : 7)) {
            case 5: case 6: *w = dictionary_[rng_() % dictionary_.size()]; break;
            case 0: ++*w; break;
            case 1: --*w; break;
            case 2: *w = static_cast<Word>(rng_() % 64); break;
            case 3: *w = static_cast<Word>(*w ^ (1u << (rng_() % 16))); break;
            // the last words before the 16-bit wrap: a far pointer there steps DS
            default: *w = rng_() % 4 ? interesting(rng_) : static_cast<Word>(0xFFFF - rng_() % 16); break;
            }
        }
        in.reads.clear();
        in.compares.clear();
        return in;
    }
private:
    std::mt19937 rng_;
    Coverage explored_;
    std::vector<Input> corpus_;
    std::vector<Word> dictionary_;
    std::set<Word> dictionary_set_;
    struct Way { unsigned hits{}; std::size_t input{}; };
    std::map<std::uint64_t, Way> ways_; // branch * 4 + direction
    std::map<std::uint32_t, std::size_t> frontier_; // branch -> first corpus input reaching it
};

// RAM addresses in a bus read log, deduplicated, without the original's own
// stack frame (lowest_sp, stack_top]: those words are its pushes, not inputs.
inline std::vector<std::uint32_t> ram_reads(const std::vector<std::uint32_t>& log, Word lowest_sp,
                                            Word stack_top) {
    std::vector<bool> seen(0x8000);
    std::vector<std::uint32_t> out;
    for (const auto a : log)
        if (a < 0x8000 && !(a > lowest_sp && a <= stack_top) && !seen[a]) {
            seen[a] = true;
            out.push_back(a);
        }
    return out;
}

} // namespace care::differential
