/*
 * hpzwaterfall.c - Sonic 2's object 13: Hidden Palace's waterfall (unused; s2disasm Obj13;
 * REV01, fixBugs = 0). Init (the top's position by the subtype, a child for the fall, a second
 * one when it is long), the waterfall: its top at its place or at the water's level, the
 * children's frames by the height left (nothing shown once the water is above it), and the
 * children, displayed while in range.
 *
 * Every register and flag as the original leaves them (with no free slot too: Init then
 * writes to whatever a1 holds). Every address and immediate checked against the ROM's bytes
 * (nmd-disasm 203AC-20528).
 */
#include "objops.h"

#define Water_Level_1               W(0xF646)
#define Obj13_Index                 0x0203BAu
#define Obj13_MapUnc_20528          0x020528u
#define JmpTo9_DisplaySprite        0x0208C4u
#define JmpTo17_DeleteObject        0x0208CAu
#define JmpTo2_Adjust2PArtPointer2  0x0208D0u
#define JmpTo11_Adjust2PArtPointer  0x0208D6u

enum { o_top = 0x34, o_bottom = 0x36, o_fall = 0x38, o_fall2 = 0x3C };

/* Obj13_LoadSubObject */
static void load_child(void)
{
    call_routine(S2_AllocateObjectAfterCurrent);
    if (!f_eq()) return;
    uint32_t a0 = A[0], a1 = A[1];
    mv8(a1 + o_id, 0x13);
    addi_m8(a1 + o_routine, 4);
    mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
    mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
    mv32(a1 + o_mappings, Obj13_MapUnc_20528);
    mv16(a1 + o_art_tile, 0xE315);
    call_routine(JmpTo2_Adjust2PArtPointer2);
    a1 = A[1];
    mv8(a1 + o_render_flags, 4);
    mv8(a1 + o_width_pixels, 0x10);
    mv8(a1 + o_priority, 1);
}

static void display_near(void)
{
    jump_routine(out_of_range(A[0] + o_x_pos) ? JmpTo17_DeleteObject : JmpTo9_DisplaySprite);
}

/* Obj13_Main */
static void waterfall(void)
{
    uint32_t a0 = A[0];
    A[1] = m68k_rd32(a0 + o_fall);
    mv8(a0 + o_mapping_frame, 0x12);
    move_w(D(0), m68k_rd16(a0 + o_top));
    move_w(D(1), m68k_rd16(Water_Level_1));
    cmp_w(M68K.d[1], M68K.d[0]);
    if (f_cs()) move_w(D(0), M68K.d[1]);
    mv16(a0 + o_y_pos, lo_w(M68K.d[0]));
    sub_w(D(0), m68k_rd16(a0 + o_bottom));
    add_w(D(0), 0x80);
    if (f_mi()) {                                   /* loc_204F0 */
        moveq(D(0), 0x13);
        mv8(a0 + o_mapping_frame, 0x13);
        mv8(A[1] + o_mapping_frame, 0x13);
        if (out_of_range(a0 + o_x_pos)) jump_routine(JmpTo17_DeleteObject);
        return;
    }
    lsr_w(D(0), 4);
    move_w(D(1), M68K.d[0]);
    cmp_w(M68K.d[0], 0x0F);
    if (!f_cs()) moveq(D(0), 0x0F);
    mv8(A[1] + o_mapping_frame, lo_b(M68K.d[0]));
    cmp_m8(a0 + o_subtype, 0x10);
    if (!f_cs()) {
        A[1] = m68k_rd32(a0 + o_fall2);
        sub_w(D(1), 0x0F);
        if (f_cs()) moveq(D(1), 0);
        add_w(D(1), 0x13);
        mv8(A[1] + o_mapping_frame, lo_b(M68K.d[1]));
    }
    display_near();
}

static void init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv32(a0 + o_mappings, Obj13_MapUnc_20528);
    mv16(a0 + o_art_tile, 0xE315);
    call_routine(JmpTo11_Adjust2PArtPointer);
    a0 = A[0];
    mv8(a0 + o_render_flags, 4);
    mv8(a0 + o_width_pixels, 0x10);
    mv8(a0 + o_priority, 1);
    mv8(a0 + o_mapping_frame, 0x12);
    load_child();
    mv8(A[1] + o_y_radius, 0xA0);
    bset_m8(A[1] + o_render_flags, 4);
    mv32(a0 + o_fall, A[1]);
    mv16(a0 + o_top, m68k_rd16(a0 + o_y_pos));
    mv16(a0 + o_bottom, m68k_rd16(a0 + o_y_pos));
    cmp_m8(a0 + o_subtype, 0x10);
    if (!f_cs()) {
        load_child();
        mv32(a0 + o_fall2, A[1]);
        mv16(A[1] + o_y_pos, m68k_rd16(a0 + o_y_pos));
        add_m16(A[1] + o_y_pos, 0x98);
    }
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a0 + o_subtype));
    move_w(D(0), m68k_rd16(a0 + o_top));
    sub_w(D(0), 0x78);
    lsl_w(D(1), 4);
    add_w(D(0), M68K.d[1]);
    mv16(a0 + o_y_pos, lo_w(M68K.d[0]));
    mv16(a0 + o_top, lo_w(M68K.d[0]));
    waterfall();
}

void abi_Obj13(void)
{
    uint32_t t = indexed(Obj13_Index, A[0] + o_routine);
    switch (t) {
    case 0x0203C0: init(); break;
    case 0x020486: waterfall(); break;
    case 0x020510: display_near(); break;
    default: jump_routine(t); break;
    }
}
