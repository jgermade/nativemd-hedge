/*
 * obj_ss.c - Sonic in the special stage (object $09; s1disasm: _incObj/09 Sonic in Special
 * Stage.asm; REV01, FixBugs = 0): rolling on the rotating layout, jumping, the walls, the
 * items (rings, 1-up, emeralds, ghost blocks) and the solid action blocks (bumpers, GOAL,
 * UP / DOWN, R, glass), the camera, the exit. Registers, bus accesses and flags as the
 * original. Debug mode (v_debuguse) jumps to DebugMode, original code.
 */
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])

enum { obRender = 0x01, obGfx = 0x02, obMap = 0x04, obX = 0x08, obY = 0x0C, obVelX = 0x10, obVelY = 0x12,
       obInertia = 0x14, obHeight = 0x16, obWidth = 0x17, obPriority = 0x18, obAnim = 0x1C,
       obStatus = 0x22, obRoutine = 0x24 };
enum { touched_id = 0x30, touched_ram = 0x32, timeout_updown = 0x36, timeout_r = 0x37, exittimer = 0x38,
       ghoststate = 0x3A };
enum { ss_block = 0x18, ss_row = 0x80, ss_timeout = 0x1E, ss_rotatespeed = 0x40 };
enum { id_SS_Bumper = 0x25, id_SS_GOAL = 0x27, id_SS_1Up = 0x28, id_SS_UP = 0x29, id_SS_DOWN = 0x2A,
       id_SS_R = 0x2B, id_SS_RedWhite = 0x2C, id_SS_Glass1 = 0x2D, id_SS_Glass4 = 0x30, id_SS_Ring = 0x3A,
       id_SS_Emerald1 = 0x3B, id_SS_Emerald6 = 0x40, id_SS_Ghost = 0x41, id_SS_InvGhostTrigger = 0x4A,
       id_SS_Glass_Ani1 = 0x4B };

