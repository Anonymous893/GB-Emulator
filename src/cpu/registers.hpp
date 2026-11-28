#pragma once
#include <cstdint>

struct Registers {
    union {
        struct { uint8_t f, a; }; // F = low byte, A = high byte
        uint16_t af;
    };
    union {
        struct { uint8_t c, b; };
        uint16_t bc;
    };
    union {
        struct { uint8_t e, d; };
        uint16_t de;
    };
    union {
        struct { uint8_t l, h; };
        uint16_t hl;
    };

    uint16_t sp = 0x0000;
    uint16_t pc = 0x0000;

    // Post-BIOS register state (what the boot ROM leaves behind)
    void reset() {
        af = 0x01B0;
        bc = 0x0013;
        de = 0x00D8;
        hl = 0x014D;
        sp = 0xFFFE;
        pc = 0x0100; // entry point of a cartridge
    }
};