/*
 * nebula.c - Sonic 2's object 99: Nebula, Sky Chase's bomber (s2disasm Obj99; REV01). Init,
 * flying until a player is within $80 pixels ahead, then in an arc dropping its bomb (object
 * 98) over the player.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 377C8-37892).
 */
#include "objops.h"

#define Obj99_Index             0x0377D6u
#define Obj98_NebulaBombFall    0x037710u
#define Ani_obj99               0x037892u

enum { o_dropped = 0x2A, o_move = 0x2A };

static void drop(void)
{
    st8(A[0] + o_dropped);
    call_routine(S2_AllocateObjectAfterCurrent);
    if (!f_eq()) return;
    uint32_t a0 = A[0], a1 = A[1];
    mv8(a1 + o_id, 0x98);
    mv8(a1 + o_mapping_frame, 4);
    mv8(a1 + o_subtype, 0x14);
    mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
    mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
    add_m16(a1 + o_y_pos, 0x18);
    A[2] = Obj98_NebulaBombFall;
    mv32(a1 + o_move, A[2]);
}

static void fly(void)
{
    call_routine(S2_ObjectMove);
    call_routine(loc_36776);
    animate(Ani_obj99);
    jump_routine(Obj_DeleteBehindScreen);
}

void abi_Obj99(void)
{
    uint32_t t = indexed(Obj99_Index, A[0] + o_routine);
    switch (t) {
    case 0x0377DC:
        call_routine(LoadSubObject);
        mv16(A[0] + o_x_vel, 0xFF40);
        break;
    case 0x0377E8:
        call_routine(Obj_GetOrientationToPlayer);
        tst_w(M68K.d[0]);
        if (f_eq()) {
            cmp_w(M68K.d[2], 0x80);
            if (f_cs()) {
                addi_m8(A[0] + o_routine, 2);
                mv16(A[0] + o_y_vel, 0xFF60);
            }
        }
        fly();
        break;
    case 0x03781C:
        if (tst8(A[0] + o_dropped) == 0) {
            call_routine(Obj_GetOrientationToPlayer);
            add_w(D(2), 8);
            cmp_w(M68K.d[2], 0x10);
            if (f_cs()) drop();
        }
        add_m16(A[0] + o_y_vel, 1);
        fly();
        break;
    default: jump_routine(t); break;
    }
}
