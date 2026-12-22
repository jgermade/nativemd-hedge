/*
 * palswitcher.c - Sonic 2's object 8B: Wing Fortress' palette switcher (s2disasm Obj8B;
 * REV01), invisible: as a player passes it, the cycling palette lit or not.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 21392-214AA).
 */
#include "objops.h"

#define Obj8B_Index             0x0213A6u
#define word_213AA              0x0213AAu
#define Obj03_MapUnc_1FFB8      0x01FFB8u
#define WFZ_SCZ_Fire_Toggle     W(0xF72E)

enum { o_half_height = 0x32, o_sides = 0x34 };

/* The player at p, its side at a2: passed to the right (lit) or to the left */
static void check(uint32_t p)
{
    A[1] = p;
    uint32_t a0 = A[0];
    uint8_t side = tst8(A[2]);
    A[2] += 1;
    cmp_w(M68K.d[1], m68k_rd16(p + o_x_pos));
    if (side == 0 ? f_hi() : !f_hi()) return;
    mv8(A[2] - 1, side == 0 ? 1 : 0);
    move_w(D(2), m68k_rd16(a0 + o_y_pos));
    move_w(D(3), M68K.d[2]);
    move_w(D(4), m68k_rd16(a0 + o_half_height));
    sub_w(D(2), M68K.d[4]);
    add_w(D(3), M68K.d[4]);
    move_w(D(4), m68k_rd16(p + o_y_pos));
    cmp_w(M68K.d[4], M68K.d[2]);
    if (f_cs()) return;
    cmp_w(M68K.d[4], M68K.d[3]);
    if (!f_cs()) return;
    bool flipped = btst(m68k_rd8(a0 + o_render_flags), 0);
    mv8(WFZ_SCZ_Fire_Toggle, flipped == (side != 0) ? 1 : 0);
}

static void switcher(void)
{
    if (tst16(Debug_placement_mode) != 0) return;
    move_w(D(1), m68k_rd16(A[0] + o_x_pos));
    A[2] = A[0] + o_sides;
    check(MainCharacter);
    check(Sidekick);
}

static void init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv32(a0 + o_mappings, Obj03_MapUnc_1FFB8);
    mv16(a0 + o_art_tile, 0x06BC);
    call_routine(Adjust2PArtPointer);
    ori_m8(a0 + o_render_flags, 4);
    mv8(a0 + o_width_pixels, 0x10);
    mv8(a0 + o_priority, 5);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    and_w(D(0), 3);
    mv8(a0 + o_mapping_frame, lo_b(M68K.d[0]));
    add_w(D(0), M68K.d[0]);
    mv16(a0 + o_half_height, m68k_rd16(word_213AA + idx(M68K.d[0])));
    move_w(D(1), m68k_rd16(a0 + o_x_pos));
    A[1] = MainCharacter;
    cmp_w(M68K.d[1], m68k_rd16(A[1] + o_x_pos));
    if (f_cs()) mv8(a0 + o_sides, 1);
    A[1] = Sidekick;
    cmp_w(M68K.d[1], m68k_rd16(A[1] + o_x_pos));
    if (f_cs()) mv8(a0 + o_sides + 1, 1);
    switcher();
}

void abi_Obj8B(void)
{
    uint32_t t = indexed(Obj8B_Index, A[0] + o_routine);
    switch (t) {
    case 0x0213B2: init(); break;
    case 0x021412: switcher(); break;
    default: call_routine(t); break;
    }
    jump_routine(S2_MarkObjGone3);
}
