#pragma once
// The SPG24x hardware the cartridge talks to: video interrupt and sprite DMA,
// timebases, GPIO, UART, ADC, system DMA, the 16-channel sound processor, and
// the two V.Smile joysticks on the UART.
//
// Registers live in the shared word space (0x2800..0x3FFF), so the renderer
// and the game code see the same words; read() and write() add what the chip
// does beyond storing a word. Time is in 27 MHz cycles and only moves in
// advance(), so a run is a pure function of its inputs: two machines given the
// same calls stay identical. Behaviour was checked against the SPG2xx
// documentation and MAME's drivers (not copied).
#include <array>
#include <cstdint>
#include <deque>
#include <span>
#include <vector>

namespace care::machine {

using Word = std::uint16_t;

struct PadInput {
    bool up{}, down{}, left{}, right{};
    std::uint8_t colors{};  // bit 0 green, 1 blue, 2 yellow, 3 red
    std::uint8_t buttons{}; // bit 0 OK, 1 quit, 2 help, 3 ABC
    bool operator==(const PadInput&) const = default;
};

class Spg24x;

// A joystick: raises RTS when it has bytes, sends them while selected, says
// 0x55 when idle and answers the console's probes.
class Joystick {
public:
    static constexpr std::uint64_t Never = ~std::uint64_t{0};
    explicit Joystick(unsigned port = 0) : port_(port) {}
    // Before the game starts: without a joystick in the port nothing answers.
    void unplug() { idle_at_ = Never; plugged_ = false; }
    void set(const PadInput& in, Spg24x& chip);
    void select(bool on, Spg24x& chip);
    void received(std::uint8_t byte, Spg24x& chip);
    [[nodiscard]] std::uint64_t next() const;
    void run(Spg24x& chip); // whatever is due now
    [[nodiscard]] bool rts() const { return rts_; }
private:
    void queue(std::uint8_t byte, Spg24x& chip);
    void report(bool everything, Spg24x& chip);
    unsigned port_;
    PadInput now_{}, sent_{};
    std::deque<std::uint8_t> out_;
    std::array<std::uint8_t, 2> probes_{};
    bool plugged_{true}, selected_{}, sending_{}, connected_{}, stale_{true}, rts_{};
    std::uint64_t send_at_{Never}, give_up_at_{Never}, idle_at_{27'000'000};
};

class Spg24x {
public:
    static constexpr std::uint64_t Clock = 27'000'000;
    static constexpr std::uint64_t LineCycles = 1716, Lines = 262, FrameCycles = LineCycles * Lines;
    static constexpr std::uint64_t SampleCycles = 384; // the mixer runs at 70,312.5 Hz
    static constexpr Word DisplayLines = 240;

    explicit Spg24x(std::span<Word> memory) : m_(memory) {}

    [[nodiscard]] static constexpr bool is_register(Word a) { return a >= 0x2800 && a < 0x4000; }
    [[nodiscard]] Word read(Word address);
    void write(Word address, Word value);

    void advance(std::uint64_t cycles);
    // The interrupt lines as a mask: bit n is IRQn, bit 8 is FIQ.
    [[nodiscard]] unsigned lines() const;

    void unplug_pad(unsigned player) { if (player < 2) pads_[player].unplug(); }
    void set_pad(unsigned player, const PadInput& in) { if (player < 2) pads_[player].set(in, *this); }

    [[nodiscard]] std::uint64_t now() const { return now_; }
    [[nodiscard]] std::uint64_t frames() const { return frames_; } // vertical blanks so far
    // Mixed stereo at 70,312.5 Hz, appended when `record_audio` is set.
    bool record_audio{};
    std::vector<std::int16_t> audio;

    // For Joystick
    void extint(unsigned port, bool on);
    void uart_receive(std::uint8_t byte);
    static constexpr std::uint64_t ByteCycles = Clock * 10 / 9600;

private:
    struct Voice {
        std::uint32_t phase{};        // 19-bit accumulator
        std::uint32_t envelope{};     // word address of the next envelope entry
        unsigned shift{};             // bit position in the current word
        unsigned envelope_ticks{}, ramp_ticks{};
        int predictor{}, step{};      // IMA ADPCM
        std::array<int, 2> history{}; // ADPCM36
        unsigned header{}, remaining{};
    };

    [[nodiscard]] Word& reg(Word a) { return m_[a]; }
    [[nodiscard]] Word reg(Word a) const { return m_[a]; }
    [[nodiscard]] Word fetch(std::uint32_t a) const { return a < m_.size() ? m_[a] : Word{0}; }

    [[nodiscard]] Word gpio_read(unsigned port);
    void gpio_changed(unsigned port);
    void sprite_dma(Word length);
    void system_dma(Word length);
    void raise(Word bits) { reg(0x3D22) = static_cast<Word>(reg(0x3D22) | bits); }

    void sample();
    void beat();
    void start(unsigned channel);
    void stop(unsigned channel);
    void finish(unsigned channel); // a sound that ended by itself
    bool step(unsigned channel);
    bool fetch_sample(unsigned channel);
    void envelope(unsigned channel);
    void ramp_down(unsigned channel);
    [[nodiscard]] unsigned envelope_period(unsigned channel) const;
    [[nodiscard]] Word& voice_reg(unsigned channel, unsigned index) { return m_[0x3000 + channel * 16 + index]; }

    std::span<Word> m_;
    std::uint64_t now_{}, frames_{};
    std::uint64_t next_blank_{LineCycles * DisplayLines}, next_sample_{SampleCycles};
    std::uint64_t tmb1_at_{Joystick::Never}, tmb2_at_{Joystick::Never}, tmb1_every_{}, tmb2_every_{};
    std::uint64_t tick4k_at_{Clock / 4096};
    unsigned tick4k_{};
    std::uint64_t tx_at_{Joystick::Never}, rx_at_{Joystick::Never}, adc_at_{Joystick::Never};
    std::deque<std::uint8_t> rx_;
    bool rx_irq_{}, tx_irq_{};
    std::array<Joystick, 2> pads_{Joystick{0}, Joystick{1}};
    std::array<Voice, 16> voices_{};
    unsigned beat_base_{}, beat_divider_{};
};

} // namespace care::machine
