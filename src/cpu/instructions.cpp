#include "cpu.hpp"
#include "memory/memory.hpp"
#include <iostream>

// =========================================================================
// Helpers used by the regular opcode blocks
// 3-bit register encoding used by most opcodes:
//   0=B, 1=C, 2=D, 3=E, 4=H, 5=L, 6=(HL), 7=A
// =========================================================================
uint8_t CPU::getReg8(uint8_t idx) {
    switch (idx) {
        case 0: return regs.b;
        case 1: return regs.c;
        case 2: return regs.d;
        case 3: return regs.e;
        case 4: return regs.h;
        case 5: return regs.l;
        case 6: return read(regs.hl);
        case 7: return regs.a;
    }
    return 0;
}

void CPU::setReg8(uint8_t idx, uint8_t value) {
    switch (idx) {
        case 0: regs.b = value; break;
        case 1: regs.c = value; break;
        case 2: regs.d = value; break;
        case 3: regs.e = value; break;
        case 4: regs.h = value; break;
        case 5: regs.l = value; break;
        case 6: write(regs.hl, value); break;
        case 7: regs.a = value; break;
    }
}

// =========================================================================
// ALU helper for the 0x80-0xBF block
// op: 0=ADD, 1=ADC, 2=SUB, 3=SBC, 4=AND, 5=XOR, 6=OR, 7=CP
// Returns cycles for the register form (4). Caller adds +4 for (HL).
// =========================================================================
int CPU::executeALU(uint8_t op, uint8_t value) {
    uint8_t a = regs.a;
    uint8_t cin = getFlag(FLAG_C) ? 1 : 0;
    uint8_t result = 0;

    switch (op) {
        case 0: { // ADD A, value
            uint16_t r = a + value;
            setFlag(FLAG_Z, (r & 0xFF) == 0);
            setFlag(FLAG_N, false);
            setFlag(FLAG_H, ((a & 0x0F) + (value & 0x0F)) > 0x0F);
            setFlag(FLAG_C, r > 0xFF);
            regs.a = static_cast<uint8_t>(r);
            return 4;
        }
        case 1: { // ADC A, value
            uint16_t r = a + value + cin;
            setFlag(FLAG_Z, (r & 0xFF) == 0);
            setFlag(FLAG_N, false);
            setFlag(FLAG_H, ((a & 0x0F) + (value & 0x0F) + cin) > 0x0F);
            setFlag(FLAG_C, r > 0xFF);
            regs.a = static_cast<uint8_t>(r);
            return 4;
        }
        case 2: { // SUB value
            result = a - value;
            setFlag(FLAG_Z, result == 0);
            setFlag(FLAG_N, true);
            setFlag(FLAG_H, (a & 0x0F) < (value & 0x0F));
            setFlag(FLAG_C, a < value);
            regs.a = result;
            return 4;
        }
        case 3: { // SBC A, value
            uint16_t sub = value + cin;
            result = static_cast<uint8_t>(a - sub);
            setFlag(FLAG_Z, result == 0);
            setFlag(FLAG_N, true);
            setFlag(FLAG_H, (a & 0x0F) < ((value & 0x0F) + cin));
            setFlag(FLAG_C, a < sub);
            regs.a = result;
            return 4;
        }
        case 4: { // AND value
            regs.a &= value;
            setFlag(FLAG_Z, regs.a == 0);
            setFlag(FLAG_N, false);
            setFlag(FLAG_H, true);
            setFlag(FLAG_C, false);
            return 4;
        }
        case 5: { // XOR value
            regs.a ^= value;
            setFlag(FLAG_Z, regs.a == 0);
            setFlag(FLAG_N, false);
            setFlag(FLAG_H, false);
            setFlag(FLAG_C, false);
            return 4;
        }
        case 6: { // OR value
            regs.a |= value;
            setFlag(FLAG_Z, regs.a == 0);
            setFlag(FLAG_N, false);
            setFlag(FLAG_H, false);
            setFlag(FLAG_C, false);
            return 4;
        }
        case 7: { // CP value — like SUB but does not touch A
            result = a - value;
            setFlag(FLAG_Z, result == 0);
            setFlag(FLAG_N, true);
            setFlag(FLAG_H, (a & 0x0F) < (value & 0x0F));
            setFlag(FLAG_C, a < value);
            return 4;
        }
    }
    return 4;
}

