/* smps_main.c - s2-smps: the sound driver alone, from a script (common/z80bench.c, scripts/smps.py). */
#include "sonic2.h"
#include "z80bench.h"

/* the drum's rate, the driver's variables, the song without the stack above it, the tracks */
static const uint16_t ram[][2] = { { 0x010C, 0x010D }, { 0x12FE, 0x1308 }, { 0x1380, 0x1B40 }, { 0x1B80, 0x1FF4 }, { 0, 0 } };

int main(int argc, char **argv)
{
    static const z80_bench bench = { "s2-smps", abi_SoundDriverLoad, sonic2_z80_routines, 2, ram };
    return z80_bench_main(argc, argv, &bench);
}
