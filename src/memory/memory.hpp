#pragma once
#include <array>
#include <cstdint>
#include <string>

class Memory {
public:
    Memory();
    uint8_t read(uint16_t addr) const;
    void    write(uint16_t addr, uint8_t value);
    const std::string& serialOutput() const { return serial_output_; }

private:
    std::array<uint8_t, 0x10000> data{};
    std::string serial_output_;
};