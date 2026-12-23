#include <care/machine/Spg24x.hpp>

#include <care/audio/ImaAdpcm.hpp>

#include <algorithm>

namespace care::machine {
namespace {
constexpr std::uint64_t Never = Joystick::Never;

enum Io : Word {
    IoAData = 0x3D01, IoBData = 0x3D06, IoCData = 0x3D0B,
    TimebaseSetup = 0x3D10, TimebaseClear = 0x3D11, VerticalLine = 0x3D1C,
    IrqEnable = 0x3D21, IrqStatus = 0x3D22, AdcControl = 0x3D25, AdcData = 0x3D27,
    TvStandard = 0x3D2B, Random1 = 0x3D2C, Random2 = 0x3D2D, FiqSource = 0x3D2E,
    UartControl = 0x3D30, UartStatus = 0x3D31, UartTx = 0x3D35, UartRx = 0x3D36, UartFifo = 0x3D37,
    DmaSource = 0x3E00, DmaSegment = 0x3E01, DmaLength = 0x3E02, DmaTarget = 0x3E03,
    CurrentLine = 0x2838, VideoIrqEnable = 0x2862, VideoIrqStatus = 0x2863,
    SpriteDmaSource = 0x2870, SpriteDmaTarget = 0x2871, SpriteDmaLength = 0x2872,
    SpriteRam = 0x2C00,
};
enum Spu : Word {
    ChannelEnable = 0x3400, MainVolume, FiqEnable, FiqStatus, BeatBase, BeatCount,
    EnvelopeClock, // four registers, 4 bits a channel
    RampDown = 0x340A, ChannelStop, ZeroCross, SpuControl, Compressor, ChannelStatus,
    WaveInL, WaveInR, Repeat = 0x3414, EnvelopeMode, ToneRelease, EnvelopeIrq,
};
enum VoiceReg : unsigned {
    WaveAddress, Mode, LoopAddress, PanVolume, Envelope0, EnvelopeData, Envelope1, EnvelopeHigh,
    EnvelopeAddress, PreviousSample, EnvelopeLoop, Sample, AdpcmSelect = 13,
};
constexpr Word IrqUart = 0x0100, IrqExt1 = 0x0200, IrqExt2 = 0x1000, IrqAdc = 0x2000;
constexpr Word BatteryLevel = 0x0300; // what the game's own 0x02B2F1 classes as good
constexpr Word UsRegion = 0x000F, ShowIntro = 0x0010;
} // namespace

// ---- registers

Word Spg24x::read(Word a) {
    switch (a) {
    case IoAData: return gpio_read(0);
    case IoBData: return gpio_read(1);
    case IoCData: return gpio_read(2);
    case VerticalLine: case CurrentLine: return static_cast<Word>(now_ % FrameCycles / LineCycles);
    case TvStandard: return 0; // NTSC
    case Random1: case Random2: {
        const Word v = reg(a);
        reg(a) = static_cast<Word>(((v << 1) | (((v >> 14) ^ (v >> 13)) & 1)) & 0x7FFF);
        return v;
    }
    case UartRx:
        if (!rx_.empty()) {
            reg(UartRx) = rx_.front();
            rx_.pop_front();
            reg(UartStatus) &= static_cast<Word>(~0x0081);
            if (!rx_.empty() && rx_at_ == Never) rx_at_ = now_ + ByteCycles;
        }
        return reg(UartRx);
    case UartFifo: return static_cast<Word>((reg(a) & ~0x0070) | (rx_.empty() ? 0 : 0x0070));
    case DmaLength: return 0; // a transfer is over before the next instruction
    default: return reg(a);
    }
}

void Spg24x::write(Word a, Word v) {
    if (a >= 0x3D01 && a <= 0x3D0F) {
        const unsigned port = (a - 0x3D01) / 5, field = (a - 0x3D01) % 5;
        reg(static_cast<Word>(field == 0 ? a + 1 : a)) = v; // data writes go to the buffer
        gpio_changed(port);
        return;
    }
    if (a >= 0x3000 && a < 0x3200) {
        if ((a & 15) == PanVolume) v &= 0x7F7F;
        if ((a & 15) == EnvelopeData) v &= 0xFF7F;
        if ((a & 15) == AdpcmSelect) v &= 0xFE00;
        reg(a) = v;
        return;
    }
    if (a >= 0x3200 && a < 0x3400) {
        const unsigned field = a & 15;
        reg(a) = field < 4 ? v & 7 : v;
        if ((field == 0 || field == 4) && ((a >> 4) & 0x1F) < 16) voices_[(a >> 4) & 15].phase = 0;
        return;
    }
    switch (a) {
    // video
    case 0x2810: case 0x2816: reg(a) = v & 0x01FF; return;
    case 0x2811: case 0x2817: reg(a) = v & 0x00FF; return;
    case 0x282A: reg(a) = v & 3; return;
    case 0x2830: reg(a) = v & 0x00FF; return;
    case 0x2836: case 0x2837: reg(a) = v & 0x01FF; return;
    case CurrentLine: return;
    case VideoIrqEnable: reg(a) = v & 7; return;
    case VideoIrqStatus: reg(a) = static_cast<Word>(reg(a) & ~v); return;
    case SpriteDmaSource: reg(a) = v & 0x3FFF; return;
    case SpriteDmaTarget: reg(a) = v & 0x03FF; return;
    case SpriteDmaLength: sprite_dma(v & 0x3FF ? v & 0x3FF : 0x400); return;
    // system
    case TimebaseSetup: {
        static constexpr std::uint32_t slow1[] = {8, 16, 32, 64}, fast1[] = {12000, 24000, 40000, 40000};
        static constexpr std::uint32_t slow2[] = {128, 256, 512, 1024}, fast2[] = {105000, 210000, 420000, 840000};
        reg(a) = v;
        tmb1_every_ = Clock / (v & 16 ? fast1 : slow1)[v & 3];
        tmb2_every_ = Clock / (v & 16 ? fast2 : slow2)[(v >> 2) & 3];
        tmb1_at_ = now_ + tmb1_every_;
        tmb2_at_ = now_ + tmb2_every_;
        return;
    }
    case TimebaseClear: tick4k_ = 0; return;
    case IrqStatus:
        reg(a) = static_cast<Word>(reg(a) & ~v);
        if (rx_irq_ || tx_irq_) raise(IrqUart);
        return;
    case AdcControl: {
        const Word old = reg(a);
        reg(a) = v & static_cast<Word>(~0x2000);
        if (old & v & 0x2000) reg(IrqStatus) &= static_cast<Word>(~IrqAdc);
        if (!(v & 1)) { adc_at_ = Never; return; }
        reg(a) |= 0x2000;                    // ready, unless a conversion starts now
        if (!(old & 0x1000) && (v & 0x1000)) {
            reg(a) &= static_cast<Word>(~0x3000);
            reg(AdcData) &= 0x7FFF;
            adc_at_ = now_ + (16u << ((v >> 2) & 3));
        }
        return;
    }
    case 0x3D27: return;
    case Random1: case Random2: reg(a) = v & 0x7FFF; return;
    case UartControl: {
        const Word changed = reg(a) ^ v;
        reg(a) = v;
        if (!(v & 0x40)) { rx_.clear(); reg(UartRx) = 0; }
        if (changed & 0x80) {
            if (v & 0x80) reg(UartStatus) |= 2;
            else { reg(UartStatus) &= static_cast<Word>(~0x42); tx_at_ = Never; }
        }
        return;
    }
    case UartStatus:
        if (v & 1) { reg(a) &= static_cast<Word>(~1); rx_irq_ = false; }
        if (v & 2) { reg(a) &= static_cast<Word>(~2); tx_irq_ = false; }
        if (!rx_irq_ && !tx_irq_) reg(IrqStatus) &= static_cast<Word>(~IrqUart);
        return;
    case UartTx:
        reg(a) = v;
        if (reg(UartControl) & 0x80) {
            tx_at_ = now_ + ByteCycles;
            reg(UartStatus) = static_cast<Word>((reg(UartStatus) & ~2) | 0x40);
        }
        return;
    case UartRx: return;
    case UartFifo:
        if (v & 0x8000) { rx_.clear(); reg(UartRx) = 0; }
        reg(a) = static_cast<Word>((reg(a) & ~v & 0x6000) | (v & 7));
        return;
    case DmaLength: if (!(v & 0xC000)) system_dma(v); return;
    // sound
    case ChannelEnable: {
        const Word changed = reg(a) ^ v;
        reg(a) = v;
        for (unsigned c = 0; c < 16; ++c) {
            const Word bit = static_cast<Word>(1u << c);
            if (!(changed & bit)) continue;
            const bool playing = reg(ChannelStatus) & bit;
            if ((v & bit) && !playing && !(reg(ChannelStop) & bit)) start(c);
            else if (!(v & bit) && playing) stop(c);
        }
        return;
    }
    case MainVolume: reg(a) = v & 0x7F; return;
    case FiqStatus: case EnvelopeIrq: reg(a) = static_cast<Word>(reg(a) & ~v); return;
    case BeatBase: reg(a) = v & 0x7FF; beat_base_ = reg(a); return;
    case BeatCount: reg(a) = static_cast<Word>((reg(a) & ~v & 0x4000) | (v & 0xBFFF)); return;
    case EnvelopeClock: case EnvelopeClock + 1: case EnvelopeClock + 2: case EnvelopeClock + 3: {
        const Word changed = reg(a) ^ v;
        reg(a) = v;
        for (unsigned i = 0; i < 4; ++i)
            if ((changed >> (4 * i)) & 15) {
                const unsigned c = (a - EnvelopeClock) * 4 + i;
                voices_[c].envelope_ticks = envelope_period(c);
            }
        return;
    }
    case RampDown: {
        const Word old = reg(a);
        reg(a) = v & reg(ChannelStatus);
        for (unsigned c = 0; c < 16; ++c)
            if (((old ^ reg(a)) & v) >> c & 1) {
                static constexpr unsigned periods[] = {52, 208, 832, 3328, 13312, 53248, 106496, 106496};
                voices_[c].ramp_ticks = periods[reg(static_cast<Word>(0x3203 + c * 16)) & 7];
            }
        return;
    }
    case ChannelStop: {
        const Word old = reg(a);
        reg(a) = static_cast<Word>(old & ~v);
        for (unsigned c = 0; c < 16; ++c) {
            const Word bit = static_cast<Word>(1u << c);
            if ((old & v & bit) && (reg(ChannelEnable) & bit) && !(reg(ChannelStatus) & bit)) start(c);
        }
        return;
    }
    case SpuControl: reg(a) = v & 0x9FE8; return;
    case ChannelStatus: return;
    default: reg(a) = v; return;
    }
}

unsigned Spg24x::lines() const {
    unsigned out = 0;
    if (reg(VideoIrqEnable) & reg(VideoIrqStatus) & 7) out |= (reg(FiqSource) & 7) == 0 ? 0x100u : 1u << 0;
    const Word io = reg(IrqEnable) & reg(IrqStatus);
    if (io & 0x0C00) out |= 1u << 2;
    if (io & 0x6100) out |= 1u << 3;
    if ((reg(BeatCount) & 0xC000) == 0xC000) out |= 1u << 4;
    if (io & 0x1200) out |= 1u << 5;
    if (io & 0x0070) out |= 1u << 6;
    if (io & 0x008B) out |= 1u << 7;
    if (reg(FiqStatus)) out |= 0x100u;
    return out;
}

// ---- general-purpose pins

// Each port: data, buffer, direction (1 = output), attribute, special function.
Word Spg24x::gpio_read(unsigned port) {
    const Word base = static_cast<Word>(IoAData + port * 5);
    const Word dir = reg(static_cast<Word>(base + 2)), special = reg(static_cast<Word>(base + 4));
    const Word out = static_cast<Word>((reg(static_cast<Word>(base + 1)) ^ (dir & ~reg(static_cast<Word>(base + 3)))) & ~special);
    Word in = 0;
    if (port == 1) in = 0x00C8;      // restart, power on and power off not pressed (active low)
    if (port == 2) {
        const bool r0 = pads_[0].rts(), r1 = pads_[1].rts();
        in = static_cast<Word>(UsRegion | ShowIntro | 0x0020 | (r0 ? 0 : 0x0400) | (r1 ? 0 : 0x1000) | (r0 && r1 ? 0 : 0x2000));
    }
    return reg(base) = static_cast<Word>((out & dir) | (in & ~dir & ~special));
}

void Spg24x::gpio_changed(unsigned port) {
    const Word data = gpio_read(port);
    if (port != 2) return;
    const Word dir = reg(IoCData + 2) & static_cast<Word>(~reg(IoCData + 4));
    if (dir & 0x0100) pads_[0].select(data & 0x0100, *this);
    if (dir & 0x0200) pads_[1].select(data & 0x0200, *this);
}

// ---- DMA

void Spg24x::sprite_dma(Word length) {
    const std::uint32_t from = reg(SpriteDmaSource) & 0x3FFF, to = reg(SpriteDmaTarget);
    for (std::uint32_t i = 0; i < length && to + i < 0x400; ++i) m_[SpriteRam + to + i] = fetch(from + i);
    reg(SpriteDmaLength) = 0;
    if (reg(VideoIrqEnable) & 4) reg(VideoIrqStatus) |= 4;
}

void Spg24x::system_dma(Word length) {
    std::uint32_t from = (std::uint32_t{reg(DmaSegment)} & 0x3F) << 16 | reg(DmaSource);
    Word to = reg(DmaTarget) & 0x3FFF;
    for (Word i = 0; i < length; ++i, ++from, to = (to + 1) & 0x3FFF) {
        const Word v = fetch(from & 0x3FFFFF);
        if (is_register(to) && !(to >= 0x2900 && to < 0x3000)) write(to, v);
        else m_[to] = v;
    }
    reg(DmaSource) = static_cast<Word>(from);
    reg(DmaSegment) = (from >> 16) & 0x3F;
    reg(DmaTarget) = to;
}

// ---- time

void Spg24x::advance(std::uint64_t cycles) {
    const std::uint64_t until = now_ + cycles;
    for (;;) {
        const std::uint64_t at = std::min({next_blank_, next_sample_, tmb1_at_, tmb2_at_, tick4k_at_, tx_at_, rx_at_,
                                           adc_at_, pads_[0].next(), pads_[1].next()});
        if (at > until) break;
        now_ = std::max(now_, at);
        if (at == next_blank_) {
            next_blank_ += FrameCycles;
            ++frames_;
            if (reg(VideoIrqEnable) & 1) reg(VideoIrqStatus) |= 1;
        }
        if (at == next_sample_) { next_sample_ += SampleCycles; sample(); }
        if (at == tmb1_at_) { tmb1_at_ += tmb1_every_; raise(1); }
        if (at == tmb2_at_) { tmb2_at_ += tmb2_every_; raise(2); }
        if (at == tick4k_at_) {
            tick4k_at_ += Clock / 4096;
            ++tick4k_;
            raise(0x40);
            if (tick4k_ % 2 == 0) raise(0x20);
            if (tick4k_ % 4 == 0) raise(0x10);
            if (tick4k_ % 1024 == 0) raise(0x08);
        }
        if (at == tx_at_) {
            tx_at_ = Never;
            reg(UartStatus) = static_cast<Word>((reg(UartStatus) | 2) & ~0x40);
            if (reg(UartControl) & 2) { tx_irq_ = true; raise(IrqUart); }
            const auto byte = static_cast<std::uint8_t>(reg(UartTx));
            pads_[0].received(byte, *this);
            pads_[1].received(byte, *this);
        }
        if (at == rx_at_) {
            rx_at_ = Never;
            if (!rx_.empty()) {
                reg(UartStatus) |= 0x81;
                if (reg(UartControl) & 1) { rx_irq_ = true; raise(IrqUart); }
            }
        }
        if (at == adc_at_) {
            adc_at_ = Never;
            reg(AdcData) = BatteryLevel | 0x8000;
            reg(AdcControl) |= 0x2000;
            if (reg(AdcControl) & 0x0200) raise(IrqAdc);
        }
        for (auto& p : pads_) if (p.next() <= now_) p.run(*this);
    }
    now_ = until;
}

void Spg24x::extint(unsigned port, bool on) {
    const Word bit = port == 0 ? IrqExt1 : IrqExt2;
    if (on) raise(bit);
    else reg(IrqStatus) &= static_cast<Word>(~bit);
}

void Spg24x::uart_receive(std::uint8_t byte) {
    if (!(reg(UartControl) & 0x40) || rx_.size() >= 8) return;
    rx_.push_back(byte);
    if (rx_at_ == Never) rx_at_ = now_; // the joystick already took the byte's time
}

// ---- sound

unsigned Spg24x::envelope_period(unsigned c) const {
    const unsigned clock = reg(static_cast<Word>(EnvelopeClock + c / 4)) >> (4 * (c % 4)) & 15;
    return 4u << std::min(clock, 11u);
}

void Spg24x::start(unsigned c) {
    reg(ChannelStatus) |= static_cast<Word>(1u << c);
    Voice& v = voices_[c];
    const unsigned ticks = v.envelope_ticks;
    v = Voice{};
    v.envelope_ticks = ticks;
    v.envelope = (std::uint32_t{voice_reg(c, EnvelopeHigh)} & 0x3F) << 16 | voice_reg(c, EnvelopeAddress);
    voice_reg(c, EnvelopeData) = static_cast<Word>((voice_reg(c, EnvelopeData) & 0x7F) | (voice_reg(c, Envelope1) & 0xFF) << 8);
}

void Spg24x::stop(unsigned c) {
    const Word keep = static_cast<Word>(~(1u << c));
    reg(ChannelStatus) &= keep;
    reg(ToneRelease) &= keep;
    reg(RampDown) &= keep;
    voice_reg(c, Mode) &= 0x7FFF;
}

void Spg24x::finish(unsigned c) {
    reg(ChannelStop) |= static_cast<Word>(1u << c);
    stop(c);
}

void Spg24x::beat() {
    if (beat_base_ > 0) --beat_base_;
    if (beat_base_ != 0) return;
    beat_base_ = reg(BeatBase);
    Word count = reg(BeatCount) & 0x3FFF;
    if (count > 0) reg(BeatCount) = static_cast<Word>((reg(BeatCount) & 0xC000) | --count);
    if (count == 0 && (reg(BeatCount) & 0x8000)) reg(BeatCount) |= 0x4000;
}

// One tick of the current sound's word stream; false when the sound ended.
bool Spg24x::fetch_sample(unsigned c) {
    Voice& v = voices_[c];
    Word& mode = voice_reg(c, Mode);
    Word& out = voice_reg(c, Sample);
    const auto address = [&] { return (std::uint32_t{mode} & 0x3F) << 16 | voice_reg(c, WaveAddress); };
    const auto next_word = [&] {
        const std::uint32_t a = address() + 1;
        voice_reg(c, WaveAddress) = static_cast<Word>(a);
        mode = static_cast<Word>((mode & ~0x3F) | ((a >> 16) & 0x3F));
    };
    voice_reg(c, PreviousSample) = out;
    const unsigned tone = (mode >> 12) & 3; // 0 software, 1 one-shot, 2-3 looped
    const bool adpcm = mode & 0x8000, adpcm36 = voice_reg(c, AdpcmSelect) & 0x8000, wide = mode & 0x4000;
    const auto end = [&] { // the 0xFFFF mark
        if (tone == 1) { finish(c); return false; }
        voice_reg(c, WaveAddress) = voice_reg(c, LoopAddress);
        mode = static_cast<Word>((mode & ~0x3F) | ((mode >> 6) & 0x3F));
        v.shift = 0;
        return true;
    };
    if (adpcm36 && tone != 0 && v.remaining == 0) {
        v.header = fetch(address());
        v.remaining = 8;
        next_word();
    }
    Word raw = tone ? fetch(address()) : out;
    unsigned bits = 16;
    if (adpcm || adpcm36) {
        bits = 4;
        if (tone && raw == 0xFFFF) {
            if (!end()) return false;
            mode &= 0x7FFF; // an ADPCM attack loops into plain samples
        } else {
            const auto nibble = static_cast<std::uint8_t>(raw >> v.shift & 15);
            if (adpcm36) {
                const int filter = static_cast<int>((v.header >> 4 & 0x3F) ^ 0x20) - 0x20;
                int s = static_cast<std::int16_t>(nibble << 12) >> (v.header & 15);
                s = static_cast<std::int16_t>(s + ((v.history[0] * filter + 32) >> 12));
                v.history = {s, v.history[0]};
                out = static_cast<Word>(s ^ 0x8000);
            } else {
                care::audio::ImaDecoderState ima{v.predictor, v.step};
                out = static_cast<Word>(ima.decode_nibble(nibble) ^ 0x8000);
                v.predictor = ima.predictor;
                v.step = ima.step_index;
            }
        }
    } else if (wide) {
        if (tone && raw == 0xFFFF) { if (!end()) return false; }
        else out = raw;
    } else {
        bits = 8;
        if (tone) {
            raw = v.shift ? static_cast<Word>(raw & 0xFF00) : static_cast<Word>(raw << 8);
            raw |= raw >> 8;
            if (raw == 0xFFFF) { if (!end()) return false; }
            else out = raw;
        }
    }
    v.shift += bits;
    if (v.shift >= 16) {
        v.shift = 0;
        next_word();
        if (adpcm36 && v.remaining) --v.remaining;
    }
    return true;
}

bool Spg24x::step(unsigned c) {
    Voice& v = voices_[c];
    const std::uint32_t rate = (std::uint32_t{reg(static_cast<Word>(0x3200 + c * 16))} & 7) << 16 | reg(static_cast<Word>(0x3204 + c * 16));
    v.phase += rate * 4; // the accumulator runs at 281,250 Hz, four times the mixer
    while (v.phase >= 1u << 19) {
        v.phase -= 1u << 19;
        if (!fetch_sample(c)) return false;
    }
    return true;
}

void Spg24x::ramp_down(unsigned c) {
    static constexpr unsigned periods[] = {52, 208, 832, 3328, 13312, 53248, 106496, 106496};
    Word& data = voice_reg(c, EnvelopeData);
    const int level = (data & 0x7F) - (voice_reg(c, EnvelopeLoop) >> 9);
    if (level <= 0) { finish(c); return; }
    data = static_cast<Word>((data & 0xFF00) | level);
    voices_[c].ramp_ticks = periods[reg(static_cast<Word>(0x3203 + c * 16)) & 7];
}

void Spg24x::envelope(unsigned c) {
    Voice& v = voices_[c];
    Word& data = voice_reg(c, EnvelopeData);
    unsigned count = data >> 8;
    if (count > 0) data = static_cast<Word>((data & 0xFF) | --count << 8);
    if (count != 0) return;
    const Word e = voice_reg(c, Envelope0);
    const int target = e >> 8 & 0x7F, by = e & 0x7F;
    int level = data & 0x7F;
    if (level != target) {
        if (e & 0x80) {
            level = std::max(level - by, 0);
            if (level < target) level = target;
            if (level == 0) { finish(c); return; }
        } else level = std::min(level + by, target);
    }
    if (level == target) {
        const Word e1 = voice_reg(c, Envelope1);
        const unsigned left = ((e1 >> 9) - 1) & 0x7F;
        if (!(e1 & 0x100)) {
            voice_reg(c, Envelope0) = fetch(v.envelope);
            voice_reg(c, Envelope1) = fetch(v.envelope + 1);
            v.envelope += 2;
        } else if (left == 0) {
            voice_reg(c, Envelope0) = fetch(v.envelope);
            voice_reg(c, Envelope1) = fetch(v.envelope + 1);
            voice_reg(c, EnvelopeLoop) = fetch(v.envelope + 2);
            v.envelope = ((std::uint32_t{voice_reg(c, EnvelopeHigh)} & 0x3F) << 16 | voice_reg(c, EnvelopeAddress)) +
                         (voice_reg(c, EnvelopeLoop) & 0x1FF);
        } else voice_reg(c, Envelope1) = static_cast<Word>((e1 & 0x1FF) | left << 9);
    }
    data = static_cast<Word>(level | (voice_reg(c, Envelope1) & 0xFF) << 8);
}

void Spg24x::sample() {
    if (++beat_divider_ == 4) { beat_divider_ = 0; beat(); }
    int left = 0, right = 0;
    for (unsigned c = 0; c < 16; ++c) {
        const Word bit = static_cast<Word>(1u << c);
        if (!(reg(ChannelStatus) & bit) || !step(c)) continue;
        Voice& v = voices_[c];
        if (record_audio) {
            int s = static_cast<std::int16_t>(voice_reg(c, Sample) ^ 0x8000);
            if (!(reg(SpuControl) & 0x0200)) {
                const int before = static_cast<std::int16_t>(voice_reg(c, PreviousSample) ^ 0x8000);
                const int f = static_cast<int>(v.phase >> 11); // 0..255
                s = (before * (256 - f) + s * f) >> 8;
            }
            s = s * (voice_reg(c, EnvelopeData) & 0x7F) >> 7;
            const int volume = voice_reg(c, PanVolume) & 0x7F, pan = voice_reg(c, PanVolume) >> 8 & 0x7F;
            left += s * ((pan < 0x40 ? 0x7F : (0x7F - pan) * 2) * volume) >> 14;
            right += s * ((pan < 0x40 ? pan * 2 : 0x7F) * volume) >> 14;
        }
        if (reg(RampDown) & bit) {
            if (v.ramp_ticks > 0) --v.ramp_ticks;
            if (v.ramp_ticks == 0) ramp_down(c);
        } else if (!(reg(EnvelopeMode) & bit)) {
            if (v.envelope_ticks > 0) --v.envelope_ticks;
            if (v.envelope_ticks == 0) { envelope(c); v.envelope_ticks = envelope_period(c); }
        }
    }
    if (!record_audio) return;
    const int shift = (reg(SpuControl) >> 6 & 3) == 0 ? 4 : 2;
    for (const int total : {left, right})
        audio.push_back(static_cast<std::int16_t>(std::clamp((total >> shift) * reg(MainVolume) >> 7, -32768, 32767)));
}

// ---- joysticks

std::uint64_t Joystick::next() const { return std::min({send_at_, give_up_at_, idle_at_}); }

void Joystick::queue(std::uint8_t byte, Spg24x& chip) {
    idle_at_ = Never;
    const bool first = out_.empty();
    if (out_.size() >= 16) return;
    out_.push_back(byte);
    if (!first) return;
    rts_ = true;
    if (selected_) { sending_ = true; send_at_ = chip.now() + Spg24x::ByteCycles; }
    else give_up_at_ = chip.now() + Spg24x::Clock / 2;
    chip.extint(port_, true);
}

void Joystick::report(bool all, Spg24x& chip) {
    const PadInput was = sent_, in = now_;
    sent_ = now_;
    stale_ = false;
    if (all || in.up != was.up || in.down != was.down) queue(in.up ? 0x87 : in.down ? 0x8F : 0x80, chip);
    if (all || in.left != was.left || in.right != was.right) queue(in.left ? 0xCF : in.right ? 0xC7 : 0xC0, chip);
    if (all || in.colors != was.colors) queue(static_cast<std::uint8_t>(0x90 | (in.colors & 15)), chip);
    if (all || in.buttons != was.buttons) {
        for (unsigned i = 0; i < 4; ++i)
            if ((in.buttons & ~(all ? 0 : was.buttons)) >> i & 1) queue(static_cast<std::uint8_t>(0xA1 + i), chip);
        if (!in.buttons) queue(0xA0, chip);
    }
}

void Joystick::set(const PadInput& in, Spg24x& chip) {
    if (in == now_) return;
    now_ = in;
    if (!connected_) return;
    if (out_.empty()) report(false, chip);
    else stale_ = true;
}

void Joystick::select(bool on, Spg24x& chip) {
    if (on == selected_) return;
    selected_ = on;
    if (on && !out_.empty() && !sending_) {
        give_up_at_ = Never;
        sending_ = true;
        send_at_ = chip.now() + Spg24x::ByteCycles;
    }
}

void Joystick::received(std::uint8_t byte, Spg24x& chip) {
    if (!plugged_ || !selected_ || ((byte & 0xF0) != 0x70 && (byte & 0xF0) != 0xB0)) return;
    probes_[0] = (byte & 0xF0) == 0x70 ? 0 : probes_[1];
    probes_[1] = byte;
    queue(static_cast<std::uint8_t>(0xB0 | (((probes_[0] + probes_[1] + 0x0F) & 0x0F) ^ 5)), chip);
}

void Joystick::run(Spg24x& chip) {
    const std::uint64_t now = chip.now();
    if (send_at_ <= now) {
        send_at_ = Never;
        chip.uart_receive(out_.front());
        out_.pop_front();
        if (out_.empty()) {
            // Everything heard: now the console knows this joystick, and gets
            // whatever changed meanwhile (all of it the first time).
            const bool first = !connected_;
            connected_ = true;
            if (first) report(true, chip);
            else if (stale_) report(false, chip);
            if (out_.empty()) idle_at_ = now + Spg24x::Clock;
        }
        if (out_.empty()) {
            sending_ = false;
            rts_ = false;
            chip.extint(port_, false);
        } else if (selected_) { sending_ = true; send_at_ = now + Spg24x::ByteCycles; }
        else sending_ = false;
    }
    if (give_up_at_ <= now) { // nobody selected it
        give_up_at_ = Never;
        out_.clear();
        connected_ = false;
        probes_ = {};
        rts_ = false;
        chip.extint(port_, false);
        queue(0x55, chip);
    }
    if (idle_at_ <= now) { idle_at_ = Never; queue(0x55, chip); }
}

} // namespace care::machine