// =========================================================================
// Main instruction dispatch
// =========================================================================
int CPU::execute(uint8_t opcode) {
    // ---------------------------------------------------------------------
    // Regular block 1: LD r, r'  (0x40-0x7F, excluding 0x76 HALT)
    // ---------------------------------------------------------------------
    if (opcode >= 0x40 && opcode <= 0x7F && opcode != 0x76) {
        uint8_t dst = (opcode >> 3) & 0x07;
        uint8_t src = opcode & 0x07;
        uint8_t value = getReg8(src);
        setReg8(dst, value);
        return (dst == 6 || src == 6) ? 8 : 4;
    }

    // ---------------------------------------------------------------------
    // Regular block 2: ALU A, r  (0x80-0xBF)
    // ---------------------------------------------------------------------
    if (opcode >= 0x80 && opcode <= 0xBF) {
        uint8_t op = (opcode >> 3) & 0x07;
        uint8_t src = opcode & 0x07;
        uint8_t value = getReg8(src);
        int cycles = executeALU(op, value);
        if (src == 6) cycles += 4;
        return cycles;
    }

    // ---------------------------------------------------------------------
    // INC r (0x04, 0x0C, ..., 0x3C)
    // ---------------------------------------------------------------------
    if ((opcode & 0xC7) == 0x04) {
        uint8_t idx = (opcode >> 3) & 0x07;
        uint8_t value = getReg8(idx);
        uint8_t result = static_cast<uint8_t>(value + 1);
        setFlag(FLAG_Z, result == 0);
        setFlag(FLAG_N, false);
        setFlag(FLAG_H, (value & 0x0F) == 0x0F);
        setReg8(idx, result);
        return (idx == 6) ? 12 : 4;
    }

    if ((opcode & 0xC7) == 0xC6) {
        uint8_t op = (opcode >> 3) & 0x07;
        uint8_t value = fetchByte();
        return executeALU(op, value) + 4; // immediate form is 8 cycles, not 4
    }

    // ---------------------------------------------------------------------
    // DEC r (0x05, 0x0D, ..., 0x3D)
    // ---------------------------------------------------------------------
    if ((opcode & 0xC7) == 0x05) {
        uint8_t idx = (opcode >> 3) & 0x07;
        uint8_t value = getReg8(idx);
        uint8_t result = static_cast<uint8_t>(value - 1);
        setFlag(FLAG_Z, result == 0);
        setFlag(FLAG_N, true);
        setFlag(FLAG_H, (value & 0x0F) == 0);
        setReg8(idx, result);
        return (idx == 6) ? 12 : 4;
    }

    // ---------------------------------------------------------------------
    // LD r, n8 (0x06, 0x0E, ..., 0x3E)
    // ---------------------------------------------------------------------
    if ((opcode & 0xC7) == 0x06) {
        uint8_t idx = (opcode >> 3) & 0x07;
        uint8_t value = fetchByte();
        setReg8(idx, value);
        return (idx == 6) ? 12 : 8;
    }

    // ---------------------------------------------------------------------
    // LD rr, nn  (0x01, 0x11, 0x21, 0x31)
    // ---------------------------------------------------------------------
    if ((opcode & 0xCF) == 0x01) {
        uint16_t nn = fetchWord();
        switch ((opcode >> 4) & 0x03) {
            case 0: regs.bc = nn; break;
            case 1: regs.de = nn; break;
            case 2: regs.hl = nn; break;
            case 3: regs.sp = nn; break;
        }
        return 12;
    }

    // INC rr (0x03, 0x13, 0x23, 0x33)
    if ((opcode & 0xCF) == 0x03) {
        switch ((opcode >> 4) & 0x03) {
            case 0: regs.bc++; break;
            case 1: regs.de++; break;
            case 2: regs.hl++; break;
            case 3: regs.sp++; break;
        }
        return 8;
    }

    // DEC rr (0x0B, 0x1B, 0x2B, 0x3B)
    if ((opcode & 0xCF) == 0x0B) {
        switch ((opcode >> 4) & 0x03) {
            case 0: regs.bc--; break;
            case 1: regs.de--; break;
            case 2: regs.hl--; break;
            case 3: regs.sp--; break;
        }
        return 8;
    }

    // ---------------------------------------------------------------------
    // ADD HL, rr  (0x09, 0x19, 0x29, 0x39)
    // ---------------------------------------------------------------------
    if ((opcode & 0xCF) == 0x09) {
        uint16_t hl = regs.hl;
        uint16_t rr;
        switch ((opcode >> 4) & 0x03) {
            case 0: rr = regs.bc; break;
            case 1: rr = regs.de; break;
            case 2: rr = regs.hl; break;
            default: rr = regs.sp; break;
        }
        uint32_t result = static_cast<uint32_t>(hl) + rr;
        setFlag(FLAG_N, false);
        setFlag(FLAG_H, ((hl & 0x0FFF) + (rr & 0x0FFF)) > 0x0FFF);
        setFlag(FLAG_C, result > 0xFFFF);
        regs.hl = static_cast<uint16_t>(result);
        return 8;
    }

    // ---------------------------------------------------------------------
    // PUSH rr  (0xC5, 0xD5, 0xE5, 0xF5)
    // ---------------------------------------------------------------------
    if ((opcode & 0xCF) == 0xC5) {
        switch ((opcode >> 4) & 0x03) {
            case 0: push16(regs.bc); break;
            case 1: push16(regs.de); break;
            case 2: push16(regs.hl); break;
            case 3: push16(regs.af); break;
        }
        return 16;
    }

    // ---------------------------------------------------------------------
    // POP rr  (0xC1, 0xD1, 0xE1, 0xF1)
    // ---------------------------------------------------------------------
    if ((opcode & 0xCF) == 0xC1) {
        uint16_t v = pop16();
        switch ((opcode >> 4) & 0x03) {
            case 0: regs.bc = v; break;
            case 1: regs.de = v; break;
            case 2: regs.hl = v; break;
            case 3: regs.af = v; regs.f &= 0xF0; break; // F low bits read as 0
        }
        return 12;
    }

    // ---------------------------------------------------------------------
    // Everything else
    // ---------------------------------------------------------------------
    switch (opcode) {
        case 0x00: return 4; // NOP

        // --- LD A <-> (BC)/(DE)/(HL+)/(HL-) ---
        case 0x02: write(regs.bc, regs.a); return 8;
        case 0x12: write(regs.de, regs.a); return 8;
        case 0x22: write(regs.hl, regs.a); regs.hl++; return 8;
        case 0x32: write(regs.hl, regs.a); regs.hl--; return 8;
        case 0x0A: regs.a = read(regs.bc); return 8;
        case 0x1A: regs.a = read(regs.de); return 8;
        case 0x2A: regs.a = read(regs.hl); regs.hl++; return 8;
        case 0x3A: regs.a = read(regs.hl); regs.hl--; return 8;

        // --- 16-bit memory ---
        case 0x08: { // LD (nn), SP
            uint16_t nn = fetchWord();
            write(nn, static_cast<uint8_t>(regs.sp & 0xFF));
            write(nn + 1, static_cast<uint8_t>(regs.sp >> 8));
            return 20;
        }
        case 0xEA: { // LD (nn), A
            uint16_t nn = fetchWord();
            write(nn, regs.a);
            return 16;
        }
        case 0xFA: { // LD A, (nn)
            uint16_t nn = fetchWord();
            regs.a = read(nn);
            return 16;
        }
        case 0xE0: { // LDH (n), A   -> write A to 0xFF00 + imm8
            uint8_t n = fetchByte();
            write(static_cast<uint16_t>(0xFF00 + n), regs.a);
            return 12;
        }
        case 0xF0: { // LDH A, (n)   -> read from 0xFF00 + imm8 into A
            uint8_t n = fetchByte();
            regs.a = read(static_cast<uint16_t>(0xFF00 + n));
            return 12;
        }

        case 0xE2: write(static_cast<uint16_t>(0xFF00 + regs.c), regs.a); return 8; // LD (C), A
        case 0xF2: regs.a = read(static_cast<uint16_t>(0xFF00 + regs.c)); return 8; // LD A, (C)

        // --- SP-relative ---
        case 0xF9: regs.sp = regs.hl; return 8; // LD SP, HL
        case 0xE8: { // ADD SP, e
            int8_t e = static_cast<int8_t>(fetchByte());
            uint16_t sp = regs.sp;
            setFlag(FLAG_Z, false);
            setFlag(FLAG_N, false);
            setFlag(FLAG_H, ((sp & 0x0F) + (static_cast<uint8_t>(e) & 0x0F)) > 0x0F);
            setFlag(FLAG_C, ((sp & 0xFF) + static_cast<uint8_t>(e)) > 0xFF);
            regs.sp = static_cast<uint16_t>(sp + e);
            return 16;
        }
        case 0xF8: { // LD HL, SP+e
            int8_t e = static_cast<int8_t>(fetchByte());
            uint16_t sp = regs.sp;
            setFlag(FLAG_Z, false);
            setFlag(FLAG_N, false);
            setFlag(FLAG_H, ((sp & 0x0F) + (static_cast<uint8_t>(e) & 0x0F)) > 0x0F);
            setFlag(FLAG_C, ((sp & 0xFF) + static_cast<uint8_t>(e)) > 0xFF);
            regs.hl = static_cast<uint16_t>(sp + e);
            return 12;
        }

        // --- A-register rotates (note: Z is always cleared!) ---
        case 0x07: { // RLCA
            uint8_t a = regs.a;
            uint8_t c = (a >> 7) & 1;
            regs.a = static_cast<uint8_t>((a << 1) | c);
            setFlag(FLAG_Z, false); setFlag(FLAG_N, false);
            setFlag(FLAG_H, false); setFlag(FLAG_C, c);
            return 4;
        }
        case 0x0F: { // RRCA
            uint8_t a = regs.a;
            uint8_t c = a & 1;
            regs.a = static_cast<uint8_t>((a >> 1) | (c << 7));
            setFlag(FLAG_Z, false); setFlag(FLAG_N, false);
            setFlag(FLAG_H, false); setFlag(FLAG_C, c);
            return 4;
        }
        case 0x17: { // RLA
            uint8_t a = regs.a;
            uint8_t cin = getFlag(FLAG_C) ? 1 : 0;
            uint8_t cout = (a >> 7) & 1;
            regs.a = static_cast<uint8_t>((a << 1) | cin);
            setFlag(FLAG_Z, false); setFlag(FLAG_N, false);
            setFlag(FLAG_H, false); setFlag(FLAG_C, cout);
            return 4;
        }
        case 0x1F: { // RRA
            uint8_t a = regs.a;
            uint8_t cin = getFlag(FLAG_C) ? 1 : 0;
            uint8_t cout = a & 1;
            regs.a = static_cast<uint8_t>((a >> 1) | (cin << 7));
            setFlag(FLAG_Z, false); setFlag(FLAG_N, false);
            setFlag(FLAG_H, false); setFlag(FLAG_C, cout);
            return 4;
        }

        // --- Misc ALU ---
        case 0x27: { // DAA
            int a = regs.a;
            int correction = 0;
            bool carry = getFlag(FLAG_C);
            if (getFlag(FLAG_H) || (!getFlag(FLAG_N) && (a & 0x0F) > 0x09))
                correction |= 0x06;
            if (carry || (!getFlag(FLAG_N) && a > 0x99)) {
                correction |= 0x60;
                carry = true;
            }
            a = getFlag(FLAG_N) ? (a - correction) : (a + correction);
            regs.a = static_cast<uint8_t>(a);
            setFlag(FLAG_Z, (a & 0xFF) == 0);
            setFlag(FLAG_H, false);
            setFlag(FLAG_C, carry);
            return 4;
        }
        case 0x2F: // CPL
            regs.a = static_cast<uint8_t>(~regs.a);
            setFlag(FLAG_N, true);
            setFlag(FLAG_H, true);
            return 4;
        case 0x37: // SCF
            setFlag(FLAG_N, false);
            setFlag(FLAG_H, false);
            setFlag(FLAG_C, true);
            return 4;
        case 0x3F: // CCF
            setFlag(FLAG_N, false);
            setFlag(FLAG_H, false);
            setFlag(FLAG_C, !getFlag(FLAG_C));
            return 4;

        // --- Control flow ---
        case 0xC3: regs.pc = fetchWord(); return 16;   // JP nn
        case 0xE9: regs.pc = regs.hl;     return 4;    // JP (HL)
        case 0x18: {                                   // JR e
            int8_t e = static_cast<int8_t>(fetchByte());
            regs.pc = static_cast<uint16_t>(regs.pc + e);
            return 12;
        }
        case 0xCD: { // CALL nn
            uint16_t nn = fetchWord();
            push16(regs.pc);
            regs.pc = nn;
            return 24;
        }
        case 0xC9: regs.pc = pop16(); return 16;       // RET
        case 0xD9: regs.pc = pop16(); ime_ = true; return 16; // RETI
        case 0x76: halted_ = true; return 4;           // HALT
        case 0xF3: ime_ = false; return 4;             // DI
        case 0xFB: ime_ = true;  return 4;             // EI

        // --- Conditional jump/call/return (cc = (opcode>>3)&3) ---
        case 0xC2: case 0xCA: case 0xD2: case 0xDA: { // JP cc, nn
            uint16_t nn = fetchWord();
            if (checkCondition((opcode >> 3) & 0x03)) { regs.pc = nn; return 16; }
            return 12;
        }
        case 0x20: case 0x28: case 0x30: case 0x38: { // JR cc, e
            int8_t e = static_cast<int8_t>(fetchByte());
            if (checkCondition((opcode >> 3) & 0x03)) {
                regs.pc = static_cast<uint16_t>(regs.pc + e);
                return 12;
            }
            return 8;
        }
        case 0xC4: case 0xCC: case 0xD4: case 0xDC: { // CALL cc, nn
            uint16_t nn = fetchWord();
            if (checkCondition((opcode >> 3) & 0x03)) {
                push16(regs.pc);
                regs.pc = nn;
                return 24;
            }
            return 12;
        }
        case 0xC0: case 0xC8: case 0xD0: case 0xD8: { // RET cc
            if (checkCondition((opcode >> 3) & 0x03)) {
                regs.pc = pop16();
                return 20;
            }
            return 8;
        }

        // --- RST n ---
        case 0xC7: case 0xCF: case 0xD7: case 0xDF:
        case 0xE7: case 0xEF: case 0xF7: case 0xFF: {
            push16(regs.pc);
            regs.pc = opcode & 0x38;
            return 16;
        }

        // --- CB prefix ---
        case 0xCB: return executeCB(fetchByte());

        default:
            std::cerr << "[CPU] Unimplemented opcode 0x" << std::hex
                      << static_cast<int>(opcode) << " at PC=0x"
                      << (regs.pc - 1) << std::dec << "\n";
            halted_ = true;
            return 4;
    }
}

