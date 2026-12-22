/*
 * solid.c - Sonic 2's solid objects and platforms (s2disasm "Solid object subroutines";
 * REV01, fixBugs = 0): the players against a solid box (SolidObject and its variants: always,
 * sloped, SolidObject45), the top of a platform (PlatformObject, SlopedPlatform,
 * PlatformObject2, PlatformObjectD5, PlatformObject11_cont), standing on them (MvSonicOnPtfm,
 * MvSonicOnSlope, RideObject_SetRide), DropOnFloor and the monitors' SolidObject_Monitor.
 *
 * The movem / bsr pushes and the a0 saves around KillCharacter and ResetOnFloor_Part2 are not
 * written to the stack (the C keeps them). The unused DoubleSlopedSolid is left out. Every
 * address and immediate checked against the ROM's bytes (nmd-disasm 1271C-127BC,
 * 19718-19F50).
 */
#include "sonic2.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A    M68K.a
#define W(a) (0xFFFF0000u | (a))

#define Debug_placement_mode    W(0xFE08)
#define Two_player_mode         W(0xFFD8)
#define Player_mode             W(0xFF70)
#define MainCharacter           W(0xB000)
#define Sidekick                W(0xB040)
#define Object_RAM              W(0xB000)
#define Ani_obj26               0x012CCEu

enum { o_id = 0x00, o_render_flags = 0x01, o_x = 0x08, o_y = 0x0C, o_x_vel = 0x10, o_y_vel = 0x12,
       o_inertia = 0x14, o_y_radius = 0x16, o_width_pixels = 0x19, o_anim = 0x1C, o_status = 0x22,
       o_routine = 0x24, o_angle = 0x26, o_obj_control = 0x2A, o_interact = 0x3D };

enum { st_in_air = 1, st_on_object = 3, st_pushing = 5 };

typedef void (*step)(void);

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static bool bhi(void) { return !flag(M68K_SR_C) && !flag(M68K_SR_Z); }
static bool bls(void) { return flag(M68K_SR_C) || flag(M68K_SR_Z); }
static void wr8_flags(uint32_t a, uint32_t v)  { m68k_wr8(a, (uint8_t)v); ccr_logic(v & 0xFF, 8); }
static void wr16_flags(uint32_t a, uint32_t v) { m68k_wr16(a, (uint16_t)v); ccr_logic(v & 0xFFFF, 16); }
static uint8_t tst_m8(uint32_t a)   { uint8_t v = m68k_rd8(a); ccr_logic(v, 8); return v; }
static uint16_t tst_m16(uint32_t a) { uint16_t v = m68k_rd16(a); ccr_logic(v, 16); return v; }
static void move_l(uint32_t *d, uint32_t v) { *d = v; ccr_logic(v, 32); }
/* bset Dn,Dm: the bit number modulo 32, Z = the old bit */
static void bset_r(uint32_t *d, unsigned bit) { bit &= 31; ccr_set(M68K_SR_Z, !((*d >> bit) & 1)); *d |= 1u << bit; }
static bool status_bit(uint32_t obj, unsigned bit) { return btst(m68k_rd8(obj + o_status), bit & 7); }
static unsigned d6_bit(void) { return M68K.d[6] & 7; }

/* d0 = the player's x from the object's left edge: x_pos(a1) - x_pos(a0) + d1 */
static void rel_x(void)
{
    move_w(D(0), m68k_rd16(A[1] + o_x));
    sub_w(D(0), m68k_rd16(A[0] + o_x));
    add_w(D(0), M68K.d[1]);
}

/* move.w d6,d4; addi.b #n,d4; bset d4,d6: the touch bits in d6's high word */
static void touched(uint8_t n)
{
    move_w(D(4), lo_w(M68K.d[6]));
    add_b(D(4), n);
    bset_r(D(6), M68K.d[4]);
}

/* ---- Standing on it: off its edges or in the air, the player leaves -------------------------- */

