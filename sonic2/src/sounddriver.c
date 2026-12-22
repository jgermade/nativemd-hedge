/*
 * sounddriver.c - the sound driver into the Z80's RAM (s2disasm: s2.sounddriver.asm
 * SoundDriverLoad, DecompressSoundDriver; REV01). Saxman's compression: a byte of flags for
 * eight items, each a byte or a copy of 3 to 18 from what is written (or of zeros, before its
 * start).
 *
 * The original saves every register: this uses none. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm EC000-EC0E8).
 */
#include "sonic2.h"

#define Z80_RAM             0xA00000u
#define zPalModeByte        0xA00007u
#define Z80_Bus_Request     0xA11100u
#define Z80_Reset           0xA11200u
#define VDP_status_low      0xC00005u
#define Snd_Driver          0x0EC0E8u
#define Snd_Driver_size     0x0F64u                     /* the instruction the builder patches */

static void decompress(void)
{
    uint32_t from = Snd_Driver, to = 0;
    uint16_t left = Snd_Driver_size, flags = 0;
    uint8_t b;
#define NEXT_BYTE() do { b = m68k_rd8(from++); if (--left == 0) return; } while (0)   /* the last is dropped */
    for (;;) {
        flags >>= 1;
        if (!(flags & 0x100)) {
            NEXT_BYTE();
            flags = (uint16_t)(b | 0xFF00);
        }
        NEXT_BYTE();
        if (flags & 1) {
            m68k_wr8(Z80_RAM + to++, b);
            continue;
        }
        uint32_t at = b;
        NEXT_BYTE();
        unsigned count = (b & 0x0Fu) + 3;
        at = ((at | (b & 0xF0u) << 4) + 0x12) & 0xFFF;
        at |= to & 0xF000;                              /* in the last 4096 bytes */
        bool zeros = false;
        if (at > to) {
            zeros = at < 0x1000;
            at -= 0x1000;
        }
        for (; count; count--) m68k_wr8(Z80_RAM + to++, zeros ? 0 : m68k_rd8(Z80_RAM + at++));
    }
#undef NEXT_BYTE
}

void abi_SoundDriverLoad(void)
{
    uint16_t sr = M68K.sr;
    M68K.sr = 0x2700;
    m68k_wr16(Z80_Bus_Request, 0x100);
    m68k_wr16(Z80_Reset, 0x100);
    while (m68k_rd8(Z80_Bus_Request) & 1) {}
    decompress();
    uint8_t pal = m68k_rd8(VDP_status_low) & 1;
    m68k_wr8(zPalModeByte, pal ? 0xFF : 0);
    m68k_wr16(Z80_Reset, 0);
    m68k_wr16(Z80_Bus_Request, 0);
    m68k_wr16(Z80_Reset, 0x100);                        /* (after 231 turns of a loop) */
    M68K.sr = sr;
}
