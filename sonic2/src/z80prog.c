/*
 * z80prog.c - the Z80's programs (nativemd z80.h): the boot's start-up code (common/z80boot.c)
 * or the sound driver SoundDriverLoad puts there later (smps.c). The entry at 0000 looks at
 * the RAM and runs that program's C.
 */
#include "sonic2.h"
#include "smps.h"
#include "z80boot.h"

/* di; ld sp,zStack; jp zStartDAC: the driver's first bytes */
static const uint8_t sound_driver[] = { 0xF3, 0x31, 0x80, 0x1B, 0xC3, 0x67, 0x01 };

static void z80_reset_entry(void)
{
    if (z80_ram_holds(sound_driver, sizeof sound_driver)) smps_run();
    else z80_boot_program();
}

const nmd_z80_routine sonic2_z80_routines[2] = {
    { 0x0000, z80_reset_entry, "Z80 reset (start-up code or sound driver)" },
    { 0x0038, smps_interrupt, "zVInt" },
};
