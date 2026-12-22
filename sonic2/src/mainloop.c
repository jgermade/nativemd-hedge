/*
 * mainloop.c - the frame wait (s2disasm: s2.asm WaitForVint; REV01).
 *
 * WaitForVint's busy loop is the game's wait point (contract, section 5): wait_until on
 * Vint_routine, which the V-INT handler clears. A wait cannot have a routine suite: it is
 * checked by the hybrid runs (with and without C).
 */
#include "sonic2.h"
#include "ccr.h"

static bool vint_done(void *user)
{
    (void)user;
    return m68k_rd8(S2_Vint_routine) == 0;              /* tst.b (Vint_routine).w */
}

void abi_WaitForVint(void)
{
    M68K.sr = 0x2300;                                   /* move #$2300,sr */
    abi_WaitForVint_loop();
}

/* The wait itself: where a state saved at the end of a frame goes on. */
void abi_WaitForVint_loop(void)
{
    wait_until(vint_done, NULL);                        /* - / bne.s - */
    s2_read_joypads_pending();                          /* MOD(input-early): V-INT's read, here */
    ccr_logic(0, 8);                                    /* the last tst.b: zero */
}
