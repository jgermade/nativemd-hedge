/*
 * spintube.c - Sonic 2's object 1E: Chemical Plant's spin tubes (s2disasm Obj1E; REV01). Each
 * player has a state of ten bytes in the object: outside; on an entry path (offsets from the
 * tube, by its width and the height the player enters at); on a main path (absolute
 * positions, forward or backward, picked by the subtype and the way out of the entry); and
 * waiting to leave the box. On a path the player moves at $800 toward the next point.
 *
 * Every register and flag as the original leaves them; the paths are read from the ROM. Every
 * address and immediate checked against the ROM's bytes (nmd-disasm 2259C-22FF0).
 */
#include "objops.h"

#define Obj1E_Index             0x0225B8u
#define word_225BC              0x0225BCu
#define off_225F4               0x0225F4u
#define byte_2266E              0x02266Eu
#define byte_227BE              0x0227BEu
#define off_22980               0x022980u
#define off_22E88               0x022E88u
#define Timer_second            W(0xFE24)

enum { o_width = 0x2A, o_player1 = 0x2C, o_player2 = 0x36,
       t_state = 0, t_path = 1, t_time = 2, t_left = 4, t_next = 6 };   /* a4 */

static bool f_ge(void) { return !f_lt(); }

/* loc_22902: the player's speeds to d4, d5 at d2 along the longer way, and the frames. MTZ's
 * tubes (loc_27374) have the same code. */
void aim_at_point(void)
{
    uint32_t a1 = A[1];
    moveq(D(0), 0);
    move_w(D(3), M68K.d[2]);
    move_w(D(0), M68K.d[4]);
    sub_w(D(0), m68k_rd16(a1 + o_x_pos));
    if (!f_ge()) { neg_w(D(0)); neg_w(D(2)); }
    moveq(D(1), 0);
    move_w(D(1), M68K.d[5]);
    sub_w(D(1), m68k_rd16(a1 + o_y_pos));
    if (!f_ge()) { neg_w(D(1)); neg_w(D(3)); }
    cmp_w(M68K.d[1], M68K.d[0]);
    if (!f_cs()) {
        moveq(D(1), 0);
        move_w(D(1), M68K.d[5]);
        sub_w(D(1), m68k_rd16(a1 + o_y_pos));
        swap_l(D(1));
        divs_w(D(1), lo_w(M68K.d[3]));
        moveq(D(0), 0);
        move_w(D(0), M68K.d[4]);
        sub_w(D(0), m68k_rd16(a1 + o_x_pos));
        if (!f_eq()) {
            swap_l(D(0));
            divs_w(D(0), lo_w(M68K.d[1]));
        }
        mv16(a1 + o_x_vel, lo_w(M68K.d[0]));
        mv16(a1 + o_y_vel, lo_w(M68K.d[3]));
        tst_w(M68K.d[1]);
        if (f_mi()) neg_w(D(1));
        mv16(A[4] + t_time, lo_w(M68K.d[1]));
        return;
    }
    moveq(D(0), 0);                                 /* loc_22952 */
    move_w(D(0), M68K.d[4]);
    sub_w(D(0), m68k_rd16(a1 + o_x_pos));
    swap_l(D(0));
    divs_w(D(0), lo_w(M68K.d[2]));
    moveq(D(1), 0);
    move_w(D(1), M68K.d[5]);
    sub_w(D(1), m68k_rd16(a1 + o_y_pos));
    if (!f_eq()) {
        swap_l(D(1));
        divs_w(D(1), lo_w(M68K.d[0]));
    }
    mv16(a1 + o_y_vel, lo_w(M68K.d[1]));
    mv16(a1 + o_x_vel, lo_w(M68K.d[2]));
    tst_w(M68K.d[0]);
    if (f_mi()) neg_w(D(0));
    mv16(A[4] + t_time, lo_w(M68K.d[0]));
}

/* In the box: d2 = its width; d0, d1 the player's offsets in it */
static bool in_box(void)
{
    move_w(D(2), m68k_rd16(A[0] + o_width));
    move_w(D(0), m68k_rd16(A[1] + o_x_pos));
    sub_w(D(0), m68k_rd16(A[0] + o_x_pos));
    cmp_w(M68K.d[0], M68K.d[2]);
    if (!f_cs()) return false;
    move_w(D(1), m68k_rd16(A[1] + o_y_pos));
    sub_w(D(1), m68k_rd16(A[0] + o_y_pos));
    cmp_w(M68K.d[1], 0x80);
    return f_cs();
}

