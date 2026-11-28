#pragma once
#include <cstdint>
#include "registers.hpp"

class Memory; // forward declare — avoids a hard dependency in the header

class CPU {
public:
    explicit CPU(Memory& memory);

    void reset();
    void step();                          // Execute one instruction
    void run(uint32_t cycleBudget);       // Execute until ~N cycles pass

    // Read-only accessors useful for a debugger / tests
    Registers&       registers()       { return regs; }
    const Registers& registers() const { return regs; }
    uint64_t cycles() const { return totalCycles_; }
    bool isHalted() const { return halted_; }

    // Flag bit positions in the F register
    static constexpr uint8_t FLAG_Z = 0x80;
    static constexpr uint8_t FLAG_N = 0x40;
    static constexpr uint8_t FLAG_H = 0x20;
    static constexpr uint8_t FLAG_C = 0x10;

private:
    // ---- Core fetch/decode/execute ----
    uint8_t  fetchByte();
    uint16_t fetchWord();
    int      execute(uint8_t opcode);        // returns cycles taken
    int      executeCB(uint8_t opcode);      // 0xCB-prefixed (unimplemented for now)

    // ---- Memory / stack helpers ----
    uint8_t  read(uint16_t addr);
    void     write(uint16_t addr, uint8_t value);
    void     push16(uint16_t value);
    uint16_t pop16();

    // ---- Flag helpers ----
    void setFlag(uint8_t mask, bool on);
    bool getFlag(uint8_t mask) const;

    // ---- State ----
    Memory&   memory;
    Registers regs;
    uint64_t  totalCycles_ = 0;
    bool      halted_ = false;
    bool      ime_    = false; // interrupt master enable

    uint8_t getReg8(uint8_t idx);
    void    setReg8(uint8_t idx, uint8_t value);
    int     executeALU(uint8_t op, uint8_t value);

    bool checkCondition(uint8_t cc) const {
        switch (cc) {
            case 0: return !getFlag(FLAG_Z); // NZ
            case 1: return  getFlag(FLAG_Z); // Z
            case 2: return !getFlag(FLAG_C); // NC
            case 3: return  getFlag(FLAG_C); // C
        }
        return false;
    }
};