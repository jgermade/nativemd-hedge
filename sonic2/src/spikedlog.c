/*
 * spikedlog.c - Sonic 2's object 17: Green Hill's rotating helix of spikes (s2disasm Obj17;
 * REV01; unused), a spike for each step, hurting when it points up.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 10310-10452).
 */
#include "objops.h"

#define Obj17_Index             0x01031Eu
#define Obj17_MapUnc_10452      0x010452u
#define Logspike_anim_frame     W(0xFEA1)

enum { o_step = 0x3E };

/* Obj17_RotateSpike */
static void rotate(void)
{
    uint32_t a0 = A[0];
    move_b(D(0), m68k_rd8(Logspike_anim_frame));
    mv8(a0 + o_collision_flags, 0);
    add_b(D(0), m68k_rd8(a0 + o_step));
    and_b(D(0), 7);
    mv8(a0 + o_mapping_frame, lo_b(M68K.d[0]));
    if (f_eq()) mv8(a0 + o_collision_flags, 0x84);
}

/* The other spikes, their slots after the subtype, which becomes their count */
static void make_helix(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv32(a0 + o_mappings, Obj17_MapUnc_10452);
    mv16(a0 + o_art_tile, 0x4398);
    call_routine(Adjust2PArtPointer);
    mv8(a0 + o_render_flags, 4);
    mv8(a0 + o_priority, 3);
    mv8(a0 + o_width_pixels, 8);
    move_w(D(2), m68k_rd16(a0 + o_y_pos));
    move_w(D(3), m68k_rd16(a0 + o_x_pos));
    move_b(D(4), m68k_rd8(a0 + o_id));
    A[2] = a0 + o_subtype;
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(A[2]));
    mv8(A[2], 0);
    A[2] += 1;
    move_w(D(0), M68K.d[1]);
    lsr_w(D(0), 1);
    lsl_w(D(0), 4);
    sub_w(D(3), M68K.d[0]);
    sub_b(D(1), 2);
    if (f_cs()) return;
    moveq(D(6), 0);
    do {
        call_routine(S2_AllocateObjectAfterCurrent);
        if (!f_eq()) return;
        uint32_t a1 = A[1];
        addi_m8(a0 + o_subtype, 1);
        move_w(D(5), a1);
        sub_w(D(5), 0xB000);
        lsr_w(D(5), 6);
        and_w(D(5), 0x7F);
        mv8(A[2], lo_b(M68K.d[5]));
        A[2] += 1;
        mv8(a1 + o_routine, 4);
        mv8(a1 + o_id, lo_b(M68K.d[4]));
        mv16(a1 + o_y_pos, lo_w(M68K.d[2]));
        mv16(a1 + o_x_pos, lo_w(M68K.d[3]));
        mv32(a1 + o_mappings, m68k_rd32(a0 + o_mappings));
        mv16(a1 + o_art_tile, 0x4398);
        call_routine(Adjust2PArtPointer2);
        mv8(a1 + o_render_flags, 4);
        mv8(a1 + o_priority, 3);
        mv8(a1 + o_width_pixels, 8);
        mv8(a1 + o_step, lo_b(M68K.d[6]));
        add_b(D(6), 1);
        and_b(D(6), 7);
        add_w(D(3), 0x10);
        cmp_w(M68K.d[3], m68k_rd16(a0 + o_x_pos));
        if (f_eq()) {                               /* its own place */
            mv8(a0 + o_step, lo_b(M68K.d[6]));
            add_b(D(6), 1);
            and_b(D(6), 7);
            add_w(D(3), 0x10);
            addi_m8(a0 + o_subtype, 1);
        }
    } while (dbra(D(1)));
}

static void delete_all(void)
{
    moveq(D(2), 0);
    A[2] = A[0] + o_subtype;
    move_b(D(2), m68k_rd8(A[2]));
    A[2] += 1;
    sub_b(D(2), 2);
    if (!f_cs()) {
        do {
            moveq(D(0), 0);
            move_b(D(0), m68k_rd8(A[2]));
            A[2] += 1;
            lsl_w(D(0), 6);
            add_l(D(0), 0xFFFFB000u);
            A[1] = M68K.d[0];
            call_routine(S2_DeleteObject2);
        } while (dbra(D(2)));
    }
    jump_routine(S2_DeleteObject);
}

void abi_Obj17(void)
{
    uint32_t t = indexed(Obj17_Index, A[0] + o_routine);
    switch (t) {
    case 0x010324: make_helix(); /* fall through */
    case 0x0103E8:
        rotate();
        if (out_of_range(A[0] + o_x_pos)) delete_all();
        else jump_routine(S2_DisplaySprite);
        break;
    case 0x01044A:
        rotate();
        jump_routine(S2_DisplaySprite);
        break;
    default: jump_routine(t); break;
    }
}
