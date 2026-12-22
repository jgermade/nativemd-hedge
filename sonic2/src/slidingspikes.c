/*
 * slidingspikes.c - Sonic 2's object 43: Oil Ocean's sliding spikes, one or two on a rail,
 * turning at its ends and off each other (s2disasm Obj43; REV01; unused).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 23E40-23FE0).
 */
#include "objops.h"

#define Obj43_Index             0x023E4Eu
#define Obj43_Properties        0x023E54u
#define Obj43_MapUnc_23FE0      0x023FE0u

enum { o_x_home = 0x30, o_x_min = 0x32, o_x_max = 0x34, o_right = 0x36, o_other = 0x3C };

static void turn_sound(void)
{
    move_w(D(0), 0xD5);
    call_routine(S2_PlaySoundLocal);
}

static void slide(void)
{
    uint32_t a0 = A[0];
    bool right = tst8(a0 + o_right) != 0;
    move_w(D(1), m68k_rd16(a0 + o_x_pos));
    if (right) add_w(D(1), 1);
    else sub_w(D(1), 1);
    cmp_w(M68K.d[1], m68k_rd16(a0 + (right ? o_x_max : o_x_min)));
    if (f_eq()) {
        mv8(a0 + o_right, right ? 0 : 1);
        turn_sound();
    }
    mv16(a0 + o_x_pos, lo_w(M68K.d[1]));
}

static void first(void)
{
    slide();
    uint32_t a0 = A[0];
    if (!out_of_range(a0 + o_x_min) || !out_of_range(a0 + o_x_max)) {
        jump_routine(S2_DisplaySprite);
        return;
    }
    A[1] = m68k_rd32(a0 + o_other);
    ccr_cmp(A[1], a0, 32);
    if (!f_eq()) call_routine(S2_DeleteObject2);
    clear_respawn();
    jump_routine(S2_DeleteObject);
}

static void init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv16(a0 + o_art_tile, 0xC30C);
    call_routine(Adjust2PArtPointer);
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a0 + o_subtype));
    A[2] = Obj43_Properties + idx(M68K.d[1]);
    move_b(D(1), m68k_rd8(A[2]));
    A[2] += 1;
    A[1] = a0;
    bool made = true;
    for (;;) {
        if (made) {
            uint32_t a1 = A[1];
            mv32(a1 + o_mappings, Obj43_MapUnc_23FE0);
            mv16(a1 + o_art_tile, m68k_rd16(a0 + o_art_tile));
            mv8(a1 + o_render_flags, 4);
            mv8(a1 + o_priority, 4);
            mv8(a1 + o_width_pixels, 0x18);
            mv8(a1 + o_collision_flags, 0xA5);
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
            mv8(a1 + o_right, 1);
        }
    }
    uint32_t a1 = A[1];
    mv32(a1 + o_other, a0);
    mv32(a0 + o_other, a1);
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
        toggle(a0 + o_right);
        toggle(a1 + o_right);
        turn_sound();
    }
    jump_routine(S2_DisplaySprite);
}

void abi_Obj43(void)
{
    uint32_t t = indexed(Obj43_Index, A[0] + o_routine);
    switch (t) {
    case 0x023E66: init(); /* fall through */
    case 0x023F0A: first(); break;
    case 0x023F5C: second(); break;
    default: jump_routine(t); break;
    }
}
