/*
 * bridge.c - the GHZ bridge (object $11) and the platform checks it shares with other
 * objects (s1disasm: _incObj/11 GHZ Bridge.asm, sub PlatformObject & SlopeObject.asm;
 * FixBugs = 0: FindFreeObj for the logs, a 256 px display width, the parent displayed
 * before its range check). Same registers and bus accesses as the original, one for one;
 * flags as it leaves them at RTS.
 */
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])

enum { obID = 0, obRender = 1, obGfx = 2, obMap = 4, obX = 8, obY = 0xC, obVelY = 0x12,
       obHeight = 0x16, obPriority = 0x18, obActWid = 0x19, obRoutine = 0x24,
       bridge_children = 0x28, bridge_children_ram = 0x29, bridge_origY = 0x3C,
       bridge_nudge = 0x3E, bridge_currentlog = 0x3F };
#define BRIDGE_GFX 0x438Eu

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static void wr8_flags(uint32_t a, uint32_t v)  { m68k_wr8(a, (uint8_t)v); ccr_logic(v, 8); }
static void wr16_flags(uint32_t a, uint32_t v) { m68k_wr16(a, (uint16_t)v); ccr_logic(v, 16); }
static void wr32_flags(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static bool dbf(int n)
{
    uint16_t c = (uint16_t)(M68K.d[n] - 1);
    M68K.d[n] = set_w(M68K.d[n], c);
    return c != 0xFFFF;
}
static void mulu_w(uint32_t *d, uint32_t s)
{
    *d = (uint32_t)lo_w(*d) * lo_w(s);
    ccr_logic(*d, 32);
}
/* moveq #0,d0; move.b (src),d0; lsl.w #6,d0; addi.l #v_objspace&$FFFFFF,d0: a slot address. */
static uint32_t slot_of(uint8_t index)
{
    moveq(D(0), 0);
    move_b(D(0), index);
    lsl_w(D(0), 6);
    ccr_add(M68K.d[0], S1_v_objspace & 0xFFFFFF, 32);
    M68K.d[0] += S1_v_objspace & 0xFFFFFF;
    return M68K.d[0];
}
/* move.w aN,d5; subi.w #v_objspace&$FFFF,d5; lsr.w #6,d5; andi.w #$7F,d5: a slot index. */
static uint8_t index_of(uint32_t a)
{
    move_w(D(5), lo_w(a));
    sub_w(D(5), S1_v_objspace & 0xFFFF);
    lsr_w(D(5), 6);
    and_w(D(5), 0x7F);
    return lo_b(M68K.d[5]);
}

/* ---- Platform checks ------------------------------------------------------------------- */

/* Plat_NoXCheck_AltY: d0 = platform top; lands Sonic (a1) on a0 if he is at most 16 px
 * into it, coming down. */
static void plat_alty(void)
{
    uint32_t a0 = M68K.a[0], a1 = M68K.a[1];
    move_w(D(2), m68k_rd16(a1 + obY));
    move_b(D(1), m68k_rd8(a1 + obHeight));
    ext_w(D(1));
    add_w(D(1), M68K.d[2]);
    add_w(D(1), 4);
    sub_w(D(0), M68K.d[1]);
    if (!flag(M68K_SR_C) && !flag(M68K_SR_Z)) return;   /* bhi: above the platform */
    cmp_w(M68K.d[0], 0xFFF0);                           /* cmpi.w #-16,d0 */
    if (flag(M68K_SR_C)) return;                        /* blo: too far below */
    if (s1_fixbugs && m68k_rd16(S1_v_debuguse)) return; /* MOD(fixbugs): not in debug mode */
    uint8_t ctrl = m68k_rd8(S1_f_playerctrl);
    ccr_logic(ctrl, 8);
    if (ctrl & 0x80) return;
    ccr_cmp(m68k_rd8(a1 + obRoutine), 6, 8);
    if (!flag(M68K_SR_C)) return;                       /* Sonic is dying */
    add_w(D(2), M68K.d[0]);
    add_w(D(2), 3);
    wr16_flags(a1 + obY, M68K.d[2]);
    addi_m8(a0 + obRoutine, 2);
    abi_Plat_NoCheck();
}

static void plat_noxcheck(void)
{
    move_w(D(0), m68k_rd16(M68K.a[0] + obY));
    sub_w(D(0), 8);                                     /* assume 8 px tall */
    plat_alty();
}

/* lea (v_player).w,a1; moving up, or left / right of [x - d1, x + d1): false. */
static bool plat_x_check(void)
{
    M68K.a[1] = sext_w(S1_v_player & 0xFFFF);
    uint16_t vy = m68k_rd16(M68K.a[1] + obVelY);
    tst_w(vy);
    if (vy & 0x8000) return false;
    move_w(D(0), m68k_rd16(M68K.a[1] + obX));
    sub_w(D(0), m68k_rd16(M68K.a[0] + obX));
    add_w(D(0), M68K.d[1]);
    if (flag(M68K_SR_N)) return false;
    add_w(D(1), M68K.d[1]);
    cmp_w(M68K.d[0], M68K.d[1]);
    return flag(M68K_SR_C);                             /* bhs: right of it */
}

void abi_PlatformObject(void)
{
    if (plat_x_check()) plat_noxcheck();
}

void abi_PlatformObject_CustomHeight(void)              /* d3 = height */
{
    if (!plat_x_check()) return;
    move_w(D(0), m68k_rd16(M68K.a[0] + obY));
    sub_w(D(0), M68K.d[3]);
    plat_alty();
}

void abi_SlopeObject(void)                              /* a2 = heightmap */
{
    if (!plat_x_check()) return;
    if (btst(m68k_rd8(M68K.a[0] + obRender), 0)) {      /* x-flipped */
        move_w(D(0), (uint16_t)~lo_w(M68K.d[0]));
        add_w(D(0), M68K.d[1]);
    }
    lsr_w(D(0), 1);
    moveq(D(3), 0);
    move_b(D(3), m68k_rd8(M68K.a[2] + sext_w(lo_w(M68K.d[0]))));
    move_w(D(0), m68k_rd16(M68K.a[0] + obY));
    sub_w(D(0), M68K.d[3]);
    plat_alty();
}

/* ---- Bridge ---------------------------------------------------------------------------- */

/* Bri_Bend: every log's Y from the nudge's sine, the log stood on and the bridge length. */
static void bri_bend(void)
{
    uint32_t a0 = M68K.a[0];
    move_b(D(0), m68k_rd8(a0 + bridge_nudge));
    abi_CalcSine();
    move_w(D(4), M68K.d[0]);
    M68K.a[4] = S1_Bri_Data_Align;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + bridge_children));
    lsl_w(D(0), 4);
    moveq(D(3), 0);
    move_b(D(3), m68k_rd8(a0 + bridge_currentlog));
    move_w(D(2), M68K.d[3]);
    add_w(D(3), M68K.d[0]);
    moveq(D(5), 0);
    M68K.a[5] = S1_Bri_Data_Y_Max;
    move_b(D(5), m68k_rd8(M68K.a[5] + sext_w(lo_w(M68K.d[3]))));
    and_w(D(3), 0xF);
    lsl_w(D(3), 4);
    M68K.a[3] = M68K.a[4] + sext_w(lo_w(M68K.d[3]));
    M68K.a[2] = a0 + bridge_children_ram;
    do {                                                /* logs left of Sonic, and his */
        M68K.a[1] = slot_of(m68k_rd8(M68K.a[2]++));
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(M68K.a[3]++));
        add_w(D(0), 1);
        mulu_w(D(0), M68K.d[5]);
        mulu_w(D(0), M68K.d[4]);
        swap_l(D(0));
        add_w(D(0), m68k_rd16(M68K.a[1] + bridge_origY));
        wr16_flags(M68K.a[1] + obY, M68K.d[0]);
    } while (dbf(2));
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + bridge_children));
    moveq(D(3), 0);
    move_b(D(3), m68k_rd8(a0 + bridge_currentlog));
    add_b(D(3), 1);
    sub_b(D(3), M68K.d[0]);
    ccr_sub(0, lo_b(M68K.d[3]), 8);                     /* neg.b d3 */
    M68K.d[3] = set_b(M68K.d[3], (uint8_t)(0u - lo_b(M68K.d[3])));
    if (flag(M68K_SR_N)) return;
    move_w(D(2), M68K.d[3]);
    lsl_w(D(3), 4);
    M68K.a[3] = M68K.a[4] + sext_w(lo_w(M68K.d[3]));
    M68K.a[3] += sext_w(lo_w(M68K.d[2]));               /* adda.w d2,a3 */
    sub_w(D(2), 1);
    if (flag(M68K_SR_C)) return;                        /* Sonic is on the rightmost log */
    do {                                                /* logs right of Sonic */
        M68K.a[1] = slot_of(m68k_rd8(M68K.a[2]++));
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(--M68K.a[3]));
        add_w(D(0), 1);
        mulu_w(D(0), M68K.d[5]);
        mulu_w(D(0), M68K.d[4]);
        swap_l(D(0));
        add_w(D(0), m68k_rd16(M68K.a[1] + bridge_origY));
        wr16_flags(M68K.a[1] + obY, M68K.d[0]);
    } while (dbf(2));
}

