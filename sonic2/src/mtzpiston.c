/*
 * mtzpiston.c - Sonic 2's object 64: Metropolis' twin stompers (s2disasm Obj64; REV01,
 * fixBugs = 0). Init (the size and the reach from a table by the subtype's high nibble), and
 * the stomper: still, or down and up 8 pixels a frame with a $5A-frame pause at each end; solid
 * while on screen, displayed or deleted by its range.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 26920-26A5C). The original keeps the old x on the stack;
 * a C local here.
 */
#include "objops.h"

#define Obj64_Index                 0x02692Eu
#define Obj64_Properties            0x026932u
#define Obj64_Modes                 0x0269F4u
#define Obj64_MapUnc_26A5C          0x026A5Cu
#define JmpTo28_Adjust2PArtPointer  0x026AD4u
#define JmpTo9_SolidObject          0x026ADAu

enum { o_half_height = 0x2E, o_base_y = 0x30, o_base_x = 0x34, o_timer = 0x36, o_out = 0x38,
       o_offset = 0x3A, o_reach = 0x3C };

/* loc_269FA */
static void stomp(void)
{
    uint32_t a0 = A[0];
    bool out = tst8(a0 + o_out) != 0;
    if (!out) {
        if (tst16(a0 + o_offset) != 0) {
            sub_m16(a0 + o_offset, 8);
        } else {
            sub_m16(a0 + o_timer, 1);
            if (f_mi()) {
                mv16(a0 + o_timer, 0x5A);
                mv8(a0 + o_out, 1);
                out = true;
            }
        }
    }
    if (out) {                                      /* loc_26A1E */
        move_w(D(0), m68k_rd16(a0 + o_offset));
        cmp_w(M68K.d[0], m68k_rd16(a0 + o_reach));
        if (!f_eq()) {
            add_m16(a0 + o_offset, 8);
        } else {
            sub_m16(a0 + o_timer, 1);
            if (f_mi()) {
                mv16(a0 + o_timer, 0x5A);
                clr8(a0 + o_out);
            }
        }
    }
    move_w(D(0), m68k_rd16(a0 + o_offset));         /* loc_26A3E */
    if (btst(m68k_rd8(a0 + o_status), 0)) {
        neg_w(D(0));
        add_w(D(0), 0x40);
    }
    move_w(D(1), m68k_rd16(a0 + o_base_y));
    add_w(D(1), M68K.d[0]);
    mv16(a0 + o_y_pos, lo_w(M68K.d[1]));
}

/* Obj64_Main */
static void stomper(void)
{
    uint32_t a0 = A[0];
    uint16_t x = m68k_rd16(a0 + o_x_pos);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    add_w(D(0), M68K.d[0]);
    move_w(D(1), m68k_rd16(Obj64_Modes + idx(M68K.d[0])));
    uint32_t t = (Obj64_Modes + idx(M68K.d[1])) & 0xFFFFFFu;
    switch (t) {
    case 0x0269F8: break;
    case 0x0269FA: stomp(); break;
    default: call_routine(t); break;
    }
    a0 = A[0];
    move_w(D(4), x);
    (void)tst8(a0 + o_render_flags);
    if (f_mi()) {                                   /* on screen */
        moveq(D(1), 0);
        move_b(D(1), m68k_rd8(a0 + o_width_pixels));
        add_w(D(1), 0x0B);
        moveq(D(2), 0);
        move_b(D(2), m68k_rd8(a0 + o_half_height));
        move_w(D(3), M68K.d[2]);
        add_w(D(3), 1);
        call_routine(JmpTo9_SolidObject);
    }
    jump_routine(out_of_range(A[0] + o_base_x) ? S2_DeleteObject : S2_DisplaySprite);
}

static void init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    lsr_w(D(0), 2);
    and_w(D(0), 0x1C);
    A[3] = Obj64_Properties + idx(M68K.d[0]);
    mv8(a0 + o_width_pixels, m68k_rd8(A[3]++));
    mv8(a0 + o_half_height, m68k_rd8(A[3]++));
    lsr_w(D(0), 2);
    mv8(a0 + o_mapping_frame, lo_b(M68K.d[0]));
    if (f_eq()) {
        mv8(a0 + o_y_radius, 0x6C);
        bset_m8(a0 + o_render_flags, 4);
    }
    mv32(a0 + o_mappings, Obj64_MapUnc_26A5C);
    mv16(a0 + o_art_tile, 0x2000);
    call_routine(JmpTo28_Adjust2PArtPointer);
    a0 = A[0];
    ori_m8(a0 + o_render_flags, 4);
    mv8(a0 + o_priority, 4);
    mv16(a0 + o_base_x, m68k_rd16(a0 + o_x_pos));
    mv16(a0 + o_base_y, m68k_rd16(a0 + o_y_pos));
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[3]++));
    mv16(a0 + o_reach, lo_w(M68K.d[0]));
    andi_m8(a0 + o_subtype, 0x0F);
    stomper();
}

void abi_Obj64(void)
{
    uint32_t t = indexed(Obj64_Index, A[0] + o_routine);
    switch (t) {
    case 0x02693A: init(); break;
    case 0x0269A2: stomper(); break;
    default: jump_routine(t); break;
    }
}
