/*
 * obj_platform.c - the platforms (object $18; s1disasm: _incObj/18 Platforms.asm,
 * FixBugs = 0) of GHZ, SYZ and SLZ: stationary, moving left / right and up / down, the
 * GHZ 2 large one, falling after being stood on, rising on a switch; nudged down while
 * Sonic stands on them. Registers, bus accesses and flags as the original; the X position
 * Plat_StoodOn pushes on the stack is a C local.
 */
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])

enum {
    obRender = 0x01, obGfx = 0x02, obMap = 0x04, obX = 0x08, obY = 0x0C, obVelY = 0x12,
    obPriority = 0x18, obActWid = 0x19, obFrame = 0x1A, obStatus = 0x22, obRoutine = 0x24,
    obSolid = 0x25, obAngle = 0x26, obSubtype = 0x28,
    plat_rawY = 0x2C, plat_origX = 0x32, plat_origY = 0x34, plat_nudge = 0x38, plat_delay = 0x3A,
};

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static void wr8_flags(uint32_t a, uint32_t v)  { m68k_wr8(a, (uint8_t)v); ccr_logic(v, 8); }
static void wr16_flags(uint32_t a, uint32_t v) { m68k_wr16(a, (uint16_t)v); ccr_logic(v, 16); }
static void wr32_flags(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static uint8_t tst8(uint32_t a)   { uint8_t v = m68k_rd8(a); ccr_logic(v, 8); return v; }
static uint16_t tst16(uint32_t a) { uint16_t v = m68k_rd16(a); ccr_logic(v, 16); return v; }
static void copy16(uint32_t from, uint32_t to) { wr16_flags(to, m68k_rd16(from)); }

/* ---- Plat_Move: the subtype's movement ------------------------------------------------ */
static void change_motion(uint32_t a0)                 /* Plat_ChangeMotion */
{
    wr8_flags(a0 + obAngle, m68k_rd8(S1_v_oscillate + 0x1A));
}

/* d0 = an origin, d1.b = the offset: X or (vertical) the raw Y. */
static void move_to(uint32_t a0, unsigned field)
{
    ext_w(D(1));
    add_w(D(0), M68K.d[1]);
    wr16_flags(a0 + field, M68K.d[0]);
    change_motion(a0);
}

static void motion_var(uint32_t a0, unsigned origin, uint32_t src, bool reverse, uint8_t centre)
{
    move_w(D(0), m68k_rd16(a0 + origin));
    move_b(D(1), m68k_rd8(src));
    if (reverse) {
        uint8_t v = lo_b(M68K.d[1]);                    /* neg.b d1 */
        ccr_sub(0, v, 8);
        M68K.d[1] = set_b(M68K.d[1], (uint8_t)(0u - v));
        add_b(D(1), centre);
    } else sub_b(D(1), centre);
}

static void fall_after_stand(uint32_t a0)              /* type 3 */
{
    if (tst16(a0 + plat_delay)) {                       /* .wait */
        sub_m16(a0 + plat_delay, 1);
        if (!flag(M68K_SR_Z)) return;
        wr16_flags(a0 + plat_delay, 32);                /* keep Sonic on for 32 frames */
        addi_m8(a0 + obSubtype, 1);                     /* type 4: falling */
        return;
    }
    if (!btst(m68k_rd8(a0 + obStatus), 3)) return;
    wr16_flags(a0 + plat_delay, 30);
}

static void falling_down(uint32_t a0)                  /* type 4 */
{
    if (tst16(a0 + plat_delay)) {
        sub_m16(a0 + plat_delay, 1);
        if (flag(M68K_SR_Z)) {
            if (btst(m68k_rd8(a0 + obStatus), 3)) {     /* Sonic still on it: let him go */
                uint32_t a1 = M68K.a[1];
                bset_m8(a1 + obStatus, 1);
                bclr_m8(a1 + obStatus, 3);
                wr8_flags(a1 + obRoutine, 2);
                bclr_m8(a0 + obStatus, 3);
                m68k_clr8(a0 + obSolid);
                ccr_logic(0, 8);
                copy16(a0 + obVelY, a1 + obVelY);
            }
            wr8_flags(a0 + obRoutine, 8);               /* .notOnPlatform: Plat_Action */
        }
    }
    M68K.d[3] = m68k_rd32(a0 + plat_rawY);              /* .fallingDown: 16.16 */
    ccr_logic(M68K.d[3], 32);
    move_w(D(0), m68k_rd16(a0 + obVelY));
    ext_l(D(0));
    asl_l(D(0), 8);
    add_l(D(3), M68K.d[0]);
    wr32_flags(a0 + plat_rawY, M68K.d[3]);
    add_m16(a0 + obVelY, 0x38);                         /* gravity */
    move_w(D(0), m68k_rd16(S1_v_limitbtm2));
    add_w(D(0), 224);
    cmp_w(M68K.d[0], m68k_rd16(a0 + plat_rawY));
    if (!flag(M68K_SR_C)) return;
    wr8_flags(a0 + obRoutine, 6);                       /* below the level: Plat_Delete */
}

static void rise_on_switch(uint32_t a0)                /* type 7 */
{
    if (tst16(a0 + plat_delay)) {
        sub_m16(a0 + plat_delay, 1);
        if (flag(M68K_SR_Z)) addi_m8(a0 + obSubtype, 1);   /* type 8: rising */
        return;
    }
    M68K.a[2] = sext_w(S1_f_switch & 0xFFFF);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obSubtype));
    lsr_w(D(0), 4);
    if (!tst8(M68K.a[2] + sext_w(M68K.d[0]))) return;
    wr16_flags(a0 + plat_delay, 1 * 60);
}

