/*
 * balkiry.c - Sonic 2's objects AC and AD: Balkiry, Sky Chase's jet badnik, and the cloud
 * Clucker stands on, solid (s2disasm ObjAC / ObjAD; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 3937A-393C2, 3941C-39452).
 */
#include "objops.h"

#define ObjAC_Index             0x039388u
#define ObjAD_Index             0x03942Au
#define byte_37B5C              0x037B5Cu
#define loc_37ABE               0x037ABEu

enum { o_child_data = 0x2E };

void abi_ObjAC(void)
{
    uint32_t t = indexed(ObjAC_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x03938C:
        call_routine(LoadSubObject);
        mv8(a0 + o_mapping_frame, 1);
        mv16(a0 + o_x_vel, 0xFD00);
        if (bclr_m8(a0 + o_render_flags, 1)) mv16(a0 + o_x_vel, 0xFB00);
        A[1] = byte_37B5C;
        mv32(a0 + o_child_data, A[1]);
        jump_routine(loc_37ABE);
        break;
    case 0x0393B6:
        call_routine(S2_ObjectMove);
        call_routine(loc_36776);
        jump_routine(Obj_DeleteBehindScreen);
        break;
    default: jump_routine(t); break;
    }
}

void abi_ObjAD(void)
{
    uint32_t t = indexed(ObjAD_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x03942E:
        call_routine(LoadSubObject);
        mv8(a0 + o_mapping_frame, 0x0C);
        break;
    case 0x03943A:
        move_w(D(1), 0x1B);
        move_w(D(2), 8);
        move_w(D(3), 8);
        move_w(D(4), m68k_rd16(a0 + o_x_pos));
        call_routine(S2_SolidObject);
        jump_routine(S2_MarkObjGone);
        break;
    default: jump_routine(t); break;
    }
}
