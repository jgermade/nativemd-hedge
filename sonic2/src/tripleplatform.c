/*
 * tripleplatform.c - Sonic 2's object 83: Aquatic Ruin's three platforms turning around a chain
 * (s2disasm Obj83; REV01). Init (the speed and the start from the subtype and the flip, a
 * second object of eight chain links, displayed only, and the two other platforms), the first
 * platform placing all of them a third of a turn apart with their links between, and the other
 * two, solid only.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 2A4FC-2A778). The original keeps the platform's old x
 * and the links' d4 / d5 on the stack; C locals here.
 */
#include "objops.h"

#define Obj83_Index             0x02A51Cu
#define Obj15_Obj83_MapUnc_1021E 0x01021Eu

enum { o_old_x = 0x2C, o_speed = 0x2E, o_base_x = 0x30, o_base_y = 0x32, o_links = 0x34,
       o_platform2 = 0x38, o_platform3 = 0x3C, m_width = 0x0E, m_children = 0x0F,
       m_sub2 = 0x10, m_height = 0x14 };

/* d0 / d1 = the angle's sine and cosine, 1/16 in 16.16 */
static void sixteenth(void)
{
    call_routine(S2_CalcSine);
    swap_l(D(0));
    swap_l(D(1));
    asr_l(D(0), 4);
    asr_l(D(1), 4);
}

/* d4 / d5 (y, x in 16.16) around the center d2 / d3, whole */
static void around(void)
{
    swap_l(D(4));
    swap_l(D(5));
    add_w(D(4), M68K.d[2]);
    add_w(D(5), M68K.d[3]);
}

static void place(uint32_t a)
{
    around();
    mv16(a + o_x_pos, lo_w(M68K.d[5]));
    mv16(a + o_y_pos, lo_w(M68K.d[4]));
}

/* Obj83_UpdateChainSpritePosition: d6 + 1 links at a2, a step further each */
static void links(void)
{
    do {
        uint32_t d4 = M68K.d[4], d5 = M68K.d[5];
        around();
        m68k_wr16(A[2], lo_w(M68K.d[5]));
        m68k_wr16(A[2] + 2, lo_w(M68K.d[4]));
        M68K.d[4] = d4;
        M68K.d[5] = d5;
        add_l(D(4), M68K.d[0]);
        add_l(D(5), M68K.d[1]);
        A[2] += 6;
    } while (dbra(D(6)));
}

static void platform(void)
{
    uint32_t a0 = A[0];
    uint16_t x = m68k_rd16(a0 + o_x_pos);
    moveq(D(0), 0);
    moveq(D(1), 0);
    move_w(D(0), m68k_rd16(a0 + o_speed));
    add_m16(a0 + o_angle, lo_w(M68K.d[0]));
    move_w(D(2), m68k_rd16(a0 + o_base_y));
    move_w(D(3), m68k_rd16(a0 + o_base_x));
    moveq(D(6), 0);
    A[1] = m68k_rd32(a0 + o_links);
    A[2] = A[1] + m_sub2;
    move_b(D(0), m68k_rd8(a0 + o_angle));
    sixteenth();
    M68K.d[4] = M68K.d[0];
    M68K.d[5] = M68K.d[1];
    place(A[1]);
    M68K.d[4] = M68K.d[0];
    M68K.d[5] = M68K.d[1];
    add_l(D(4), M68K.d[0]);
    add_l(D(5), M68K.d[1]);
    moveq(D(6), 1);
    links();
    place(A[0]);
    move_b(D(0), m68k_rd8(A[0] + o_angle));
    addi_b(D(0), 0x55);
    sixteenth();
    M68K.d[4] = M68K.d[0];
    M68K.d[5] = M68K.d[1];
    moveq(D(6), 2);
    links();
    around();
    A[1] = m68k_rd32(A[0] + o_platform2);
    mv16(A[1] + o_x_pos, lo_w(M68K.d[5]));
    mv16(A[1] + o_y_pos, lo_w(M68K.d[4]));
    move_b(D(0), m68k_rd8(A[0] + o_angle));
    sub_b(D(0), 0x55);
    sixteenth();
    M68K.d[4] = M68K.d[0];
    M68K.d[5] = M68K.d[1];
    moveq(D(6), 2);
    links();
    around();
    A[1] = m68k_rd32(A[0] + o_platform3);
    mv16(A[1] + o_x_pos, lo_w(M68K.d[5]));
    mv16(A[1] + o_y_pos, lo_w(M68K.d[4]));
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(A[0] + o_width_pixels));
    add_w(D(1), 0x0B);
    move_w(D(2), 8);
    move_w(D(3), 9);
    move_w(D(4), x);
    call_routine(S2_PlatformObject);
    if (tst16(Two_player_mode) != 0 || !out_of_range(A[0] + o_base_x)) {
        jump_routine(S2_DisplaySprite);
        return;
    }
    A[1] = m68k_rd32(A[0] + o_links);
    call_routine(S2_DeleteObject2);
    jump_routine(S2_DeleteObject);
}

