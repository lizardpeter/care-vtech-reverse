#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

#include <care/platform/StartupResourceVm.hpp>
#include <care/rom/WordView.hpp>

namespace care::platform {

struct StartupVmLoadPalette final {
    std::uint16_t palette_id{};
    std::vector<std::uint16_t> transparent_entry_indices{};
};

struct StartupVmWritePaletteEntry final {
    StartupVmPaletteWrite write{};
};

struct StartupVmPaletteTransition final {
    StartupVmOpcode opcode{};
};

struct StartupVmConfigurePage final {
    StartupVmOpcode opcode{};
    std::uint16_t parameter{};
    StartupVmPageAction action{};
};

struct StartupVmServiceDelay final {
    std::uint16_t count{};
};

struct StartupVmFarJumpInstruction final {
    StartupVmFarJump raw_operands{};
};

struct StartupVmWaitTicks final {
    StartupVmTickWait wait{};
};

struct StartupVmStoreLocalState final {
    std::uint16_t value{};
};

struct StartupVmFillPalette final {
    StartupVmPaletteFill fill{};
};

struct StartupVmEnd final {};

using StartupVmDecodedPayload = std::variant<
    StartupVmLoadPalette,
    StartupVmWritePaletteEntry,
    StartupVmPaletteTransition,
    StartupVmConfigurePage,
    StartupVmServiceDelay,
    StartupVmFarJumpInstruction,
    StartupVmWaitTicks,
    StartupVmStoreLocalState,
    StartupVmFillPalette,
    StartupVmEnd
>;

struct StartupVmDecodedInstruction final {
    std::uint32_t opcode_word{};
    std::uint32_t next_word{};
    StartupVmDecodedPayload payload{};
};

enum class StartupVmDecodeError : std::uint8_t {
    None,
    OutsideRom,
    UnknownOpcode,
    UnresolvedOperandContract,
    UnterminatedPaletteIndexList,
};

struct StartupVmDecodeResult final {
    std::vector<StartupVmDecodedInstruction> instructions{};
    StartupVmDecodeError error{StartupVmDecodeError::None};
    std::uint32_t error_word{};
    std::uint16_t raw_opcode{};