static void rising(uint32_t a0)                        /* type 8 */
{
    sub_m16(a0 + plat_rawY, 2);
    move_w(D(0), m68k_rd16(a0 + plat_origY));
    sub_w(D(0), 0x200);
    cmp_w(M68K.d[0], m68k_rd16(a0 + plat_rawY));
    if (!flag(M68K_SR_Z)) return;
    m68k_clr8(a0 + obSubtype);                          /* type 0: stationary */
    ccr_logic(0, 8);
}

static void plat_move(uint32_t a0)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obSubtype));
    and_w(D(0), 0xF);
    add_w(D(0), M68K.d[0]);
    move_w(D(1), m68k_rd16(S1_Plat_TypeIndex + sext_w(M68K.d[0])));
    uint32_t t = S1_Plat_TypeIndex + sext_w(M68K.d[1]);
    switch (t) {
    case S1_Plat_Stationary: return;
    case S1_Plat_LeftRight:
        motion_var(a0, plat_origX, a0 + obAngle, true, 0x40);
        move_to(a0, obX);
        return;
    case S1_Plat_RightLeft:
        motion_var(a0, plat_origX, a0 + obAngle, false, 0x40);
        move_to(a0, obX);
        return;
    case S1_Plat_UpDown_Slow:
        motion_var(a0, plat_origY, S1_v_oscillate + 0x0E, true, 0x30);
        move_to(a0, plat_rawY);
        return;
    case S1_Plat_DownUp_Slow:
        motion_var(a0, plat_origY, S1_v_oscillate + 0x0E, false, 0x30);
        move_to(a0, plat_rawY);
        return;
    case S1_Plat_UpDown:
        motion_var(a0, plat_origY, a0 + obAngle, true, 0x40);
        move_to(a0, plat_rawY);
        return;
    case S1_Plat_DownUp:
        motion_var(a0, plat_origY, a0 + obAngle, false, 0x40);
        move_to(a0, plat_rawY);
        return;
    case S1_Plat_FallAfterStand: fall_after_stand(a0); return;
    case S1_Plat_FallingDown: falling_down(a0); return;
    case S1_Plat_RiseOnSwitch: rise_on_switch(a0); return;
    case S1_Plat_Rising: rising(a0); return;
    case S1_Plat_DownUp_LargeGHZ2:
        motion_var(a0, plat_origY, a0 + obAngle, false, 0x40);
        ext_w(D(1));
        asr_w(D(1), 1);                                 /* half the range */
        add_w(D(0), M68K.d[1]);
        wr16_flags(a0 + plat_rawY, M68K.d[0]);
        change_motion(a0);
        return;
    default:
        nmd_fatal("BasicPlatform: no movement at $%06X", t);
    }
}

