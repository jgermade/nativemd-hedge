/*
 * scenery.c - Sonic 2's objects 1C and 71: scenery, still (bridge stakes, falling oil, Hill
 * Top's lift poles...) and animated (the bridge and orbs of Hidden Palace, Metropolis' lava
 * bubble), their data by the subtype (s2disasm Obj1C / Obj71; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 111D4-1136A).
 */
#include "objops.h"

#define Obj1C_Index             0x0111E2u
#define Obj1C_InitData          0x0111E6u
#define Obj1C_Radii             0x01128Eu
#define Obj71_Index             0x0112FEu
#define Obj71_InitData          0x011302u
#define Ani_obj71               0x01136Au

/* The data's eight bytes from a1 on: the frame over the mappings' top byte, the tile, the
 * width and the priority */
static void load(void)
{
    uint32_t a0 = A[0];
    mv8(a0 + o_mapping_frame, m68k_rd8(A[1]));
    mv32(a0 + o_mappings, m68k_rd32(A[1]));
    A[1] += 4;
    mv16(a0 + o_art_tile, m68k_rd16(A[1]));
    A[1] += 2;
    call_routine(Adjust2PArtPointer);
    ori_m8(a0 + o_render_flags, 4);
    mv8(a0 + o_width_pixels, m68k_rd8(A[1]));
    A[1] += 1;
    mv8(a0 + o_priority, m68k_rd8(A[1]));
    A[1] += 1;
}

void abi_Obj1C(void)
{
    uint32_t t = indexed(Obj1C_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x0112A4:
        addi_m8(a0 + o_routine, 2);
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + o_subtype));
        move_w(D(1), M68K.d[0]);
        lsl_w(D(0), 3);
        A[1] = Obj1C_InitData;
        A[1] += idx(M68K.d[0]);
        load();
        A[1] = Obj1C_Radii;
        move_b(D(1), m68k_rd8(A[1] + idx(M68K.d[1])));
        if (!f_eq()) {
            mv8(a0 + o_y_radius, lo_b(M68K.d[1]));
            bset_m8(a0 + o_render_flags, 4);
        }
        /* fall through */
    case 0x0112EC: jump_routine(S2_MarkObjGone); break;
    default: jump_routine(t); break;
    }
}

void abi_Obj71(void)
{
    uint32_t t = indexed(Obj71_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x01131A:
        addi_m8(a0 + o_routine, 2);
        move_b(D(0), m68k_rd8(a0 + o_subtype));
        and_w(D(0), 0x0F);
        lsl_w(D(0), 3);
        A[1] = Obj71_InitData;
        A[1] += idx(M68K.d[0]);
        load();
        move_b(D(0), m68k_rd8(a0 + o_subtype));
        and_w(D(0), 0xF0);
        lsr_b(D(0), 4);
        mv8(a0 + o_anim, lo_b(M68K.d[0]));
        /* fall through */
    case 0x01135C:
        animate(Ani_obj71);
        jump_routine(S2_MarkObjGone);
        break;
    default: jump_routine(t); break;
    }
}