static void off_object(void)                                  /* loc_1975A and the like */
{
    bclr_m8(A[1] + o_status, st_on_object);
    bset_m8(A[1] + o_status, st_in_air);
    bclr_m8(A[0] + o_status, d6_bit());
    moveq(D(4), 0);
}

/* d2 = width; still on it (on the ground, within the width)? */
static bool still_on(void)
{
    move_w(D(2), lo_w(M68K.d[1]));
    add_w(D(2), M68K.d[2]);
    if (status_bit(A[1], st_in_air)) return false;
    rel_x();
    if (flag(M68K_SR_N)) return false;
    cmp_w(M68K.d[0], M68K.d[2]);
    return flag(M68K_SR_C);
}

/* MvSonicOnPtfm's common part (loc_19BA2): d0 the top, d2 the object's previous x */
static void mv_common(void)
{
    tst_m8(A[1] + o_obj_control);
    if (flag(M68K_SR_N)) return;
    cmp_b(m68k_rd8(A[1] + o_routine), 6);
    if (!flag(M68K_SR_C)) return;
    tst_m16(Debug_placement_mode);
    if (!flag(M68K_SR_Z)) return;
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(A[1] + o_y_radius));
    sub_w(D(0), M68K.d[1]);
    wr16_flags(A[1] + o_y, M68K.d[0]);
    sub_w(D(2), m68k_rd16(A[0] + o_x));
    sub_m16(A[1] + o_x, lo_w(M68K.d[2]));
}

static void mv_ptfm(void)                                     /* MvSonicOnPtfm */
{
    move_w(D(0), m68k_rd16(A[0] + o_y));
    sub_w(D(0), M68K.d[3]);
    mv_common();
}

static void mv_slope(void)                                    /* MvSonicOnSlope: a2 the heights */
{
    if (!status_bit(A[1], st_on_object)) return;
    rel_x();
    lsr_w(D(0), 1);
    if (btst(m68k_rd8(A[0] + o_render_flags), 0)) {
        not_w(D(0));
        add_w(D(0), M68K.d[1]);
    }
    move_b(D(1), m68k_rd8(A[2] + sext_w(lo_w(M68K.d[0]))));
    ext_w(D(1));
    move_w(D(0), m68k_rd16(A[0] + o_y));
    sub_w(D(0), M68K.d[1]);
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(A[1] + o_y_radius));
    sub_w(D(0), M68K.d[1]);
    wr16_flags(A[1] + o_y, M68K.d[0]);
    sub_w(D(2), m68k_rd16(A[0] + o_x));
    sub_m16(A[1] + o_x, lo_w(M68K.d[2]));
}

/* One player: standing on it (d6's bit in the object's status) or not (cont). */
static void single(step cont, step mv)
{
    if (!status_bit(A[0], d6_bit())) { cont(); return; }
    if (!still_on()) { off_object(); return; }
    move_w(D(2), lo_w(M68K.d[4]));
    mv();
    moveq(D(4), 0);
}

/* Both players: Sonic (bit 3), then Tails (bit 4); d1-d4 kept for the second. */
static void both(step one)
{
    A[1] = MainCharacter;
    moveq(D(6), 3);
    uint32_t d1 = M68K.d[1], d2 = M68K.d[2], d3 = M68K.d[3], d4 = M68K.d[4];
    one();
    M68K.d[1] = d1; M68K.d[2] = d2; M68K.d[3] = d3; M68K.d[4] = d4;
    A[1] = Sidekick;
    add_b(D(6), 1);
    one();
}

/* ---- The solid box ----------------------------------------------------------------------------- */

static void no_collision(void) { moveq(D(4), 0); }

static void not_pushing(void)                                 /* Solid_NotPushing */
{
    move_l(D(4), M68K.d[6]);
    add_b(D(4), 2);
    bclr_m8(A[0] + o_status, M68K.d[4] & 7);
    bclr_m8(A[1] + o_status, st_pushing);
    no_collision();
}

