/*
 * corkscrew.c - Sonic 2's object 06: Emerald Hill's corkscrew and Metropolis's rotating
 * cylinder (s2disasm Obj06; REV01, fixBugs = 0). Init (positive subtypes the spiral, negative
 * the cylinder); for each player, getting on (RideObject_SetRide at the ends, by the direction
 * of travel), riding (the height and the flip angle from the x through the tables, or the
 * cylinder's angle through CalcSine) and falling off (too slow, airborne or past the ends);
 * the unload in one-player mode.
 *
 * Every register and flag as the original leaves them; the tables are read from the ROM like
 * the original. RideObject_SetRide is called directly, CalcSine through its JmpTo stub,
 * DeleteObject through its stub, like the original. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 214C4-21634, 21808-21928).
 */
#include "sonic2.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A    M68K.a
#define W(a) (0xFFFF0000u | (a))

#define Two_player_mode_w       W(0xFFD8)
#define Camera_X_pos_coarse     W(0xF7DA)
#define MainCharacter           W(0xB000)
#define Sidekick                W(0xB040)

#define Obj06_Index             0x0214F4u
#define JmpTo19_DeleteObject    0x0214EEu
#define Obj06_FlipAngleTable    0x021634u
#define Obj06_CosineTable       0x021668u
#define JmpTo6_CalcSine         0x021920u

enum { o_x_pos = 0x08, o_y_pos = 0x0C, o_x_vel = 0x10, o_y_vel = 0x12, o_inertia = 0x14,
       o_y_radius = 0x16, o_width_pixels = 0x19, o_anim = 0x1C, o_status = 0x22,
       o_routine = 0x24, o_flip_angle = 0x27, o_subtype = 0x28, o_flips_remaining = 0x29,
       o_obj_control = 0x2A, o_flip_turned = 0x2C, o_flip_speed = 0x2D };

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static void mv8(uint32_t a, uint8_t v)   { m68k_wr8(a, v);  ccr_logic(v, 8); }
static void mv16(uint32_t a, uint16_t v) { m68k_wr16(a, v); ccr_logic(v, 16); }
static uint8_t tst8(uint32_t a)  { uint8_t v = m68k_rd8(a);   ccr_logic(v, 8);  return v; }
static uint16_t tst16(uint32_t a) { uint16_t v = m68k_rd16(a); ccr_logic(v, 16); return v; }
static bool btst_m(uint32_t a, uint32_t n) { return btst(m68k_rd8(a), n & 7); }
static bool bcs(void) { return flag(M68K_SR_C); }
static bool blt(void) { return flag(M68K_SR_N) != flag(M68K_SR_V); }
static bool bgt(void) { return !flag(M68K_SR_Z) && flag(M68K_SR_N) == flag(M68K_SR_V); }

/* d0 = the player's x - the object's x */
static void dx(void)
{
    move_w(D(0), m68k_rd16(A[1] + o_x_pos));
    sub_w(D(0), m68k_rd16(A[0] + o_x_pos));
}

/* d0 in [lo, hi] (signed) */
static bool within(uint16_t lo, uint16_t hi, bool lo_first)
{
    if (lo_first) {
        cmp_w(M68K.d[0], lo); if (blt()) return false;
        cmp_w(M68K.d[0], hi); if (bgt()) return false;
    } else {
        cmp_w(M68K.d[0], hi); if (bgt()) return false;
        cmp_w(M68K.d[0], lo); if (blt()) return false;
    }
    return true;
}

/* the player's height over the object: d1 - $10 below $30 */
static bool in_height(void)
{
    move_w(D(1), m68k_rd16(A[1] + o_y_pos));
    sub_w(D(1), m68k_rd16(A[0] + o_y_pos));
    sub_w(D(1), 0x10);
    cmp_w(M68K.d[1], 0x30);
    return bcs();
}

/* the player off the object: its standing bits cleared, the flip reset */
static void fall_off(void)
{
    uint32_t a1 = A[1];
    bclr_m8(a1 + o_status, 3);
    bclr_m8(A[0] + o_status, M68K.d[6] & 7);
    mv8(a1 + o_flip_turned, 0);
    mv8(a1 + o_flip_speed, 4);
}

/* y = the object's y + d1 - (y_radius - $13) */
static void set_height(void)
{
    uint32_t a1 = A[1];
    move_w(D(2), m68k_rd16(A[0] + o_y_pos));
    add_w(D(2), M68K.d[1]);
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a1 + o_y_radius));
    sub_w(D(1), 0x13);
    sub_w(D(2), M68K.d[1]);
    mv16(a1 + o_y_pos, lo_w(M68K.d[2]));
}

/* loc_21520: the spiral, for the player at a1 (standing bit d6) */
static void spiral_player(void)
{
    uint32_t a0 = A[0], a1 = A[1];
    if (btst_m(a0 + o_status, M68K.d[6])) {
        move_w(D(0), m68k_rd16(a1 + o_inertia));
        if (flag(M68K_SR_N)) neg_w(D(0));
        cmp_w(M68K.d[0], 0x600);
        if (bcs()) { fall_off(); return; }
        if (btst(m68k_rd8(a1 + o_status), 1)) { fall_off(); return; }
        dx();
        add_w(D(0), 0xD0);
        if (flag(M68K_SR_N)) { fall_off(); return; }
        cmp_w(M68K.d[0], 0x1A0);
        if (!bcs()) { fall_off(); return; }
        if (!btst(m68k_rd8(a1 + o_status), 3)) return;
        move_b(D(1), m68k_rd8(Obj06_CosineTable + (uint32_t)(int16_t)lo_w(M68K.d[0])));
        ext_w(D(1));
        set_height();
        lsr_w(D(0), 3);
        and_w(D(0), 0x3F);
        mv8(a1 + o_flip_angle, m68k_rd8(Obj06_FlipAngleTable + (uint32_t)(int16_t)lo_w(M68K.d[0])));
        return;
    }
    if (btst(m68k_rd8(a1 + o_status), 1)) return;
    if (btst(m68k_rd8(a1 + o_status), 3)) {
        dx();
        if (tst16(a1 + o_x_vel) & 0x8000) {
            if (!within(0xB0, 0xC0, true)) return;
        } else if (!within(0xFF40, 0xFF50, false)) {
            return;
        }
        if (!in_height()) return;
        call_routine(S2_RideObject_SetRide);
        return;
    }
    dx();
    if (tst16(a1 + o_x_vel) & 0x8000) {
        if (!within(0xC0, 0xD0, true)) return;
    } else if (!within(0xFF30, 0xFF40, false)) {
        return;
    }
    if (!in_height()) return;
    if (tst8(a1 + o_obj_control) != 0) return;
    call_routine(S2_RideObject_SetRide);
}

