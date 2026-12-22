/*
 * spring.c - Sonic 2's object 41: the springs (s2disasm Obj41; REV01, fixBugs = 0). Init (the
 * direction by the subtype: up, horizontal, down, diagonally up or down; red or yellow), and for
 * each direction the solid body for each player alone and the bounce: the player's speed from
 * the strength, airborne (or, horizontally, pushed along the ground, also when running into it
 * on the ground), the twirl flip for the subtypes with bit 0, the layer switch by bits 2-3, the
 * sound; the animation, then MarkObjGone.
 *
 * Every register and flag as the original leaves them; the tables are read from the ROM like
 * the original. The solid routines, AnimateSprite, Adjust2PArtPointer, PlaySound and
 * MarkObjGone are called directly like the original; the movem / move.w stack saves are kept in
 * C locals (the contract leaves the stack range out). Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 18888-18FAA).
 */
#include "sonic2.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A    M68K.a
#define W(a) (0xFFFF0000u | (a))

#define MainCharacter           W(0xB000)
#define Sidekick                W(0xB040)

#define Obj41_Index             0x01889Cu
#define Obj41_Init_Subtypes     0x0188DEu
#define Obj41_Strengths         0x01897Cu
#define Obj41_SlopeData_DiagUp  0x018FAAu
#define Obj41_SlopeData_DiagDown 0x018FC6u
#define Ani_obj41               0x018FE2u
#define Obj41_MapUnc_1901C      0x01901Cu
#define Obj41_MapUnc_19032      0x019032u
#define Adjust2PArtPointer      0x016D6Eu