static void bri_chkdel(void)
{
    uint32_t a0 = M68K.a[0];
    if (!s1_out_of_range(a0)) {
        if (s1_fixbugs) abi_DisplaySprite();            /* MOD(fixbugs): displayed if kept */
        return;
    }
    moveq(D(2), 0);
    M68K.a[2] = a0 + bridge_children;
    move_b(D(2), m68k_rd8(M68K.a[2]++));
    sub_b(D(2), 1);
    if (!flag(M68K_SR_C)) {
        do {
            M68K.a[1] = slot_of(m68k_rd8(M68K.a[2]++));
            cmp_w(M68K.d[0], lo_w(a0));                 /* the parent: deleted last */
            if (!flag(M68K_SR_Z)) abi_DeleteChild();
        } while (dbf(2));
    }
    abi_DeleteObject();
}

static void bri_check_on_bridge(void)
{
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(M68K.a[0] + bridge_children));
    lsl_w(D(1), 3);
    move_w(D(2), M68K.d[1]);
    add_w(D(1), 8);
    add_w(D(2), M68K.d[2]);
    M68K.a[1] = sext_w(S1_v_player & 0xFFFF);
    uint16_t vy = m68k_rd16(M68K.a[1] + obVelY);
    tst_w(vy);
    if (vy & 0x8000) return;
    move_w(D(0), m68k_rd16(M68K.a[1] + obX));
    sub_w(D(0), m68k_rd16(M68K.a[0] + obX));
    add_w(D(0), M68K.d[1]);
    if (flag(M68K_SR_N)) return;
    cmp_w(M68K.d[0], M68K.d[2]);
    if (!flag(M68K_SR_C)) return;
    plat_noxcheck();
}

