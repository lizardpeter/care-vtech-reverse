// The game without a window: runs the native machine from reset for a number
// of frames, with scripted joysticks, and writes pictures and sound.
//
//   care_game <care.bin> --frames N [--script input.txt | random:SEED] [--draw-every N] [--shot-every N]
//             [--shot F]... [--ram yes] [--out directory] [--wav file.wav]
//
// --ram yes writes the RAM beside every picture, for enhanced-rust's own renderer to draw it too.
#include <care/machine/InputScript.hpp>
#include <care/machine/NativeMachine.hpp>
#include <care/machine/Picture.hpp>

#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>

namespace {
using namespace care::machine;
struct Finished {};

std::vector<Word> load(const char* path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error(std::string("cannot read ") + path);
    const std::vector<char> bytes{std::istreambuf_iterator<char>(in), {}};
    std::vector<Word> words(bytes.size() / 2);
    for (std::size_t i = 0; i < words.size(); ++i)
        words[i] = static_cast<Word>(static_cast<unsigned char>(bytes[2 * i]) | static_cast<unsigned char>(bytes[2 * i + 1]) << 8);
    return words;
}

void write_wav(const std::string& path, const std::vector<std::int16_t>& samples) {
    constexpr std::uint32_t rate = 70'312;
    const auto size = static_cast<std::uint32_t>(samples.size() * 2);
    std::ofstream out(path, std::ios::binary);
    const auto u32 = [&](std::uint32_t v) { for (int i = 0; i < 4; ++i) out.put(static_cast<char>(v >> 8 * i)); };
    const auto u16 = [&](std::uint16_t v) { out.put(static_cast<char>(v)); out.put(static_cast<char>(v >> 8)); };
    out << "RIFF"; u32(36 + size); out << "WAVEfmt "; u32(16); u16(1); u16(2); u32(rate); u32(rate * 4); u16(4); u16(16);
    out << "data"; u32(size);
    for (const auto s : samples) u16(static_cast<std::uint16_t>(s));
}
} // namespace

int main(int argc, char** argv) try {
    std::uint64_t frames = 600, every = 0;
    std::set<std::uint64_t> shots;
    std::vector<ScriptedInput> script;
    std::string out = ".", wav, input;
    bool ram = false;
    std::uint64_t drawn = 0; // draw every so many frames, only to see that it can be
    if (argc < 2) { std::fprintf(stderr, "usage: %s <care.bin> --frames N [--script f] [--shot-every N] [--shot F] [--out dir] [--wav f]\n", argv[0]); return 2; }
    for (int i = 2; i + 1 < argc; i += 2) {
        const std::string o = argv[i];
        if (o == "--frames") frames = std::stoull(argv[i + 1]);
        else if (o == "--script") input = argv[i + 1];
        else if (o == "--draw-every") drawn = std::stoull(argv[i + 1]);
        else if (o == "--shot-every") every = std::stoull(argv[i + 1]);
        else if (o == "--shot") shots.insert(std::stoull(argv[i + 1]));
        else if (o == "--out") out = argv[i + 1];
        else if (o == "--ram") ram = true;
        else if (o == "--wav") wav = argv[i + 1];
        else throw std::runtime_error("unknown option " + o);
    }
    if (!input.empty()) script = input_script(input, frames);
    std::filesystem::create_directories(out);
    NativeMachine game(load(argv[1]));
    game.chip().record_audio = !wav.empty();
    Picture picture(game.memory());
    std::size_t next = 0;
    int status = 0;
    std::map<std::string, unsigned> undrawn;
    const auto began = std::chrono::steady_clock::now();
    game.on_frame = [&] {
        const std::uint64_t f = game.chip().frames();
        while (next < script.size() && script[next].frame <= f) { game.chip().set_pad(script[next].player, script[next].pad); ++next; }
        if (drawn && f % drawn == 0 && !picture.draw() && ++undrawn[picture.why()] == 1)
            std::printf("frame %llu, mode %02X: %s\n", static_cast<unsigned long long>(f), static_cast<unsigned>(game.memory()[0x21FE]), picture.why().c_str());
        if ((every && f % every == 0) || shots.count(f)) {
            if (!picture.draw()) { std::printf("frame %llu: %s\n", static_cast<unsigned long long>(f), picture.why().c_str()); status = 1; }
            char name[32];
            std::snprintf(name, sizeof name, "/frame_%06llu.ppm", static_cast<unsigned long long>(f));
            std::ofstream ppm(out + name, std::ios::binary);
            ppm << "P6\n" << Picture::Width << ' ' << Picture::Height << "\n255\n";
            ppm.write(reinterpret_cast<const char*>(picture.rgb().data()), static_cast<std::streamsize>(picture.rgb().size()));
            if (ram) {
                std::snprintf(name, sizeof name, "/frame_%06llu.ram", static_cast<unsigned long long>(f));
                std::ofstream words(out + name, std::ios::binary);
                for (std::uint32_t a = 0; a < 0x8000; ++a) words.put(static_cast<char>(game.memory()[a])).put(static_cast<char>(game.memory()[a] >> 8));
            }
        }
        if (f >= frames) throw Finished{};
    };
    try { game.run(); }
    catch (const Finished&) {}
    catch (const Stopped& s) { std::printf("stopped: %s\n", s.what()); status = 1; }
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
    for (const auto& [why, n] : undrawn) { std::printf("not drawn %u times: %s\n", n, why.c_str()); status = 1; }
    if (!wav.empty()) write_wav(wav, game.chip().audio);
    std::printf("%llu frames, mode %02X, %llu calls, %.2f s\n", static_cast<unsigned long long>(game.chip().frames()),
                static_cast<unsigned>(game.memory()[0x21FE]), static_cast<unsigned long long>(game.calls()), seconds);
    return status;
} catch (const std::exception& e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 2;
}