/* ---- Plat_Nudge: the raw Y plus up to 4 px while stood on ------------------------------ */
static void plat_nudge_y(uint32_t a0)
{
    move_b(D(0), m68k_rd8(a0 + plat_nudge));
    abi_CalcSine();
    move_w(D(1), 0x400);
    muls_w(D(0), (int16_t)lo_w(M68K.d[1]));
    swap_l(D(0));
    add_w(D(0), m68k_rd16(a0 + plat_rawY));
    wr16_flags(a0 + obY, M68K.d[0]);
}

static void plat_chkdel(void)                          /* Plat_ChkDel (FixBugs = 0: displayed before) */
{
    if (s1_out_of_range_pos(M68K.a[0] + plat_origX)) abi_DeleteObject();   /* Plat_Delete */
    else if (s1_fixbugs) abi_DisplaySprite();           /* MOD(fixbugs): bra.w DisplaySprite */
}

static void plat_action(uint32_t a0)                   /* routine 8 (and after Plat_Solid) */
{
    plat_move(a0);
    plat_nudge_y(a0);
    if (!s1_fixbugs) abi_DisplaySprite();               /* MOD(fixbugs) */
    plat_chkdel();
}

void obj_BasicPlatform(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Plat_Index, obRoutine);
    if (t == S1_Plat_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr16_flags(a0 + obGfx, 0x4000);                 /* ArtTile_Level | Tile_Pal3 */
        wr32_flags(a0 + obMap, S1_Map_Plat_GHZ);
        wr8_flags(a0 + obActWid, 64 / 2);
        ccr_cmp(m68k_rd8(S1_v_zone), 4, 8);             /* id_SYZ */
        if (flag(M68K_SR_Z)) {
            wr32_flags(a0 + obMap, S1_Map_Plat_SYZ);
            wr8_flags(a0 + obActWid, 64 / 2);
        }
        ccr_cmp(m68k_rd8(S1_v_zone), 3, 8);             /* id_SLZ */
        if (flag(M68K_SR_Z)) {
            wr32_flags(a0 + obMap, S1_Map_Plat_SLZ);
            wr8_flags(a0 + obActWid, 64 / 2);
            wr16_flags(a0 + obGfx, 0x4000);
            wr8_flags(a0 + obSubtype, 3);               /* falls after being stood on */
        }
        wr8_flags(a0 + obRender, 4);
        wr8_flags(a0 + obPriority, 4);
        copy16(a0 + obY, a0 + plat_rawY);
        copy16(a0 + obY, a0 + plat_origY);
        copy16(a0 + obX, a0 + plat_origX);
        wr16_flags(a0 + obAngle, 0x80);
        moveq(D(1), 0);
        move_b(D(0), m68k_rd8(a0 + obSubtype));
        cmp_b(M68K.d[0], 0x0A);                         /* the large GHZ 2 platform */
        if (flag(M68K_SR_Z)) {
            add_b(D(1), 1);
            wr8_flags(a0 + obActWid, 64 / 2);
        }
        wr8_flags(a0 + obFrame, M68K.d[1]);
        t = S1_Plat_Solid;
    }
    if (t == S1_Plat_Solid) {
        if (tst8(a0 + plat_nudge)) subi_m8(a0 + plat_nudge, 4);
        moveq(D(1), 0);
        move_b(D(1), m68k_rd8(a0 + obActWid));
        abi_PlatformObject();
        plat_action(a0);
    } else if (t == S1_Plat_Action) plat_action(a0);
    else if (t == S1_Plat_StoodOn) {
        ccr_cmp(m68k_rd8(a0 + plat_nudge), 0x40, 8);
        if (!flag(M68K_SR_Z)) addi_m8(a0 + plat_nudge, 4);
        moveq(D(1), 0);
        move_b(D(1), m68k_rd8(a0 + obActWid));
        abi_ExitPlatform();
        uint16_t x = m68k_rd16(a0 + obX);               /* move.w obX(a0),-(sp) */
        plat_move(a0);
        plat_nudge_y(a0);
        move_w(D(2), x);                                /* move.w (sp)+,d2 */
        abi_MvSonicOnPtfm2();
        if (!s1_fixbugs) abi_DisplaySprite();               /* MOD(fixbugs) */
        plat_chkdel();
    } else if (t == S1_Plat_Delete) abi_DeleteObject();
    else jump_routine(t);
}
