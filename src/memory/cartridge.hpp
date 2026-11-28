#pragma once
#include <cstdint>
#include <string>
#include <vector>

class Memory;

class Cartridge {
public:
    bool load(const std::string& path);
    void writeToMemory(Memory& mem) const; // temporary until banking exists

    size_t size() const { return rom_.size(); }
    const std::string& title() const { return title_; }

private:
    std::vector<uint8_t> rom_;
    std::string title_;
};