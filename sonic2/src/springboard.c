/*
 * springboard.c - Sonic 2's object 40: the springboards of Chemical Plant, Aquatic Ruin and
 * Mystic Cave (s2disasm Obj40; REV01). Init (the strength by the subtype), and for each player
 * the sloped solid; on its springy half it is pressed, then throws the player up, more the
 * further along it, with the twirl flip (bit 0) and the layer switch (bits 2-3).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 26370-265F4). The original keeps d1-d4 on the stack
 * between the players; C locals here.
 */
#include "objops.h"

#define Obj40_Index             0x026382u
#define Obj40_Strengths         0x026386u
#define byte_26550              0x026550u
#define Obj40_SlopeData_DiagUp  0x026598u
#define Obj40_SlopeData_Straight 0x0265C0u
#define Ani_obj40               0x0265E8u
#define Obj40_MapUnc_265F4      0x0265F4u

enum { o_strength = 0x30, p_flip_angle = 0x27, p_flips_remaining = 0x2C, p_flip_speed = 0x2D,
       p_top_solid_bit = 0x3E, p_lrb_solid_bit = 0x3F };

/* loc_2641E: the player at a1, standing on it */
static void press(void)
{
    uint32_t a0 = A[0], a1 = A[1];
    if (!btst(m68k_rd8(a0 + o_status), 0)) {
        move_w(D(0), m68k_rd16(a0 + o_x_pos));
        sub_w(D(0), 0x10);
        cmp_w(M68K.d[0], m68k_rd16(a1 + o_x_pos));
        if (!f_cs()) return;
    } else {
        move_w(D(0), m68k_rd16(a0 + o_x_pos));
        add_w(D(0), 0x10);
        cmp_w(M68K.d[0], m68k_rd16(a1 + o_x_pos));
        if (f_cs()) return;
    }
    cmp_m8(a0 + o_anim, 1);
    if (!f_eq()) {
        mv16(a0 + o_anim, 0x0100);
        return;
    }
    if (tst8(a0 + o_mapping_frame) != 0) return;
    move_w(D(0), m68k_rd16(a0 + o_x_pos));          /* loc_2645E: thrown */
    sub_w(D(0), 0x1C);
    sub_w(D(0), m68k_rd16(a1 + o_x_pos));
    neg_w(D(0));
    if (btst(m68k_rd8(a0 + o_status), 0)) {
        not_w(D(0));
        add_w(D(0), 0x27);
    }
    tst_w(M68K.d[0]);
    if (f_mi()) moveq(D(0), 0);
    A[3] = byte_26550;
    move_b(D(0), m68k_rd8(A[3] + idx(M68K.d[0])));
    mv16(a1 + o_y_vel, 0xFC00);
    subi_m8(a1 + o_y_vel, lo_b(M68K.d[0]));
    bset_m8(a1 + o_status, 0);
    if (!btst(m68k_rd8(a0 + o_status), 0)) {
        bclr_m8(a1 + o_status, 0);
        neg_b(D(0));
    }
    move_w(D(1), m68k_rd16(a1 + o_x_vel));
    if (f_mi()) neg_w(D(1));
    cmp_w(M68K.d[1], 0x400);
    if (!f_cs()) subi_m8(a1 + o_x_vel, lo_b(M68K.d[0]));
    bset_m8(a1 + o_status, 1);
    bclr_m8(a1 + o_status, 3);
    mv8(a1 + o_anim, 0x10);
    mv8(a1 + o_routine, 2);
    mv8(a1 + o_pinball_mode, 0);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    if (btst(M68K.d[0], 0)) {
        mv16(a1 + o_inertia, 1);
        mv8(a1 + p_flip_angle, 1);
        mv8(a1 + o_anim, 0);
        mv8(a1 + p_flips_remaining, 1);
        mv8(a1 + p_flip_speed, 8);
        if (!btst(M68K.d[0], 1)) mv8(a1 + p_flips_remaining, 3);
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
    call_routine(S2_SlopedSolid_SingleCharacter);
    if (btst(m68k_rd8(A[0] + o_status), bit)) press();
}

static void board(void)
{
    animate(Ani_obj40);
    move_w(D(1), 0x27);
    move_w(D(2), 8);
    move_w(D(4), m68k_rd16(A[0] + o_x_pos));
    A[2] = Obj40_SlopeData_DiagUp;
    if (tst8(A[0] + o_mapping_frame) != 0) A[2] = Obj40_SlopeData_Straight;
    uint32_t d1 = M68K.d[1], d2 = M68K.d[2], d3 = M68K.d[3], d4 = M68K.d[4];
    solid(MainCharacter, 3);
    M68K.d[1] = d1;
    M68K.d[2] = d2;
    M68K.d[3] = d3;
    M68K.d[4] = d4;
    solid(Sidekick, 4);
}

static void init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv32(a0 + o_mappings, Obj40_MapUnc_265F4);
    mv16(a0 + o_art_tile, 0x0440);
    call_routine(Adjust2PArtPointer);
    a0 = A[0];
    ori_m8(a0 + o_render_flags, 4);
    mv8(a0 + o_width_pixels, 0x1C);
    mv8(a0 + o_priority, 4);
    bset_m8(a0 + o_status, 7);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    and_w(D(0), 2);
    mv16(a0 + o_strength, m68k_rd16(Obj40_Strengths + idx(M68K.d[0])));
    board();
}

void abi_Obj40(void)
{
    uint32_t t = indexed(Obj40_Index, A[0] + o_routine);
    switch (t) {
    case 0x02638C: init(); break;
    case 0x0263C8: board(); break;
    default: call_routine(t); break;
    }
    jump_routine(S2_MarkObjGone);
}
