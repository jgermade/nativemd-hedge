/*
 * pipespring.c - Sonic 2's object 7B: the spring in Chemical Plant's pipe exits (s2disasm
 * Obj7B; REV01). Init (the strength by the subtype); solid while closed, throwing the player
 * standing on it up (with the twirl flip, bit 0, and the layer switch, bits 2-3); opening for
 * a player inside the $30 pixels below it.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 29590-29768). The original keeps d1-d4 on the stack
 * between the players; C locals here.
 */
#include "objops.h"

#define Obj7B_Index             0x0295C0u
#define Obj7B_Strengths         0x0295C4u
#define Ani_obj7B               0x029768u
#define Obj7B_MapUnc_29780      0x029780u
#define Tails_CPU_routine       W(0xF708)

enum { o_prev_anim = 0x1D, o_strength = 0x30, p_flip_angle = 0x27, p_flips_remaining = 0x2C,
       p_flip_speed = 0x2D, p_top_solid_bit = 0x3E, p_lrb_solid_bit = 0x3F };

/* loc_296C2: the player at a1 */
static void launch(void)
{
    uint32_t a0 = A[0], a1 = A[1];
    mv16(a0 + o_anim, 0x0100);
    add_m16(a1 + o_y_pos, 4);
    mv16(a1 + o_y_vel, m68k_rd16(a0 + o_strength));
    bset_m8(a1 + o_status, 1);
    bclr_m8(a1 + o_status, 3);
    mv8(a1 + o_anim, 0x10);
    mv8(a1 + o_routine, 2);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    if (f_mi()) mv16(a1 + o_x_vel, 0);
    if (btst(M68K.d[0], 0)) {
        mv16(a1 + o_inertia, 1);
        mv8(a1 + p_flip_angle, 1);
        mv8(a1 + o_anim, 0);
        mv8(a1 + p_flips_remaining, 0);
        mv8(a1 + p_flip_speed, 4);
        if (!btst(M68K.d[0], 1)) mv8(a1 + p_flips_remaining, 1);
        if (btst(m68k_rd8(a1 + o_status), 0)) {
            neg_m8(a1 + p_flip_angle);
            neg_m16(a1 + o_inertia);
        }
    }
    and_b(D(0), 0x0C);
    cmp_b(M68K.d[0], 4);
    if (f_eq()) {
        mv8(a1 + p_top_solid_bit, 0x0C);
        mv8(a1 + p_lrb_solid_bit, 0x0D);
    }
    cmp_b(M68K.d[0], 8);
    if (f_eq()) {
        mv8(a1 + p_top_solid_bit, 0x0E);
        mv8(a1 + p_lrb_solid_bit, 0x0F);
    }
    move_w(D(0), 0xCC);
    jump_routine(S2_PlaySound);
}

static void solid(uint32_t p, unsigned bit)
{
    A[1] = p;
    moveq(D(6), (int8_t)bit);
    call_routine(S2_SolidObject_Always_SingleCharacter);
    if (btst(m68k_rd8(A[0] + o_status), bit)) launch();
}

/* The player at p inside d4-d5, d2-d3 */
static bool inside(uint32_t p)
{
    move_w(D(0), m68k_rd16(p + o_x_pos));
    cmp_w(M68K.d[0], M68K.d[4]);
    if (f_cs()) return false;
    cmp_w(M68K.d[0], M68K.d[5]);
    if (!f_cs()) return false;
    move_w(D(0), m68k_rd16(p + o_y_pos));
    cmp_w(M68K.d[0], M68K.d[2]);
    if (f_cs()) return false;
    cmp_w(M68K.d[0], M68K.d[3]);
    return f_cs();
}

static void open_with(uint8_t anim)
{
    cmp_m8(A[0] + o_prev_anim, anim);
    if (!f_eq()) mv8(A[0] + o_anim, anim);
}

static void lid(void)
{
    cmp_m8(A[0] + o_mapping_frame, 1);
    if (!f_eq()) {
        move_w(D(1), 0x1B);
        move_w(D(2), 8);
        move_w(D(3), 0x10);
        move_w(D(4), m68k_rd16(A[0] + o_x_pos));
        uint32_t d1 = M68K.d[1], d2 = M68K.d[2], d3 = M68K.d[3], d4 = M68K.d[4];
        A[1] = MainCharacter;
        solid(MainCharacter, 3);
        M68K.d[1] = d1;
        M68K.d[2] = d2;
        M68K.d[3] = d3;
        M68K.d[4] = d4;
        solid(Sidekick, 4);
    }
    move_w(D(4), m68k_rd16(A[0] + o_x_pos));
    move_w(D(5), M68K.d[4]);
    sub_w(D(4), 0x10);
    add_w(D(5), 0x10);
    move_w(D(2), m68k_rd16(A[0] + o_y_pos));
    move_w(D(3), M68K.d[2]);
    add_w(D(3), 0x30);
    if (inside(MainCharacter)) open_with(2);
    if (inside(Sidekick)) {
        cmp_m16(Tails_CPU_routine, 4);
        if (!f_eq()) open_with(3);
    }
    animate(Ani_obj7B);
}

static void init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv32(a0 + o_mappings, Obj7B_MapUnc_29780);
    mv16(a0 + o_art_tile, 0x03E0);
    ori_m8(a0 + o_render_flags, 4);
    mv8(a0 + o_width_pixels, 0x10);
    mv8(a0 + o_priority, 1);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    and_w(D(0), 2);
    mv16(a0 + o_strength, m68k_rd16(Obj7B_Strengths + idx(M68K.d[0])));
    call_routine(Adjust2PArtPointer);
    lid();
}

void abi_Obj7B(void)
{
    uint32_t t = indexed(Obj7B_Index, A[0] + o_routine);
    switch (t) {
    case 0x0295C8: init(); break;
    case 0x0295FE: lid(); break;
    default: call_routine(t); break;
    }
    if (tst16(Two_player_mode) != 0) jump_routine(S2_DisplaySprite);
    else display_in_range(A[0] + o_x_pos);
}