static void test_clear_push(void)                             /* SolidObject_TestClearPush */
{
    move_l(D(4), M68K.d[6]);
    add_b(D(4), 2);
    if (!btst(m68k_rd8(A[0] + o_status), M68K.d[4] & 7)) { no_collision(); return; }
    cmp_b(m68k_rd8(A[1] + o_anim), 2);                        /* AniIDSonAni_Roll */
    if (!flag(M68K_SR_Z)) wr16_flags(A[1] + o_anim, 0x0001);  /* Walk, restarted as Run */
    not_pushing();
}

static void side_air(void)                                    /* SolidObject_SideAir */
{
    not_pushing();
    touched(0x0D);
    moveq(D(4), 1);
}

static void at_edge(void)                                     /* SolidObject_AtEdge */
{
    sub_m16(A[1] + o_x, lo_w(M68K.d[0]));
    if (status_bit(A[1], st_in_air)) { side_air(); return; }
    move_l(D(4), M68K.d[6]);
    add_b(D(4), 2);
    bset_m8(A[0] + o_status, M68K.d[4] & 7);
    bset_m8(A[1] + o_status, st_pushing);
    touched(0x0D);
    moveq(D(4), 1);
}

static void left_right(void)                                  /* SolidObject_LeftRight */
{
    cmp_w(M68K.d[1], 4);
    if (bls()) { side_air(); return; }
    tst_w(M68K.d[0]);
    if (flag(M68K_SR_Z)) { at_edge(); return; }
    tst_m16(A[1] + o_x_vel);
    if (flag(M68K_SR_N) != !!(lo_w(M68K.d[0]) & 0x8000)) { at_edge(); return; }   /* moving away */
    wr16_flags(A[1] + o_inertia, 0);                          /* SolidObject_StopCharacter */
    wr16_flags(A[1] + o_x_vel, 0);
    at_edge();
}

static void bottom(void)                                      /* loc_19B1C */
{
    touched(0x0F);
    moveq(D(4), -2);
}

static void landed(void)                                      /* SolidObject_Landed */
{
    sub_w(D(3), 4);
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(A[0] + o_width_pixels));
    move_w(D(2), lo_w(M68K.d[1]));
    add_w(D(2), M68K.d[2]);
    add_w(D(1), m68k_rd16(A[1] + o_x));
    sub_w(D(1), m68k_rd16(A[0] + o_x));
    if (flag(M68K_SR_N)) { moveq(D(4), 0); return; }
    cmp_w(M68K.d[1], M68K.d[2]);
    if (!flag(M68K_SR_C)) { moveq(D(4), 0); return; }
    tst_m16(A[1] + o_y_vel);
    if (flag(M68K_SR_N)) { moveq(D(4), 0); return; }
    sub_m16(A[1] + o_y, lo_w(M68K.d[3]));
    sub_m16(A[1] + o_y, 1);
    abi_RideObject_SetRide();
    touched(0x11);
    moveq(D(4), -1);
}

static void squash(void)                                      /* SolidObject_Squash */
{
    if (status_bit(A[1], st_in_air)) { bottom(); return; }
    move_w(D(4), lo_w(M68K.d[0]));
    if (flag(M68K_SR_N)) neg_w(D(4));
    cmp_w(M68K.d[4], 0x10);
    if (flag(M68K_SR_C)) { left_right(); return; }
    uint32_t a0 = A[0];
    A[0] = A[1];
    call_routine(S2_KillCharacter);
    A[0] = a0;
    bottom();
}

static void top_bottom(void)                                  /* SolidObject_TopBottom */
{
    tst_w(M68K.d[3]);
    if (flag(M68K_SR_N)) {                                    /* SolidObject_InsideBottom */
        tst_m16(A[1] + o_y_vel);
        if (flag(M68K_SR_Z)) { squash(); return; }
        if (!flag(M68K_SR_N)) { bottom(); return; }
        tst_w(M68K.d[3]);
        if (!flag(M68K_SR_N)) { bottom(); return; }
        sub_m16(A[1] + o_y, lo_w(M68K.d[3]));
        wr16_flags(A[1] + o_y_vel, 0);
        bottom();
        return;
    }
    cmp_w(M68K.d[3], 0x10);
    if (flag(M68K_SR_C)) { landed(); return; }
    cmp_b(m68k_rd8(A[0] + o_id), 0x85);                       /* ObjID_LauncherSpring */
    if (!flag(M68K_SR_Z)) { test_clear_push(); return; }
    cmp_w(M68K.d[3], 0x14);
    if (flag(M68K_SR_C)) { landed(); return; }
    test_clear_push();
}

