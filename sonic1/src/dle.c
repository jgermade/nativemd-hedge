/*
 * dle.c - DynamicLevelEvents (s1disasm: _inc/DynamicLevelEvents.asm, FixBugs = 0): the
 * zone's camera limits by position, then the bottom limit eased toward its target (2 px a
 * frame, 8 when Sonic is in the air and the camera close to it). Green Hill's acts (and
 * act 3's boss arena) have C; the other zones' handlers run as original code until they
 * have it. Registers, bus accesses and flags as the original.
 */
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static void wr8_flags(uint32_t a, uint32_t v)  { m68k_wr8(a, (uint8_t)v); ccr_logic(v, 8); }
static void wr16_flags(uint32_t a, uint32_t v) { m68k_wr16(a, (uint16_t)v); ccr_logic(v, 16); }
static bool camx_below(uint16_t x) { ccr_cmp(m68k_rd16(S1_v_screenposx), x, 16); return flag(M68K_SR_C); }
static void limit_btm(uint16_t y) { wr16_flags(S1_v_limitbtm1, y); }

/* jmp Table(pc,d0.w) with d0 = the byte at sel doubled (or as is: word-indexed bytes). */
static uint32_t table_target(uint32_t table, uint32_t sel, bool doubled)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(sel));
    if (doubled) add_w(D(0), M68K.d[0]);
    move_w(D(0), m68k_rd16(table + sext_w(M68K.d[0])));
    return table + sext_w(M68K.d[0]);
}

static void dle_ghz1(void)
{
    if (s1_fixbugs && m68k_rd8(S1_v_gamemode) == 0x04) return;   /* MOD(fixbugs): not on the title */
    limit_btm(0x300);
    if (camx_below(0x1780)) return;
    limit_btm(0x400);
}

static void dle_ghz2(void)
{
    limit_btm(0x300);
    if (camx_below(0x0ED0)) return;
    limit_btm(0x200);
    if (camx_below(0x1600)) return;
    limit_btm(0x400);
    if (camx_below(0x1D60)) return;
    limit_btm(0x300);
}

static void dle_ghz3(void)
{
    uint32_t t = table_target(S1_DLE_GHZ3_Index, S1_v_dle_routine, false);
    if (t == S1_DLE_GHZ3_Main) {
        limit_btm(0x300);
        if (camx_below(0x380)) return;
        limit_btm(0x310);
        if (camx_below(0x960)) return;
        ccr_cmp(m68k_rd16(S1_v_screenposy), 0x280, 16);
        if (!flag(M68K_SR_C)) {
            limit_btm(0x400);
            if (camx_below(0x1380)) {                   /* the underground part */
                limit_btm(0x4C0);
                wr16_flags(S1_v_limitbtm2, 0x4C0);
            }
            if (camx_below(0x1700)) return;
        }
        limit_btm(0x300);                               /* .final_section: boss_ghz_y */
        addi_m8(S1_v_dle_routine, 2);
    } else if (t == S1_DLE_GHZ3_Boss) {
        if (camx_below(0x960)) subi_m8(S1_v_dle_routine, 2);   /* back before the arena */
        if (camx_below(0x2960)) return;                 /* boss_ghz_x */
        abi_FindFreeObj();
        if (flag(M68K_SR_Z)) {
            uint32_t a1 = M68K.a[1];
            wr8_flags(a1 + 0x00, 0x3D);                 /* id_BossGreenHill */
            wr16_flags(a1 + 0x08, 0x2A60);              /* boss_ghz_x + $100 */
            wr16_flags(a1 + 0x0C, 0x0280);              /* boss_ghz_y - $80 */
        }
        move_w(D(0), 0x8C);                             /* .fail: bgm_Boss */
        abi_QueueSound1();
        wr8_flags(S1_f_lockscreen, 1);
        addi_m8(S1_v_dle_routine, 2);
        moveq(D(0), 0x11);                              /* plcid_Boss */
        abi_AddPLC();
    } else if (t == S1_DLE_GHZ3_End)
        wr16_flags(S1_v_limitleft2, m68k_rd16(S1_v_screenposx));
    else jump_routine(t);
}