/* A point offset from the tube, in d4, d5 */
static void relative_point(void)
{
    move_w(D(4), next_word());
    add_w(D(4), m68k_rd16(A[0] + o_x_pos));
    move_w(D(5), next_word());
    add_w(D(5), m68k_rd16(A[0] + o_y_pos));
}

/* loc_225FC: outside */
static void enter(void)
{
    if (tst16(Debug_placement_mode) != 0) return;
    if (!in_box()) return;
    uint32_t a1 = A[1];
    cmp_m8(a1 + o_anim, 0x20);
    if (f_eq()) return;
    moveq(D(3), 0);
    cmp_w(M68K.d[2], 0xA0);
    if (!f_eq()) {
        moveq(D(3), 8);
        cmp_w(M68K.d[2], 0x120);
        if (!f_eq()) {
            moveq(D(3), 4);
            neg_w(D(0));
            add_w(D(0), 0x100);
        }
    }
    cmp_w(M68K.d[0], 0x80);
    if (!f_cs()) {
        moveq(D(2), 0);
        move_b(D(0), m68k_rd8(A[0] + o_subtype));
        lsr_w(D(0), 2);
        and_w(D(0), 0x0F);
        move_b(D(2), m68k_rd8(byte_2266E + idx(M68K.d[0])));
        cmp_b(M68K.d[2], 2);
        if (f_eq()) {                               /* by the clock */
            move_b(D(2), m68k_rd8(Timer_second));
            and_b(D(2), 1);
        }
    } else {
        moveq(D(2), 2);
        cmp_w(M68K.d[1], 0x40);
        if (f_cs()) moveq(D(2), 3);
    }
    mv8(A[4] + t_path, lo_b(M68K.d[2]));
    add_w(D(2), M68K.d[3]);
    add_w(D(2), M68K.d[2]);
    and_w(D(2), 0x1E);
    A[2] = off_22980;
    A[2] += sext_w(m68k_rd16(A[2] + idx(M68K.d[2])));
    mv16(A[4] + t_left, next_word());
    sub_m16(A[4] + t_left, 4);
    move_w(D(4), next_word());
    add_w(D(4), m68k_rd16(A[0] + o_x_pos));
    mv16(a1 + o_x_pos, lo_w(M68K.d[4]));
    move_w(D(5), next_word());
    add_w(D(5), m68k_rd16(A[0] + o_y_pos));
    mv16(a1 + o_y_pos, lo_w(M68K.d[5]));
    mv32(A[4] + t_next, A[2]);
    relative_point();
    addi_m8(A[4] + t_state, 2);
    mv8(a1 + o_obj_control, 0x81);
    mv8(a1 + o_anim, 2);
    mv16(a1 + o_inertia, 0x800);
    mv16(a1 + o_x_vel, 0);
    mv16(a1 + o_y_vel, 0);
    bclr_m8(A[0] + o_status, 5);
    bclr_m8(a1 + o_status, 5);
    bset_m8(a1 + o_status, 1);
    mv8(a1 + o_jumping, 0);
    bclr_m8(a1 + o_art_tile, 7);
    move_w(D(2), 0x800);
    aim_at_point();
    move_w(D(0), 0xBE);
    call_routine(S2_PlaySound);
}

/* The next point's pointer: back two points on a backward path */
static void advance(void)
{
    tst8(A[4] + t_path);
    if (f_mi()) A[2] -= 8;
    mv32(A[4] + t_next, A[2]);
    sub_m16(A[4] + t_left, 4);
}

/* loc_22892: onto the main path d0 (backward if negative) */
static void main_path(void)
{
    uint32_t a1 = A[1];
    if (f_mi()) {
        neg_b(D(0));
        mv8(A[4] + t_path, 0xFC);
        add_w(D(0), M68K.d[0]);
        A[2] = off_22E88;
        A[2] += sext_w(m68k_rd16(A[2] + idx(M68K.d[0])));
        move_w(D(0), next_word());
        sub_w(D(0), 4);
        mv16(A[4] + t_left, lo_w(M68K.d[0]));
        A[2] += idx(M68K.d[0]);
        move_w(D(4), next_word());
        mv16(a1 + o_x_pos, lo_w(M68K.d[4]));
        move_w(D(5), next_word());
        mv16(a1 + o_y_pos, lo_w(M68K.d[5]));
        A[2] -= 8;
    } else {
        add_w(D(0), M68K.d[0]);
        A[2] = off_22E88;
        A[2] += sext_w(m68k_rd16(A[2] + idx(M68K.d[0])));
        mv16(A[4] + t_left, next_word());
        sub_m16(A[4] + t_left, 4);
        move_w(D(4), next_word());
        mv16(a1 + o_x_pos, lo_w(M68K.d[4]));
        move_w(D(5), next_word());
        mv16(a1 + o_y_pos, lo_w(M68K.d[5]));
    }
    mv32(A[4] + t_next, A[2]);
    move_w(D(4), next_word());
    move_w(D(5), next_word());
    move_w(D(2), 0x800);
    aim_at_point();
    move_w(D(0), 0xBE);
    call_routine(S2_PlaySound);
    addi_m8(A[4] + t_state, 2);
}