static void chk_bounds(void)                                  /* SolidObject_ChkBounds */
{
    tst_m8(A[1] + o_obj_control);
    if (flag(M68K_SR_N)) { test_clear_push(); return; }
    cmp_b(m68k_rd8(A[1] + o_routine), 6);
    if (!flag(M68K_SR_C)) { no_collision(); return; }
    tst_m16(Debug_placement_mode);
    if (!flag(M68K_SR_Z)) { no_collision(); return; }
    move_w(D(5), lo_w(M68K.d[0]));
    cmp_w(M68K.d[1], M68K.d[0]);
    if (flag(M68K_SR_C)) {                                    /* to the right */
        add_w(D(1), M68K.d[1]);
        sub_w(D(0), M68K.d[1]);
        move_w(D(5), lo_w(M68K.d[0]));
        neg_w(D(5));
    }
    move_w(D(1), lo_w(M68K.d[3]));
    cmp_w(M68K.d[2], M68K.d[3]);
    if (flag(M68K_SR_C)) {                                    /* below */
        sub_w(D(3), 4);
        sub_w(D(3), M68K.d[4]);
        move_w(D(1), lo_w(M68K.d[3]));
        neg_w(D(1));
    }
    cmp_w(M68K.d[5], M68K.d[1]);
    if (bhi()) { top_bottom(); return; }
    left_right();
}

/* The vertical part shared by the conts: d3 = y(a1) - d5 + 4 + d2 (d2 += y_radius). */
static void box_y(void)
{
    move_b(D(3), m68k_rd8(A[1] + o_y_radius));
    ext_w(D(3));
    add_w(D(2), M68K.d[3]);
    move_w(D(3), m68k_rd16(A[1] + o_y));
    sub_w(D(3), M68K.d[5]);
    add_w(D(3), 4);
    add_w(D(3), M68K.d[2]);
}

static void box_y_end(void)
{
    if (flag(M68K_SR_N)) { test_clear_push(); return; }
    move_w(D(4), lo_w(M68K.d[2]));
    add_w(D(4), M68K.d[4]);
    cmp_w(M68K.d[3], M68K.d[4]);
    if (!flag(M68K_SR_C)) { test_clear_push(); return; }
    chk_bounds();
}

static void solid_cont(void)                                  /* SolidObject_cont */
{
    rel_x();
    if (flag(M68K_SR_N)) { test_clear_push(); return; }
    move_w(D(3), lo_w(M68K.d[1]));
    add_w(D(3), M68K.d[3]);
    cmp_w(M68K.d[0], M68K.d[3]);
    if (bhi()) { test_clear_push(); return; }
    move_b(D(3), m68k_rd8(A[1] + o_y_radius));
    ext_w(D(3));
    add_w(D(2), M68K.d[3]);
    move_w(D(3), m68k_rd16(A[1] + o_y));
    sub_w(D(3), m68k_rd16(A[0] + o_y));
    add_w(D(3), 4);
    add_w(D(3), M68K.d[2]);
    if (flag(M68K_SR_N)) { test_clear_push(); return; }
    and_w(D(3), 0x7FF);
    move_w(D(4), lo_w(M68K.d[2]));
    add_w(D(4), M68K.d[4]);
    cmp_w(M68K.d[3], M68K.d[4]);
    if (!flag(M68K_SR_C)) { test_clear_push(); return; }
    chk_bounds();
}

static void onscreen_cont(void)                               /* SolidObject_OnScreenTest */
{
    tst_m8(A[0] + o_render_flags);
    if (!flag(M68K_SR_N)) { test_clear_push(); return; }
    solid_cont();
}

