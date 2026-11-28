#include "core/rom_runner.hpp"
#include <iostream>

int main(int argc, char** argv) {
    const char* path = (argc > 1) ? argv[1] : "roms/01-special.gb";
    RomResult r = run_rom(path);
    if (r.loadFailed) return 1;

    std::cout << r.serial;
    if (!r.serial.empty() && r.serial.back() != '\n') std::cout << '\n';

    std::cout << "[done] " << r.cycles << " cycles"
              << (r.crashed ? " (halted)" : "") << "\n";
    return r.passed ? 0 : 1;
}