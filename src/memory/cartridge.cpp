#include "cartridge.hpp"
#include "memory.hpp"
#include <fstream>
#include <iostream>

bool Cartridge::load(const std::string& path) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) {
        std::cerr << "[Cart] Could not open " << path << "\n";
        return false;
    }

    std::streamsize size = file.tellg();
    file.seekg(0, std::ios::beg);
    rom_.resize(static_cast<size_t>(size));
    if (!file.read(reinterpret_cast<char*>(rom_.data()), size)) {
        std::cerr << "[Cart] Read failed on " << path << "\n";
        return false;
    }

    // Title lives at 0x0134..0x0143 (ASCII, null/zero padded)
    title_.assign(reinterpret_cast<const char*>(rom_.data() + 0x0134), 16);
    title_.erase(title_.find('\0') == std::string::npos
                     ? title_.size() : title_.find('\0'));

    std::cout << "[Cart] Loaded \"" << title_ << "\" ("
              << rom_.size() << " bytes)\n";
    return true;
}

void Cartridge::writeToMemory(Memory& mem) const {
    // Good enough for 32 KiB no-MBC ROMs like Blargg's individual tests.
    for (size_t i = 0; i < rom_.size() && i < 0x8000; ++i)
        mem.write(static_cast<uint16_t>(i), rom_[i]);
}