#include <care/machine/NativeMachine.hpp>

#include <care/runtime/RetailSystemRom.hpp>

#include <algorithm>
#include <cstdio>

namespace care::machine {
namespace {
constexpr std::size_t SpaceWords = 0x400000, CodeWords = 0x30000;
constexpr Word StackTop = 0x271F;

std::string at(std::uint32_t address, const char* what) {
    char text[80];
    std::snprintf(text, sizeof text, "%s 0x%06X", what, static_cast<unsigned>(address));
    return text;
}
} // namespace

NativeMachine::NativeMachine(std::span<const Word> cartridge) : memory_(SpaceWords), chip_(memory_), functions_(CodeWords) {
    std::copy_n(cartridge.begin() + std::min<std::size_t>(cartridge.size(), 0x8000),
                std::min(cartridge.size(), SpaceWords) - std::min<std::size_t>(cartridge.size(), 0x8000), memory_.begin() + 0x8000);
    static_cast<void>(runtime::startup::GameCompatibleSystemRom::install(memory_)); // the space is large enough
    for (const auto& e : lifted::functions()) functions_[e.address] = e.run;
    replace(hand_written());
    cpu_.memory = memory_;
    cpu_.sp = StackTop;
    cpu_.user = this;
    cpu_.dispatch = dispatch;
    cpu_.on_spin = [](void* user, lifted::Cpu&) {
        auto& self = *static_cast<NativeMachine*>(user);
        wait_passes(self);
        self.frame_passed();
    };
    cpu_.io_read = [](void* user, Word a) { return static_cast<NativeMachine*>(user)->chip_.read(a); };
    cpu_.io_write = [](void* user, Word a, Word v) { static_cast<NativeMachine*>(user)->chip_.write(a, v); };
}

void NativeMachine::replace(std::span<const HandWritten> functions) {
    for (const auto& f : functions) functions_[f.address] = f.run;
}

void NativeMachine::run() {
    for (;;) {
        cpu_.sp = StackTop;
        cpu_.ds = 0;
        cpu_.irq = cpu_.fiq = in_irq_ = in_fiq_ = false;
        try {
            enter(memory_[ResetVector], {}, {});
            throw Stopped(memory_[ResetVector], "the reset code returned");
        } catch (const Restart&) {
        }
    }
}

void NativeMachine::frame_passed() {
    if (frame_ == chip_.frames() || in_irq_ || in_fiq_) return;
    frame_ = chip_.frames();
    if (on_frame) on_frame();
}

lifted::Regs NativeMachine::dispatch(void* user, lifted::Cpu& cpu, std::uint32_t target, lifted::Args args, lifted::Regs in, bool) {
    auto& self = *static_cast<NativeMachine*>(user);
    const Word sp = cpu.sp;
    cpu.sp = static_cast<Word>(sp - args.count); // where the caller pushed them
    call_passes(self);
    self.frame_passed();
    ++self.calls_;
    if (cpu.sp < self.lowest_sp_) self.lowest_sp_ = cpu.sp;
    if (self.on_call) self.on_call(target);
    cpu.sp = static_cast<Word>(cpu.sp - 2);      // return PC and SR
    const lifted::Regs out = self.enter(target, args, in);
    cpu.sp = sp;
    return out;
}

lifted::Regs NativeMachine::enter(std::uint32_t target, const lifted::Args& args, const lifted::Regs& in) {
    const Function f = target < functions_.size() ? functions_[target] : nullptr;
    if (!f) throw Stopped(target, at(target, "no C++ for the function at"));
    return f(cpu_, args, in);
}

void NativeMachine::interrupt(std::uint32_t vector) {
    const Word sp = cpu_.sp, ds = cpu_.ds;
    bool& active = vector == FiqVector ? in_fiq_ : in_irq_;
    active = true;
    cpu_.sp = static_cast<Word>(sp - 2);
    if (on_interrupt) on_interrupt(memory_[vector]);
    enter(memory_[vector], {}, {});
    cpu_.sp = sp;
    cpu_.ds = ds;
    active = false;
}

} // namespace care::machine
