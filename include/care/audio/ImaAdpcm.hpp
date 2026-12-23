#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace care::audio {

inline constexpr std::array<int, 8> ImaIndexTable{
    -1, -1, -1, -1, 2, 4, 6, 8,
};

inline constexpr std::array<int, 89> ImaStepTable{
    7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,
    73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,
    449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,
    2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,
    7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,
    24623,27086,29794,32767,
};

struct ImaDecoderState final {
    int predictor{};
    int step_index{};

    [[nodiscard]] constexpr std::int16_t decode_nibble(std::uint8_t nibble) noexcept {
        nibble &= 0x0F;

        const int step = ImaStepTable[static_cast<std::size_t>(step_index)];
        int diff = step >> 3;
        if ((nibble & 0x01U) != 0) diff += step >> 2;
        if ((nibble & 0x02U) != 0) diff += step >> 1;
        if ((nibble & 0x04U) != 0) diff += step;

        predictor += (nibble & 0x08U) != 0 ? -diff : diff;
        predictor = std::clamp(predictor, -32768, 32767);

        step_index += ImaIndexTable[nibble & 0x07U];
        step_index = std::clamp(step_index, 0, 88);

        return static_cast<std::int16_t>(predictor);
    }
};

// Care Bears SunplusTech.02 voice/SFX payloads use standard mono IMA ADPCM.
// Retail/vgmstream ordering is low nibble first, then high nibble, with an
// initial predictor of zero and step index zero for every object.
[[nodiscard]] inline std::vector<std::int16_t>
decode_voice_ima(std::span<const std::uint8_t> payload) {
    ImaDecoderState state{};
    std::vector<std::int16_t> samples;
    samples.reserve(payload.size() * 2U);

    for (const std::uint8_t byte : payload) {
        samples.push_back(state.decode_nibble(byte & 0x0FU));
        samples.push_back(state.decode_nibble(byte >> 4U));
    }

    return samples;
}

} // namespace care::audio
