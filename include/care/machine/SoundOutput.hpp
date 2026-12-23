#pragma once
// The sound chip's 70,312.5 Hz stereo as the 48 kHz a host device plays.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <mutex>
#include <span>
#include <vector>

namespace care::machine {

class SoundOutput {
public:
    static constexpr std::uint32_t Rate = 48'000;

    // Takes all of `chip` (interleaved stereo) and empties it. Every output
    // sample is the average of the input it covers.
    void take(std::vector<std::int16_t>& chip) {
        const std::scoped_lock lock(mutex_);
        for (std::size_t i = 0; i + 1 < chip.size(); i += 2) {
            double left = 1.0; // how much of this input sample is still to place
            while (left > 1e-12) {
                const double part = std::min(left, Step - filled_);
                sum_[0] += part * chip[i];
                sum_[1] += part * chip[i + 1];
                filled_ += part;
                left -= part;
                if (Step - filled_ < 1e-12) {
                    for (double& s : sum_) { ready_.push_back(static_cast<std::int16_t>(s / Step)); s = 0; }
                    filled_ = 0;
                }
            }
        }
        chip.clear();
        // The host fell behind (a stalled window): keep the delay short.
        constexpr std::size_t limit = Rate / 5 * 2, keep = Rate / 20 * 2;
        if (ready_.size() > limit) ready_.erase(ready_.begin(), ready_.end() - static_cast<std::ptrdiff_t>(keep));
    }

    // For the device: silence once nothing is ready.
    void render(std::span<std::int16_t> out) {
        const std::scoped_lock lock(mutex_);
        const std::size_t n = std::min(out.size(), ready_.size());
        std::copy_n(ready_.begin(), n, out.begin());
        ready_.erase(ready_.begin(), ready_.begin() + static_cast<std::ptrdiff_t>(n));
        std::fill(out.begin() + static_cast<std::ptrdiff_t>(n), out.end(), std::int16_t{0});
    }

private:
    static constexpr double Step = 70'312.5 / Rate;
    std::mutex mutex_;
    std::deque<std::int16_t> ready_;
    double sum_[2]{}, filled_{};
};

} // namespace care::machine
