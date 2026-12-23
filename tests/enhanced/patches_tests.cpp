// Each change of the enhanced build against the original function over random
// memory: the same results, calls and memory, except in the case it is meant
// to change. (enhanced-rust/crates/game/tests/patches.rs is the same test.)
#include <care/enhanced/Patches.hpp>

#include <algorithm>
#include <cstdio>
#include <functional>
#include <map>
#include <random>

namespace {
using namespace care::lifted;
using Function = care::machine::NativeMachine::Function;
using Call = std::array<Word, 8>;

struct Machine {
    std::vector<Word> memory = std::vector<Word>(0x100000);
    std::vector<Call> calls;
    Cpu cpu;
    Machine() {
        cpu.memory = memory;
        cpu.user = this;
        cpu.dispatch = [](void* user, Cpu&, std::uint32_t target, Args a, Regs, bool) {
            auto& calls = static_cast<Machine*>(user)->calls;
            const auto n = static_cast<Word>(calls.size());
            calls.push_back({static_cast<Word>(target), a[0], a[1], a[2], a[3], a[4], a[5], a[6]});
            Word answer = 0;
            switch (target) {
            case 0x01C578: answer = std::array<Word, 4>{0xFFFF, 0x0012, 0x0113, 0x0214}[a[0] & 3]; break;
            case 0x01C709: answer = 0x0212; break;
            case 0x025B1F: answer = a[0] & 1; break;
            case 0x02BB0B: answer = a[0] % 50; break;
            case 0x0149BD: answer = 0x1000; break;
            case 0x00EEE8: answer = static_cast<Word>(100 + n); break;
            default: break;
            }
            return Regs{answer, static_cast<Word>(80 + n)};
        };
    }
    std::vector<Word> ram() const { return {memory.begin(), memory.begin() + 0x4000}; }
};

std::mt19937 rng{1};
Word any(unsigned below = 0x10000) { return static_cast<Word>(rng() % below); }
bool failed = false;
void expect(bool ok, const char* what) {
    if (!ok && !failed) std::printf("FAILED: %s\n", what);
    failed |= !ok;
}

using State = std::vector<Word>;
void compare(const char* name, std::uint32_t address, bool answers, const std::function<std::array<Word, 4>(State&)>& make,
             const std::function<bool(const State& start, const Machine& old, const Machine& now, Word result)>& check) {
    const auto find = [&](const auto& list) { return std::ranges::find(list, address, [](const auto& f) { return f.address; })->run; };
    const Function original = find(functions()), changed = find(care::enhanced::patches());
    Machine old, now;
    for (std::size_t i = 0x8000; i < old.memory.size(); ++i) old.memory[i] = now.memory[i] = any();
    unsigned shown = 0;
    for (int trial = 0; trial < 20'000 && !failed; ++trial) {
        State start(0x4000);
        for (auto& w : start) w = any();
        start[0x3D2F] = 0;
        const auto a = make(start);
        const Args args{{a[0], a[1], a[2], a[3]}, 4};
        const Regs in{any()};
        Word result[2];
        for (Machine* m : {&old, &now}) {
            std::ranges::copy(start, m->memory.begin());
            m->calls.clear();
            m->cpu.ds = 0;
            result[m == &now] = (m == &now ? changed : original)(m->cpu, args, in).r1;
        }
        if (check(start, old, now, result[1])) ++shown;
        else expect((!answers || result[0] == result[1]) && old.calls == now.calls && old.ram() == now.ram() && old.cpu.ds == now.cpu.ds, name);
    }
    expect(shown > 100, "the case is reached");
    std::printf("%s: shown %u times\n", name, shown);
}
} // namespace

int main() {
    compare("P0001 a full queue keeps its events", 0x02B224, false,
        [](State& m) -> std::array<Word, 4> { m[0x2176] = any(50); m[0x2177] = any(50); return {}; },
        [](const State& start, const Machine&, const Machine& now, Word) {
            const bool full = (start[0x2177] + 1) % 50 == start[0x2176];
            if (full) expect(now.ram() == start, "a full queue stays as it is");
            return full;
        });
    compare("P0002 a sound without a free record writes none", 0x0258EA, true,
        [](State& m) -> std::array<Word, 4> {
            for (int slot = 0; slot < 4; ++slot) {
                m[0x218D + slot] = any(2);
                m[0x2191 + slot] = any(8);
                m[0x2195 + slot] = any(2) ? any(4) : Word{0xFFFF};
                m[0x219E + 7 * slot] = std::array<Word, 4>{0xFFFF, 0x0212, 0x0333, 0x0333}[any(4)];
            }
            return {any(), any(), any(8), static_cast<Word>(any(4) | (any() & 0x8000))};
        },
        [](const State& start, const Machine& old, const Machine& now, Word result) {
            bool taken = std::ranges::any_of(old.calls, [](const Call& c) { return c[0] == 0xC709; });
            for (int slot = 0; slot < 4; ++slot) taken = taken && start[0x219E + 7 * slot] == 0x0333;
            if (taken) {
                expect(result == 0xFFFF && now.calls == old.calls, "no slot is the answer");
                expect(std::equal(&now.memory[0x2199], &now.memory[0x219C], &start[0x2199]) && now.memory[0x218C] == start[0x218C], "nothing is overwritten");
            }
            return taken;
        });
    compare("P0003 a jump starts where the character is", 0x01B390, true,
        [](State& m) -> std::array<Word, 4> {
            m[0x57] = static_cast<Word>(2 + any(6));
            m[0x58] = any(6);
            for (int i = 0; i < 4; ++i) m[0x1000 + i] = static_cast<Word>(std::array{20, 20, 300, 220}[i] + any(30));
            return {0x0800, any(2)};
        },
        [](const State& start, const Machine& old, const Machine& now, Word) {
            const bool shows = std::ranges::none_of(old.calls, [](const Call& c) { return c[0] == 0xEEE8; });
            if (shows) {
                const Call& jump = now.calls.back();
                expect(start[0x58] < start[0x57] - 2 && now.ram() == old.ram(), "only for those still waiting");
                expect(jump[0] == 0x8411 && jump[1] == 0x080B && jump[2] == 102 && jump[3] == 82, "from where 0x00EEE8 found it");
            }
            return shows;
        });
    return failed;
}
