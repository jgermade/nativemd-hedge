/* dac_main.c - s1-dac: the DAC driver alone, from a script (common/z80bench.c, scripts/dac.py). */
#include "sonic1.h"
#include "z80bench.h"

static const uint16_t ram[][2] = { { 0x1FFF, 0x2000 }, { 0, 0 } };   /* zDAC_Sample */

int main(int argc, char **argv)
{
    static const z80_bench bench = { "s1-dac", abi_DACDriverLoad, sonic1_z80_routines, 1, ram };
    return z80_bench_main(argc, argv, &bench);
}
