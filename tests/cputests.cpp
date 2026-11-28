#include <catch2/catch_test_macros.hpp>
#include <initializer_list>
#include <vector>

#include "cpu/cpu.hpp"
#include "cpu/registers.hpp"
#include "memory/memory.hpp"

// -------------------------------------------------------------------------
// Fixture: fresh CPU + Memory. Program is written at the cartridge entry
// point 0x0100, and reset() already points PC there.
// -------------------------------------------------------------------------
struct CPUFixture {
    Memory mem;
    CPU    cpu;

    CPUFixture() : cpu(mem) {}

    void load(std::initializer_list<uint8_t> bytes) {
        uint16_t addr = 0x0100;
        for (uint8_t b : bytes) mem.write(addr++, b);
    }

    // Convenience: run N instructions
    void step(int n = 1) {
        for (int i = 0; i < n; ++i) cpu.step();
    }

    bool flag(uint8_t mask) const {
        return (cpu.registers().f & mask) != 0;
    }
};

// =========================================================================
// Basic execution / fetch / decode
// =========================================================================
TEST_CASE_METHOD(CPUFixture, "NOP advances PC by 1 and costs 4 cycles", "[cpu]") {
    load({0x00});
    step();
    REQUIRE(cpu.registers().pc == 0x0101);
    REQUIRE(cpu.cycles() == 4);
}

TEST_CASE_METHOD(CPUFixture, "HALT sets halted flag", "[cpu]") {
    load({0x76});
    step();
    REQUIRE(cpu.isHalted());
}

// =========================================================================
// 8-bit loads
// =========================================================================
TEST_CASE_METHOD(CPUFixture, "LD B, n8 loads an immediate byte", "[cpu][ld]") {
    load({0x06, 0x42}); // LD B, 0x42
    step();
    REQUIRE(cpu.registers().b == 0x42);
    REQUIRE(cpu.registers().pc == 0x0102);
    REQUIRE(cpu.cycles() == 8);
}

TEST_CASE_METHOD(CPUFixture, "LD B, C copies between registers", "[cpu][ld]") {
    cpu.registers().c = 0x99;
    load({0x41}); // LD B, C
    step();
    REQUIRE(cpu.registers().b == 0x99);
    REQUIRE(cpu.cycles() == 4);
}

TEST_CASE_METHOD(CPUFixture, "LD (HL), n8 writes through to memory", "[cpu][ld]") {
    cpu.registers().hl = 0xC000;
    load({0x36, 0xAA}); // LD (HL), 0xAA
    step();
    REQUIRE(mem.read(0xC000) == 0xAA);
    REQUIRE(cpu.cycles() == 12); // memory form is slower
}

// =========================================================================
// INC / DEC
// =========================================================================
TEST_CASE_METHOD(CPUFixture, "INC A increments and sets Z/N/H flags", "[cpu][inc]") {
    cpu.registers().a = 0x0F;
    load({0x3C}); // INC A
    step();
    REQUIRE(cpu.registers().a == 0x10);
    REQUIRE_FALSE(flag(CPU::FLAG_Z));
    REQUIRE_FALSE(flag(CPU::FLAG_N));
    REQUIRE(flag(CPU::FLAG_H)); // 0x0F + 1 carries from bit 3
}

TEST_CASE_METHOD(CPUFixture, "INC A wraps 0xFF -> 0x00 and sets Z+H", "[cpu][inc]") {
    cpu.registers().a = 0xFF;
    load({0x3C});
    step();
    REQUIRE(cpu.registers().a == 0x00);
    REQUIRE(flag(CPU::FLAG_Z));
    REQUIRE(flag(CPU::FLAG_H));
}

TEST_CASE_METHOD(CPUFixture, "DEC B borrows and sets N", "[cpu][dec]") {
    cpu.registers().b = 0x00;
    load({0x05}); // DEC B
    step();
    REQUIRE(cpu.registers().b == 0xFF);
    REQUIRE(flag(CPU::FLAG_N));
    REQUIRE(flag(CPU::FLAG_H));
    REQUIRE_FALSE(flag(CPU::FLAG_Z));
}

// =========================================================================
// ALU
// =========================================================================
TEST_CASE_METHOD(CPUFixture, "ADD A, r updates all flags", "[cpu][alu]") {
    cpu.registers().a = 0x0F;
    cpu.registers().b = 0x01;
    load({0x80}); // ADD A, B
    step();
    REQUIRE(cpu.registers().a == 0x10);
    REQUIRE(flag(CPU::FLAG_H));            // half-carry
    REQUIRE_FALSE(flag(CPU::FLAG_C));
    REQUIRE_FALSE(flag(CPU::FLAG_N));
}

