/*
 * explosion.c - Sonic 2's objects 27 and 29: the explosion, with or without an animal out of
 * it, and the points (s2disasm Obj27 / Obj29; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 21088-21120, 11DC6-11E1C).
 */
#include "objops.h"

#define Obj27_Index             0x021096u
#define Obj27_MapUnc_21120      0x021120u
#define Obj29_Index             0x011DD4u
#define Obj29_MapUnc_11ED0      0x011ED0u

enum { o_parent = 0x3E };

void abi_Obj27(void)
{
    uint32_t t = indexed(Obj27_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x02109C:
        addi_m8(a0 + o_routine, 2);
        call_routine(S2_AllocateObject);
        if (f_eq()) {
            mv8(A[1] + o_id, 0x28);
            mv16(A[1] + o_x_pos, m68k_rd16(a0 + o_x_pos));
            mv16(A[1] + o_y_pos, m68k_rd16(a0 + o_y_pos));
            mv16(A[1] + o_parent, m68k_rd16(a0 + o_parent));
        }
        /* fall through */
    case 0x0210BE:
        addi_m8(a0 + o_routine, 2);
        mv32(a0 + o_mappings, Obj27_MapUnc_21120);
        mv16(a0 + o_art_tile, 0x05A4);
        call_routine(Adjust2PArtPointer);
        mv8(a0 + o_render_flags, 4);
        mv8(a0 + o_priority, 1);
        mv8(a0 + o_collision_flags, 0);
        mv8(a0 + o_width_pixels, 0x0C);
        mv8(a0 + o_anim_frame_duration, 3);
        mv8(a0 + o_mapping_frame, 0);
        move_w(D(0), 0xC1);
        call_routine(S2_PlaySound);
        /* fall through */
    case 0x021102:
        subi_m8(a0 + o_anim_frame_duration, 1);
        if (f_mi()) {
            mv8(a0 + o_anim_frame_duration, 7);
            addi_m8(a0 + o_mapping_frame, 1);
            cmp_m8(a0 + o_mapping_frame, 5);
            if (f_eq()) {
                jump_routine(S2_DeleteObject);
                break;
            }
        }
        jump_routine(S2_DisplaySprite);
        break;
    default: jump_routine(t); break;
    }
}

void abi_Obj29(void)
{
    uint32_t t = indexed(Obj29_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x011DD8:
        addi_m8(a0 + o_routine, 2);
        mv32(a0 + o_mappings, Obj29_MapUnc_11ED0);
        mv16(a0 + o_art_tile, 0x84AC);
        call_routine(Adjust2PArtPointer);
        mv8(a0 + o_render_flags, 4);
        mv8(a0 + o_priority, 1);
        mv8(a0 + o_width_pixels, 8);
        mv16(a0 + o_y_vel, 0xFD00);
        /* fall through */
    case 0x011E06:
        tst16(a0 + o_y_vel);
        if (!f_mi()) {
            jump_routine(S2_DeleteObject);
            break;
        }
        call_routine(S2_ObjectMove);
        add_m16(a0 + o_y_vel, 0x18);
        jump_routine(S2_DisplaySprite);
        break;
    default: jump_routine(t); break;
    }
}
