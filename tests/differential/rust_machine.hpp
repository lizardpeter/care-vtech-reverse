#pragma once
// The Rust game (enhanced-rust, through crates/bridge) with the interface of
// care::machine::NativeMachine that machine_diff uses.
#include <care/machine/NativeMachine.hpp>

#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <vector>

extern "C" {
struct Bridge;
Bridge* care_new(const std::uint8_t* rom, std::size_t bytes, bool faithful, bool (*on_call)(void*, std::uint32_t), void* user);
void care_free(Bridge*);
bool care_run_frame(Bridge*, std::uint32_t* why);
std::uint16_t* care_memory(const Bridge*);
std::uint64_t care_frames(const Bridge*);
void care_set_pad(const Bridge*, std::uint32_t player, std::uint32_t held);
const std::int16_t* care_take_audio(Bridge*, std::size_t* count);
}

namespace care::differential {

class RustMachine {
public:
    explicit RustMachine(const std::vector<std::uint16_t>& cartridge)
        : game_(care_new(reinterpret_cast<const std::uint8_t*>(cartridge.data()), cartridge.size() * 2, true, called, this)) {
        if (!game_) throw std::runtime_error("the Rust game refused the cartridge");
    }
    ~RustMachine() { care_free(game_); }
    RustMachine(const RustMachine&) = delete;
    RustMachine& operator=(const RustMachine&) = delete;

    std::function<void(std::uint32_t)> on_call, on_interrupt; // the second is never called

    // Until on_call throws; what it threw is thrown on from here.
    void run() {
        std::uint32_t why = 0;
        while (care_run_frame(game_, &why)) {}
        if (thrown_) std::rethrow_exception(thrown_);
        throw machine::Stopped(why, "the Rust game stopped at 0x" + std::to_string(why));
    }
    std::span<std::uint16_t> memory() { return {care_memory(game_), 0x400000}; }
    std::span<const std::int16_t> take_audio() {
        std::size_t n = 0;
        const auto* p = care_take_audio(game_, &n);
        return {p, n};
    }
    [[nodiscard]] std::uint64_t calls() const { return calls_; }
    [[nodiscard]] std::uint16_t lowest_sp() const { return 0x2560; } // below any depth seen
    struct Chip {
        Bridge* game;
        [[nodiscard]] std::uint64_t frames() const { return care_frames(game); }
        void set_pad(unsigned player, const machine::PadInput& in) const {
            care_set_pad(game, player, static_cast<std::uint32_t>(in.up | in.down << 1 | in.left << 2 | in.right << 3) |
                                           std::uint32_t{in.colors} << 4 | std::uint32_t{in.buttons} << 8);
        }
    };
    [[nodiscard]] Chip chip() const { return {game_}; }

private:
    static bool called(void* user, std::uint32_t target) {
        auto& self = *static_cast<RustMachine*>(user);
        ++self.calls_;
        try { self.on_call(target); }
        catch (...) { self.thrown_ = std::current_exception(); return false; }
        return true;
    }
    Bridge* game_;
    std::uint64_t calls_{};
    std::exception_ptr thrown_;
};

} // namespace care::differential