static void sloped_cont(void)                                 /* SlopedSolid_cont: a2 the heights */
{
    rel_x();
    if (flag(M68K_SR_N)) { test_clear_push(); return; }
    move_w(D(3), lo_w(M68K.d[1]));
    add_w(D(3), M68K.d[3]);
    cmp_w(M68K.d[0], M68K.d[3]);
    if (bhi()) { test_clear_push(); return; }
    move_w(D(5), lo_w(M68K.d[0]));
    if (btst(m68k_rd8(A[0] + o_render_flags), 0)) {
        not_w(D(5));
        add_w(D(5), M68K.d[3]);
    }
    lsr_w(D(5), 1);
    move_b(D(3), m68k_rd8(A[2] + sext_w(lo_w(M68K.d[5]))));
    sub_b(D(3), m68k_rd8(A[2]));
    ext_w(D(3));
    move_w(D(5), m68k_rd16(A[0] + o_y));
    sub_w(D(5), M68K.d[3]);
    box_y();
    box_y_end();
}

static void cont45(void)                                      /* SolidObject45_cont */
{
    rel_x();
    if (flag(M68K_SR_N)) { test_clear_push(); return; }
    move_w(D(4), lo_w(M68K.d[1]));
    add_w(D(4), M68K.d[4]);
    cmp_w(M68K.d[0], M68K.d[4]);
    if (bhi()) { test_clear_push(); return; }
    move_w(D(5), m68k_rd16(A[0] + o_y));
    add_w(D(5), M68K.d[3]);
    box_y();
    box_y_end();
}

static void solid_single(void)  { single(onscreen_cont, mv_ptfm); }
static void always_single(void) { single(solid_cont, mv_ptfm); }
static void sloped_single(void) { single(sloped_cont, mv_slope); }

/* SolidObject: Tails only while on screen */
void abi_SolidObject(void)
{
    A[1] = MainCharacter;
    moveq(D(6), 3);
    uint32_t d1 = M68K.d[1], d2 = M68K.d[2], d3 = M68K.d[3], d4 = M68K.d[4];
    solid_single();
    M68K.d[1] = d1; M68K.d[2] = d2; M68K.d[3] = d3; M68K.d[4] = d4;
    A[1] = Sidekick;
    tst_m8(A[1] + o_render_flags);
    if (!flag(M68K_SR_N)) return;
    add_b(D(6), 1);
    solid_single();
}

void abi_SolidObject_Always(void)                    { both(always_single); }
void abi_SolidObject_Always_SingleCharacter(void)    { always_single(); }
void abi_SlopedSolid(void)                           { both(sloped_single); }
void abi_SlopedSolid_SingleCharacter(void)           { sloped_single(); }
void abi_SolidObject_cont(void)                      { solid_cont(); }

static void single45(void)
{
    if (!status_bit(A[0], d6_bit())) { cont45(); return; }
    if (status_bit(A[1], st_in_air)) { off_object(); return; }
    rel_x();
    if (flag(M68K_SR_N)) { off_object(); return; }
    add_w(D(1), M68K.d[1]);
    cmp_w(M68K.d[0], M68K.d[1]);
    if (!flag(M68K_SR_C)) { off_object(); return; }
    move_w(D(0), m68k_rd16(A[0] + o_y));                      /* MvSonicOnPtfm, inlined */
    sub_w(D(0), M68K.d[2]);
    add_w(D(0), M68K.d[3]);
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(A[1] + o_y_radius));
    sub_w(D(0), M68K.d[1]);
    wr16_flags(A[1] + o_y, M68K.d[0]);
    sub_w(D(4), m68k_rd16(A[0] + o_x));
    sub_m16(A[1] + o_x, lo_w(M68K.d[4]));
    moveq(D(4), 0);
}

void abi_SolidObject45(void) { both(single45); }

void abi_MvSonicOnPtfm(void) { mv_ptfm(); }

/* ---- Platforms: the top only ------------------------------------------------------------------- */