/* ---- Marble Zone: act 1's lava rooms (top and bottom limits by camera), act 2's end,
 * act 3's boss --------------------------------------------------------------------- */
static bool camy_below(uint16_t y) { ccr_cmp(m68k_rd16(S1_v_screenposy), y, 16); return flag(M68K_SR_C); }
static void limit_top(uint16_t y) { wr16_flags(S1_v_limittop2, y); }

static void dle_mz1(void)
{
    uint32_t t = table_target(S1_DLE_MZ1_Index, S1_v_dle_routine, false);
    if (t == S1_DLE_MZ1_0) {
        limit_btm(0x1D0);
        if (camx_below(0x700)) return;
        limit_btm(0x220);
        if (camx_below(0xD00)) return;
        limit_btm(0x340);
        if (camy_below(0x340)) return;
        addi_m8(S1_v_dle_routine, 2);
    } else if (t == S1_DLE_MZ1_2) {
        if (camy_below(0x340)) { subi_m8(S1_v_dle_routine, 2); return; }
        limit_top(0);
        if (!camx_below(0xE00)) return;
        limit_top(0x340);
        limit_btm(0x340);
        if (!camx_below(0xA90)) return;
        limit_btm(0x500);
        if (camy_below(0x370)) return;
        addi_m8(S1_v_dle_routine, 2);
    } else if (t == S1_DLE_MZ1_4) {
        if (camy_below(0x370)) { subi_m8(S1_v_dle_routine, 2); return; }
        if (camy_below(0x500)) return;
        if (camx_below(0xB80)) return;                  /* REV01 */
        limit_top(0x500);
        addi_m8(S1_v_dle_routine, 2);
    } else if (t == S1_DLE_MZ1_6) {
        if (camx_below(0xB80)) {                        /* REV01: back up to the middle */
            ccr_cmp(m68k_rd16(S1_v_limittop2), 0x340, 16);
            if (flag(M68K_SR_Z)) return;
            sub_m16(S1_v_limittop2, 2);
            return;
        }
        ccr_cmp(m68k_rd16(S1_v_limittop2), 0x500, 16);  /* .skip_mid */
        if (!flag(M68K_SR_Z)) {
            if (camy_below(0x500)) return;
            limit_top(0x500);
        }
        if (camx_below(0xE70)) return;                  /* .skip_btm */
        limit_top(0);
        limit_btm(0x500);
        if (camx_below(0x1430)) return;
        limit_btm(0x210);
    } else jump_routine(t);
}

static void dle_mz3(void)
{
    uint32_t t = table_target(S1_DLE_MZ3_Index, S1_v_dle_routine, false);
    if (t == S1_DLE_MZ3_Boss) {
        limit_btm(0x720);
        if (camx_below(0x1800 - 0x2A0)) return;         /* boss_mz_x */
        limit_btm(0x210);                               /* boss_mz_y */
        if (camx_below(0x1800 - 0x10)) return;
        abi_FindFreeObj();
        if (flag(M68K_SR_Z)) {
            uint32_t a1 = M68K.a[1];
            wr8_flags(a1 + 0x00, 0x73);                 /* id_BossMarble */
            wr16_flags(a1 + 0x08, 0x1800 + 0x1F0);
            wr16_flags(a1 + 0x0C, 0x210 + 0x1C);
        }
        move_w(D(0), 0x8C);                             /* .fail: bgm_Boss */
        abi_QueueSound1();
        wr8_flags(S1_f_lockscreen, 1);
        addi_m8(S1_v_dle_routine, 2);
        moveq(D(0), 0x11);                              /* plcid_Boss */
        abi_AddPLC();
    } else if (t == S1_DLE_MZ3_End)
        wr16_flags(S1_v_limitleft2, m68k_rd16(S1_v_screenposx));
    else jump_routine(t);
}

static void dle_mz(void)
{
    uint32_t t = table_target(S1_DLE_MZx, S1_v_act, true);
    if (t == S1_DLE_MZ1) dle_mz1();
    else if (t == S1_DLE_MZ2) {
        limit_btm(0x520);
        if (camx_below(0x1700)) return;
        limit_btm(0x200);
    } else if (t == S1_DLE_MZ3) dle_mz3();
    else jump_routine(t);
}

