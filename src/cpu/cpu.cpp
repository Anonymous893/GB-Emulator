#include "cpu.hpp"
#include "memory/memory.hpp" // provides read/write interface
#include <iostream>

CPU::CPU(Memory& mem) : memory(mem) {
    reset();
}

void CPU::reset() {
    regs.reset();
    totalCycles_ = 0;
    halted_ = false;
    ime_    = false;
}

// ---------------------------------------------------------------
// Fetch helpers
// ---------------------------------------------------------------
uint8_t CPU::fetchByte() {
    uint8_t value = read(regs.pc);
    regs.pc++;
    return value;
}

uint16_t CPU::fetchWord() {
    // Game Boy is little-endian
    uint8_t lo = fetchByte();
    uint8_t hi = fetchByte();
    return static_cast<uint16_t>(hi << 8 | lo);
}

// ---------------------------------------------------------------
// The main loop step: fetch -> decode -> execute
// ---------------------------------------------------------------
void CPU::step() {
    // TODO: check for pending interrupts here before fetching
    //       (V-Blank, Timer, Serial, Joypad).

    if (halted_) {
        totalCycles_ += 4;
        return;
    }

    uint8_t opcode = fetchByte();
    int cycles = execute(opcode);
    totalCycles_ += cycles;
}

void CPU::run(uint32_t cycleBudget) {
    uint64_t end = totalCycles_ + cycleBudget;
    while (totalCycles_ < end) {
        step();
    }
}

// ---------------------------------------------------------------
// Memory access wrappers — the Memory class decides what's ROM,
// VRAM, WRAM, or memory-mapped I/O.
// ---------------------------------------------------------------
uint8_t CPU::read(uint16_t addr) {
    return memory.read(addr);
}

void CPU::write(uint16_t addr, uint8_t value) {
    memory.write(addr, value);
}

// ---------------------------------------------------------------
// Stack helpers (SP is pre-decrement on push, post-increment on pop)
// ---------------------------------------------------------------
void CPU::push16(uint16_t value) {
    regs.sp--;
    write(regs.sp, static_cast<uint8_t>(value >> 8));
    regs.sp--;
    write(regs.sp, static_cast<uint8_t>(value & 0xFF));
}

uint16_t CPU::pop16() {
    uint8_t lo = read(regs.sp++);
    uint8_t hi = read(regs.sp++);
    return static_cast<uint16_t>(hi << 8 | lo);
}

// ---------------------------------------------------------------
// Flag helpers
// ---------------------------------------------------------------
void CPU::setFlag(uint8_t mask, bool on) {
    if (on) regs.f |= mask;
    else    regs.f &= ~mask;
    regs.f &= 0xF0; // bits 0-3 of F are unused on real hardware
}

bool CPU::getFlag(uint8_t mask) const {
    return (regs.f & mask) != 0;
}