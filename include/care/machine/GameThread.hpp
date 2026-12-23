#pragma once
// The native machine on a thread of its own, at the console's speed, for a
// window: give it the joysticks, take its latest picture and its sound.
#include <care/machine/NativeMachine.hpp>
#include <care/machine/Picture.hpp>
#include <care/machine/SoundOutput.hpp>

#include <array>
#include <chrono>
#include <cstdint>
#include <functional>
#include <mutex>
#include <span>
#include <string>
#include <thread>
#include <vector>

namespace care::machine {

class GameThread {
public:
    static constexpr unsigned Width = Picture::Width, Height = Picture::Height;

    // `each_frame` runs on the game's thread after every frame (to feed the
    // sound device, say). `replace`: see NativeMachine.
    GameThread(std::vector<Word> cartridge, bool two_players, std::function<void(SoundOutput&)> each_frame = {},
               std::span<const HandWritten> replace = {})
        : each_frame_(std::move(each_frame)), replace_(replace),
          thread_([this, two_players, rom = std::move(cartridge)](std::stop_token stop) { play(stop, rom, two_players); }) {}

    void set_pad(unsigned player, const PadInput& in) {
        const std::scoped_lock lock(mutex_);
        if (player < 2) pads_[player] = in;
    }
    // The latest picture as 0x00RRGGBB; false when it is the one already taken.
    bool take_picture(std::span<std::uint32_t> out) {
        const std::scoped_lock lock(mutex_);
        if (!fresh_ || out.size() < picture_.size()) return false;
        std::copy(picture_.begin(), picture_.end(), out.begin());
        fresh_ = false;
        return true;
    }
    // Why the game ended; empty while it runs.
    [[nodiscard]] std::string stopped() const { const std::scoped_lock lock(mutex_); return stopped_; }
    [[nodiscard]] std::uint64_t frames() const { const std::scoped_lock lock(mutex_); return frames_; }
    [[nodiscard]] Word mode() const { const std::scoped_lock lock(mutex_); return mode_; }
    [[nodiscard]] SoundOutput& sound() { return sound_; }

private:
    struct Quit {};
    void play(const std::stop_token& stop, const std::vector<Word>& rom, bool two_players) {
        using Clock = std::chrono::steady_clock;
        constexpr auto period = std::chrono::nanoseconds(Spg24x::FrameCycles * 1'000'000'000 / Spg24x::Clock);
        std::string why;
        try {
            NativeMachine game(rom);
            game.replace(replace_);
            game.chip().record_audio = true;
            if (!two_players) game.chip().unplug_pad(1);
            Picture picture(game.memory());
            auto due = Clock::now();
            game.on_frame = [&] {
                if (stop.stop_requested()) throw Quit{};
                picture.draw();
                sound_.take(game.chip().audio);
                {
                    const std::scoped_lock lock(mutex_);
                    const auto rgb = picture.rgb();
                    for (std::size_t i = 0; i < picture_.size(); ++i)
                        picture_[i] = static_cast<std::uint32_t>(rgb[3 * i] << 16 | rgb[3 * i + 1] << 8 | rgb[3 * i + 2]);
                    fresh_ = true;
                    frames_ = game.chip().frames();
                    mode_ = game.memory()[0x21FE];
                    for (unsigned p = 0; p < (two_players ? 2u : 1u); ++p) game.chip().set_pad(p, pads_[p]);
                }
                if (each_frame_) each_frame_(sound_);
                due += period;
                const auto now = Clock::now();
                if (due < now - 5 * period) due = now; // after a stall, do not race
                std::this_thread::sleep_until(due);
            };
            game.run();
        } catch (const Quit&) { why = "closed";
        } catch (const std::exception& e) { why = e.what(); }
        const std::scoped_lock lock(mutex_);
        stopped_ = why;
    }

    mutable std::mutex mutex_;
    std::array<PadInput, 2> pads_{};
    std::vector<std::uint32_t> picture_ = std::vector<std::uint32_t>(Width * Height);
    bool fresh_{};
    std::uint64_t frames_{};
    Word mode_{};
    std::string stopped_;
    SoundOutput sound_;
    std::function<void(SoundOutput&)> each_frame_;
    std::span<const HandWritten> replace_;
    std::jthread thread_; // last: it uses the rest
};

} // namespace care::machine