/* ---- Spring Yard: act 2's bottom limit by camera and Sonic, act 3's boss blocks and boss */
static void dle_syz3(void)
{
    uint32_t t = table_target(S1_DLE_SYZ3_Index, S1_v_dle_routine, false);
    if (t == S1_DLE_SYZ3_Main) {
        if (camx_below(0x2C00 - 0x140)) return;         /* boss_syz_x - $140 */
        abi_FindFreeObj();
        if (!flag(M68K_SR_Z)) return;
        wr8_flags(M68K.a[1], 0x76);                     /* id_BossBlock */
        addi_m8(S1_v_dle_routine, 2);
    } else if (t == S1_DLE_SYZ3_Boss) {
        if (camx_below(0x2C00)) return;                 /* boss_syz_x */
        limit_btm(0x4CC);                               /* boss_syz_y */
        abi_FindFreeObj();
        if (flag(M68K_SR_Z)) {
            wr8_flags(M68K.a[1], 0x75);                 /* id_BossSpringYard */
            addi_m8(S1_v_dle_routine, 2);
        }
        move_w(D(0), 0x8C);                             /* .fail: bgm_Boss */
        abi_QueueSound1();
        wr8_flags(S1_f_lockscreen, 1);
        moveq(D(0), 0x11);                              /* plcid_Boss */
        abi_AddPLC();
    } else if (t == S1_DLE_SYZ3_End)
        wr16_flags(S1_v_limitleft2, m68k_rd16(S1_v_screenposx));
    else jump_routine(t);
}

static void dle_syz(void)
{
    uint32_t t = table_target(S1_DLE_SYZx, S1_v_act, true);
    if (t == S1_DLE_SYZ1) return;
    if (t == S1_DLE_SYZ2) {
        limit_btm(0x520);
        if (camx_below(0x25A0)) return;
        limit_btm(0x420);
        ccr_cmp(m68k_rd16(S1_v_player + 0x0C), 0x4D0, 16);
        if (flag(M68K_SR_C)) return;                    /* Sonic above $4D0 */
        limit_btm(0x520);
    } else if (t == S1_DLE_SYZ3) dle_syz3();
    else jump_routine(t);
}

/* ---- Star Light: act 3's bottom limit and boss ----------------------------------------- */
static void dle_slz(void)
{
    uint32_t t = table_target(S1_DLE_SLZx, S1_v_act, true);
    if (t == S1_DLE_SLZ12) return;
    if (t != S1_DLE_SLZ3) { jump_routine(t); return; }
    t = table_target(S1_DLE_SLZ3_Index, S1_v_dle_routine, false);
    if (t == S1_DLE_SLZ3_Main) {
        if (camx_below(0x2000 - 0x190)) return;         /* boss_slz_x - $190 */
        limit_btm(0x210);                               /* boss_slz_y */
        addi_m8(S1_v_dle_routine, 2);
    } else if (t == S1_DLE_SLZ3_Boss) {
        if (camx_below(0x2000)) return;                 /* boss_slz_x */
        abi_FindFreeObj();
        if (flag(M68K_SR_Z)) wr8_flags(M68K.a[1], 0x7A);   /* id_BossStarLight */
        move_w(D(0), 0x8C);                             /* .fail: bgm_Boss */
        abi_QueueSound1();
        wr8_flags(S1_f_lockscreen, 1);
        addi_m8(S1_v_dle_routine, 2);
        moveq(D(0), 0x11);                              /* plcid_Boss */
        abi_AddPLC();
    } else if (t == S1_DLE_SLZ3_End)
        wr16_flags(S1_v_limitleft2, m68k_rd16(S1_v_screenposx));
    else jump_routine(t);
}

/* ---- Scrap Brain: act 1's bottom limits; act 2's collapsing floor and Eggman; FZ's boss -- */
static void sbz2_set_boundary(void) { wr16_flags(S1_v_limitleft2, m68k_rd16(S1_v_screenposx)); }