TEST_CASE_METHOD(CPUFixture, "ADD A, r produces carry on overflow", "[cpu][alu]") {
    cpu.registers().a = 0xFF;
    cpu.registers().b = 0x01;
    load({0x80});
    step();
    REQUIRE(cpu.registers().a == 0x00);
    REQUIRE(flag(CPU::FLAG_Z));
    REQUIRE(flag(CPU::FLAG_C));
    REQUIRE(flag(CPU::FLAG_H));
}

TEST_CASE_METHOD(CPUFixture, "ADC A, r includes carry-in", "[cpu][alu]") {
    cpu.registers().a  = 0x01;
    cpu.registers().b  = 0x01;
    cpu.registers().f |= CPU::FLAG_C;      // preset carry
    load({0x88}); // ADC A, B
    step();
    REQUIRE(cpu.registers().a == 0x03);
    REQUIRE_FALSE(flag(CPU::FLAG_C));
}

TEST_CASE_METHOD(CPUFixture, "SUB sets N and C on borrow", "[cpu][alu]") {
    cpu.registers().a = 0x01;
    cpu.registers().b = 0x02;
    load({0x90}); // SUB B
    step();
    REQUIRE(cpu.registers().a == 0xFF);
    REQUIRE(flag(CPU::FLAG_N));
    REQUIRE(flag(CPU::FLAG_C));
    REQUIRE(flag(CPU::FLAG_H));
}

TEST_CASE_METHOD(CPUFixture, "AND clears N and C, sets H", "[cpu][alu]") {
    cpu.registers().a = 0xF0;
    cpu.registers().b = 0x0F;
    load({0xA0}); // AND B
    step();
    REQUIRE(cpu.registers().a == 0x00);
    REQUIRE(flag(CPU::FLAG_Z));
    REQUIRE(flag(CPU::FLAG_H));
    REQUIRE_FALSE(flag(CPU::FLAG_N));
    REQUIRE_FALSE(flag(CPU::FLAG_C));
}

TEST_CASE_METHOD(CPUFixture, "XOR A, A zeroes A and clears flags", "[cpu][alu]") {
    cpu.registers().a = 0x55;
    load({0xAF}); // XOR A
    step();
    REQUIRE(cpu.registers().a == 0x00);
    REQUIRE(flag(CPU::FLAG_Z));
    REQUIRE_FALSE(flag(CPU::FLAG_N));
    REQUIRE_FALSE(flag(CPU::FLAG_H));
    REQUIRE_FALSE(flag(CPU::FLAG_C));
}

TEST_CASE_METHOD(CPUFixture, "CP does not modify A", "[cpu][alu]") {
    cpu.registers().a = 0x10;
    cpu.registers().b = 0x10;
    load({0xB8}); // CP B
    step();
    REQUIRE(cpu.registers().a == 0x10);
    REQUIRE(flag(CPU::FLAG_Z));
    REQUIRE(flag(CPU::FLAG_N));
}

// =========================================================================
// 16-bit operations
// =========================================================================
TEST_CASE_METHOD(CPUFixture, "LD BC, nn loads a 16-bit immediate (little-endian)",
                 "[cpu][ld16]") {
    load({0x01, 0x34, 0x12}); // LD BC, 0x1234
    step();
    REQUIRE(cpu.registers().bc == 0x1234);
    REQUIRE(cpu.cycles() == 12);
}

TEST_CASE_METHOD(CPUFixture, "ADD HL, DE updates H and C flags", "[cpu][alu16]") {
    cpu.registers().hl = 0x0FFF;
    cpu.registers().de = 0x0001;
    load({0x19}); // ADD HL, DE
    step();
    REQUIRE(cpu.registers().hl == 0x1000);
    REQUIRE(flag(CPU::FLAG_H));
    REQUIRE_FALSE(flag(CPU::FLAG_C));
    REQUIRE_FALSE(flag(CPU::FLAG_N));
}

// =========================================================================
// Control flow
// =========================================================================
TEST_CASE_METHOD(CPUFixture, "JP nn jumps unconditionally", "[cpu][jump]") {
    load({0xC3, 0x00, 0x02}); // JP 0x0200
    step();
    REQUIRE(cpu.registers().pc == 0x0200);
    REQUIRE(cpu.cycles() == 16);
}

TEST_CASE_METHOD(CPUFixture, "JP NZ, nn taken when Z clear", "[cpu][jump]") {
    cpu.registers().f &= ~CPU::FLAG_Z;   // <-- added
    load({0xC2, 0x00, 0x02}); // JP NZ, 0x0200
    step();
    REQUIRE(cpu.registers().pc == 0x0200);
    REQUIRE(cpu.cycles() == 16);
}

TEST_CASE_METHOD(CPUFixture, "JP NZ, nn skipped when Z set", "[cpu][jump]") {
    cpu.registers().f |= CPU::FLAG_Z;
    load({0xC2, 0x00, 0x02});
    step();
    REQUIRE(cpu.registers().pc == 0x0103); // past the 3-byte instr
    REQUIRE(cpu.cycles() == 12);
}

