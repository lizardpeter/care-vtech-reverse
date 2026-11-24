#pragma once
#include <care/runtime/RetailStartupCore.hpp>
#include <optional>

namespace care::runtime::startup {
// Native host interrupt-delivery policy, not a CPU interpreter. IRQ/FIQ
// acceptance is separate from SPG2xx MMIO enable bits. Actual delivery,
// ordering, latency and ISR execution remain unimplemented.
enum class InterruptMask : std::uint8_t { Off=0, Irq=1, Fiq=2, Both=3 };
struct InterruptControl {
    std::optional<InterruptMask> accepted;
    // 0x025C33, original words 0x025C3D/3F/41/43: F143/F140/F141/F142.
    // Other mask values leave the acceptance state unchanged.
    constexpr void apply_025C33(Word raw) noexcept {
        switch(raw){
        case 0:accepted=InterruptMask::Off;break;
        case 1:accepted=InterruptMask::Irq;break;
        case 0x10:accepted=InterruptMask::Fiq;break;
        case 0x11:accepted=InterruptMask::Both;break;
        default:break;
        }
    }
    constexpr bool irq_enabled() const noexcept {
        return accepted && (static_cast<unsigned>(*accepted)&1);
    }
    constexpr bool fiq_enabled() const noexcept {
        return accepted && (static_cast<unsigned>(*accepted)&2);
    }
    // 0x025C91 starts with F140, saves the previous RAM[220B] in R2,
    // writes the supplied mask, invokes 25C33, then returns old mask in R1.
    // Only the proven low return word is exposed by the native ABI.
    constexpr Word exchange_025C91(Word& raw,Word next) noexcept {
        accepted=InterruptMask::Off;
        const Word old=raw;raw=next;apply_025C33(raw);return old;
    }
    constexpr std::optional<Word> query(std::uint32_t target,Word raw) const noexcept {
        switch(target){
        case 0x025C45:return raw&1;
        case 0x025C49:return raw&0x10;
        case 0x025C8E:return raw;
        default:return std::nullopt;
        }
    }
    constexpr bool modify(std::uint32_t target,Word& raw) noexcept {
        Word next{};
        switch(target){
        case 0x025C4D:next=raw|1;break;
        case 0x025C58:next=raw&0xFFFE;break;
        case 0x025C65:next=raw|0x10;break;
        case 0x025C70:next=raw&0xFFEF;break;
        case 0x025C7D:next=0;break;
        case 0x025C84:next=0x11;break;
        default:return false;
        }
        (void)exchange_025C91(raw,next);return true;
    }
};
} // namespace care::runtime::startup