    [[nodiscard]] bool ok() const noexcept {
        return error == StartupVmDecodeError::None;
    }
};

[[nodiscard]] inline std::optional<std::uint16_t>
startup_vm_read_word(const care::rom::WordView& rom, std::uint32_t word) noexcept {
    return rom.word(word);
}

[[nodiscard]] inline StartupVmDecodeResult
decode_startup_vm_script(
    const care::rom::WordView& rom,
    std::uint32_t start_word,
    std::size_t max_instructions = 4096
) {
    StartupVmDecodeResult result{};
    auto pc = start_word;

    const auto require_word = [&](std::uint32_t word) -> std::optional<std::uint16_t> {
        return startup_vm_read_word(rom, word);
    };

    for (std::size_t step = 0; step < max_instructions; ++step) {
        const auto raw = require_word(pc);
        if (!raw) {
            result.error = StartupVmDecodeError::OutsideRom;
            result.error_word = pc;
            return result;
        }

        if (*raw == StartupVmEndWord) {
            result.instructions.push_back({
                .opcode_word = pc,
                .next_word = pc + 1U,
                .payload = StartupVmEnd{},
            });
            return result;
        }

        if (*raw < static_cast<std::uint16_t>(StartupVmOpcode::LoadPalette)
            || *raw > static_cast<std::uint16_t>(StartupVmOpcode::FillPalette)) {
            result.error = StartupVmDecodeError::UnknownOpcode;
            result.error_word = pc;
            result.raw_opcode = *raw;
            return result;
        }

        const auto opcode = static_cast<StartupVmOpcode>(*raw);
        const auto opcode_word = pc;
        ++pc;

        switch (opcode) {
        case StartupVmOpcode::LoadPalette: {
            const auto palette_id = require_word(pc++);
            if (!palette_id) {
                result.error = StartupVmDecodeError::OutsideRom;
                result.error_word = pc - 1U;
                return result;
            }

            std::vector<std::uint16_t> transparent{};
            for (;;) {
                const auto entry = require_word(pc++);
                if (!entry) {
                    result.error = StartupVmDecodeError::UnterminatedPaletteIndexList;
                    result.error_word = pc - 1U;
                    return result;
                }
                if (*entry == StartupVmEndWord) {
                    break;
                }
                transparent.push_back(*entry);
            }

            result.instructions.push_back({
                .opcode_word = opcode_word,
                .next_word = pc,
                .payload = StartupVmLoadPalette{
                    .palette_id = *palette_id,
                    .transparent_entry_indices = std::move(transparent),
                },
            });
            break;
        }

        case StartupVmOpcode::WritePaletteEntry: {
            const auto index = require_word(pc++);
            const auto value = require_word(pc++);
            if (!index || !value) {
                result.error = StartupVmDecodeError::OutsideRom;
                result.error_word = pc - 1U;
                return result;
            }
            result.instructions.push_back({
                .opcode_word = opcode_word,
                .next_word = pc,
                .payload = StartupVmWritePaletteEntry{
                    .write = {.index = *index, .value = *value},
                },
            });
            break;
        }

        case StartupVmOpcode::PaletteTransitionA:
        case StartupVmOpcode::PaletteTransitionB:
            result.instructions.push_back({
                .opcode_word = opcode_word,
                .next_word = pc,
                .payload = StartupVmPaletteTransition{.opcode = opcode},
            });
            break;

        case StartupVmOpcode::ConfigurePage2:
        case StartupVmOpcode::ConfigurePage1: {
            const auto parameter = require_word(pc++);
            if (!parameter) {
                result.error = StartupVmDecodeError::OutsideRom;
                result.error_word = pc - 1U;
                return result;
            }
            result.instructions.push_back({
                .opcode_word = opcode_word,
                .next_word = pc,
                .payload = StartupVmConfigurePage{
                    .opcode = opcode,
                    .parameter = *parameter,
                    .action = startup_vm_page_action(*parameter),
                },
            });
            break;
        }

        case StartupVmOpcode::ServiceDelay: {
            const auto count = require_word(pc++);
            if (!count) {
                result.error = StartupVmDecodeError::OutsideRom;
                result.error_word = pc - 1U;
                return result;
            }
            result.instructions.push_back({
                .opcode_word = opcode_word,
                .next_word = pc,
                .payload = StartupVmServiceDelay{.count = *count},
            });
            break;
        }

        case StartupVmOpcode::FarJump: {
            const auto word0 = require_word(pc++);
            const auto word1 = require_word(pc++);
            if (!word0 || !word1) {
                result.error = StartupVmDecodeError::OutsideRom;
                result.error_word = pc - 1U;
                return result;
            }
            result.instructions.push_back({
                .opcode_word = opcode_word,
                .next_word = pc,
                .payload = StartupVmFarJumpInstruction{
                    .raw_operands = {.word0 = *word0, .word1 = *word1},
                },
            });
            // Do not follow the jump. Its serialized segment/offset polarity
            // is intentionally unresolved.
            return result;
        }

        case StartupVmOpcode::WaitTicks: {
            const auto duration = require_word(pc++);
            if (!duration) {
                result.error = StartupVmDecodeError::OutsideRom;
                result.error_word = pc - 1U;
                return result;
            }
            result.instructions.push_back({
                .opcode_word = opcode_word,
                .next_word = pc,
                .payload = StartupVmWaitTicks{
                    .wait = {.duration_ticks = *duration},
                },
            });
            break;
        }

        case StartupVmOpcode::StoreLocalState: {
            const auto value = require_word(pc++);
            if (!value) {
                result.error = StartupVmDecodeError::OutsideRom;
                result.error_word = pc - 1U;
                return result;
            }
            result.instructions.push_back({
                .opcode_word = opcode_word,
                .next_word = pc,
                .payload = StartupVmStoreLocalState{.value = *value},
            });
            break;
        }

        case StartupVmOpcode::FillPalette: {
            const auto color = require_word(pc++);
            if (!color) {
                result.error = StartupVmDecodeError::OutsideRom;
                result.error_word = pc - 1U;
                return result;
            }
            result.instructions.push_back({
                .opcode_word = opcode_word,
                .next_word = pc,
                .payload = StartupVmFillPalette{
                    .fill = {.color_word = *color},
                },
            });
            break;
        }

        case StartupVmOpcode::ResourceObjectList:
        case StartupVmOpcode::Service258EA:
        case StartupVmOpcode::IoService:
            result.error = StartupVmDecodeError::UnresolvedOperandContract;
            result.error_word = opcode_word;
            result.raw_opcode = *raw;
            return result;
        }
    }

    result.error = StartupVmDecodeError::OutsideRom;
    result.error_word = pc;
    return result;
}

} // namespace care::platform