/* RideObject_SetRide: off the object it stood on, onto this one (a0). */
void abi_RideObject_SetRide(void)
{
    if (status_bit(A[1], st_on_object)) {
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(A[1] + o_interact));
        lsl_w(D(0), 6);
        add_l(D(0), Object_RAM);
        A[3] = M68K.d[0];
        bclr_m8(A[3] + o_status, d6_bit());
    }
    move_w(D(0), lo_w(A[0]));
    sub_w(D(0), lo_w(Object_RAM));
    lsr_w(D(0), 6);
    and_w(D(0), 0x7F);
    wr8_flags(A[1] + o_interact, M68K.d[0]);
    wr8_flags(A[1] + o_angle, 0);
    wr16_flags(A[1] + o_y_vel, 0);
    wr16_flags(A[1] + o_inertia, m68k_rd16(A[1] + o_x_vel));
    if (status_bit(A[1], st_in_air)) {
        uint32_t a0 = A[0];
        A[0] = A[1];
        move_w(D(1), lo_w(A[0]));
        sub_w(D(1), lo_w(Object_RAM));
        bool sonic = flag(M68K_SR_Z);
        if (sonic) { cmp_w(m68k_rd16(Player_mode), 2); sonic = !flag(M68K_SR_Z); }
        call_routine(sonic ? S2_Sonic_ResetOnFloor_Part2 : S2_Tails_ResetOnFloor_Part2);
        A[0] = a0;
    }
    bset_m8(A[1] + o_status, st_on_object);
    bclr_m8(A[1] + o_status, st_in_air);
    bset_m8(A[0] + o_status, d6_bit());
}

/* d0 = the platform's top: within $10 px above the player's feet, he lands on it. */
static void chk_y_range(void)                                 /* PlatformObject_ChkYRange */
{
    move_w(D(2), m68k_rd16(A[1] + o_y));
    move_b(D(1), m68k_rd8(A[1] + o_y_radius));
    ext_w(D(1));
    add_w(D(1), M68K.d[2]);
    add_w(D(1), 4);
    sub_w(D(0), M68K.d[1]);
    if (bhi()) return;
    cmp_w(M68K.d[0], 0xFFF0);
    if (flag(M68K_SR_C)) return;
    tst_m8(A[1] + o_obj_control);
    if (flag(M68K_SR_N)) return;
    cmp_b(m68k_rd8(A[1] + o_routine), 6);
    if (!flag(M68K_SR_C)) return;
    add_w(D(2), M68K.d[0]);
    add_w(D(2), 3);
    wr16_flags(A[1] + o_y, M68K.d[2]);
    abi_RideObject_SetRide();
}

/* falling and within the width (d1 half of it)? d0 = the x from the left edge */
static bool falling_within(void)
{
    tst_m16(A[1] + o_y_vel);
    if (flag(M68K_SR_N)) return false;
    rel_x();
    if (flag(M68K_SR_N)) return false;
    add_w(D(1), M68K.d[1]);
    cmp_w(M68K.d[0], M68K.d[1]);
    return flag(M68K_SR_C);
}

static void platform_top(void)                                /* loc_19DD8 */
{
    move_w(D(0), m68k_rd16(A[0] + o_y));
    sub_w(D(0), M68K.d[3]);
    chk_y_range();
}

static void platform_cont(void) { if (falling_within()) platform_top(); }   /* PlatformObject(2)_cont */

static void sloped_platform_cont(void)                        /* SlopedPlatform_cont */
{
    if (!falling_within()) return;
    if (btst(m68k_rd8(A[0] + o_render_flags), 0)) {
        not_w(D(0));
        add_w(D(0), M68K.d[1]);
    }
    lsr_w(D(0), 1);
    move_b(D(3), m68k_rd8(A[2] + sext_w(lo_w(M68K.d[0]))));
    ext_w(D(3));
    move_w(D(0), m68k_rd16(A[0] + o_y));
    sub_w(D(0), M68K.d[3]);
    chk_y_range();
}

static void platform_single(void)        { single(platform_cont, mv_ptfm); }
static void sloped_platform_single(void) { single(sloped_platform_cont, mv_slope); }