TEST_CASE_METHOD(CPUFixture, "CALL + RET round-trip restores PC", "[cpu][call]") {
    // 0x0100: CALL 0x0200
    load({0xCD, 0x00, 0x02});
    // 0x0200: RET
    mem.write(0x0200, 0xC9);

    step();
    REQUIRE(cpu.registers().pc == 0x0200);
    // SP should have decremented by 2 from 0xFFFE
    REQUIRE(cpu.registers().sp == 0xFFFC);

    step();
    REQUIRE(cpu.registers().pc == 0x0103); // return address
    REQUIRE(cpu.registers().sp == 0xFFFE);
}

TEST_CASE_METHOD(CPUFixture, "PUSH/POP preserve register pairs", "[cpu][stack]") {
    cpu.registers().sp = 0xFFFE; // Ensure known initial stack pointer
    cpu.registers().bc = 0xBEEF;

    load({
        0xC5, // PUSH BC
        0xC1  // POP BC
    });

    step(); // PUSH BC -> writes 0xBE to 0xFFFD, 0xEF to 0xFFFC, SP becomes 0xFFFC
    REQUIRE(cpu.registers().sp == 0xFFFC);

    // Optional: clobber BC now to prove POP BC really loads 0xBEEF from the stack
    cpu.registers().bc = 0x1234;

    step(); // POP BC -> reads 0xEF from 0xFFFC, 0xBE from 0xFFFD, SP becomes 0xFFFE
    REQUIRE(cpu.registers().bc == 0xBEEF);
    REQUIRE(cpu.registers().sp == 0xFFFE);
}

// =========================================================================
// CB prefix
// =========================================================================
TEST_CASE_METHOD(CPUFixture, "CB RLC B rotates left with carry", "[cpu][cb]") {
    cpu.registers().b = 0x81;
    load({0xCB, 0x00}); // RLC B
    step();
    REQUIRE(cpu.registers().b == 0x03);
    REQUIRE(flag(CPU::FLAG_C));
    REQUIRE_FALSE(flag(CPU::FLAG_Z));
}

TEST_CASE_METHOD(CPUFixture, "CB BIT 7, A clears Z when bit set", "[cpu][cb]") {
    cpu.registers().a = 0x80;
    load({0xCB, 0x7F}); // BIT 7, A
    step();
    REQUIRE_FALSE(flag(CPU::FLAG_Z));
    REQUIRE(flag(CPU::FLAG_H));
    REQUIRE_FALSE(flag(CPU::FLAG_N));
}

TEST_CASE_METHOD(CPUFixture, "CB SET 0, C sets bit", "[cpu][cb]") {
    cpu.registers().c = 0x00;
    load({0xCB, 0xC1}); // SET 0, C
    step();
    REQUIRE(cpu.registers().c == 0x01);
}

TEST_CASE_METHOD(CPUFixture, "CB RES 3, B clears bit", "[cpu][cb]") {
    cpu.registers().b = 0xFF;
    load({0xCB, 0x98}); // RES 3, B   (was 0x99, which is RES 3, C)
    step();
    REQUIRE(cpu.registers().b == 0xF7);
}

TEST_CASE_METHOD(CPUFixture, "CB BIT 7, (HL) reads high bit", "[cpu][cb]") {
    cpu.registers().hl = 0xC000;
    mem.write(0xC000, 0x80);
    load({0xCB, 0x7E}); // BIT 7, (HL)
    step();
    REQUIRE_FALSE(flag(CPU::FLAG_Z));
    REQUIRE(cpu.cycles() == 12);
}

TEST_CASE_METHOD(CPUFixture, "CB SET 0, (HL) writes bit", "[cpu][cb]") {
    cpu.registers().hl = 0xC000;
    mem.write(0xC000, 0x00);
    load({0xCB, 0xC6}); // SET 0, (HL)
    step();
    REQUIRE(mem.read(0xC000) == 0x01);
    REQUIRE(cpu.cycles() == 16);
}

TEST_CASE_METHOD(CPUFixture, "ALU ADD A, (HL) reads through HL", "[cpu][alu]") {
    cpu.registers().a  = 0x10;
    cpu.registers().hl = 0xC000;
    mem.write(0xC000, 0x05);
    load({0x86}); // ADD A, (HL)
    step();
    REQUIRE(cpu.registers().a == 0x15);
    REQUIRE(cpu.cycles() == 8);
}

TEST_CASE_METHOD(CPUFixture, "ALU CP (HL) sets flags, leaves A", "[cpu][alu]") {
    cpu.registers().a  = 0x05;
    cpu.registers().hl = 0xC000;
    mem.write(0xC000, 0x05);
    load({0xBE}); // CP (HL)
    step();
    REQUIRE(cpu.registers().a == 0x05);
    REQUIRE(flag(CPU::FLAG_Z));
    REQUIRE(cpu.cycles() == 8);
}