/*
 * ssshadow.c - Sonic 2's object 63: the players' shadows in the special stage (s2disasm Obj63;
 * REV01): under the player around the tube, its frame and place by one of eight angles.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 340A4-341E4).
 */
#include "objops.h"

#define loc_33D02               0x033D02u
#define word_3417A              0x03417Au
#define byte_341E2              0x0341E2u
#define SS_Offset_X             W(0xF73E)
#define SS_Offset_Y             W(0xF740)

enum { o_player = 0x38, p_ss_z_pos = 0x34 };

/* loc_340CC: the player at a1 */
static void place(void)
{
    uint32_t a0 = A[0], a1 = A[1];
    cmp_m8(a1 + o_routine, 2);
    if (!f_eq()) {                                  /* in the air: at the tube's edge */
        call_routine(loc_33D02);
        a0 = A[0];
        a1 = A[1];
        move_b(D(0), m68k_rd8(a0 + o_angle));
        call_routine(S2_CalcSine);
        muls_w(D(1), (int16_t)m68k_rd16(a1 + p_ss_z_pos));
        muls_w(D(1), 0xCC);
        swap_l(D(1));
        add_w(D(1), m68k_rd16(SS_Offset_X));
        mv16(a0 + o_x_pos, lo_w(M68K.d[1]));
        muls_w(D(0), (int16_t)m68k_rd16(a1 + p_ss_z_pos));
        asr_l(D(0), 8);
        add_w(D(0), m68k_rd16(SS_Offset_Y));
        mv16(a0 + o_y_pos, lo_w(M68K.d[0]));
    } else {
        mv16(a0 + o_x_pos, m68k_rd16(a1 + o_x_pos));
        mv16(a0 + o_y_pos, m68k_rd16(a1 + o_y_pos));
        mv8(a0 + o_angle, m68k_rd8(a1 + o_angle));
    }
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_angle));
    sub_b(D(0), 0x10);
    lsr_b(D(0), 5);
    move_b(D(1), M68K.d[0]);
    lsl_w(D(0), 3);
    A[2] = word_3417A;
    A[2] += idx(M68K.d[0]);
    mv16(a0 + o_art_tile, next_word());
    move_w(D(0), next_word());
    add_m16(a0 + o_x_pos, lo_w(M68K.d[0]));
    move_w(D(0), next_word());
    add_m16(a0 + o_y_pos, lo_w(M68K.d[0]));
    mv8(a0 + o_mapping_frame, m68k_rd8(A[2]));
    A[2] += 1;
    move_b(D(0), m68k_rd8(a0 + o_render_flags));
    and_b(D(0), 0xFC);
    or_b(D(0), m68k_rd8(A[2]));
    A[2] += 1;
    mv8(a0 + o_render_flags, lo_b(M68K.d[0]));
    tst8(a0 + o_angle);
    if (!f_mi()) return;
    cmp_b(M68K.d[1], 3);
    if (!f_eq()) cmp_b(M68K.d[1], 7);
    if (f_eq()) addi_m8(a0 + o_mapping_frame, 3);
    move_w(D(1), m68k_rd16(SS_Offset_Y));
    sub_w(D(1), m68k_rd16(a0 + o_y_pos));
    add_w(D(1), M68K.d[1]);
    add_m16(a0 + o_y_pos, lo_w(M68K.d[1]));
}

void abi_Obj63(void)
{
    A[1] = m68k_rd32(A[0] + o_player);
    ccr_cmp(A[1], MainCharacter, 32);
    if (f_eq()) {
        A[1] = MainCharacter;
        place();
    } else {
        A[1] = Sidekick;
        place();
        cmp_m8(A[1] + o_anim, 1);                   /* loc_341BA: Tails' tails to one side */
        if (f_eq()) {
            move_b(D(1), m68k_rd8(A[1] + o_status));
            and_w(D(1), 3);
            cmp_b(M68K.d[1], 2);
            if (f_cs()) {
                move_b(D(0), m68k_rd8(byte_341E2 + idx(M68K.d[1])));
                ext_w(D(0));
                add_m16(A[0] + o_x_pos, lo_w(M68K.d[0]));
                sub_m16(A[0] + o_y_pos, 4);
            }
        }
    }
    jump_routine(S2_DisplaySprite);
}
