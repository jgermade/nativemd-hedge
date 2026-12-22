/*
 * stairs.c - Sonic 2's object 78: Chemical Plant's four blocks that become stairs, down when
 * stood on, up when hit from below (s2disasm Obj78; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 291CC-29388).
 */
#include "objops.h"

#define Obj78_Index             0x0291E2u
#define Obj78_Types             0x0292B8u
#define Obj6B_MapUnc_2800E      0x02800Eu

enum { o_x_home = 0x30, o_y_home = 0x32, o_wait = 0x2C, o_touched = 0x2E, o_step = 0x2F, o_steps = 0x34,
       o_first = 0x3C };

static void init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    moveq(D(3), 0x34);
    moveq(D(4), 2);
    if (btst(m68k_rd8(a0 + o_status), 0)) {
        moveq(D(3), 0x3A);
        moveq(D(4), -2);
    }
    move_w(D(2), m68k_rd16(a0 + o_x_pos));
    A[1] = a0;
    moveq(D(1), 3);
    for (;;) {
        uint32_t a1 = A[1];
        mv8(a1 + o_id, m68k_rd8(a0 + o_id));
        mv32(a1 + o_mappings, Obj6B_MapUnc_2800E);
        mv16(a1 + o_art_tile, 0x6418);
        call_routine(Adjust2PArtPointer2);
        mv8(a1 + o_render_flags, 4);
        mv8(a1 + o_priority, 3);
        mv8(a1 + o_width_pixels, 0x10);
        mv8(a1 + o_subtype, m68k_rd8(a0 + o_subtype));
        mv16(a1 + o_x_pos, lo_w(M68K.d[2]));
        mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
        mv16(a1 + o_x_home, m68k_rd16(a0 + o_x_pos));
        mv16(a1 + o_y_home, m68k_rd16(a1 + o_y_pos));
        add_w(D(2), 0x20);
        mv8(a1 + o_step, lo_b(M68K.d[3]));
        mv32(a1 + o_first, a0);
        add_b(D(3), M68K.d[4]);
        if (!dbra(D(1))) break;
        call_routine(S2_AllocateObjectAfterCurrent);
        if (!f_eq()) break;
        mv8(A[1] + o_routine, 4);
    }
}

/* Touched as `mask` says, then waiting `time`; true while it waits */
static bool touched(uint8_t mask, uint16_t time)
{
    uint32_t a0 = A[0];
    if (tst16(a0 + o_wait) != 0) return true;
    move_b(D(0), m68k_rd8(a0 + o_touched));
    and_b(D(0), mask);
    if (!f_eq()) mv16(a0 + o_wait, time);
    return false;
}

/* The next type at the wait's end */
static bool wait_over(void)
{
    uint32_t a0 = A[0];
    sub_m16(a0 + o_wait, 1);
    if (!f_eq()) return false;
    addi_m8(a0 + o_subtype, 1);
    return true;
}

static void push_word(uint32_t d)
{
    mv16(A[1], lo_w(d));
    A[1] += 2;
}

/* The steps' heights: the first's to 80 or -80, the others three, two and one quarters of it */
static void move_steps(bool up)
{
    A[1] = A[0] + o_steps;
    cmp_m16(A[1], up ? 0xFF80 : 0x80);
    if (f_eq()) return;
    if (up) sub_m16(A[1], 1);
    else add_m16(A[1], 1);
    moveq(D(1), 0);
    move_w(D(1), m68k_rd16(A[1]));
    A[1] += 2;
    swap_l(D(1));
    if (up) asr_l(D(1), 1);
    else lsr_l(D(1), 1);
    M68K.d[2] = M68K.d[1];
    if (up) asr_l(D(1), 1);
    else lsr_l(D(1), 1);
    M68K.d[3] = M68K.d[1];
    add_l(D(3), M68K.d[2]);
    swap_l(D(1));
    swap_l(D(2));
    swap_l(D(3));
    push_word(M68K.d[3]);
    push_word(M68K.d[2]);
    push_word(M68K.d[1]);
}

/* Shaking, each step against the next, before it goes up */
static void shake(void)
{
    A[1] = A[0] + o_steps;
    move_w(D(0), m68k_rd16(A[0] + o_wait));
    lsr_b(D(0), 2);
    and_b(D(0), 1);
    push_word(M68K.d[0]);
    for (int i = 0; i < 3; i++) {
        move_b(D(0), M68K.d[0] ^ 1);
        push_word(M68K.d[0]);
    }
}

void abi_Obj78(void)
{
    uint32_t t = indexed(Obj78_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x0291E8: init(); /* fall through */
    case 0x02926C: {
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + o_subtype));
        and_w(D(0), 7);
        add_w(D(0), M68K.d[0]);
        move_w(D(1), m68k_rd16(Obj78_Types + idx(M68K.d[0])));
        uint32_t type = Obj78_Types + idx(M68K.d[1]);
        switch (type) {
        case 0x0292C8:
            if (touched(0x30, 0x1E)) wait_over();
            break;
        case 0x0292EC:
            if (touched(0x0C, 0x3C) && !wait_over()) shake();
            break;
        case 0x029334: move_steps(false); break;
        case 0x02935E: move_steps(true); break;
        default: call_routine(type); break;
        }
    }
        /* fall through */
    case 0x029280: {
        uint32_t a2 = A[2] = m68k_rd32(a0 + o_first);
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + o_step));
        move_w(D(0), m68k_rd16(a2 + idx(M68K.d[0])));
        add_w(D(0), m68k_rd16(a0 + o_y_home));
        mv16(a0 + o_y_pos, lo_w(M68K.d[0]));
        moveq(D(1), 0);
        move_b(D(1), m68k_rd8(a0 + o_width_pixels));
        add_w(D(1), 0x0B);
        move_w(D(2), 0x10);
        move_w(D(3), 0x11);
        move_w(D(4), m68k_rd16(a0 + o_x_pos));
        call_routine(S2_SolidObject);
        swap_l(D(6));
        uint8_t v = m68k_rd8(A[2] + o_touched);
        mv8(A[2] + o_touched, v | lo_b(M68K.d[6]));
        break;
    }
    default: call_routine(t); break;
    }
    move_w(D(0), m68k_rd16(A[0] + o_x_home));
    jump_routine(S2_MarkObjGone2);
}
