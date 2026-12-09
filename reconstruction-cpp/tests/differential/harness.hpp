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

// Functions records/functions.tsv claims as `matches` (or higher): the
// differential tests must prove every one of them.
inline std::set<std::uint32_t> load_expected(const char* path) {
    std::set<std::uint32_t> out;
    if (!path) return out;
    std::ifstream in(path);
    std::string line;
    while (std::getline(in, line)) {
        if (line.rfind("0x", 0) != 0) continue;
        std::istringstream row(line);
        std::string address, status;
        std::getline(row, address, '\t');
        std::getline(row, status, '\t');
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

} // namespace care::differential