static void bri_action(void)
{
    uint32_t a0 = M68K.a[0];
    bri_check_on_bridge();
    uint8_t nudge = m68k_rd8(a0 + bridge_nudge);
    ccr_logic(nudge, 8);
    if (nudge) {
        subi_m8(a0 + bridge_nudge, 4);
        bri_bend();
    }
    if (!s1_fixbugs) abi_DisplaySprite();               /* MOD(fixbugs) */
    bri_chkdel();
}

static void bri_stood_on(void)
{
    uint32_t a0 = M68K.a[0];
    moveq(D(1), 0);                                     /* Bri_WalkOff */
    move_b(D(1), m68k_rd8(a0 + bridge_children));
    lsl_w(D(1), 3);
    move_w(D(2), M68K.d[1]);
    add_w(D(1), 8);
    abi_ExitPlatform2();
    if (flag(M68K_SR_C)) {                              /* still on the bridge */
        lsr_w(D(0), 4);
        wr8_flags(a0 + bridge_currentlog, M68K.d[0]);
        move_b(D(0), m68k_rd8(a0 + bridge_nudge));
        cmp_b(M68K.d[0], 0x40);
        if (!flag(M68K_SR_Z)) addi_m8(a0 + bridge_nudge, 4);
        bri_bend();
        moveq(D(0), 0);                                 /* Bri_MoveSonic */
        move_b(D(0), m68k_rd8(a0 + bridge_currentlog));
        M68K.a[2] = slot_of(m68k_rd8(a0 + bridge_children_ram + sext_w(lo_w(M68K.d[0]))));
        M68K.a[1] = sext_w(S1_v_player & 0xFFFF);
        move_w(D(0), m68k_rd16(M68K.a[2] + obY));
        sub_w(D(0), 8);
        moveq(D(1), 0);
        move_b(D(1), m68k_rd8(M68K.a[1] + obHeight));
        sub_w(D(0), M68K.d[1]);
        wr16_flags(M68K.a[1] + obY, M68K.d[0]);
    }
    if (!s1_fixbugs) abi_DisplaySprite();               /* MOD(fixbugs) */
    bri_chkdel();
}

