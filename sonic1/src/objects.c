/*
 * objects.c - object helper routines of Sonic 1: FindFreeObj, out_of_range, RememberState.
 * DeleteObject, ObjectFall, SpeedToPos, DisplaySprite and FindNextFreeObj are shared with
 * Sonic 2: common/obj.c.
 * Bus accesses and register/flag results match the originals one for one.
 */
#include "sonic1.h"
#include "ccr.h"
#include "obj.h"

/* Object fields (_Constants.asm) */
enum { obX = 0x08, obRespawnNo = 0x23 };
#define OBJECT_SIZE     0x40u

void abi_FindFreeObj(void)
{
    M68K.a[1] = sext_w(S1_v_lvlobjspace & 0xFFFF);             /* lea (v_lvlobjspace).w,a1 */
    sc_scan_free((uint16_t)((S1_v_lvlobjend - S1_v_lvlobjspace) / OBJECT_SIZE - 1));
}

/* ---- out_of_range (macro) and RememberState ------------------------------------------ */

/*
 * out_of_range: d0 = (obX & $FF80) - ((screen x - 128) & $FF80); true if d0 > 640
 * (unsigned: objects left of the window wrap to large values). Leaves d0/d1 and flags
 * as the macro does (cmpi.w #128+320+192,d0).
 */
bool s1_out_of_range(uint32_t a0) { return s1_out_of_range_pos(a0 + obX); }

/* out_of_range with an explicit position operand (e.g. ring_origX(a0)). */
bool s1_out_of_range_pos(uint32_t pos)
{
    uint16_t x = (uint16_t)(m68k_rd16(pos) & 0xFF80);        /* move.w pos,d0; andi.w */
    uint16_t sx = m68k_rd16(S1_v_screenposx);                 /* move.w (v_screenposx).w,d1 */
    uint16_t d1 = (uint16_t)((uint16_t)(sx - 128) & 0xFF80);  /* subi.w #128,d1; andi.w */
    uint16_t d0 = (uint16_t)(x - d1);                         /* sub.w d1,d0 */
    ccr_sub(x, d1, 16);
    M68K.d[0] = set_w(M68K.d[0], d0);
    M68K.d[1] = set_w(M68K.d[1], d1);
    ccr_cmp(d0, 128 + 320 + 192, 16);
    return d0 > 128 + 320 + 192;                              /* bhi */
}

/* moveq #0,d0; move.b field(a0),d0; move.w Index(pc,d0.w),d1: the jump table target.
 * The jump itself (jmp / jsr Index(pc,d1.w)) does not change the flags. */
uint32_t s1_routine_target(uint32_t index, unsigned field)
{
    uint8_t r = m68k_rd8(M68K.a[0] + field);
    M68K.d[0] = r;
    uint16_t off = m68k_rd16(index + sext_w(r));
    M68K.d[1] = set_w(M68K.d[1], off);
    ccr_logic(off, 16);
    return (index + sext_w(off)) & 0xFFFFFF;
}

void abi_RememberState(void)
{
    uint32_t a0 = M68K.a[0];
    if (!s1_out_of_range(a0)) {
        abi_DisplaySprite();                                  /* bra.w DisplaySprite */
        return;
    }
    M68K.a[2] = sext_w(S1_v_objstate & 0xFFFF);               /* lea (v_objstate).w,a2 */
    uint8_t n = m68k_rd8(a0 + obRespawnNo);                   /* moveq #0,d0; move.b */
    M68K.d[0] = n;
    ccr_logic(n, 8);
    if (n != 0) {                                             /* bclr #7,2(a2,d0.w) */
        uint32_t a = M68K.a[2] + 2 + n;
        uint8_t v = m68k_rd8(a);
        m68k_wr8(a, v & 0x7F);
        ccr_set(M68K_SR_Z, !(v & 0x80));
    }
    abi_DeleteObject();                                       /* bra.w DeleteObject */
}
