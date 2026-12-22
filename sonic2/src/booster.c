/*
 * booster.c - Sonic 2's object 1B: Chemical Plant's speed booster (s2disasm Obj1B; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 222AC-223E2).
 */
#include "objops.h"

#define Obj1B_Index             0x0222BAu
#define Obj1B_BoosterSpeeds     0x0222BEu
#define Obj1B_MapUnc_223E2      0x0223E2u

enum { o_speed = 0x30, p_move_lock = 0x2E };

/* Obj1B_GiveBoost: the player at a1 */
static void boost(void)
{
    uint32_t a0 = A[0], a1 = A[1];
    move_w(D(0), m68k_rd16(a1 + o_x_vel));
    if (btst(m68k_rd8(a0 + o_status), 0)) neg_w(D(0));
    cmp_w(M68K.d[0], 0x1000);
    if (f_lt()) {
        mv16(a1 + o_x_vel, m68k_rd16(a0 + o_speed));
        bclr_m8(a1 + o_status, 0);
        if (btst(m68k_rd8(a0 + o_status), 0)) {
            bset_m8(a1 + o_status, 0);
            neg_m16(a1 + o_x_vel);
        }
        mv16(a1 + p_move_lock, 0x0F);
        mv16(a1 + o_inertia, m68k_rd16(a1 + o_x_vel));
        bclr_m8(a0 + o_status, 5);
        bclr_m8(a0 + o_status, 6);
        bclr_m8(a1 + o_status, 5);
    }
    move_w(D(0), 0xCC);
    call_routine(S2_PlaySound);
}

/* The player at p on the ground within the box of d0-d3 */
static bool over(uint32_t p)
{
    A[1] = p;
    if (btst(m68k_rd8(p + o_status), 1)) return false;
    move_w(D(4), m68k_rd16(p + o_x_pos));
    cmp_w(M68K.d[4], M68K.d[0]);
    if (f_cs()) return false;
    cmp_w(M68K.d[4], M68K.d[1]);
    if (!f_cs()) return false;
    move_w(D(4), m68k_rd16(p + o_y_pos));
    cmp_w(M68K.d[4], M68K.d[2]);
    if (f_cs()) return false;
    cmp_w(M68K.d[4], M68K.d[3]);
    return f_cs();
}

void abi_Obj1B(void)
{
    uint32_t t = indexed(Obj1B_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x0222C2:
        addi_m8(a0 + o_routine, 2);
        mv32(a0 + o_mappings, Obj1B_MapUnc_223E2);
        mv16(a0 + o_art_tile, 0xE39C);
        call_routine(Adjust2PArtPointer);
        ori_m8(a0 + o_render_flags, 4);
        mv8(a0 + o_width_pixels, 0x20);
        mv8(a0 + o_priority, 1);
        move_b(D(0), m68k_rd8(a0 + o_subtype));
        and_w(D(0), 2);
        mv16(a0 + o_speed, m68k_rd16(Obj1B_BoosterSpeeds + idx(M68K.d[0])));
        /* fall through */
    case 0x0222F8: {
        move_b(D(0), m68k_rd8(Level_frame_counter + 1));
        and_b(D(0), 2);
        mv8(a0 + o_mapping_frame, lo_b(M68K.d[0]));
        move_w(D(0), m68k_rd16(a0 + o_x_pos));
        move_w(D(1), M68K.d[0]);
        sub_w(D(0), 0x10);
        add_w(D(1), 0x10);
        move_w(D(2), m68k_rd16(a0 + o_y_pos));
        move_w(D(3), M68K.d[2]);
        sub_w(D(2), 0x10);
        add_w(D(3), 0x10);
        if (over(MainCharacter)) {
            uint16_t left = lo_w(M68K.d[0]);
            boost();
            move_w(D(0), left);
        }
        if (over(Sidekick)) boost();
        jump_routine(S2_MarkObjGone);
        break;
    }
    default: jump_routine(t); break;
    }
}