#define V_SSROTATE   0xFFF782u
#define V_JPADPRESS2 0xFFF603u
#define SS_LAYOUT    0x00FF0000u

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static bool dbf(int n)
{
    uint16_t c = (uint16_t)(M68K.d[n] - 1);
    M68K.d[n] = set_w(M68K.d[n], c);
    return c != 0xFFFF;
}
static void wr8_flags(uint32_t a, uint32_t v)  { m68k_wr8(a, (uint8_t)v); ccr_logic(v & 0xFF, 8); }
static void wr16_flags(uint32_t a, uint32_t v) { m68k_wr16(a, (uint16_t)v); ccr_logic(v & 0xFFFF, 16); }
static void wr32_flags(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static void neg_b(uint32_t *d) { ccr_sub(0, lo_b(*d), 8); *d = set_b(*d, (uint8_t)(0u - lo_b(*d))); }
static void add_m32(uint32_t a, uint32_t s) { uint32_t v = m68k_rd32(a); ccr_add(v, s, 32); m68k_wr32(a, v + s); }
static void sub_m32(uint32_t a, uint32_t s) { uint32_t v = m68k_rd32(a); ccr_sub(v, s, 32); m68k_wr32(a, v - s); }
static void divu_small(uint32_t *d, uint16_t s)        /* divu.w #s,d: dividend < $10000, no overflow */
{
    uint32_t n = *d, q = n / s, r = n % s;
    *d = (q & 0xFFFF) | r << 16;
    ccr_logic(q, 16);
}
static void mulu_imm(uint32_t *d, uint16_t s) { *d = (uint32_t)lo_w(*d) * s; ccr_logic(*d, 32); }
static void move_l(uint32_t *d, uint32_t v) { *d = v; ccr_logic(v, 32); }
static bool bgt(void) { return !flag(M68K_SR_Z) && flag(M68K_SR_N) == flag(M68K_SR_V); }
static bool blt(void) { return flag(M68K_SR_N) != flag(M68K_SR_V); }

/* ---- SS_FixCamera: the camera follows Sonic (never left of 0 / above 0) ---------------------- */
static void ss_fix_camera(uint32_t a0)
{
    move_w(D(2), m68k_rd16(a0 + obY));
    move_w(D(3), m68k_rd16(a0 + obX));
    move_w(D(0), m68k_rd16(S1_v_screenposx));
    sub_w(D(3), 320 / 2);
    if (!flag(M68K_SR_C)) {
        sub_w(D(0), M68K.d[3]);
        sub_m16(S1_v_screenposx, lo_w(M68K.d[0]));
    }
    move_w(D(0), m68k_rd16(S1_v_screenposy));            /* .updatevertical */
    sub_w(D(2), 224 / 2);
    if (flag(M68K_SR_C)) return;
    sub_w(D(0), M68K.d[2]);
    sub_m16(S1_v_screenposy, lo_w(M68K.d[0]));
}

/* ---- SonicSS_FindWall: the 2 x 2 cells at d3 / d2 (X / Y, 16.16); Z clear: a solid one ------ */
static void ss_check_type(uint32_t a0)                 /* flags: from the move.b of the cell */
{
    if (flag(M68K_SR_Z)) return;
    cmp_b(M68K.d[4], id_SS_1Up);
    if (flag(M68K_SR_Z)) return;
    cmp_b(M68K.d[4], id_SS_Ring);
    if (!flag(M68K_SR_C)) {
        cmp_b(M68K.d[4], id_SS_Glass_Ani1);
        if (flag(M68K_SR_C)) return;                   /* rings, emeralds, ghosts: not solid */
    }
    wr8_flags(a0 + touched_id, M68K.d[4]);              /* .solidblock */
    wr32_flags(a0 + touched_ram, M68K.a[1]);
    moveq(D(5), -1);
}

static bool ss_find_wall(uint32_t a0)
{
    M68K.a[1] = SS_LAYOUT;
    moveq(D(4), 0);
    swap_l(D(2));
    move_w(D(4), M68K.d[2]);
    swap_l(D(2));
    add_w(D(4), 20 + ss_block * 2);
    divu_small(D(4), ss_block);
    mulu_imm(D(4), ss_row);
    M68K.a[1] += M68K.d[4];
    moveq(D(4), 0);
    swap_l(D(3));
    move_w(D(4), M68K.d[3]);
    swap_l(D(3));
    add_w(D(4), 20);
    divu_small(D(4), ss_block);
    M68K.a[1] += sext_w(M68K.d[4]);
    moveq(D(5), 0);
    for (int k = 0; k < 4; k++) {
        if (k == 2) M68K.a[1] += ss_row - 2;
        move_b(D(4), m68k_rd8(M68K.a[1])); M68K.a[1] += 1;
        ss_check_type(a0);
    }
    ccr_logic(lo_b(M68K.d[5]), 8);                      /* tst.b d5 */
    return !flag(M68K_SR_Z);
}

/* ---- Movement ------------------------------------------------------------------------------- */
static void ss_move_left(uint32_t a0)
{
    bset_m8(a0 + obStatus, 0);
    move_w(D(0), m68k_rd16(a0 + obInertia));
    if (!flag(M68K_SR_Z) && !flag(M68K_SR_N)) {         /* .changeddirection */
        sub_w(D(0), 0x40);
        wr16_flags(a0 + obInertia, M68K.d[0]);
        return;
    }
    sub_w(D(0), 0xC);                                   /* .accelerate */
    cmp_w(M68K.d[0], (uint16_t)-0x800);
    if (!bgt()) move_w(D(0), (uint16_t)-0x800);
    wr16_flags(a0 + obInertia, M68K.d[0]);
}

static void ss_move_right(uint32_t a0)
{
    bclr_m8(a0 + obStatus, 0);
    move_w(D(0), m68k_rd16(a0 + obInertia));
    if (flag(M68K_SR_N)) {                              /* .changedirection */
        add_w(D(0), 0x40);
        wr16_flags(a0 + obInertia, M68K.d[0]);
        return;
    }
    add_w(D(0), 0xC);
    cmp_w(M68K.d[0], 0x800);
    if (!blt()) move_w(D(0), 0x800);
    wr16_flags(a0 + obInertia, M68K.d[0]);
}

static void ss_move(uint32_t a0)
{
    if (btst(m68k_rd8(S1_v_jpadhold2), 2)) ss_move_left(a0);    /* bitL */
    if (btst(m68k_rd8(S1_v_jpadhold2), 3)) ss_move_right(a0);   /* bitR */
    move_b(D(0), m68k_rd8(S1_v_jpadhold2));             /* SonicSS_CheckDpadLetGo */
    and_b(D(0), 0x0C);
    if (flag(M68K_SR_Z)) {
        move_w(D(0), m68k_rd16(a0 + obInertia));
        if (!flag(M68K_SR_Z)) {
            if (flag(M68K_SR_N)) {
                add_w(D(0), 0xC);
                if (flag(M68K_SR_C)) move_w(D(0), 0);
            } else {
                sub_w(D(0), 0xC);
                if (flag(M68K_SR_C)) move_w(D(0), 0);
            }
            wr16_flags(a0 + obInertia, M68K.d[0]);
        }
    }
    move_b(D(0), m68k_rd8(S1_v_ssangle));               /* SonicSS_AngleSpeed */
    addi_b(D(0), 0x20);
    and_b(D(0), 0xC0);
    neg_b(D(0));
    abi_CalcSine();
    muls_w(D(1), (int16_t)m68k_rd16(a0 + obInertia));
    add_m32(a0 + obX, M68K.d[1]);
    muls_w(D(0), (int16_t)m68k_rd16(a0 + obInertia));
    add_m32(a0 + obY, M68K.d[0]);
    uint32_t d0 = M68K.d[0], d1 = M68K.d[1];            /* movem.l d0-d1,-(sp) */
    move_l(D(2), m68k_rd32(a0 + obY));
    move_l(D(3), m68k_rd32(a0 + obX));
    bool wall = ss_find_wall(a0);
    M68K.d[0] = d0; M68K.d[1] = d1;
    if (!wall) return;
    sub_m32(a0 + obX, M68K.d[1]);
    sub_m32(a0 + obY, M68K.d[0]);
    wr16_flags(a0 + obInertia, 0);
}

static void ss_jump(uint32_t a0)
{
    move_b(D(0), m68k_rd8(V_JPADPRESS2));
    and_b(D(0), 0x70);                                  /* btnABC */
    if (flag(M68K_SR_Z)) return;
    move_b(D(0), m68k_rd8(S1_v_ssangle));
    and_b(D(0), 0xFC);
    neg_b(D(0));
    sub_b(D(0), 0x40);
    abi_CalcSine();
    muls_w(D(1), 0x680);
    asr_l(D(1), 8);
    wr16_flags(a0 + obVelX, M68K.d[1]);
    muls_w(D(0), 0x680);
    asr_l(D(0), 8);
    wr16_flags(a0 + obVelY, M68K.d[0]);
    bset_m8(a0 + obStatus, 1);
    move_w(D(0), 0xA0);                                 /* sfx_Jump */
    abi_QueueSound2();
}

static void ss_fall(uint32_t a0)
{
    move_l(D(2), m68k_rd32(a0 + obY));
    move_l(D(3), m68k_rd32(a0 + obX));
    move_b(D(0), m68k_rd8(S1_v_ssangle));
    and_b(D(0), 0xFC);
    abi_CalcSine();
    move_w(D(4), m68k_rd16(a0 + obVelX));
    ext_l(D(4));
    asl_l(D(4), 8);
    muls_w(D(0), 0x2A);                                 /* sonss_gravity */
    add_l(D(0), M68K.d[4]);
    move_w(D(4), m68k_rd16(a0 + obVelY));
    ext_l(D(4));
    asl_l(D(4), 8);
    muls_w(D(1), 0x2A);
    add_l(D(1), M68K.d[4]);
    add_l(D(3), M68K.d[0]);
    if (ss_find_wall(a0)) {                             /* a wall left / right */
        sub_l(D(3), M68K.d[0]);
        moveq(D(0), 0);
        wr16_flags(a0 + obVelX, M68K.d[0]);
        bclr_m8(a0 + obStatus, 1);
        add_l(D(2), M68K.d[1]);
        if (ss_find_wall(a0)) {
            sub_l(D(2), M68K.d[1]);
            moveq(D(1), 0);
            wr16_flags(a0 + obVelY, M68K.d[1]);
            return;
        }
    } else {                                            /* .noleftrightwall */
        add_l(D(2), M68K.d[1]);
        if (!ss_find_wall(a0)) {                        /* .airborne */
            asr_l(D(0), 8);
            asr_l(D(1), 8);
            wr16_flags(a0 + obVelX, M68K.d[0]);
            wr16_flags(a0 + obVelY, M68K.d[1]);
            bset_m8(a0 + obStatus, 1);
            return;
        }
        sub_l(D(2), M68K.d[1]);
        moveq(D(1), 0);
        wr16_flags(a0 + obVelY, M68K.d[1]);
        bclr_m8(a0 + obStatus, 1);
    }
    asr_l(D(0), 8);                                     /* .nofloor */
    asr_l(D(1), 8);
    wr16_flags(a0 + obVelX, M68K.d[0]);
    wr16_flags(a0 + obVelY, M68K.d[1]);
}

/* ---- The items Sonic's centre is on (not solid) ---------------------------------------------- */
static bool new_animation(uint8_t id, uint32_t block) /* bsr SS_FindFreeAnimationSlot; bne; ... */
{
    abi_SS_FindFreeAnimationSlot();
    if (!flag(M68K_SR_Z)) return false;
    wr8_flags(M68K.a[2], id);
    wr32_flags(M68K.a[2] + 4, block);
    return true;
}

static void ss_make_ghost_solid(uint32_t a0)
{
    ccr_cmp(m68k_rd8(a0 + ghoststate), 2, 8);
    if (flag(M68K_SR_Z)) {
        M68K.a[1] = 0x00FF1020u;                        /* v_sslayout_actual */
        moveq(D(1), 0x40 - 1);
        do {
            moveq(D(2), ss_row / 2 - 1);
            do {
                ccr_cmp(m68k_rd8(M68K.a[1]), id_SS_Ghost, 8);
                if (flag(M68K_SR_Z)) wr8_flags(M68K.a[1], id_SS_RedWhite);
                M68K.a[1] += 1;
            } while (dbf(2));
            M68K.a[1] += ss_row / 2;
        } while (dbf(1));
    }
    m68k_clr8(a0 + ghoststate); ccr_logic(0, 8);        /* SonicSS_GhostNotSolid */
    moveq(D(4), 0);
}

static void ss_items_nonsolid(uint32_t a0)
{
    M68K.a[1] = SS_LAYOUT;
    moveq(D(4), 0);
    move_w(D(4), m68k_rd16(a0 + obY));
    add_w(D(4), 80);
    divu_small(D(4), ss_block);
    mulu_imm(D(4), ss_row);
    M68K.a[1] += M68K.d[4];
    moveq(D(4), 0);
    move_w(D(4), m68k_rd16(a0 + obX));
    add_w(D(4), 32);
    divu_small(D(4), ss_block);
    M68K.a[1] += sext_w(M68K.d[4]);
    move_b(D(4), m68k_rd8(M68K.a[1]));
    if (flag(M68K_SR_Z)) {
        ccr_logic(m68k_rd8(a0 + ghoststate), 8);
        if (!flag(M68K_SR_Z)) { ss_make_ghost_solid(a0); return; }
        moveq(D(4), 0);
        return;
    }
    cmp_b(M68K.d[4], id_SS_Ring);                       /* SonicSS_ChkRing */
    if (flag(M68K_SR_Z)) {
        new_animation(1, M68K.a[1]);
        abi_CollectRing();                              /* SonicSS_GetContinue */
        ccr_cmp(m68k_rd16(S1_v_rings), 50, 16);         /* ss_continue_rings */
        if (!flag(M68K_SR_C) && !bset_m8(S1_v_lifecount, 0)) {
            addi_m8(S1_v_continues, 1);
            move_w(D(0), 0xBF);                         /* sfx_Continue */
            abi_QueueSound1();
        }
        moveq(D(4), 0);
        return;
    }
    cmp_b(M68K.d[4], id_SS_1Up);                        /* SonicSS_Chk1Up */
    if (flag(M68K_SR_Z)) {
        new_animation(3, M68K.a[1]);
        addi_m8(S1_v_lives, 1);                         /* SonicSS_Get1Up */
        addi_m8(S1_f_lifecount, 1);
        move_w(D(0), 0x88);                             /* bgm_ExtraLife */
        abi_QueueSound1();
        moveq(D(4), 0);
        return;
    }
    cmp_b(M68K.d[4], id_SS_Emerald1);                   /* SonicSS_ChkEmerald */
    if (!flag(M68K_SR_C)) {
        cmp_b(M68K.d[4], id_SS_Emerald6);
        if (flag(M68K_SR_C) || flag(M68K_SR_Z)) {
            new_animation(5, M68K.a[1]);
            ccr_cmp(m68k_rd8(S1_v_emeralds), 6, 8);     /* SonicSS_GetEmerald */
            if (!flag(M68K_SR_Z)) {
                sub_b(D(4), id_SS_Emerald1);
                moveq(D(0), 0);
                move_b(D(0), m68k_rd8(S1_v_emeralds));
                M68K.a[2] = sext_w(S1_v_emldlist & 0xFFFF);
                wr8_flags(M68K.a[2] + sext_w(M68K.d[0]), M68K.d[4]);
                addi_m8(S1_v_emeralds, 1);
            }
            move_w(D(0), 0x93);                         /* bgm_Emerald */
            abi_QueueSound2();
            moveq(D(4), 0);
            return;
        }
    }
    cmp_b(M68K.d[4], id_SS_Ghost);                      /* SonicSS_ChkGhost */
    if (flag(M68K_SR_Z)) wr8_flags(a0 + ghoststate, 1);
    cmp_b(M68K.d[4], id_SS_InvGhostTrigger);            /* SonicSS_ChkGhostTag */
    if (flag(M68K_SR_Z)) {
        ccr_cmp(m68k_rd8(a0 + ghoststate), 1, 8);
        if (flag(M68K_SR_Z)) wr8_flags(a0 + ghoststate, 2);
    }
    moveq(D(4), -1);                                    /* SonicSS_NoItemBlock */
}

/* ---- The solid block Sonic touched (SonicSS_FindWall's) -------------------------------------- */
static void ss_rotate_switch(uint32_t a0, bool up)     /* SonicSS_ChkUP / SonicSS_ChkDOWN */
{
    ccr_logic(m68k_rd8(a0 + timeout_updown), 8);
    if (!flag(M68K_SR_Z)) return;
    wr8_flags(a0 + timeout_updown, ss_timeout);
    bool go;
    if (s1_fixbugs) {                                   /* MOD(fixbugs): by the speed's size */
        move_w(D(0), m68k_rd16(V_SSROTATE));
        if (lo_w(M68K.d[0]) & 0x8000) neg_w(D(0));
        go = up ? lo_w(M68K.d[0]) < 0x80 : lo_w(M68K.d[0]) > 0x40;
    } else {
        bool bit6 = btst(m68k_rd8(V_SSROTATE + 1), 6);
        go = bit6 == up;
    }
    if (go) {                                           /* UP doubles $40; DOWN halves $80 */
        uint16_t v = m68k_rd16(V_SSROTATE);
        uint16_t r;
        if (up) {                                       /* asl.w (v_ssrotate).w */
            r = (uint16_t)(v << 1);
            ccr_logic(r, 16);
            ccr_set(M68K_SR_V, ((r ^ v) & 0x8000) != 0);
            ccr_set(M68K_SR_C, (v & 0x8000) != 0);
            ccr_set(M68K_SR_X, (v & 0x8000) != 0);
        } else {                                        /* asr.w (v_ssrotate).w */
            r = (uint16_t)((int16_t)v >> 1);
            ccr_logic(r, 16);
            ccr_set(M68K_SR_C, v & 1);
            ccr_set(M68K_SR_X, v & 1);
        }
        m68k_wr16(V_SSROTATE, r);
        M68K.a[1] = m68k_rd32(a0 + touched_ram);
        M68K.a[1] -= 1;
        wr8_flags(M68K.a[1], up ? id_SS_DOWN : id_SS_UP);
    }
    move_w(D(0), 0xA9);                                 /* sfx_SSItem */
    abi_QueueSound2();
}

static void ss_items_solid(uint32_t a0)
{
    move_b(D(0), m68k_rd8(a0 + touched_id));
    if (flag(M68K_SR_Z)) {                              /* nothing: the switches' timeouts */
        subi_m8(a0 + timeout_updown, 1);
        if (flag(M68K_SR_N)) wr8_flags(a0 + timeout_updown, 0);
        subi_m8(a0 + timeout_r, 1);
        if (flag(M68K_SR_N)) wr8_flags(a0 + timeout_r, 0);
        return;
    }
    cmp_b(M68K.d[0], id_SS_Bumper);
    if (flag(M68K_SR_Z)) {                              /* bounce away from the bumper's centre */
        move_l(D(1), m68k_rd32(a0 + touched_ram));
        sub_l(D(1), SS_LAYOUT + 1);
        move_w(D(2), M68K.d[1]);
        and_w(D(1), ss_row - 1);
        mulu_imm(D(1), ss_block);
        sub_w(D(1), 20);
        lsr_w(D(2), 7);
        and_w(D(2), ss_row - 1);
        mulu_imm(D(2), ss_block);
        sub_w(D(2), 20 + ss_block * 2);
        sub_w(D(1), m68k_rd16(a0 + obX));
        sub_w(D(2), m68k_rd16(a0 + obY));
        abi_CalcAngle();
        abi_CalcSine();
        muls_w(D(1), -0x700);
        asr_l(D(1), 8);
        wr16_flags(a0 + obVelX, M68K.d[1]);
        muls_w(D(0), -0x700);
        asr_l(D(0), 8);
        wr16_flags(a0 + obVelY, M68K.d[0]);
        bset_m8(a0 + obStatus, 1);
        abi_SS_FindFreeAnimationSlot();
        if (flag(M68K_SR_Z)) {
            wr8_flags(M68K.a[2], 2);
            move_l(D(0), m68k_rd32(a0 + touched_ram));
            sub_l(D(0), 1);
            wr32_flags(M68K.a[2] + 4, M68K.d[0]);
        }
        move_w(D(0), 0xB4);                             /* sfx_Bumper */
        abi_QueueSound2();
        return;
    }
    cmp_b(M68K.d[0], id_SS_GOAL);
    if (flag(M68K_SR_Z)) {
        addi_m8(a0 + obRoutine, 2);
        move_w(D(0), 0xA8);                             /* sfx_SSGoal */
        abi_QueueSound2();
        return;
    }
    cmp_b(M68K.d[0], id_SS_UP);
    if (flag(M68K_SR_Z)) { ss_rotate_switch(a0, true); return; }
    cmp_b(M68K.d[0], id_SS_DOWN);
    if (flag(M68K_SR_Z)) { ss_rotate_switch(a0, false); return; }
    cmp_b(M68K.d[0], id_SS_R);
    if (flag(M68K_SR_Z)) {                              /* reverse the rotation */
        ccr_logic(m68k_rd8(a0 + timeout_r), 8);
        if (!flag(M68K_SR_Z)) return;
        wr8_flags(a0 + timeout_r, ss_timeout);
        abi_SS_FindFreeAnimationSlot();
        if (flag(M68K_SR_Z)) {
            wr8_flags(M68K.a[2], 4);
            move_l(D(0), m68k_rd32(a0 + touched_ram));
            sub_l(D(0), 1);
            wr32_flags(M68K.a[2] + 4, M68K.d[0]);
        }
        neg_m16(V_SSROTATE);                            /* SonicSS_RevStage */
        move_w(D(0), 0xA9);
        abi_QueueSound2();
        return;
    }
    bool glass = false;                                 /* SonicSS_ChkGlass */
    for (uint8_t id = id_SS_Glass1; id <= id_SS_Glass4; id++) {
        cmp_b(M68K.d[0], id);
        if (flag(M68K_SR_Z)) { glass = true; break; }
    }
    if (!glass) return;
    abi_SS_FindFreeAnimationSlot();
    if (flag(M68K_SR_Z)) {
        wr8_flags(M68K.a[2], 6);
        M68K.a[1] = m68k_rd32(a0 + touched_ram);
        M68K.a[1] -= 1;
        wr32_flags(M68K.a[2] + 4, M68K.a[1]);
        move_b(D(0), m68k_rd8(M68K.a[1]));
        add_b(D(0), 1);
        cmp_b(M68K.d[0], id_SS_Glass4);
        if (!flag(M68K_SR_C) && !flag(M68K_SR_Z)) { M68K.d[0] = set_b(M68K.d[0], 0); ccr_logic(0, 8); }
        wr8_flags(M68K.a[2] + 4, M68K.d[0]);            /* SonicSS_GlassUpdate */
    }
    move_w(D(0), 0xBA);                                 /* sfx_SSGlass */
    abi_QueueSound2();
}

/* ---- The routines ----------------------------------------------------------------------------- */
static void ss_display(uint32_t a0)                    /* SonicSS_Display */
{
    ss_items_nonsolid(a0);
    ss_items_solid(a0);
    abi_SpeedToPos();
    ss_fix_camera(a0);
    move_w(D(0), m68k_rd16(S1_v_ssangle));
    add_w(D(0), m68k_rd16(V_SSROTATE));
    wr16_flags(S1_v_ssangle, M68K.d[0]);
    abi_Sonic_Animate();
}

static void ss_control(uint32_t a0)
{
    tst_w(m68k_rd16(S1_f_debugmode));
    if (!flag(M68K_SR_Z) && btst(m68k_rd8(S1_v_jpadpress1), 4))   /* bitB: debug mode */
    {
        wr16_flags(S1_v_debuguse, 1);                   /* FixBugs = 0: no rts */
        if (s1_fixbugs) return;                         /* MOD(fixbugs) */
    }
    wr8_flags(a0 + touched_id, 0);                      /* SonicSS_NoDebug */
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obStatus));
    and_w(D(0), 2);                                     /* status_in_air */
    move_w(D(1), m68k_rd16(S1_SonicSS_Modes + sext_w(M68K.d[0])));
    if (lo_w(M68K.d[0]) == 0) ss_jump(a0);              /* SonicSS_OnWall */
    ss_move(a0);                                        /* (SonicSS_InAir: an rts first) */
    ss_fall(a0);
    ss_display(a0);
    abi_Sonic_LoadGfx();
    abi_DisplaySprite();
}

