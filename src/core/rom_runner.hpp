#pragma once
#include "cpu/cpu.hpp"
#include "memory/cartridge.hpp"
#include "memory/memory.hpp"
#include <cstdint>
#include <filesystem>
#include <string>
#include <iostream>
#include <set>
#include <vector>

struct RomResult {
    std::string name;
    std::string serial;
    uint64_t    cycles      = 0;
    bool        crashed     = false;
    bool        passed      = false;
    bool        loadFailed  = false;
};

inline RomResult run_rom(const std::filesystem::path& path,
                         uint64_t maxCycles = 100'000'000) {
    RomResult r;
    r.name = path.filename().string();

    Memory    mem;
    CPU       cpu(mem);
    Cartridge cart;
    if (!cart.load(path.string())) { r.loadFailed = true; return r; }
    cart.writeToMemory(mem);

    std::vector<uint16_t> recentPCs;
    recentPCs.reserve(64);

    while (cpu.cycles() < maxCycles && !cpu.isHalted()) {
        recentPCs.push_back(cpu.registers().pc);
        if (recentPCs.size() > 64) recentPCs.erase(recentPCs.begin());
        cpu.step();
    }

    r.cycles  = cpu.cycles();
    r.crashed = cpu.isHalted();
    r.serial  = mem.serialOutput();
    r.passed  = r.serial.find("Passed") != std::string::npos;

    if (!r.crashed && r.cycles >= maxCycles && !r.passed) {
        std::cerr << "\n[HANG] " << r.name << "\n";
        std::cerr << "  Register state: ";
        const auto& reg = cpu.registers();
        std::cerr << "AF=" << std::hex << reg.af
                  << " BC=" << reg.bc
                  << " DE=" << reg.de
                  << " HL=" << reg.hl
                  << " SP=" << reg.sp
                  << " PC=" << reg.pc << std::dec << "\n";
        std::cerr << "  Last 64 PCs: ";
        for (auto pc : recentPCs) std::cerr << std::hex << pc << " ";
        std::cerr << std::dec << "\n";

        // How tight is the loop?
        std::set<uint16_t> uniq(recentPCs.begin(), recentPCs.end());
        std::cerr << "  Unique PCs in window: " << uniq.size() << "\n";
    }

    return r;
}