/* Obj83_LoadSubObject */
static void load_platform(void)
{
    call_routine(S2_AllocateObjectAfterCurrent);
    if (!f_eq()) return;
    uint32_t a0 = A[0], a1 = A[1];
    addi_m8(a1 + o_routine, 4);
    mv8(a1 + o_id, m68k_rd8(a0 + o_id));
    mv32(a1 + o_mappings, m68k_rd32(a0 + o_mappings));
    mv16(a1 + o_art_tile, m68k_rd16(a0 + o_art_tile));
    mv8(a1 + o_render_flags, 4);
    mv8(a1 + o_priority, 4);
    mv8(a1 + o_width_pixels, 0x20);
    mv16(a1 + o_base_x, m68k_rd16(a0 + o_x_pos));
    mv16(a1 + o_base_y, m68k_rd16(a0 + o_y_pos));
    mv16(a1 + o_old_x, m68k_rd16(a0 + o_x_pos));
}

static void init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv32(a0 + o_mappings, Obj15_Obj83_MapUnc_1021E);
    mv16(a0 + o_art_tile, 0);
    call_routine(Adjust2PArtPointer);
    a0 = A[0];
    mv8(a0 + o_render_flags, 4);
    mv8(a0 + o_priority, 4);
    mv8(a0 + o_width_pixels, 0x20);
    mv16(a0 + o_base_x, m68k_rd16(a0 + o_x_pos));
    mv16(a0 + o_base_y, m68k_rd16(a0 + o_y_pos));
    move_b(D(1), m68k_rd8(a0 + o_subtype));
    move_b(D(0), M68K.d[1]);
    and_w(D(1), 0x0F);
    and_b(D(0), 0xF0);
    ext_w(D(0));
    lsl_w(D(0), 3);                                 /* asl.w: the next move sets V */
    mv16(a0 + o_speed, lo_w(M68K.d[0]));
    move_b(D(0), m68k_rd8(a0 + o_status));
    ror_b(D(0), 2);
    and_b(D(0), 0xC0);
    mv8(a0 + o_angle, lo_b(M68K.d[0]));
    call_routine(S2_AllocateObjectAfterCurrent);
    if (f_eq()) {                                   /* the links */
        a0 = A[0];
        uint32_t a1 = A[1];
        mv8(a1 + o_id, m68k_rd8(a0 + o_id));
        mv32(a1 + o_mappings, m68k_rd32(a0 + o_mappings));
        mv16(a1 + o_art_tile, m68k_rd16(a0 + o_art_tile));
        mv8(a1 + o_render_flags, 4);
        bset_m8(a1 + o_render_flags, 6);
        mv8(a1 + m_width, 0x40);
        moveq(D(1), 8);
        mv8(a1 + m_children, lo_b(M68K.d[1]));
        sub_w(D(1), 1);
        A[2] = a1 + m_sub2;
        do {
            mv16(A[2] + 4, 1);
            A[2] += 6;
        } while (dbra(D(1)));
        mv8(a1 + 0x0B, 1);
        mv8(a1 + m_height, 0x40);
        bset_m8(a1 + o_render_flags, 4);
        mv32(a0 + o_links, a1);
        load_platform();
        mv32(A[0] + o_platform2, A[1]);
        load_platform();
        mv32(A[0] + o_platform3, A[1]);
    }
    platform();
}

/* Obj83_PlatformSubObject */
static void other_platform(void)
{
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(A[0] + o_width_pixels));
    add_w(D(1), 0x0B);
    move_w(D(2), 8);
    move_w(D(3), 9);
    move_w(D(4), m68k_rd16(A[0] + o_old_x));
    call_routine(S2_PlatformObject);
    mv16(A[0] + o_old_x, m68k_rd16(A[0] + o_x_pos));
    move_w(D(0), m68k_rd16(A[0] + o_base_x));
    jump_routine(S2_MarkObjGone2);
}

void abi_Obj83(void)
{
    if (btst(m68k_rd8(A[0] + o_render_flags), 6)) {
        move_w(D(0), 0x280);
        jump_routine(S2_DisplaySprite3);
        return;
    }
    uint32_t t = indexed(Obj83_Index, A[0] + o_routine);
    switch (t) {
    case 0x02A522: init(); break;
    case 0x02A620: platform(); break;
    case 0x02A74E: other_platform(); break;
    default: jump_routine(t); break;
    }
}
