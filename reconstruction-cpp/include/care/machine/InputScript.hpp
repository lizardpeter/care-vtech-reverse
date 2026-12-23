#pragma once
// Joystick input for tests and recordings, one change per line:
//   frame player buttons...
// From that frame on the player's joystick (0 or 1) holds exactly those:
// up down left right ok quit help abc green blue yellow red.
#include <care/machine/Spg24x.hpp>

#include <cstdint>
#include <fstream>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace care::machine {

struct ScriptedInput { std::uint64_t frame{}; unsigned player{}; PadInput pad; };

inline std::vector<ScriptedInput> load_script(const char* path) {
    std::vector<ScriptedInput> out;
    std::ifstream in(path);
    if (!in) throw std::runtime_error(std::string("cannot read ") + path);
    for (std::string line; std::getline(in, line);) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream words(line);
        ScriptedInput i;
        words >> i.frame >> i.player;
        for (std::string w; words >> w;) {
            if (w == "up") i.pad.up = true;
            else if (w == "down") i.pad.down = true;
            else if (w == "left") i.pad.left = true;
            else if (w == "right") i.pad.right = true;
            else if (w == "ok") i.pad.buttons |= 1;
            else if (w == "quit") i.pad.buttons |= 2;
            else if (w == "help") i.pad.buttons |= 4;
            else if (w == "abc") i.pad.buttons |= 8;
            else if (w == "green") i.pad.colors |= 1;
            else if (w == "blue") i.pad.colors |= 2;
            else if (w == "yellow") i.pad.colors |= 4;
            else if (w == "red") i.pad.colors |= 8;
            else throw std::runtime_error("unknown button " + w);
        }
        out.push_back(i);
    }
    return out;
}


// Someone pressing buttons at random, two players from time to time: mostly
// directions and OK, seldom quit.
inline std::vector<ScriptedInput> random_script(std::uint32_t seed, std::uint64_t frames) {
    std::mt19937 rng(seed);
    std::vector<ScriptedInput> out;
    const bool two = seed % 3 == 0;
    for (std::uint64_t f = 200 + rng() % 200; f < frames; f += 2 + rng() % 40) {
        ScriptedInput i{f, two && rng() % 3 == 0 ? 1u : 0u, {}};
        switch (rng() % 16) {
        case 0: case 1: i.pad.up = true; break;
        case 2: case 3: i.pad.down = true; break;
        case 4: case 5: i.pad.left = true; break;
        case 6: case 7: i.pad.right = true; break;
        case 8: case 9: case 10: i.pad.buttons = 1; break;
        case 11: i.pad.colors = static_cast<std::uint8_t>(1u << rng() % 4); break;
        case 12: i.pad.buttons = rng() % 4 == 0 ? 2 : 4; break;
        case 13: i.pad.buttons = rng() % 4 == 0 ? 8 : 1; break;
        case 14: i.pad.up = true; (rng() % 2 ? i.pad.left : i.pad.right) = true; break;
        default: break;
        }
        out.push_back(i);
        out.push_back({f + 1 + rng() % (rng() % 4 == 0 ? 90 : 12), i.player, {}});
        f = out.back().frame;
    }
    return out;
}


// A file, or `random:SEED`.
inline std::vector<ScriptedInput> input_script(const std::string& what, std::uint64_t frames) {
    return what.starts_with("random:") ? random_script(static_cast<std::uint32_t>(std::stoul(what.substr(7))), frames) : load_script(what.c_str());
}

} // namespace care::machine
