/*
 * teleporter.c - Sonic 2's object 67: Metropolis' teleporter tubes (s2disasm Obj67; REV01).
 * Each player has a state of ten bytes in the object: outside; lifted inside it for $40
 * frames; and on its path (picked by the subtype, backward if negative) at $1000 toward each
 * point.
 *
 * Every register and flag as the original leaves them; the paths are read from the ROM. Every
 * address and immediate checked against the ROM's bytes (nmd-disasm 2715C-27594).
 */
#include "objops.h"

#define Obj67_Index             0x027184u
#define off_271CA               0x0271CAu
#define off_273F2               0x0273F2u
#define Ani_obj67               0x02752Eu
#define Obj67_MapUnc_27548      0x027548u

enum { o_player1 = 0x2C, o_player2 = 0x36,
       t_state = 0, t_lift = 1, t_time = 2, t_left = 4, t_next = 6 };   /* a4 */

/* loc_271D0: outside */
static void enter(void)
{
    if (tst16(Debug_placement_mode) != 0) return;
    uint32_t a0 = A[0], a1 = A[1];
    move_w(D(0), m68k_rd16(a1 + o_x_pos));
    sub_w(D(0), m68k_rd16(a0 + o_x_pos));
    add_w(D(0), 3);
    if (btst(m68k_rd8(a0 + o_status), 0)) add_w(D(0), 0x0A);
    cmp_w(M68K.d[0], 0x10);
    if (!f_cs()) return;
    move_w(D(1), m68k_rd16(a1 + o_y_pos));
    sub_w(D(1), m68k_rd16(a0 + o_y_pos));
    add_w(D(1), 0x20);
    cmp_w(M68K.d[1], 0x40);
    if (!f_cs()) return;
    if (tst8(a1 + o_obj_control) != 0) return;
    addi_m8(A[4] + t_state, 2);
    mv8(a1 + o_obj_control, 0x81);
    mv8(a1 + o_anim, 2);
    mv16(a1 + o_inertia, 0x800);
    mv16(a1 + o_x_vel, 0);
    mv16(a1 + o_y_vel, 0);
    bclr_m8(a0 + o_status, 5);
    bclr_m8(a1 + o_status, 5);
    bset_m8(a1 + o_status, 1);
    mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
    mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
    clr8(A[4] + t_lift);
    move_w(D(0), 0xBE);
    call_routine(S2_PlaySound);
    mv16(A[0] + o_anim, 0x0100);
}

/* loc_27310: onto the path */
static void path(void)
{
    uint32_t a1 = A[1];
    move_b(D(0), m68k_rd8(A[0] + o_subtype));
    bool back = f_mi();
    if (back) neg_b(D(0));
    and_w(D(0), 0x0F);
    add_w(D(0), M68K.d[0]);
    A[2] = off_273F2;
    A[2] += sext_w(m68k_rd16(A[2] + idx(M68K.d[0])));
    if (back) {
        move_w(D(0), next_word());
        sub_w(D(0), 4);
        mv16(A[4] + t_left, lo_w(M68K.d[0]));
        A[2] += idx(M68K.d[0]);
    } else {
        mv16(A[4] + t_left, next_word());
        sub_m16(A[4] + t_left, 4);
    }
    move_w(D(4), next_word());
    mv16(a1 + o_x_pos, lo_w(M68K.d[4]));
    move_w(D(5), next_word());
    mv16(a1 + o_y_pos, lo_w(M68K.d[5]));
    if (back) A[2] -= 8;
    mv32(A[4] + t_next, A[2]);
    move_w(D(4), next_word());
    move_w(D(5), next_word());
    move_w(D(2), 0x1000);
    aim_at_point();
}

/* loc_27260: lifted */
static void lift(void)
{
    move_b(D(0), m68k_rd8(A[4] + t_lift));
    addi_m8(A[4] + t_lift, 2);
    call_routine(S2_CalcSine);
    asr_w(D(0), 5);
    move_w(D(2), m68k_rd16(A[0] + o_y_pos));
    sub_w(D(2), M68K.d[0]);
    mv16(A[1] + o_y_pos, lo_w(M68K.d[2]));
    cmp_m8(A[4] + t_lift, 0x80);
    if (!f_eq()) return;
    path();
    addi_m8(A[4] + t_state, 2);
    move_w(D(0), 0xBC);
    call_routine(S2_PlaySound);
}

/* loc_27294: on the path */
static void move(void)
{
    uint32_t a1 = A[1];
    subi_m8(A[4] + t_time, 1);
    if (!f_mi()) {
        move_by_speed(a1 + o_x_pos, a1 + o_y_pos, a1 + o_x_vel);
        return;
    }
    A[2] = m68k_rd32(A[4] + t_next);
    move_w(D(4), next_word());
    mv16(a1 + o_x_pos, lo_w(M68K.d[4]));
    move_w(D(5), next_word());
    mv16(a1 + o_y_pos, lo_w(M68K.d[5]));
    tst8(A[0] + o_subtype);
    if (f_mi()) A[2] -= 8;
    mv32(A[4] + t_next, A[2]);
    sub_m16(A[4] + t_left, 4);
    if (!f_eq()) {
        move_w(D(4), next_word());
        move_w(D(5), next_word());
        move_w(D(2), 0x1000);
        aim_at_point();
        return;
    }
    uint16_t y = m68k_rd16(a1 + o_y_pos) & 0x7FF;
    mv16(a1 + o_y_pos, y);
    clr8(A[4]);
    clr8(a1 + o_obj_control);
    if (btst(m68k_rd8(A[0] + o_subtype), 4)) return;
    mv16(a1 + o_x_vel, 0);
    mv16(a1 + o_y_vel, 0);
}

static void player(uint32_t p, uint32_t state)
{
    A[1] = p;
    A[4] = state;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[4]));
    move_w(D(0), m68k_rd16(off_271CA + idx(M68K.d[0])));
    uint32_t t = (off_271CA + idx(M68K.d[0])) & 0xFFFFFFu;
    switch (t) {
    case 0x0271D0: enter(); break;
    case 0x027260: lift(); break;
    case 0x027294: move(); break;
    default: call_routine(t); break;
    }
}

void abi_Obj67(void)
{
    uint32_t t = indexed(Obj67_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x027188:
        addi_m8(a0 + o_routine, 2);
        mv32(a0 + o_mappings, Obj67_MapUnc_27548);
        mv16(a0 + o_art_tile, 0x656B);
        ori_m8(a0 + o_render_flags, 4);
        mv8(a0 + o_width_pixels, 0x10);
        mv8(a0 + o_priority, 5);
        /* fall through */
    case 0x0271AC:
        player(MainCharacter, a0 + o_player1);
        player(Sidekick, a0 + o_player2);
        break;
    default: call_routine(t); break;
    }
    move_b(D(0), m68k_rd8(A[0] + o_player1));
    add_b(D(0), m68k_rd8(A[0] + o_player2));
    if (f_eq()) {
        jump_routine(S2_MarkObjGone3);
        return;
    }
    animate(Ani_obj67);
    jump_routine(S2_DisplaySprite);
}