static void ss_exit_tail(uint32_t a0)
{
    abi_Sonic_Animate();
    abi_Sonic_LoadGfx();
    ss_fix_camera(a0);
    abi_DisplaySprite();
}

void obj_SonicSpecial(void)
{
    uint32_t a0 = M68K.a[0];
    tst_w(m68k_rd16(S1_v_debuguse));
    if (!flag(M68K_SR_Z)) {
        ss_fix_camera(a0);
        jump_routine(S1_DebugMode);
        return;
    }
    uint32_t t = s1_routine_target(S1_SonicSS_Index, obRoutine);
    if (t == S1_SonicSS_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr8_flags(a0 + obHeight, 0xE);                  /* sonic_roll_height */
        wr8_flags(a0 + obWidth, 7);
        wr32_flags(a0 + obMap, S1_Map_Sonic);
        wr16_flags(a0 + obGfx, 0x780);                  /* ArtTile_Sonic */
        wr8_flags(a0 + obRender, 4);                    /* sprite_cam_field */
        wr8_flags(a0 + obPriority, 0);
        wr8_flags(a0 + obAnim, 2);                      /* id_Roll */
        bset_m8(a0 + obStatus, 2);                      /* rolling */
        bset_m8(a0 + obStatus, 1);                      /* in the air */
        ss_control(a0);
    } else if (t == S1_SonicSS_Control) {
        ss_control(a0);
    } else if (t == S1_SonicSS_ExitStage) {
        add_m16(V_SSROTATE, ss_rotatespeed);
        ccr_cmp(m68k_rd16(V_SSROTATE), 0x60 * ss_rotatespeed, 16);
        if (flag(M68K_SR_Z)) wr8_flags(S1_v_gamemode, 0x0C);   /* id_Level */
        ccr_cmp(m68k_rd16(V_SSROTATE), 2 * 0x60 * ss_rotatespeed, 16);   /* .noexit */
        if (!blt()) {
            wr16_flags(V_SSROTATE, 0);
            wr16_flags(S1_v_ssangle, 0x4000);
            addi_m8(a0 + obRoutine, 2);
            wr16_flags(a0 + exittimer, 60);
        }
        move_w(D(0), m68k_rd16(S1_v_ssangle));          /* .noexit2 */
        add_w(D(0), m68k_rd16(V_SSROTATE));
        wr16_flags(S1_v_ssangle, M68K.d[0]);
        ss_exit_tail(a0);
    } else if (t == S1_SonicSS_ExitStage_Unused) {
        sub_m16(a0 + exittimer, 1);
        if (flag(M68K_SR_Z)) wr8_flags(S1_v_gamemode, 0x0C);
        ss_exit_tail(a0);
    } else {
        jump_routine(t);
    }
}
