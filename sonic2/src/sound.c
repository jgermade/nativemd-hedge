/*
 * sound.c - the 68000's sound queue (s2disasm: s2.asm PlayMusic, PlaySound, PlaySound2,
 * PlaySoundLocal; REV01): d0 = the ID, into Sound_Queue, which V_Int hands to the Z80's
 * driver (vint.c sndDriverInput). Flags as the original (a routine's last move or tst).
 */
#include "sonic2.h"

#include "ops.h"

#define Q_MUSIC0 (S2_Sound_Queue + 0)
#define Q_SFX0   (S2_Sound_Queue + 1)
#define Q_SFX1   (S2_Sound_Queue + 2)
#define Q_MUSIC1 (S2_Sound_Queue + 4)

static void put(uint32_t slot)                          /* move.b d0,(slot).w */
{
    m68k_wr8(slot, lo_b(M68K.d[0]));
    ccr_logic(lo_b(M68K.d[0]), 8);
}

void abi_PlayMusic(void)                                /* the first music slot, else the second */
{
    uint8_t m = m68k_rd8(Q_MUSIC0);
    ccr_logic(m, 8);
    put(m ? Q_MUSIC1 : Q_MUSIC0);
}

void abi_PlaySound(void)  { put(Q_SFX0); }
void abi_PlaySound2(void) { put(Q_SFX1); }

void abi_PlaySoundLocal(void)                           /* only for an object on screen (render flag 7) */
{
    uint8_t r = m68k_rd8(M68K.a[0] + 1);                /* tst.b render_flags(a0) */
    ccr_logic(r, 8);
    if (r & 0x80) put(Q_SFX0);
}