static void dle_sbz(void)
{
    uint32_t t = table_target(S1_DLE_SBZx, S1_v_act, true);
    if (t == S1_DLE_SBZ1) {
        limit_btm(0x720);
        if (camx_below(0x1880)) return;
        limit_btm(0x620);
        if (camx_below(0x2000)) return;
        limit_btm(0x2A0);
        return;
    }
    if (t == S1_DLE_SBZ2) {
        t = table_target(S1_DLE_SBZ2_Index, S1_v_dle_routine, false);
        if (t == S1_DLE_SBZ2_Main) {
            limit_btm(0x800);
            if (camx_below(0x1800)) return;
            limit_btm(0x510);                           /* boss_sbz2_y */
            if (camx_below(0x1E00)) return;
            addi_m8(S1_v_dle_routine, 2);
        } else if (t == S1_DLE_SBZ2_Blocks) {
            if (camx_below(0x2050 - 0x1A0)) return;
            abi_FindFreeObj();
            if (!flag(M68K_SR_Z)) return;
            wr8_flags(M68K.a[1], 0x83);                 /* id_FalseFloor */
            addi_m8(S1_v_dle_routine, 2);
            moveq(D(0), 0x1E);                          /* plcid_EggmanSBZ2 */
            abi_AddPLC();
        } else if (t == S1_DLE_SBZ2_Eggman) {
            if (!camx_below(0x2050 - 0xF0)) {
                abi_FindFreeObj();
                if (flag(M68K_SR_Z)) {
                    wr8_flags(M68K.a[1], 0x82);         /* id_ScrapEggman */
                    addi_m8(S1_v_dle_routine, 2);
                }
                wr8_flags(S1_f_lockscreen, 1);          /* .fail */
            }
            sbz2_set_boundary();
        } else if (t == S1_DLE_SBZ2_End) {
            if (camx_below(0x2050)) sbz2_set_boundary();
        } else jump_routine(t);
        return;
    }
    if (t != S1_DLE_FZ) { jump_routine(t); return; }
    t = table_target(S1_DLE_FZ_Index, S1_v_dle_routine, false);
    if (t == S1_DLE_FZ_Main) {
        if (!camx_below(0x2450 - 0x308)) {
            addi_m8(S1_v_dle_routine, 2);
            moveq(D(0), 0x1F);                          /* plcid_FZBoss */
            abi_AddPLC();
        }
    } else if (t == S1_DLE_FZ_Boss) {
        if (!camx_below(0x2450 - 0x150)) {
            abi_FindFreeObj();
            if (flag(M68K_SR_Z)) {
                wr8_flags(M68K.a[1], 0x85);             /* id_BossFinal */
                addi_m8(S1_v_dle_routine, 2);
                wr8_flags(S1_f_lockscreen, 1);
            }
        }
    } else if (t == S1_DLE_FZ_Arena) {
        if (!camx_below(0x2450)) addi_m8(S1_v_dle_routine, 2);
    } else if (t == S1_DLE_FZ_Wait) return;
    else if (t != S1_DLE_FZ_End) { jump_routine(t); return; }
    sbz2_set_boundary();
}