void abi_PlatformObject(void)                        { both(platform_single); }
void abi_PlatformObject_SingleCharacter(void)        { platform_single(); }
void abi_PlatformObject2(void)                       { both(platform_single); }
void abi_SlopedPlatform(void)                        { both(sloped_platform_single); }
void abi_SlopedPlatform_SingleCharacter(void)        { sloped_platform_single(); }

/* the CNZ elevators: nothing while the player stands on another object */
static void d5_single(void)
{
    if (status_bit(A[0], d6_bit())) {
        if (!still_on()) { off_object(); return; }
        move_w(D(2), lo_w(M68K.d[4]));
        mv_ptfm();
        moveq(D(4), 0);
        return;
    }
    if (status_bit(A[1], st_on_object)) { moveq(D(4), 0); return; }
    platform_cont();
}

void abi_PlatformObjectD5(void) { both(d5_single); }

/* the EHZ / HPZ log bridges: d2 the full width */
void abi_PlatformObject11_cont(void)
{
    tst_m16(A[1] + o_y_vel);
    if (flag(M68K_SR_N)) return;
    rel_x();
    if (flag(M68K_SR_N)) return;
    cmp_w(M68K.d[0], M68K.d[2]);
    if (!flag(M68K_SR_C)) return;
    platform_top();
}

/* ---- DropOnFloor: a player dragged into the terrain lands on it -------------------------------- */

static void drop(uint32_t player, unsigned bit)
{
    A[1] = player;
    if (!btst(m68k_rd8(A[0] + o_status), bit)) return;
    call_routine(S2_ChkFloorEdge2);
    tst_w(M68K.d[1]);
    if (!flag(M68K_SR_Z) && !flag(M68K_SR_N)) return;
    A[1] = player;
    bclr_m8(A[1] + o_status, st_on_object);
    bset_m8(A[1] + o_status, st_in_air);
    bclr_m8(A[0] + o_status, bit);
}

void abi_DropOnFloor(void)
{
    drop(MainCharacter, 3);
    drop(Sidekick, 4);
    moveq(D(4), 0);
}

/* ---- SolidObject_Monitor: solid unless rolling into it (Tails: always, in one player) ---------- */

static void monitor_over_edge(void)                           /* Obj26_ChkOverEdge */
{
    if (!still_on()) { off_object(); return; }
    move_w(D(2), lo_w(M68K.d[4]));
    mv_ptfm();
    moveq(D(4), 0);
}

void abi_SolidObject_Monitor(void)
{
    move_w(D(1), 0x1A);
    move_w(D(2), 0x0F);
    move_w(D(3), lo_w(M68K.d[2]));
    add_w(D(3), 1);
    move_w(D(4), m68k_rd16(A[0] + o_x));
    A[1] = MainCharacter;
    moveq(D(6), 3);
    uint32_t d1 = M68K.d[1], d2 = M68K.d[2], d3 = M68K.d[3], d4 = M68K.d[4];
    if (status_bit(A[0], d6_bit())) monitor_over_edge();      /* SolidObject_Monitor_Sonic */
    else {
        cmp_b(m68k_rd8(A[1] + o_anim), 2);
        if (!flag(M68K_SR_Z)) solid_cont();
    }
    M68K.d[1] = d1; M68K.d[2] = d2; M68K.d[3] = d3; M68K.d[4] = d4;
    A[1] = Sidekick;
    moveq(D(6), 4);
    if (status_bit(A[0], d6_bit())) monitor_over_edge();      /* SolidObject_Monitor_Tails */
    else {
        tst_m16(Two_player_mode);
        if (flag(M68K_SR_Z)) solid_cont();
        else {
            cmp_b(m68k_rd8(A[1] + o_anim), 2);
            if (!flag(M68K_SR_Z)) solid_cont();
        }
    }
    A[1] = Ani_obj26;                                         /* Obj26_Animate */
    call_routine(S2_AnimateSprite);
    jump_routine(S2_MarkObjGone);
}
