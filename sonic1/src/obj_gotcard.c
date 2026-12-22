/*
 * obj_gotcard.c - the end-of-act results card (object $3A; s1disasm: _incObj/3A Got
 * Through Card.asm, FixBugs = 0): "SONIC HAS PASSED", the act, the time and ring bonuses
 * slide in, the bonuses are counted into the score, then the next level (LevelOrder) or
 * the SBZ2 cutscene. Registers, bus accesses and flags as the original.
 */
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])

enum {
    obID = 0x00, obRender = 0x01, obGfx = 0x02, obMap = 0x04, obX = 0x08, obScreenY = 0x0A,
    obFrame = 0x1A, obTimeFrame = 0x1E, obRoutine = 0x24, got_mainX = 0x30, got_finalX = 0x32,
};

#define V_ENDCARDRING 0xFFD700u                         /* the ring bonus element's slot */

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static bool dbf(int n)
{
    uint16_t c = (uint16_t)(M68K.d[n] - 1);
    M68K.d[n] = set_w(M68K.d[n], c);
    return c != 0xFFFF;
}
static void wr8_flags(uint32_t a, uint32_t v)  { m68k_wr8(a, (uint8_t)v); ccr_logic(v, 8); }
static void wr16_flags(uint32_t a, uint32_t v) { m68k_wr16(a, (uint16_t)v); ccr_logic(v, 16); }
static void wr32_flags(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static void clr8(uint32_t a) { m68k_clr8(a); ccr_logic(0, 8); }

/* Got_Main: the seven elements, from Got_ItemData, back to back from a0. */
static void got_main(uint32_t a0)
{
    M68K.a[1] = a0;
    M68K.a[2] = S1_Got_ItemData;
    moveq(D(1), 7 - 1);
    do {
        uint32_t a1 = M68K.a[1];
        wr8_flags(a1 + obID, 0x3A);                     /* id_GotThroughCard */
        wr16_flags(a1 + obX, m68k_rd16(M68K.a[2]));
        wr16_flags(a1 + got_finalX, m68k_rd16(M68K.a[2])); M68K.a[2] += 2;
        wr16_flags(a1 + got_mainX, m68k_rd16(M68K.a[2])); M68K.a[2] += 2;
        wr16_flags(a1 + obScreenY, m68k_rd16(M68K.a[2])); M68K.a[2] += 2;
        wr8_flags(a1 + obRoutine, m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
        move_b(D(0), m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
        cmp_b(M68K.d[0], 6);
        if (flag(M68K_SR_Z)) add_b(D(0), m68k_rd8(S1_v_act));   /* the act number */
        wr8_flags(a1 + obFrame, M68K.d[0]);
        wr32_flags(a1 + obMap, S1_Map_Got);
        wr16_flags(a1 + obGfx, 0x8580);                 /* ArtTile_Title_Card | Tile_Prio */
        wr8_flags(a1 + obRender, 0);
        M68K.a[1] += 0x40;
    } while (dbf(1));
}

/* Display unless off screen: bmi / bhs (FixBugs = 0) skip it. */
static void display_on_screen(uint32_t a0)
{
    move_w(D(0), m68k_rd16(a0 + obX));
    if (flag(M68K_SR_N)) return;
    cmp_w(M68K.d[0], 0x80 + 320 + 64);
    if (s1_fixbugs) {                                   /* MOD(fixbugs): $50 < X <= $200 */
        if ((int16_t)lo_w(M68K.d[0]) > 0x80 + 320 + 64) return;
        cmp_w(M68K.d[0], 0x80 - 64 + 16);
        if ((int16_t)lo_w(M68K.d[0]) > 0x80 - 64 + 16) abi_DisplaySprite();
        return;
    }
    if (!flag(M68K_SR_C)) return;
    abi_DisplaySprite();
}

/* Toward the target in d0 at d1 (cmp.w obX(a0),d0; beq; bge: d1, else -d1): true when there. */
static bool move_toward(uint32_t a0)
{
    cmp_w(M68K.d[0], m68k_rd16(a0 + obX));
    if (flag(M68K_SR_Z)) return true;
    if (flag(M68K_SR_N) != flag(M68K_SR_V)) neg_w(D(1));   /* blt: from the right */
    add_m16(a0 + obX, lo_w(M68K.d[1]));
    return false;
}

static void got_wait(uint32_t a0)                      /* routines 4, 8, $C */
{
    sub_m16(a0 + obTimeFrame, 1);
    if (flag(M68K_SR_Z)) addi_m8(a0 + obRoutine, 2);
    abi_DisplaySprite();
}

static void got_sbz2_move_out(uint32_t a0)             /* routine $E */
{
    moveq(D(1), 2 * 0x10);
    move_w(D(0), m68k_rd16(a0 + got_finalX));
    if (!move_toward(a0)) { display_on_screen(a0); return; }
    ccr_cmp(m68k_rd8(a0 + obFrame), 4, 8);              /* Got_SBZ2_StartCutscene */
    if (!flag(M68K_SR_Z)) { abi_DeleteObject(); return; }
    addi_m8(a0 + obRoutine, 2);
    clr8(S1_f_lockctrl);
    move_w(D(0), 0x8D);                                 /* bgm_FZ */
    abi_QueueSound1();
}

static void got_move_in(uint32_t a0)                   /* routine 2 */
{
    moveq(D(1), 0x10);
    move_w(D(0), m68k_rd16(a0 + got_mainX));
    if (!move_toward(a0)) { display_on_screen(a0); return; }
    ccr_cmp(m68k_rd8(V_ENDCARDRING + obRoutine), 0x0E, 8);   /* .reachedXTarget */
    if (flag(M68K_SR_Z)) {                              /* the SBZ2 cutscene */
        wr8_flags(a0 + obRoutine, 0x0E);
        got_sbz2_move_out(a0);
        return;
    }
    ccr_cmp(m68k_rd8(a0 + obFrame), 4, 8);
    if (!flag(M68K_SR_Z)) { display_on_screen(a0); return; }   /* only the ring bonus goes on */
    addi_m8(a0 + obRoutine, 2);
    wr16_flags(a0 + obTimeFrame, 3 * 60);
    got_wait(a0);
}

static void got_bonus(uint32_t a0)                     /* routine 6 */
{
    abi_DisplaySprite();
    wr8_flags(S1_f_endactbonus, 1);
    moveq(D(0), 0);
    uint16_t v = m68k_rd16(S1_v_timebonus);
    tst_w(v);
    if (v) { add_w(D(0), 10); sub_m16(S1_v_timebonus, 10); }
    v = m68k_rd16(S1_v_ringbonus);
    tst_w(v);
    if (v) { add_w(D(0), 10); sub_m16(S1_v_ringbonus, 10); }
    tst_w(M68K.d[0]);
    if (lo_w(M68K.d[0])) {                              /* .addBonusPoints */
        abi_AddPoints();
        move_b(D(0), m68k_rd8(S1_v_vblank_byte));
        and_b(D(0), 3);
        if (!flag(M68K_SR_Z)) return;
        move_w(D(0), 0xCD);                             /* sfx_Switch: every fourth frame */
        abi_QueueSound2();
        return;
    }
    move_w(D(0), 0xC5);                                 /* sfx_Cash */
    abi_QueueSound2();
    addi_m8(a0 + obRoutine, 2);
    ccr_cmp(m68k_rd16(S1_v_zone), 0x0501, 16);          /* id_SBZ_act2 */
    if (flag(M68K_SR_Z)) addi_m8(a0 + obRoutine, 4);
    wr16_flags(a0 + obTimeFrame, 3 * 60);
}

static void got_next_level(void)                       /* routine $A */
{
    move_b(D(0), m68k_rd8(S1_v_zone));
    and_w(D(0), 7);
    lsl_w(D(0), 3);
    move_b(D(1), m68k_rd8(S1_v_act));
    and_w(D(1), 3);
    add_w(D(1), M68K.d[1]);
    add_w(D(0), M68K.d[1]);
    move_w(D(0), m68k_rd16(S1_LevelOrder + sext_w(M68K.d[0])));
    wr16_flags(S1_v_zone, M68K.d[0]);
    tst_w(M68K.d[0]);
    if (!lo_w(M68K.d[0])) wr8_flags(S1_v_gamemode, 0x00);     /* back to the Sega screen */
    else {
        clr8(S1_v_lastlamp);
        uint8_t r = m68k_rd8(S1_f_bigring);
        ccr_logic(r, 8);
        if (r) wr8_flags(S1_v_gamemode, 0x10);          /* id_Special */
        else wr16_flags(S1_f_restart, 1);
    }
    abi_DisplaySprite();
}

void obj_GotThroughCard(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Got_Index, obRoutine);
    if (t == S1_Got_ChkPLC) {
        uint32_t p = m68k_rd32(S1_v_plc_buffer);
        ccr_logic(p, 32);
        if (p) return;                                  /* the title card art is still coming */
        got_main(a0);
        got_move_in(a0);
    } else if (t == S1_Got_MoveIn) got_move_in(a0);
    else if (t == S1_Got_Wait) got_wait(a0);
    else if (t == S1_Got_Bonus) got_bonus(a0);
    else if (t == S1_Got_NextLevel) got_next_level();
    else if (t == S1_Got_SBZ2_MoveOut) got_sbz2_move_out(a0);
    else if (t == S1_Got_SBZ2_Boundary) {
        add_m16(S1_v_limitright2, 2);
        ccr_cmp(m68k_rd16(S1_v_limitright2), 0x2100, 16);   /* boss_sbz2_x + $B0 */
        if (flag(M68K_SR_Z)) abi_DeleteObject();
    } else jump_routine(t);
}