// =========================================================================
// CB-prefixed: rotates, shifts, BIT, RES, SET
// =========================================================================
int CPU::executeCB(uint8_t opcode) {
    uint8_t idx  = opcode & 0x07;
    uint8_t bit  = (opcode >> 3) & 0x07;
    uint8_t value = getReg8(idx);
    uint8_t result = value;

    // 0x00-0x3F: rotates/shifts
    if (opcode < 0x40) {
        switch (bit) {
            case 0: { // RLC
                uint8_t c = (value >> 7) & 1;
                result = static_cast<uint8_t>((value << 1) | c);
                setFlag(FLAG_Z, result == 0); setFlag(FLAG_N, false);
                setFlag(FLAG_H, false); setFlag(FLAG_C, c);
                break;
            }
            case 1: { // RRC
                uint8_t c = value & 1;
                result = static_cast<uint8_t>((value >> 1) | (c << 7));
                setFlag(FLAG_Z, result == 0); setFlag(FLAG_N, false);
                setFlag(FLAG_H, false); setFlag(FLAG_C, c);
                break;
            }
            case 2: { // RL
                uint8_t cin = getFlag(FLAG_C) ? 1 : 0;
                uint8_t cout = (value >> 7) & 1;
                result = static_cast<uint8_t>((value << 1) | cin);
                setFlag(FLAG_Z, result == 0); setFlag(FLAG_N, false);
                setFlag(FLAG_H, false); setFlag(FLAG_C, cout);
                break;
            }
            case 3: { // RR
                uint8_t cin = getFlag(FLAG_C) ? 1 : 0;
                uint8_t cout = value & 1;
                result = static_cast<uint8_t>((value >> 1) | (cin << 7));
                setFlag(FLAG_Z, result == 0); setFlag(FLAG_N, false);
                setFlag(FLAG_H, false); setFlag(FLAG_C, cout);
                break;
            }
            case 4: { // SLA
                uint8_t c = (value >> 7) & 1;
                result = static_cast<uint8_t>(value << 1);
                setFlag(FLAG_Z, result == 0); setFlag(FLAG_N, false);
                setFlag(FLAG_H, false); setFlag(FLAG_C, c);
                break;
            }
            case 5: { // SRA
                uint8_t c = value & 1;
                result = static_cast<uint8_t>((value >> 1) | (value & 0x80));
                setFlag(FLAG_Z, result == 0); setFlag(FLAG_N, false);
                setFlag(FLAG_H, false); setFlag(FLAG_C, c);
                break;
            }
            case 6: { // SWAP
                result = static_cast<uint8_t>(((value & 0x0F) << 4) | ((value & 0xF0) >> 4));
                setFlag(FLAG_Z, result == 0); setFlag(FLAG_N, false);
                setFlag(FLAG_H, false); setFlag(FLAG_C, false);
                break;
            }
            case 7: { // SRL
                uint8_t c = value & 1;
                result = static_cast<uint8_t>(value >> 1);
                setFlag(FLAG_Z, result == 0); setFlag(FLAG_N, false);
                setFlag(FLAG_H, false); setFlag(FLAG_C, c);
                break;
            }
        }
        setReg8(idx, result);
        return (idx == 6) ? 16 : 8;
    }

    // 0x40-0x7F: BIT b, r
    if (opcode < 0x80) {
        setFlag(FLAG_Z, ((value >> bit) & 1) == 0);
        setFlag(FLAG_N, false);
        setFlag(FLAG_H, true);
        return (idx == 6) ? 12 : 8;
    }

    // 0x80-0xBF: RES b, r
    if (opcode < 0xC0) {
        result = static_cast<uint8_t>(value & ~(1 << bit));
        setReg8(idx, result);
        return (idx == 6) ? 16 : 8;
    }

    // 0xC0-0xFF: SET b, r
    result = static_cast<uint8_t>(value | (1 << bit));
    setReg8(idx, result);
    return (idx == 6) ? 16 : 8;
}