/* loc_2271A: on the entry path */
static void entry_path(void)
{
    uint32_t a1 = A[1];
    subi_m8(A[4] + t_time, 1);
    if (!f_mi()) {
        move_by_speed(a1 + o_x_pos, a1 + o_y_pos, a1 + o_x_vel);
        return;
    }
    A[2] = m68k_rd32(A[4] + t_next);
    move_w(D(4), next_word());
    add_w(D(4), m68k_rd16(A[0] + o_x_pos));
    mv16(a1 + o_x_pos, lo_w(M68K.d[4]));
    move_w(D(5), next_word());
    add_w(D(5), m68k_rd16(A[0] + o_y_pos));
    mv16(a1 + o_y_pos, lo_w(M68K.d[5]));
    advance();
    if (!f_eq()) {
        relative_point();
        move_w(D(2), 0x800);
        aim_at_point();
        return;
    }
    cmp_m8(A[4] + t_path, 4);                       /* loc_22784 */
    if (f_cs()) {
        move_b(D(0), m68k_rd8(A[0] + o_subtype));
        and_w(D(0), 0xFC);
        add_b(D(0), m68k_rd8(A[4] + t_path));
        mv8(A[4] + t_path, 4);
        move_b(D(0), m68k_rd8(byte_227BE + idx(M68K.d[0])));
        if (!f_eq()) {
            main_path();
            return;
        }
    }
    uint16_t y = m68k_rd16(a1 + o_y_pos) & 0x7FF;
    mv16(a1 + o_y_pos, y);
    mv8(A[4] + t_state, 6);
    clr8(a1 + o_obj_control);
    move_w(D(0), 0xBC);
    jump_routine(S2_PlaySound);
}

/* loc_227FE: on the main path */
static void main_path_move(void)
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
    advance();
    if (!f_eq()) {
        move_w(D(4), next_word());
        move_w(D(5), next_word());
        move_w(D(2), 0x800);
        aim_at_point();
        return;
    }
    uint16_t y = m68k_rd16(a1 + o_y_pos) & 0x7FF;   /* loc_22858 */
    mv16(a1 + o_y_pos, y);
    clr8(A[4] + t_state);
    move_w(D(0), 0xBC);
    jump_routine(S2_PlaySound);
}

/* The player at p, its state at a4 */
static void player(uint32_t p, uint32_t state)
{
    A[1] = p;
    A[4] = state;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[4]));
    move_w(D(0), m68k_rd16(off_225F4 + idx(M68K.d[0])));
    uint32_t t = (off_225F4 + idx(M68K.d[0])) & 0xFFFFFFu;
    switch (t) {
    case 0x0225FC: enter(); break;
    case 0x02271A: entry_path(); break;
    case 0x0227FE: main_path_move(); break;
    case 0x02286A: if (!in_box()) clr8(A[4]); break;
    default: call_routine(t); break;
    }
}

static void tube(void)
{
    player(MainCharacter, A[0] + o_player1);
    player(Sidekick, A[0] + o_player2);
}

void abi_Obj1E(void)
{
    uint32_t t = indexed(Obj1E_Index, A[0] + o_routine);
    switch (t) {
    case 0x0225C2:
        addi_m8(A[0] + o_routine, 2);
        move_b(D(0), m68k_rd8(A[0] + o_subtype));
        add_w(D(0), M68K.d[0]);
        and_w(D(0), 6);
        mv16(A[0] + o_width, m68k_rd16(word_225BC + idx(M68K.d[0])));
        tube();
        break;
    case 0x0225D6: tube(); break;
    default: call_routine(t); break;
    }
    move_b(D(0), m68k_rd8(A[0] + o_player1));
    add_b(D(0), m68k_rd8(A[0] + o_player2));
    if (f_eq()) jump_routine(S2_MarkObjGone3);
}