static void log_setup(uint32_t a)   /* mappings, art, render mode, priority */
{
    wr32_flags(a + obMap, S1_Map_Bri);
    wr16_flags(a + obGfx, BRIDGE_GFX);
    wr8_flags(a + obRender, 4);                         /* sprite_cam_field */
    wr8_flags(a + obPriority, 3);
}

static void bri_main(void)
{
    uint32_t a0 = M68K.a[0];
    addi_m8(a0 + obRoutine, 2);
    log_setup(a0);
    wr8_flags(a0 + obActWid, FIX(16 / 2, 0x80));        /* 256 px (FixBugs = 0; MOD(fixbugs)) */
    move_w(D(2), m68k_rd16(a0 + obY));
    move_w(D(3), m68k_rd16(a0 + obX));
    move_b(D(4), m68k_rd8(a0 + obID));
    M68K.a[2] = a0 + bridge_children;
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(M68K.a[2]));
    wr8_flags(M68K.a[2]++, 0);
    move_w(D(0), M68K.d[1]);
    lsr_w(D(0), 1);
    lsl_w(D(0), 4);
    sub_w(D(3), M68K.d[0]);
    sub_b(D(1), 2);
    if (!flag(M68K_SR_C)) {
        do {
            if (s1_fixbugs) abi_FindNextFreeObj();      /* MOD(fixbugs) */
            else
            abi_FindFreeObj();
            if (!flag(M68K_SR_Z)) break;                /* object RAM full */
            addi_m8(a0 + bridge_children, 1);
            cmp_w(M68K.d[3], m68k_rd16(a0 + obX));
            if (flag(M68K_SR_Z)) {                      /* the parent is the middle log */
                add_w(D(3), 16);
                wr16_flags(a0 + obY, M68K.d[2]);
                wr16_flags(a0 + bridge_origY, M68K.d[2]);
                wr8_flags(M68K.a[2]++, index_of(a0));
                addi_m8(a0 + bridge_children, 1);
            }
            uint32_t a1 = M68K.a[1];
            wr8_flags(M68K.a[2]++, index_of(a1));
            wr8_flags(a1 + obRoutine, 0xA);             /* Bri_ChildLog */
            wr8_flags(a1 + obID, M68K.d[4]);
            wr16_flags(a1 + obY, M68K.d[2]);
            wr16_flags(a1 + bridge_origY, M68K.d[2]);
            wr16_flags(a1 + obX, M68K.d[3]);
            log_setup(a1);
            wr8_flags(a1 + obActWid, 8);
            add_w(D(3), 16);
        } while (dbf(1));
    }
    bri_action();
}

void obj_Bridge(void)
{
    uint32_t t = s1_routine_target(S1_Bri_Index, obRoutine);
    if (t == S1_Bri_Main) bri_main();
    else if (t == S1_Bri_Action) bri_action();
    else if (t == S1_Bri_StoodOn) bri_stood_on();
    else if (t == S1_Bri_Delete) abi_DeleteObject();
    else if (t == S1_Bri_ChildLog) abi_DisplaySprite();
    else jump_routine(t);
}