/* loc_218A8: off the cylinder, in the air */
static void cylinder_off(void)
{
    fall_off();
    bset_m8(A[1] + o_status, 1);
}

/* loc_2181E: the cylinder, for the player at a1 (standing bit d6, its angle at a2) */
static void cylinder_player(void)
{
    uint32_t a0 = A[0], a1 = A[1], a2 = A[2];
    if (btst_m(a0 + o_status, M68K.d[6])) {
        if (btst(m68k_rd8(a1 + o_status), 1)) {
            move_b(D(0), m68k_rd8(a2));
            addi_b(D(0), 0x20);
            cmp_b(M68K.d[0], 0x40);
            if (bcs()) asr_m16(a1 + o_y_vel);
            else mv16(a1 + o_y_vel, 0);
            cylinder_off();
            return;
        }
        dx();
        add_w(D(0), 0xC0);
        if (flag(M68K_SR_N)) { cylinder_off(); return; }
        cmp_w(M68K.d[0], 0x180);
        if (!bcs()) { cylinder_off(); return; }
        if (!btst(m68k_rd8(a1 + o_status), 3)) return;
        move_b(D(0), m68k_rd8(a2));
        call_routine(JmpTo6_CalcSine);
        muls_w(D(1), 0x2800);
        swap_l(D(1));
        set_height();
        move_b(D(0), m68k_rd8(a2));
        mv8(a1 + o_flip_angle, lo_b(M68K.d[0]));
        addi_m8(a2, 4);
        if (tst16(a1 + o_inertia) == 0) mv16(a1 + o_inertia, 1);
        return;
    }
    dx();
    cmp_w(M68K.d[0], 0xFF40);
    if (blt()) return;
    cmp_w(M68K.d[0], 0xC0);
    if (!blt()) return;
    move_w(D(0), m68k_rd16(a0 + o_y_pos));
    add_w(D(0), 0x3C);
    move_w(D(2), m68k_rd16(a1 + o_y_pos));
    move_b(D(1), m68k_rd8(a1 + o_y_radius));
    ext_w(D(1));
    add_w(D(1), M68K.d[2]);
    add_w(D(1), 4);
    sub_w(D(0), M68K.d[1]);
    if (!flag(M68K_SR_C) && !flag(M68K_SR_Z)) return;
    cmp_w(M68K.d[0], 0xFFF0);
    if (bcs()) return;
    ccr_cmp(m68k_rd8(a1 + o_routine), 6, 8);
    if (!bcs()) return;
    add_w(D(2), M68K.d[0]);
    add_w(D(2), 3);
    mv16(a1 + o_y_pos, lo_w(M68K.d[2]));
    mv8(a1 + o_flips_remaining, 1);
    call_routine(S2_RideObject_SetRide);
    a1 = A[1];
    mv16(a1 + o_anim, 1);
    mv8(A[2], 0);
    if (tst16(a1 + o_inertia) == 0) mv16(a1 + o_inertia, 1);
}

static void spiral(void)
{
    A[1] = MainCharacter;
    moveq(D(6), 3);
    spiral_player();
    A[1] = Sidekick;
    addi_b(D(6), 1);
    spiral_player();
}

static void cylinder(void)
{
    A[1] = MainCharacter;
    A[2] = W(0xF7B2);
    moveq(D(6), 3);
    cylinder_player();
    A[1] = Sidekick;
    A[2] = W(0xF7B3);
    addi_b(D(6), 1);
    cylinder_player();
}

void abi_Obj06(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_routine));
    move_w(D(1), m68k_rd16(Obj06_Index + (uint32_t)(int16_t)lo_w(M68K.d[0])));
    uint32_t t = (Obj06_Index + (uint32_t)(int16_t)lo_w(M68K.d[1])) & 0xFFFFFFu;
    switch (t) {
    case 0x0214FA:
        addi_m8(a0 + o_routine, 2);
        mv8(a0 + o_width_pixels, 0xD0);
        if (tst8(a0 + o_subtype) & 0x80) {
            addi_m8(a0 + o_routine, 2);
            cylinder();
        } else {
            spiral();
        }
        break;
    case 0x021512: spiral(); break;
    case 0x021808: cylinder(); break;
    default: call_routine(t); break;
    }
    if (tst16(Two_player_mode_w) != 0) return;
    move_w(D(0), m68k_rd16(a0 + o_x_pos));
    and_w(D(0), 0xFF80);
    sub_w(D(0), m68k_rd16(Camera_X_pos_coarse));
    cmp_w(M68K.d[0], 0x280);
    if (!flag(M68K_SR_C) && !flag(M68K_SR_Z)) jump_routine(JmpTo19_DeleteObject);
}
