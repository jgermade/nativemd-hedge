/*
 * nemesis.h - a Nemesis archive's tiles decoded from the ROM image (not through the bus: no
 * traced access, no machine state), for what the games draw outside their code (the host's
 * menu, mods). Shared by Sonic 1 and Sonic 2.
 */
#ifndef COMMON_NEMESIS_H
#define COMMON_NEMESIS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "nativemd/nativemd.h"

/*
 * The tiles (32 bytes each, as in VRAM) of the archive at `at` in the ROM, at most
 * max_tiles. The format (NemDec): a header word (bit 15: XOR rows; the tile count), a code
 * table (a byte with bit 7 set: the next entries' palette index; else repeat count - 1 in
 * bits 4-6 and code length in bits 0-3, then the code), $FF, then the bit stream: a code, or
 * 111111 and 7 inline bits (repeat count - 1, index). Returns the tile count (0: none, or
 * not an archive).
 */
static inline int nemesis_tiles(uint32_t at, uint8_t *out, int max_tiles)
{
    size_t size;
    const uint8_t *rom = nmd_rom(&size);
    if (at + 2 > size) return 0;
    unsigned head = (unsigned)rom[at] << 8 | rom[at + 1];
    bool xor_rows = (head & 0x8000) != 0;
    int tiles = (int)(head & 0x7FFF);
    if (tiles > max_tiles) return 0;
    size_t p = at + 2;
    struct { uint8_t len, nyb, count; } table[256] = { { 0, 0, 0 } };
    unsigned nyb = 0;
    while (p < size && rom[p] != 0xFF) {
        uint8_t b = rom[p++];
        if (b & 0x80) { nyb = b & 0x0F; continue; }
        unsigned len = b & 0x0F, count = ((b >> 4) & 7) + 1, code = p < size ? rom[p++] : 0;
        if (len == 0 || len > 8) return 0;
        unsigned first = (code << (8 - len)) & 0xFF;
        for (unsigned k = 0; k < (1u << (8 - len)); k++) {
            table[first + k].len = (uint8_t)len;
            table[first + k].nyb = (uint8_t)nyb;
            table[first + k].count = (uint8_t)count;
        }
    }
    p++;                                                /* the $FF */
    uint32_t bits = 0;
    int nbits = 0;
    unsigned rows = (unsigned)tiles * 8, row_n = 0, nybs = 0;
    uint32_t row = 0, prev = 0;
#define NEED(n) while (nbits < (n)) { bits = bits << 8 | (p < size ? rom[p] : 0); p++; nbits += 8; }
    while (row_n < rows) {
        NEED(8);
        unsigned peek = (bits >> (nbits - 8)) & 0xFF, n, v;
        if ((peek >> 2) == 0x3F) {                      /* inline */
            nbits -= 6;
            NEED(7);
            unsigned in = (bits >> (nbits - 7)) & 0x7F;
            nbits -= 7;
            n = (in >> 4) + 1;
            v = in & 0x0F;
        } else {
            if (!table[peek].len) return 0;
            nbits -= table[peek].len;
            n = table[peek].count;
            v = table[peek].nyb;
        }
        while (n-- && row_n < rows) {
            row = row << 4 | v;
            if (++nybs == 8) {
                if (xor_rows) row ^= prev;
                prev = row;
                uint8_t *o = out + row_n * 4;
                o[0] = (uint8_t)(row >> 24); o[1] = (uint8_t)(row >> 16); o[2] = (uint8_t)(row >> 8); o[3] = (uint8_t)row;
                row_n++;
                nybs = 0;
                row = 0;
            }
        }
    }
#undef NEED
    return tiles;
}

/* Pixel (r, c) of a 4-bit tile: its colour index. */
static inline int nemesis_px(const uint8_t *t, int r, int c) { uint8_t b = t[r * 4 + c / 2]; return (c & 1) ? b & 15 : b >> 4; }

#endif
