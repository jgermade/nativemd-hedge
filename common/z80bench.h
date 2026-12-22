/*
 * z80bench.h - a game's Z80 driver alone, played from a script, with its C or as the original
 * program interpreted: both must give the same accesses to the chips at the same cycles, and
 * the same RAM as each frame starts (scripts/smps.py, sonic1/scripts/dac.py).
 */
#ifndef COMMON_Z80BENCH_H
#define COMMON_Z80BENCH_H

#include <stddef.h>
#include <stdint.h>

#include "nativemd/nativemd.h"

typedef struct z80_bench {
    const char *name;
    void (*load)(void);                                 /* the 68000's: the driver into Z80 RAM, its reset */
    const nmd_z80_routine *z80;                         /* its C */
    size_t z80_count;
    const uint16_t (*ram)[2];                           /* what the checksums cover, [from, to); ends in { 0, 0 } */
} z80_bench;

int z80_bench_main(int argc, char **argv, const z80_bench *b);

#endif
