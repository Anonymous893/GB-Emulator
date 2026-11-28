#include "memory.hpp"

Memory::Memory() = default;

uint8_t Memory::read(uint16_t addr) const { return data[addr]; }
void    Memory::write(uint16_t addr, uint8_t value) { 
    data[addr] = value;

    // --- Blargg serial output hook ---
    if (addr == 0xFF02 && value == 0x81) {
        char c = static_cast<char>(data[0xFF01]);
        serial_output_.push_back(c);
        data[0xFF02] = 0x00; // Acknowledge the transfer
    }
}