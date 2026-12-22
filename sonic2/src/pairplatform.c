/*
 * pairplatform.c - Sonic 2's object 7A: Chemical Plant's and Mystic Cave's platforms, one or two
 * on a rail, turning at its ends and off each other (s2disasm Obj7A; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 293A0-29564).
 */
#include "objops.h"

#define Obj7A_Index             0x0293AEu
#define Obj7A_Properties        0x0293B4u
#define Obj7A_MapUnc_29564      0x029564u
#define Obj15_Obj7A_MapUnc_10256 0x010256u

enum { o_x_home = 0x30, o_x_min = 0x32, o_x_max = 0x34, o_left = 0x36, o_other = 0x3C };

static void slide(void)
{
    uint32_t a0 = A[0];
    uint16_t x = m68k_rd16(a0 + o_x_pos);
    bool left = tst8(a0 + o_left) != 0;
    move_w(D(0), m68k_rd16(a0 + o_x_pos));
    if (left) sub_w(D(0), 1);
    else add_w(D(0), 1);
    cmp_w(M68K.d[0], m68k_rd16(a0 + (left ? o_x_min : o_x_max)));
    if (f_eq()) mv8(a0 + o_left, left ? 0 : 1);
    mv16(a0 + o_x_pos, lo_w(M68K.d[0]));
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a0 + o_width_pixels));
    move_w(D(3), 8);
    move_w(D(4), x);
    call_routine(S2_PlatformObject);
}

static void init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv32(a0 + o_mappings, Obj7A_MapUnc_29564);
    mv16(a0 + o_art_tile, 0xE418);
    cmp_m8(Current_Zone, 0x0B);
    if (f_eq()) {
        mv32(a0 + o_mappings, Obj15_Obj7A_MapUnc_10256);
        mv16(a0 + o_art_tile, 0);
    }
    call_routine(Adjust2PArtPointer);
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a0 + o_subtype));
    A[2] = Obj7A_Properties + idx(M68K.d[1]);
    move_b(D(1), m68k_rd8(A[2]));
    A[2] += 1;
    A[1] = a0;
    for (bool made = true;;) {
        if (made) {
            uint32_t a1 = A[1];
            mv32(a1 + o_mappings, m68k_rd32(a0 + o_mappings));
            mv16(a1 + o_art_tile, m68k_rd16(a0 + o_art_tile));
            mv8(a1 + o_render_flags, 4);
            mv8(a1 + o_priority, 4);
            mv8(a1 + o_width_pixels, 0x18);
            mv16(a1 + o_x_home, m68k_rd16(a1 + o_x_pos));
        }
        if (!dbra(D(1))) break;
        call_routine(S2_AllocateObjectAfterCurrent);
        made = f_eq();
        if (made) {
            uint32_t a1 = A[1];
            mv8(a1 + o_id, m68k_rd8(a0 + o_id));
            mv8(a1 + o_routine, 4);
            mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
            mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
        }
    }
    uint32_t a1 = A[1];
    mv32(a1 + o_other, a0);
    mv32(a0 + o_other, a1);
    cmp_m8(a0 + o_subtype, 0x0C);
    if (f_eq()) mv8(a0 + o_left, 1);
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(A[2]));
    A[2] += 1;
    move_w(D(0), m68k_rd16(a0 + o_x_home));
    sub_w(D(0), M68K.d[1]);
    mv16(a0 + o_x_min, lo_w(M68K.d[0]));
    mv16(a1 + o_x_min, lo_w(M68K.d[0]));
    add_w(D(0), M68K.d[1]);
    add_w(D(0), M68K.d[1]);
    mv16(a0 + o_x_max, lo_w(M68K.d[0]));
    mv16(a1 + o_x_max, lo_w(M68K.d[0]));
    move_w(D(0), next_word());
    add_m16(a0 + o_x_pos, lo_w(M68K.d[0]));
    move_w(D(0), next_word());
    add_m16(a1 + o_x_pos, lo_w(M68K.d[0]));
}

static void first(void)
{
    slide();
    uint32_t a0 = A[0];
    if (tst16(Two_player_mode) != 0 || !out_of_range(a0 + o_x_min) || !out_of_range(a0 + o_x_max)) {
        jump_routine(S2_DisplaySprite);
        return;
    }
    A[1] = m68k_rd32(a0 + o_other);
    ccr_cmp(A[1], a0, 32);
    if (!f_eq()) call_routine(S2_DeleteObject2);
    clear_respawn();
    jump_routine(S2_DeleteObject);
}

static void toggle(uint32_t a)
{
    uint8_t v = m68k_rd8(a);
    mv8(a, v ^ 1);
}

/* The second: meeting the first, both turn */
static void second(void)
{
    slide();
    uint32_t a0 = A[0], a1 = A[1] = m68k_rd32(a0 + o_other);
    move_w(D(0), m68k_rd16(a0 + o_x_pos));
    sub_w(D(0), 0x18);
    move_w(D(2), m68k_rd16(a1 + o_x_pos));
    add_w(D(2), 0x18);
    cmp_w(M68K.d[2], M68K.d[0]);
    if (f_eq()) {
        toggle(a0 + o_left);
        toggle(a1 + o_left);
    }
    jump_routine(S2_DisplaySprite);
}

void abi_Obj7A(void)
{
    uint32_t t = indexed(Obj7A_Index, A[0] + o_routine);
    switch (t) {
    case 0x0293CC: init(); /* fall through */
    case 0x02948E: first(); break;
    case 0x0294EA: second(); break;
    default: jump_routine(t); break;
    }
}
