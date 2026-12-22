/*
 * z80boot.c - the boot's start-up code for the Z80 (SetupValues_Z80 in both disassemblies,
 * the same 38 bytes): Z80 RAM cleared, the registers too, then a jump to itself forever.
 */
#include <string.h>

#include "nativemd/nativemd.h"
#include "z80boot.h"

/* Its first bytes, as the 68000 copies them. */
static const uint8_t startup_code[] = { 0xAF, 0x01, 0xD9, 0x1F, 0x11, 0x27, 0x00, 0x21, 0x26, 0x00 };

bool z80_ram_holds(const uint8_t *code, size_t n) { return memcmp(nmd_z80_ram(), code, n) == 0; }

/* Clear the rest of Z80 RAM (21 cycles a byte), then jump to itself forever. */
static void startup(void)
{
    z80_delay(4 + 10 + 10 + 10 + 6);                    /* xor a; ld bc; ld de; ld hl; ld sp,hl */
    z80_wr(0x0026, 0);                                  /* ld (hl),a */
    z80_delay(7);
    for (uint16_t de = 0x0027; de != 0x2000; de++) {    /* ldir: the stack, to the end of RAM */
        z80_wr(de, z80_rd((uint16_t)(de - 1)));
        z80_delay(de == 0x1FFF ? 16 : 21);
    }
    /* pops (zeros), ld i,a; ld r,a; ex af,af'; exx; ld sp,hl; di; im 1 */
    memset(&Z80, 0, sizeof Z80);
    Z80.im = 1;
    z80_delay(14 * 2 + 9 * 2 + 10 * 8 + 4 + 4 + 6 + 4 + 8);
    z80_wr(0x0000, 0xE9);                               /* ld (hl),0E9h: jp (hl) */
    z80_delay(10 + 4);
    for (;;) z80_wait_vblank();                         /* jp (hl) at 0000, forever */
}

void z80_boot_program(void)
{
    if (z80_ram_holds(startup_code, sizeof startup_code)) startup();
    if (nmd_z80_ram()[0] == 0xE9) for (;;) z80_wait_vblank();   /* jp (hl) at 0000 */
    nmd_fatal("Z80 released from reset with an unknown program in its RAM (%02X %02X %02X %02X)",
              nmd_z80_ram()[0], nmd_z80_ram()[1], nmd_z80_ram()[2], nmd_z80_ram()[3]);
}