enum { o_render_flags = 0x01, o_art_tile = 0x02, o_mappings = 0x04, o_x_pos = 0x08,
       o_y_pos = 0x0C, o_x_vel = 0x10, o_y_vel = 0x12, o_inertia = 0x14, o_priority = 0x18,
       o_width_pixels = 0x19, o_mapping_frame = 0x1A, o_anim = 0x1C, o_status = 0x22,
       o_routine = 0x24, o_flip_angle = 0x27, o_subtype = 0x28, o_flip_turned = 0x2C,
       o_flip_speed = 0x2D, o_move_lock = 0x2E, o_strength = 0x30, o_layer = 0x3E,
       o_layer_plus = 0x3F };

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static void mv8(uint32_t a, uint8_t v)   { m68k_wr8(a, v);  ccr_logic(v, 8); }
static void mv16(uint32_t a, uint16_t v) { m68k_wr16(a, v); ccr_logic(v, 16); }
static void mv32(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static bool bcs(void) { return flag(M68K_SR_C); }

/* the solid routine for the player at a1 (d6), with the movem save of d1-d4 around it */
typedef struct { uint32_t d1, d2, d3, d4; } saved;
static saved save(void) { saved s = { M68K.d[1], M68K.d[2], M68K.d[3], M68K.d[4] }; return s; }
static void restore(saved s) { M68K.d[1] = s.d1; M68K.d[2] = s.d2; M68K.d[3] = s.d3; M68K.d[4] = s.d4; }

/* the flip (subtype bit 0: twirl; bit 1: the turns), the layer (bits 2-3), the sound */
static void finish(uint8_t turned0, uint8_t speed, uint8_t turned1, bool horizontal)
{
    uint32_t a1 = A[1];
    if (btst(M68K.d[0], 0)) {
        mv16(a1 + o_inertia, 1);
        mv8(a1 + o_flip_angle, 1);
        mv8(a1 + o_anim, 0);
        mv8(a1 + o_flip_turned, turned0);
        mv8(a1 + o_flip_speed, speed);
        if (!btst(M68K.d[0], 1)) mv8(a1 + o_flip_turned, turned1);
        if (btst(m68k_rd8(a1 + o_status), 0)) {
            neg_m8(a1 + o_flip_angle);
            neg_m16(a1 + o_inertia);
        }
    }
    and_b(D(0), 0x0C);
    cmp_b(M68K.d[0], 4);
    if (flag(M68K_SR_Z)) {
        mv8(a1 + o_layer, 0x0C);
        mv8(a1 + o_layer_plus, 0x0D);
    }
    cmp_b(M68K.d[0], 8);
    if (flag(M68K_SR_Z)) {
        mv8(a1 + o_layer, 0x0E);
        mv8(a1 + o_layer_plus, 0x0F);
    }
    if (horizontal) {
        bclr_m8(A[0] + o_status, 5);
        bclr_m8(A[0] + o_status, 6);
        bclr_m8(a1 + o_status, 5);
    }
    move_w(D(0), 0xCC);
    call_routine(S2_PlaySound);
}

/* the player airborne, in its spring routine */
static void airborne(uint32_t a1)
{
    bset_m8(a1 + o_status, 1);
    bclr_m8(a1 + o_status, 3);
}

/* d0.b = the subtype; negative: no x speed (or no y speed) */
static void subtype_clear(uint32_t field)
{
    move_b(D(0), m68k_rd8(A[0] + o_subtype));
    if (flag(M68K_SR_N)) mv16(A[1] + field, 0);
}

/* loc_189CA: the up spring's bounce */
static void bounce_up(void)
{
    uint32_t a0 = A[0], a1 = A[1];
    mv16(a0 + o_anim, 0x100);
    add_m16(a1 + o_y_pos, 8);
    mv16(a1 + o_y_vel, m68k_rd16(a0 + o_strength));
    airborne(a1);
    mv8(a1 + o_anim, 0x10);
    mv8(a1 + o_routine, 2);
    subtype_clear(o_x_vel);
    finish(0, 4, 1, false);
}

/* loc_18AEE: the horizontal spring's push */
static void bounce_horizontal(void)
{
    uint32_t a0 = A[0], a1 = A[1];
    mv16(a0 + o_anim, 0x300);
    mv16(a1 + o_x_vel, m68k_rd16(a0 + o_strength));
    add_m16(a1 + o_x_pos, 8);
    bset_m8(a1 + o_status, 0);
    if (!btst(m68k_rd8(a0 + o_status), 0)) {
        bclr_m8(a1 + o_status, 0);
        sub_m16(a1 + o_x_pos, 0x10);
        neg_m16(a1 + o_x_vel);
    }
    mv16(a1 + o_move_lock, 0x0F);
    mv16(a1 + o_inertia, m68k_rd16(a1 + o_x_vel));
    if (!btst(m68k_rd8(a1 + o_status), 2)) mv8(a1 + o_anim, 0);
    subtype_clear(o_y_vel);
    finish(1, 8, 3, true);
}

/* loc_18CC6: the down spring's bounce */
static void bounce_down(void)
{
    uint32_t a0 = A[0], a1 = A[1];
    mv16(a0 + o_anim, 0x100);
    sub_m16(a1 + o_y_pos, 8);
    mv16(a1 + o_y_vel, m68k_rd16(a0 + o_strength));
    neg_m16(a1 + o_y_vel);
    subtype_clear(o_x_vel);
    uint32_t d0 = M68K.d[0];
    /* the flip and layer come before the airborne bits here */
    if (btst(d0, 0)) {
        mv16(a1 + o_inertia, 1);
        mv8(a1 + o_flip_angle, 1);
        mv8(a1 + o_anim, 0);
        mv8(a1 + o_flip_turned, 0);
        mv8(a1 + o_flip_speed, 4);
        if (!btst(M68K.d[0], 1)) mv8(a1 + o_flip_turned, 1);
        if (btst(m68k_rd8(a1 + o_status), 0)) {
            neg_m8(a1 + o_flip_angle);
            neg_m16(a1 + o_inertia);
        }
    }
    and_b(D(0), 0x0C);
    cmp_b(M68K.d[0], 4);
    if (flag(M68K_SR_Z)) { mv8(a1 + o_layer, 0x0C); mv8(a1 + o_layer_plus, 0x0D); }
    cmp_b(M68K.d[0], 8);
    if (flag(M68K_SR_Z)) { mv8(a1 + o_layer, 0x0E); mv8(a1 + o_layer_plus, 0x0F); }
    airborne(a1);
    mv8(a1 + o_routine, 2);
    move_w(D(0), 0xCC);
    call_routine(S2_PlaySound);
}

/* loc_18DD8 / loc_18EE6: the diagonal springs' bounce (dy +6 up, -6 down) */
static void bounce_diagonal(bool down)
{
    uint32_t a0 = A[0], a1 = A[1];
    mv16(a0 + o_anim, 0x500);
    mv16(a1 + o_y_vel, m68k_rd16(a0 + o_strength));
    if (down) neg_m16(a1 + o_y_vel);
    mv16(a1 + o_x_vel, m68k_rd16(a0 + o_strength));
    if (down) sub_m16(a1 + o_y_pos, 6); else add_m16(a1 + o_y_pos, 6);
    add_m16(a1 + o_x_pos, 6);
    bset_m8(a1 + o_status, 0);
    if (!btst(m68k_rd8(a0 + o_status), 0)) {
        bclr_m8(a1 + o_status, 0);
        sub_m16(a1 + o_x_pos, 0x0C);
        neg_m16(a1 + o_x_vel);
    }
    airborne(a1);
    if (!down) mv8(a1 + o_anim, 0x10);
    mv8(a1 + o_routine, 2);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    finish(1, 8, 3, false);
}

/* loc_18DB4: the diagonally-up spring bounces a player on its high side */
static void diag_up_check(void)
{
    uint32_t a0 = A[0], a1 = A[1];
    if (!btst(m68k_rd8(a0 + o_status), 0)) {
        move_w(D(0), m68k_rd16(a0 + o_x_pos));
        sub_w(D(0), 4);
        cmp_w(M68K.d[0], m68k_rd16(a1 + o_x_pos));
        if (!bcs()) return;
    } else {
        move_w(D(0), m68k_rd16(a0 + o_x_pos));
        add_w(D(0), 4);
        cmp_w(M68K.d[0], m68k_rd16(a1 + o_x_pos));
        if (bcs()) return;
    }
    bounce_diagonal(false);
}

static void animate(void)
{
    A[1] = Ani_obj41;
    call_routine(S2_AnimateSprite);
}

/* Up / Down / diagonal: both players through the solid routine, then the bounce */
static void two_players(uint32_t solid, bool by_bits, void (*bounce)(void))
{
    uint32_t a0 = A[0];
    A[1] = MainCharacter;
    moveq(D(6), 3);
    saved s = save();
    call_routine(solid);
    if (by_bits) { if (btst(m68k_rd8(a0 + o_status), 3)) bounce(); }
    else { cmp_w(M68K.d[4], 0xFFFE); if (flag(M68K_SR_Z)) bounce(); }
    restore(s);
    A[1] = Sidekick;
    moveq(D(6), 4);
    call_routine(solid);
    if (by_bits) { if (btst(m68k_rd8(a0 + o_status), 4)) bounce(); }
    else { cmp_w(M68K.d[4], 0xFFFE); if (flag(M68K_SR_Z)) bounce(); }
    animate();
}

static void up(void)
{
    move_w(D(1), 0x1B);
    move_w(D(2), 8);
    move_w(D(3), 0x10);
    move_w(D(4), m68k_rd16(A[0] + o_x_pos));
    two_players(S2_SolidObject_Always_SingleCharacter, true, bounce_up);
}

static void down(void)
{
    move_w(D(1), 0x1B);
    move_w(D(2), 8);
    move_w(D(3), 0x10);
    move_w(D(4), m68k_rd16(A[0] + o_x_pos));
    two_players(S2_SolidObject_Always_SingleCharacter, false, bounce_down);
}

static void bounce_diag_down(void) { bounce_diagonal(true); }

static void diag_up(void)
{
    move_w(D(1), 0x1B);
    move_w(D(2), 0x10);
    move_w(D(4), m68k_rd16(A[0] + o_x_pos));
    A[2] = Obj41_SlopeData_DiagUp;
    two_players(S2_SlopedSolid_SingleCharacter, true, diag_up_check);
}

static void diag_down(void)
{
    move_w(D(1), 0x1B);
    move_w(D(2), 0x10);
    move_w(D(4), m68k_rd16(A[0] + o_x_pos));
    A[2] = Obj41_SlopeData_DiagDown;
    two_players(S2_SlopedSolid_SingleCharacter, false, bounce_diag_down);
}

/* the horizontal spring pushes a player touching its front (push bit 5 / 6) */
static void push_check(unsigned bit)
{
    uint32_t a0 = A[0];
    if (!btst(m68k_rd8(a0 + o_status), bit)) return;
    move_b(D(1), m68k_rd8(a0 + o_status));
    move_w(D(0), m68k_rd16(a0 + o_x_pos));
    sub_w(D(0), m68k_rd16(A[1] + o_x_pos));
    if (!bcs()) M68K.d[1] = set_b(M68K.d[1], (uint8_t)(lo_b(M68K.d[1]) ^ 1)), ccr_logic(lo_b(M68K.d[1]), 8);
    and_b(D(1), 1);
    if (flag(M68K_SR_Z)) bounce_horizontal();
}

/* in the spring's box, running into its front on the ground */
static bool in_front(void)
{
    uint32_t a0 = A[0], a1 = A[1];
    if (btst(m68k_rd8(a1 + o_status), 1)) return false;
    move_w(D(4), m68k_rd16(a1 + o_inertia));
    if (btst(m68k_rd8(a0 + o_status), 0)) neg_w(D(4));
    tst_w(M68K.d[4]);
    if (flag(M68K_SR_N)) return false;
    move_w(D(4), m68k_rd16(a1 + o_x_pos));
    cmp_w(M68K.d[4], M68K.d[0]); if (bcs()) return false;
    cmp_w(M68K.d[4], M68K.d[1]); if (!bcs()) return false;
    move_w(D(4), m68k_rd16(a1 + o_y_pos));
    cmp_w(M68K.d[4], M68K.d[2]); if (bcs()) return false;
    cmp_w(M68K.d[4], M68K.d[3]); if (!bcs()) return false;
    return true;
}

/* loc_18BC6 */
static void horizontal_ground(void)
{
    uint32_t a0 = A[0];
    ccr_cmp(m68k_rd8(a0 + o_anim), 3, 8);
    if (flag(M68K_SR_Z)) return;
    move_w(D(0), m68k_rd16(a0 + o_x_pos));
    move_w(D(1), M68K.d[0]);
    add_w(D(1), 0x28);
    if (btst(m68k_rd8(a0 + o_status), 0)) {
        move_w(D(1), M68K.d[0]);
        sub_w(D(0), 0x28);
    }
    move_w(D(2), m68k_rd16(a0 + o_y_pos));
    move_w(D(3), M68K.d[2]);
    sub_w(D(2), 0x18);
    add_w(D(3), 0x18);
    A[1] = MainCharacter;
    if (in_front()) {
        uint32_t d0 = M68K.d[0];
        bounce_horizontal();
        move_w(D(0), d0);
    }
    A[1] = Sidekick;
    if (in_front()) bounce_horizontal();
}

static void horizontal(void)
{
    move_w(D(1), 0x13);
    move_w(D(2), 0x0E);
    move_w(D(3), 0x0F);
    move_w(D(4), m68k_rd16(A[0] + o_x_pos));
    A[1] = MainCharacter;
    moveq(D(6), 3);
    saved s = save();
    call_routine(S2_SolidObject_Always_SingleCharacter);
    push_check(5);
    restore(s);
    A[1] = Sidekick;
    moveq(D(6), 4);
    call_routine(S2_SolidObject_Always_SingleCharacter);
    push_check(6);
    horizontal_ground();
    animate();
}

/* Obj41_Init */
static void init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv32(a0 + o_mappings, Obj41_MapUnc_1901C);
    mv16(a0 + o_art_tile, 0x045C);
    ori_m8(a0 + o_render_flags, 4);
    mv8(a0 + o_width_pixels, 0x10);
    mv8(a0 + o_priority, 4);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    lsr_w(D(0), 3);
    and_w(D(0), 0x0E);
    move_w(D(0), m68k_rd16(Obj41_Init_Subtypes + (uint32_t)(int16_t)lo_w(M68K.d[0])));
    uint32_t t = (Obj41_Init_Subtypes + (uint32_t)(int16_t)lo_w(M68K.d[0])) & 0xFFFFFFu;
    switch (t) {
    case 0x018954: break;
    case 0x0188E8:
        mv8(a0 + o_routine, 4);
        mv8(a0 + o_anim, 2);
        mv8(a0 + o_mapping_frame, 3);
        mv16(a0 + o_art_tile, 0x0470);
        mv8(a0 + o_width_pixels, 8);
        break;
    case 0x018908:
        mv8(a0 + o_routine, 6);
        mv8(a0 + o_mapping_frame, 6);
        bset_m8(a0 + o_status, 1);
        break;
    case 0x01891C:
        mv8(a0 + o_routine, 8);
        mv8(a0 + o_anim, 4);
        mv8(a0 + o_mapping_frame, 7);
        mv16(a0 + o_art_tile, 0x043C);
        break;
    case 0x018936:
        mv8(a0 + o_routine, 0x0A);
        mv8(a0 + o_anim, 4);
        mv8(a0 + o_mapping_frame, 0x0A);
        mv16(a0 + o_art_tile, 0x043C);
        bset_m8(a0 + o_status, 1);
        break;
    default: jump_routine(t); return;
    }
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    and_w(D(0), 2);
    mv16(a0 + o_strength, m68k_rd16(Obj41_Strengths + (uint32_t)(int16_t)lo_w(M68K.d[0])));
    if (btst(M68K.d[0], 1)) {
        bset_m8(a0 + o_art_tile, 5);
        mv32(a0 + o_mappings, Obj41_MapUnc_19032);
    }
    call_routine(Adjust2PArtPointer);
}

void abi_Obj41(void)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[0] + o_routine));
    move_w(D(1), m68k_rd16(Obj41_Index + (uint32_t)(int16_t)lo_w(M68K.d[0])));
    uint32_t t = (Obj41_Index + (uint32_t)(int16_t)lo_w(M68K.d[1])) & 0xFFFFFFu;
    switch (t) {
    case 0x0188A8: init(); break;
    case 0x018980: up(); break;
    case 0x018A70: horizontal(); break;
    case 0x018C80: down(); break;
    case 0x018D6A: diag_up(); break;
    case 0x018E9E: diag_down(); break;
    default: call_routine(t); break;
    }
    jump_routine(S2_MarkObjGone);
}
