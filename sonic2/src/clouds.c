/*
 * clouds.c - Sonic 2's object B3: Sky Chase's clouds (s2disasm ObjB3; REV01), each kind at its
 * speed.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 3B2DE-3B322).
 */
#include "objops.h"

#define ObjB3_Index             0x03B2ECu
#define word_3B30C              0x03B30Cu
#define Tornado_Velocity_X      W(0xF736)

void abi_ObjB3(void)
{
    uint32_t t = indexed(ObjB3_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x03B2F0:
        call_routine(LoadSubObject);
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + o_subtype));
        sub_b(D(0), 0x5E);
        mv16(a0 + o_x_vel, m68k_rd16(word_3B30C + idx(M68K.d[0])));
        lsr_w(D(0), 1);
        mv8(a0 + o_mapping_frame, lo_b(M68K.d[0]));
        break;
    case 0x03B312:
        call_routine(S2_ObjectMove);
        move_w(D(0), m68k_rd16(Tornado_Velocity_X));
        add_m16(a0 + o_x_pos, lo_w(M68K.d[0]));
        jump_routine(Obj_DeleteBehindScreen);
        break;
    default: jump_routine(t); break;
    }
}