/* ---- Labyrinth: act 3's rumbling switch and boss; SBZ 3 (LZ act 4) into Final Zone ----- */
static void dle_lz(void)
{
    uint32_t t = table_target(S1_DLE_LZx, S1_v_act, true);
    if (t == S1_DLE_LZ12) return;
    if (t == S1_DLE_SBZ3) {
        if (camx_below(0xD00)) return;
        ccr_cmp(m68k_rd16(S1_v_player + 0x0C), 0x18, 16);
        if (!flag(M68K_SR_C)) return;                   /* Sonic at the top: on to FZ */
        m68k_clr8(S1_v_lastlamp); ccr_logic(0, 8);
        wr16_flags(S1_f_restart, 1);
        wr16_flags(S1_v_zone, 0x0502);                  /* id_FZ */
        wr8_flags(S1_f_playerctrl, 1);
        return;
    }
    if (t != S1_DLE_LZ3) { jump_routine(t); return; }
    uint8_t sw = m68k_rd8(S1_f_switch + 0x0F);          /* DLE_LZ3 */
    ccr_logic(sw, 8);
    if (sw) {
        M68K.a[1] = sext_w(0xA506);                     /* the layout's chunk at row 1, column 6 */
        ccr_cmp(m68k_rd8(M68K.a[1]), 7, 8);
        if (!flag(M68K_SR_Z)) {
            wr8_flags(M68K.a[1], 7);                    /* the wall opens */
            move_w(D(0), 0xB7);                         /* sfx_Rumbling */
            abi_QueueSound2();
        }
    }
    uint8_t r = m68k_rd8(S1_v_dle_routine);             /* .skip_layout */
    ccr_logic(r, 8);
    if (r) return;
    if (camx_below(FIX(0x1DE0 - 0x1C0, 0x1CA0))) return;   /* boss_lz_x - $140 (MOD(fixbugs): - $1C0) */
    ccr_cmp(m68k_rd16(S1_v_screenposy), 0x600, 16);     /* boss_lz_y + $540 */
    if (!flag(M68K_SR_C)) return;
    abi_FindFreeObj();
    if (flag(M68K_SR_Z)) wr8_flags(M68K.a[1], 0x77);    /* id_BossLabyrinth */
    move_w(D(0), 0x8C);                                 /* .fail: bgm_Boss */
    abi_QueueSound1();
    wr8_flags(S1_f_lockscreen, 1);
    addi_m8(S1_v_dle_routine, 2);
    moveq(D(0), 0x11);                                  /* plcid_Boss */
    abi_AddPLC();
}

void abi_DynamicLevelEvents(void)
{
    uint32_t t = table_target(S1_DLE_Index, S1_v_zone, true);   /* jsr DLE_Index(pc,d0.w) */
    if (t == S1_DLE_GHZ) {
        uint32_t g = table_target(S1_DLE_GHZx, S1_v_act, true);
        if (g == S1_DLE_GHZ1) dle_ghz1();
        else if (g == S1_DLE_GHZ2) dle_ghz2();
        else if (g == S1_DLE_GHZ3) dle_ghz3();
        else jump_routine(g);
    } else if (t == S1_DLE_LZ) dle_lz();
    else if (t == S1_DLE_MZ) dle_mz();
    else if (t == S1_DLE_SYZ) dle_syz();
    else if (t == S1_DLE_SLZ) dle_slz();
    else if (t == S1_DLE_SBZ) dle_sbz();
    else if (t == S1_DLE_Ending) {}                     /* DLE_Ending: rts */
    else call_routine(t);
    moveq(D(1), 2);
    move_w(D(0), m68k_rd16(S1_v_limitbtm1));
    sub_w(D(0), m68k_rd16(S1_v_limitbtm2));
    if (flag(M68K_SR_Z)) return;                        /* at its target */
    if (!flag(M68K_SR_C)) {                             /* .move_boundary_down */
        move_w(D(0), m68k_rd16(S1_v_screenposy));
        add_w(D(0), 8);
        cmp_w(M68K.d[0], m68k_rd16(S1_v_limitbtm2));
        if (!flag(M68K_SR_C) && btst(m68k_rd8(S1_v_player + 0x22), 1)) {
            add_w(D(1), M68K.d[1]);                     /* in the air: 8 px */
            add_w(D(1), M68K.d[1]);
        }
        add_m16(S1_v_limitbtm2, lo_w(M68K.d[1]));       /* .down_2px */
        wr8_flags(S1_f_bgscrollvert, 1);
        return;
    }
    neg_w(D(1));                                        /* up */
    move_w(D(0), m68k_rd16(S1_v_screenposy));
    cmp_w(M68K.d[0], m68k_rd16(S1_v_limitbtm1));
    if (!(flag(M68K_SR_C) || flag(M68K_SR_Z))) {        /* the camera is below the target */
        wr16_flags(S1_v_limitbtm2, M68K.d[0]);
        uint16_t v = m68k_rd16(S1_v_limitbtm2) & 0xFFFE;   /* andi.w #$FFFE,(v_limitbtm2).w */
        m68k_wr16(S1_v_limitbtm2, v);
        ccr_logic(v, 16);
    }
    add_m16(S1_v_limitbtm2, lo_w(M68K.d[1]));           /* .camera_below */
    wr8_flags(S1_f_bgscrollvert, 1);
}
