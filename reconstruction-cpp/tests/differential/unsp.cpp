#include "unsp.hpp"

#include <cstdio>

namespace care::differential {
namespace {
std::string hex(std::uint32_t v, int width = 4) {
    char text[16];
    std::snprintf(text, sizeof text, "%0*X", width, static_cast<unsigned>(v));
    return text;
}
} // namespace

Word Bus::read(std::uint32_t address) {
    address &= 0x3FFFFF;
    if (read_log) read_log->push_back(address);
    if (address == DataSegmentRegister && cpu) return cpu->ds();
    if (!space.empty()) {
        if (chip && address < 0x8000 && machine::Spg24x::is_register(static_cast<Word>(address))) return chip->read(static_cast<Word>(address));
        return space[address];
    }
    if (address < ram.size()) return ram[address];
    const auto& image = shared_rom ? *shared_rom : rom;
    if (address < image.size()) return image[address];
    return 0; // open bus beyond the cartridge image
}

void Bus::write(std::uint32_t address, Word value) {
    address &= 0x3FFFFF;
    if (address < ram.size()) {
        if (address >= guard_low && address <= guard_high) guard_hit = true;
        if (!space.empty()) {
            ++stores;
            if (chip && address != DataSegmentRegister && machine::Spg24x::is_register(static_cast<Word>(address))) chip->write(static_cast<Word>(address), value);
            else space[address] = value;
        } else ram[address] = value;
        if (address == DataSegmentRegister && cpu) cpu->set_ds(value);
        return;
    }
    // The cartridge ignores writes; count them so a test can tell when an
    // input drove the code outside RAM.
    ++ignored_writes;
}

bool Unsp::fail(std::string why) {
    if (!bus_.fault) bus_.fault = std::move(why);
    return false;
}

void Unsp::add_lpc(std::uint32_t delta) noexcept {
    const std::uint32_t next = (lpc() + delta) & 0x3FFFFF;
    r[PC] = static_cast<Word>(next);
    r[SR] = static_cast<Word>((r[SR] & ~0x3F) | (next >> 16));
}

Word Unsp::fetch() noexcept {
    auto* log = bus_.read_log; // instruction fetches are not data reads
    bus_.read_log = nullptr;
    const Word w = bus_.read(lpc());
    bus_.read_log = log;
    add_lpc(1);
    return w;
}

void Unsp::push(Word value, Word& sp, bool stack_derived) {
    mark(sp, stack_derived);
    bus_.write(sp, value);
    sp = static_cast<Word>(sp - 1);
    if (&sp == &r[SP] && sp < lowest_sp) lowest_sp = sp;
}

Word Unsp::pop(Word& sp) {
    sp = static_cast<Word>(sp + 1);
    return bus_.read(sp);
}

void Unsp::set_nz(std::uint32_t value) noexcept {
    r[SR] &= static_cast<Word>(~(N | Z));
    if (value & 0x8000) r[SR] |= N;
    if ((value & 0xFFFF) == 0) r[SR] |= Z;
}

// a + b (+carry) where the caller has already complemented b for subtraction.
// S is the signed "less than" flag: carry-out differs from the sign of a^b.
void Unsp::set_nzsc(std::uint32_t value, Word a, Word b) noexcept {
    r[SR] &= static_cast<Word>(~(N | Z | S | C));
    const bool carry = (value >> 16) & 1;
    if (carry != (((a ^ b) >> 15) & 1)) r[SR] |= S;
    if (value & 0x8000) r[SR] |= N;
    if ((value & 0xFFFF) == 0) r[SR] |= Z;
    if (carry) r[SR] |= C;
}

bool Unsp::jump(Word op) {
    const unsigned cond = op >> 12;
    const Word sr = r[SR];
    const bool n = sr & N, z = sr & Z, s = sr & S, c = sr & C;
    bool taken = false;
    switch (cond) {
    case 0: taken = !c; break;            // JB  (borrow)
    case 1: taken = c; break;             // JAE
    case 2: taken = !s; break;            // JGE
    case 3: taken = s; break;             // JL
    case 4: taken = !z; break;            // JNE
    case 5: taken = z; break;             // JE
    case 6: taken = !n; break;            // JPL
    case 7: taken = n; break;             // JMI
    case 8: taken = !(!z && c); break;    // JBE
    case 9: taken = !z && c; break;       // JA
    case 10: taken = z || s; break;       // JLE
    case 11: taken = !z && !s; break;     // JG
    case 12: taken = n == s; break;       // JVC
    case 13: taken = n != s; break;       // JVS
    case 14: taken = true; break;         // JMP
    default: return fail("bad jump " + hex(op));
    }
    if (branch_log && depth_ == 0 && cond != 14) (*branch_log)[lpc() - 1] |= taken ? 1 : 2;
    if (taken) {
        const std::uint32_t imm = op & 0x3F;
        add_lpc(((op >> 6) & 7) == 0 ? imm : (0u - imm));
    }
    return true;
}

bool Unsp::alu(Word op) {
    const unsigned op0 = op >> 12, opa = (op >> 9) & 7, op1 = (op >> 6) & 7;
    const unsigned opn = (op >> 3) & 7, opb = op & 7;

    if (op1 == 2) {
        if (op0 == 0xD) { // PUSH rA-(n-1)..rA to [rB]
            if (opn > opa + 1) return fail("push register range " + hex(op));
            unsigned reg = opa;
            for (unsigned i = 0; i < opn; ++i, --reg) push(r[reg], r[opb], derived(reg));
            return true;
        }
        if (op0 == 0x9) {
            if (op == 0x9A98) {
                if (!on_reti) return fail("RETI at " + hex(lpc() - 1, 6));
                r[SR] = pop(r[SP]);
                r[PC] = pop(r[SP]);
                on_reti();
                return true;
            }
            if ((op & 0xFFF8) == 0x9A90 && opb != SP && on_far_jump) on_far_jump();
            // `pop sr, pc <- [rB]` from a pointer other than SP: a far call through
            // a (SR, PC) slot, the return address having been pushed by hand.
            if ((op & 0xFFF8) == 0x9A90 && opb != SP && depth_ == 0 && on_slot_call) {
                const Word sr = bus_.read(static_cast<Word>(r[opb] + 1)), pc = bus_.read(static_cast<Word>(r[opb] + 2));
                if (r[opb] + 2u > lowest_sp && r[opb] < stack_top_) stack_read_ = true;
                const Word back_sr = bus_.read(static_cast<Word>(r[SP] + 1)), back_pc = bus_.read(static_cast<Word>(r[SP] + 2));
                r[SP] = static_cast<Word>(r[SP] + 2);
                on_slot_call(static_cast<Word>(r[opb] + 1), (static_cast<std::uint32_t>(sr & 0x3F) << 16) | pc, static_cast<Word>(sr >> 10), *this);
                argument_base_ = r[SP];
                r[PC] = back_pc;
                r[SR] = back_sr;
                return true;
            }
            if (opa + opn > 7) return fail("pop register range " + hex(op));
            unsigned reg = opa; // POP rA+1..rA+n from [rB]
            for (unsigned i = 0; i < opn; ++i) {
                ++reg;
                r[reg] = pop(r[opb]);
                rt_[reg] = marked(r[opb]);
            }
            return true;
        }
        return fail("bad stack op " + hex(op));
    }
    if (op0 == 5 || op0 == 7 || op0 == 0xE || op0 == 0xF) return fail("bad ALU op " + hex(op));

    const bool store = op0 == 0xD;
    Word a = r[opa], b = 0;
    // Provenance (see derived()): whether each operand came from SP/BP.
    bool at = derived(opa), bt = false;
    std::uint32_t address = 0;
    bool memory_result = false; // op1=4 opn=3: result goes to [imm16]
    bool pointer_derived = false; // the indirect address register came from SP/BP

    switch (op1) {
    case 0: // rA op [bp+imm6]
        address = static_cast<Word>(r[BP] + (op & 0x3F));
        if (!store) { b = bus_.read(address); bt = marked(address); }
        break;
    case 1: // rA op imm6
        if (store) return fail("store to immediate " + hex(op));
        b = op & 0x3F;
        break;
    case 3: { // indirect, optional DS: and post/pre increment
        const bool ds = opn & 4;
        const unsigned mode = opn & 3;
        auto bump = [&](int delta) {
            const Word before = r[opb];
            r[opb] = static_cast<Word>(before + delta);
            if (ds) {
                if (delta < 0 && r[opb] == 0xFFFF) r[SR] = static_cast<Word>(r[SR] - 0x0400);
                if (delta > 0 && r[opb] == 0x0000) r[SR] = static_cast<Word>(r[SR] + 0x0400);
            }
        };
        if (mode == 3) bump(+1);
        address = ds ? ds_address(opb) : r[opb];
        if (address == Bus::DataSegmentRegister && depth_ == 0) bus_.ds_by_pointer = true;
        pointer_derived = derived(opb);
        if (!store && depth_ == 0 && address > lowest_sp && address <= stack_top_) {
            // A data pointer that happens to reach the stack, or an index past a local array.
            const bool own = address >= locals_low && address < locals_high;
            const bool argument = locals_high && address > locals_high + 2u;
            if (!pointer_derived || (locals_high && !own && !argument)) stack_read_ = true;
        }
        if (!store) { b = bus_.read(address); bt = marked(address); }
        if (mode == 1) bump(-1);
        if (mode == 2) bump(+1);
        break;
    }
    case 4:
        switch (opn) {
        case 0: // rA op rB
            if (store) return fail("store to register " + hex(op));
            b = r[opb];
            bt = derived(opb);
            break;
        case 1: // rA = rB op imm16
            if (store) return fail("store to immediate " + hex(op));
            a = r[opb];
            at = derived(opb);
            b = fetch();
            break;
        case 2: // rA = rB op [imm16]
            a = r[opb];
            at = derived(opb);
            address = fetch();
            if (!store) { b = bus_.read(address); bt = marked(address); }
            break;
        case 3: // [imm16] = rB op rA   (ST: [imm16] = rB; assemblers encode rA == rB)
            b = a;
            bt = at;
            a = r[opb];
            at = derived(opb);
            address = fetch();
            memory_result = true;
            break;
        default: { // rA op (rB ASR n), n = opn-3
            if (store) return fail("store with shift " + hex(op));
            std::uint32_t v = (static_cast<std::uint32_t>(r[opb]) << 4) | sb;
            if (v & 0x80000) v |= 0xF00000;
            v >>= (opn - 3);
            sb = v & 0xF;
            b = static_cast<Word>(v >> 4);
            bt = derived(opb);
            break;
        }
        }
        break;
    case 5: { // LSL / LSR through the shift buffer
        if (store) return fail("store with shift " + hex(op));
        bt = derived(opb);
        if (opn & 4) {
            const std::uint32_t v = ((static_cast<std::uint32_t>(r[opb]) << 4) | sb) >> (opn - 3);
            sb = v & 0xF;
            b = static_cast<Word>(v >> 4);
        } else {
            const std::uint32_t v = ((static_cast<std::uint32_t>(sb) << 16) | r[opb]) << (opn + 1);
            sb = (v >> 16) & 0xF;
            b = static_cast<Word>(v);
        }
        break;
    }
    case 6: { // ROL / ROR through the shift buffer
        if (store) return fail("store with rotate " + hex(op));
        bt = derived(opb);
        std::uint64_t v = ((((static_cast<std::uint64_t>(sb) << 16) | r[opb]) << 4) | sb);
        if (opn & 4) {
            v >>= (opn - 3);
            sb = v & 0xF;
        } else {
            v <<= (opn + 1);
            sb = (v >> 20) & 0xF;
        }
        b = static_cast<Word>(v >> 4);
        break;
    }
    case 7: // rA op [imm6]
        address = op & 0x3F;
        if (!store) { b = bus_.read(address); bt = marked(address); }
        break;
    default:
        return fail("bad addressing mode " + hex(op));
    }

    if (depth_ == 0 && (op0 == 4 || op0 == 0xC)) { // CMP / TEST
        if (compare_log) compare_log->insert(b);
        if (compare_pairs && compare_pairs->size() < 4096) compare_pairs->emplace_back(at_, a, b);
    }
    // A store into the live stack (above SP, up to the caller's frame)
    // through a pointer that does not come from SP/BP: a data value that
    // happens to point at the stack, so the code overwrites its own frame.
    // (An out-parameter, a pointer to a local passed down, comes from SP/BP.)
    const bool frame_access = op1 == 0 || pointer_derived;
    auto note_stack_store = [&](std::uint32_t to, bool value_derived) {
        if (!frame_access && to > r[SP] && to <= stack_top_) stack_written_ = true;
        // an index past a local array: into the saved BP, the return address, ...
        if (op1 == 3 && pointer_derived && opb != SP && locals_high && depth_ == 0 && to > lowest_sp && to <= stack_top_ &&
            !(to >= locals_low && to < locals_high) && to <= locals_high + 2u + (to < locals_low ? 0x10000u : 0u)) stack_written_ = true;
        mark(to, value_derived);
    };
    if (store) {
        note_stack_store(address, at);
        bus_.write(address, a);
        return true;
    }

    const bool flags = opa != PC;
    std::uint32_t result = 0;
    bool write = true;
    const std::uint32_t carry = (r[SR] & C) ? 1 : 0;
    switch (op0) {
    case 0x0: result = std::uint32_t{a} + b; if (flags) set_nzsc(result, a, b); break;            // ADD
    case 0x1: result = std::uint32_t{a} + b + carry; if (flags) set_nzsc(result, a, b); break;    // ADC
    case 0x2: result = std::uint32_t{a} + static_cast<Word>(~b) + 1; if (flags) set_nzsc(result, a, static_cast<Word>(~b)); break; // SUB
    case 0x3: result = std::uint32_t{a} + static_cast<Word>(~b) + carry; if (flags) set_nzsc(result, a, static_cast<Word>(~b)); break; // SBC
    case 0x4: result = std::uint32_t{a} + static_cast<Word>(~b) + 1; if (flags) set_nzsc(result, a, static_cast<Word>(~b)); write = false; break; // CMP
    case 0x6: result = 0u - b; if (flags) set_nz(result); break;                                  // NEG
    case 0x8: result = a ^ b; if (flags) set_nz(result); break;                                   // XOR
    case 0x9: result = b; if (flags) set_nz(result); break;                                       // LOAD
    case 0xA: result = a | b; if (flags) set_nz(result); break;                                   // OR
    case 0xB: result = a & b; if (flags) set_nz(result); break;                                   // AND
    case 0xC: result = a & b; if (flags) set_nz(result); write = false; break;                    // TEST
    default: return fail("bad ALU op " + hex(op));
    }
    if (!write) return true;
    if (memory_result) {
        note_stack_store(address, at || bt);
        bus_.write(address, static_cast<Word>(result));
    }
    else {
        r[opa] = static_cast<Word>(result);
        rt_[opa] = op0 == 0x9 || op0 == 0x6 ? bt : (at || bt);
    }
    return true;
}

bool Unsp::group_f(Word op) {
    const unsigned group = (op >> 6) & 7;
    const unsigned opa = (op >> 9) & 7, opb = op & 7;
    switch (group) {
    case 0: // MUL us: R4:R3 = rA (unsigned) * rB (signed)
        if ((op & 0xF1F8) != 0xF008) break;
        {
            std::uint32_t v = std::uint32_t{r[opa]} * r[opb];
            if (r[opb] & 0x8000) v -= std::uint32_t{r[opa]} << 16;
            r[R4] = static_cast<Word>(v >> 16);
            r[R3] = static_cast<Word>(v);
        }
        return true;
    case 1: // CALL far: push PC, push SR, jump
        if ((op & 0xF3C0) != 0xF040) break;
        {
            const Word target = fetch();
            if (on_call && on_call((static_cast<std::uint32_t>(op & 0x3F) << 16) | target, *this)) {
                argument_base_ = r[SP];
                return true;
            }
            push(r[PC], r[SP]);
            push(r[SR], r[SP]);
            r[PC] = target;
            r[SR] = static_cast<Word>((r[SR] & 0xFFC0) | (op & 0x3F));
            ++depth_;
        }
        return true;
    case 2: // GOTO far
        if ((op & 0xFFC0) != 0xFE80) break;
        {
            const Word target = fetch();
            r[PC] = target;
            r[SR] = static_cast<Word>((r[SR] & 0xFFC0) | (op & 0x3F));
        }
        return true;
    case 4: // MUL ss
        if ((op & 0xF1F8) != 0xF108) break;
        {
            std::uint32_t v = std::uint32_t{r[opa]} * r[opb];
            if (r[opb] & 0x8000) v -= std::uint32_t{r[opa]} << 16;
            if (r[opa] & 0x8000) v -= std::uint32_t{r[opb]} << 16;
            r[R4] = static_cast<Word>(v >> 16);
            r[R3] = static_cast<Word>(v);
        }
        return true;
    case 5:
        switch (op & 0xF1FF) {
        case 0xF140: irq_enabled = false; fiq_enabled = false; return true; // INT OFF
        case 0xF141: irq_enabled = true; fiq_enabled = false; return true;  // INT IRQ
        case 0xF142: irq_enabled = false; fiq_enabled = true; return true;  // INT FIQ
        case 0xF143: irq_enabled = true; fiq_enabled = true; return true;   // INT FIQ,IRQ
        case 0xF148: irq_enabled = false; return true;                      // IRQ OFF
        case 0xF149: irq_enabled = true; return true;                       // IRQ ON
        case 0xF14C: fiq_enabled = false; return true;                      // FIQ OFF
        case 0xF14E: fiq_enabled = true; return true;                       // FIQ ON
        case 0xF144: case 0xF145: return true;                               // FIR_MOV on/off (only affects MULS)
        case 0xF165: case 0xF16D: case 0xF175: case 0xF17D: return true;    // NOP
        default: break;
        }
        break;
    default:
        break;
    }
    return fail("unimplemented opcode " + hex(op) + " at " + hex(lpc() - 1, 6));
}

bool Unsp::step() {
    if (bus_.fault) return false;
    const Word op = fetch();
    ++steps;
    // Prologue `bp = sp + 1` (0x0B08 0x0001) fixes the frame base once.
    const bool prologue = !frame_set_ && op == 0x0B08 && bus_.read(lpc()) == 0x0001;
    const unsigned op0 = op >> 12, opa = (op >> 9) & 7, op1 = (op >> 6) & 7;
    const std::uint32_t at = lpc() - 1;
    at_ = at;
    const unsigned depth = depth_;
    bool ok;
    if (op0 == 0xF) ok = group_f(op);
    else if (opa == 7 && op1 < 2) ok = jump(op);
    else ok = alu(op);
    if (op == 0x9A90 && depth_ > 0) --depth_; // RETF from a callee
    // A computed PC write (`pc = [r1]`, not a stack op or an immediate goto).
    const bool constant_goto = op0 == 9 && (op1 == 1 || (op1 == 4 && ((op >> 3) & 7) == 1));
    if (indirect_log && depth == 0 && op0 != 0xF && opa == 7 && op1 >= 2 && op1 != 2 && !constant_goto)
        indirect_log->insert((std::uint64_t{at} << 22) | lpc());
    if (r[SP] < lowest_sp) lowest_sp = r[SP];
    if (prologue) {
        frame_set_ = true;
        argument_base_ = r[SP];
    } else if (r[SP] > argument_base_) {
        argument_base_ = r[SP];
    }
    return ok && !bus_.fault;
}

Unsp::CallResult Unsp::call(std::uint32_t entry, std::span<const Word> args, Word stack_top,
                            std::uint64_t max_steps, std::array<Word, 4> registers) {
    constexpr std::uint32_t sentinel = 0x3FFFFF; // no code lives here
    bus_.fault.reset();
    steps = 0;
    r[SP] = stack_top;
    lowest_sp = stack_top;
    depth_ = 0;
    stack_top_ = stack_top;
    stack_written_ = false;
    stack_read_ = false;
    rt_.fill(false);
    std::fill(mt_.begin(), mt_.end(), std::uint8_t{0});
    r[SR] = 0;
    for (std::size_t i = args.size(); i-- > 0;) push(args[i], r[SP]);
    const Word caller_sr = static_cast<Word>(((caller_ds & 0x3F) << 10) | (sentinel >> 16));
    push(static_cast<Word>(sentinel), r[SP]);           // return PC
    push(caller_sr, r[SP]);                             // caller SR: its DS, CS of the return
    bus_.guard_low = static_cast<Word>(r[SP] + 1);
    bus_.guard_high = static_cast<Word>(r[SP] + 2);
    bus_.guard_hit = false;
    for (unsigned i = 0; i < registers.size(); ++i) r[R1 + i] = registers[i];
    r[PC] = static_cast<Word>(entry);
    r[SR] = static_cast<Word>(((caller_ds & 0x3F) << 10) | (entry >> 16));
    argument_base_ = r[SP]; // a routine without a prologue pushes from here
    frame_set_ = false;

    CallResult out;
    while (lpc() != sentinel) {
        if (steps >= max_steps) {
            out.fault = "step limit at " + hex(lpc(), 6);
            out.step_limit = true;
            out.steps = steps;
            break;
        }
        if (!step()) {
            out.fault = bus_.fault.value_or("fault");
            out.steps = steps;
            break;
        }
    }
    out.return_clobbered = bus_.guard_hit;
    out.stack_written = stack_written_;
    out.stack_read = stack_read_;
    bus_.guard_low = 1;
    bus_.guard_high = 0;
    if (!out.fault.empty()) return out;
    out.ok = true;
    out.r1 = r[R1];
    out.r2 = r[R2];
    out.steps = steps;
    return out;
}

} // namespace care::differential
