/*
 * button.c - Sonic 2's object 47: the button (s2disasm Obj47; REV01), setting its trigger (a
 * bit of a byte, by its subtype) while a player stands on it.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 24CF4-24D96).
 */
#include "objops.h"

#define Obj47_Index             0x024D02u
#define Obj47_MapUnc_24D96      0x024D96u
#define ButtonVine_Trigger      W(0xF7E0)

static void button(void)
{
    uint32_t a0 = A[0];
    if (on_screen(a0)) {
        move_w(D(1), 0x1B);
        move_w(D(2), 4);
        move_w(D(3), 5);
        move_w(D(4), m68k_rd16(a0 + o_x_pos));
        call_routine(S2_SolidObject);
        a0 = A[0];
        mv8(a0 + o_mapping_frame, 0);
        move_b(D(0), m68k_rd8(a0 + o_subtype));
        and_w(D(0), 0x0F);
        A[3] = ButtonVine_Trigger;
        A[3] += idx(M68K.d[0]);
        moveq(D(3), 0);
        if (btst(m68k_rd8(a0 + o_subtype), 6)) moveq(D(3), 7);
        move_b(D(0), m68k_rd8(a0 + o_status));
        and_b(D(0), 0x18);
        if (f_eq()) {
            bclr_m8(A[3], M68K.d[3] & 7);
        } else {
            if (tst8(A[3]) == 0) {
                move_w(D(0), 0xCD);
                call_routine(S2_PlaySound);
            }
            bset_m8(A[3], M68K.d[3] & 7);
            mv8(A[0] + o_mapping_frame, 1);
        }
    }
    jump_routine(S2_MarkObjGone);
}

void abi_Obj47(void)
{
    uint32_t t = indexed(Obj47_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x024D06:
        addi_m8(a0 + o_routine, 2);
        mv32(a0 + o_mappings, Obj47_MapUnc_24D96);
        mv16(a0 + o_art_tile, 0x0424);
        call_routine(Adjust2PArtPointer);
        a0 = A[0];
        mv8(a0 + o_render_flags, 4);
        mv8(a0 + o_width_pixels, 0x10);
        mv8(a0 + o_priority, 4);
        add_m16(a0 + o_y_pos, 4);
        button();
        break;
    case 0x024D32: button(); break;
    default: jump_routine(t); break;
    }
}
