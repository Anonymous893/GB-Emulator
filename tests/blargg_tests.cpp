#include <catch2/catch_test_macros.hpp>
#include "core/rom_runner.hpp"
#include <filesystem>

namespace fs = std::filesystem;

TEST_CASE("Blargg cpu_instrs", "[blargg][integration]") {
    const fs::path romsDir = GB_ROMS_DIR;

    const char* roms[] = {
        "01-special.gb",
        "03-op sp,hl.gb",
        "04-op r,imm.gb",
        "05-op rp.gb",
        "06-ld r,r.gb",
        "07-jr,jp,call,ret,rst.gb",
        "08-misc instrs.gb",
        "09-op r,r.gb",
        "10-bit ops.gb",
        "11-op a,(hl).gb",
    };

    for (const char* name : roms) {
        DYNAMIC_SECTION(name) {
            auto path = romsDir / name;
            if (!fs::exists(path)) {
                WARN("ROM missing, skipping: " << path);
                return;
            }
            RomResult r = run_rom(path);
            INFO("Serial output:\n" << r.serial);
            INFO("Cycles: " << r.cycles << (r.crashed ? " (crashed)" : ""));
            REQUIRE_FALSE(r.loadFailed);
            REQUIRE(r.passed);
        }
    }
}

// Separate entry for 02 so its expected failure doesn't pollute the list above.
// Remove the [!mayfail] tag once interrupt dispatch is implemented.
TEST_CASE("Blargg 02-interrupts", "[blargg][!mayfail]") {
    fs::path path = fs::path(GB_ROMS_DIR) / "02-interrupts.gb";
    if (!fs::exists(path)) { WARN("ROM missing, skipping"); return; }
    RomResult r = run_rom(path);
    INFO("Serial output:\n" << r.serial);
    REQUIRE(r.passed);
}