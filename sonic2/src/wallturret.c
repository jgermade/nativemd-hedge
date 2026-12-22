/*
 * wallturret.c - Sonic 2's object B8: Wing Fortress' wall turret (s2disasm ObjB8; REV01),
 * aiming at the player under it and shooting every $60 frames (an object 98).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 3B968-3BA36).
 */
#include "objops.h"

#define ObjB8_Index             0x03B976u
#define byte_3BA2A              0x03BA2Au
#define Obj98_WallTurretShotMove 0x037756u

enum { o_timer = 0x2A, o_move = 0x2A };

/* loc_3B9D8 */
static void shoot(void)
{
    call_routine(S2_AllocateObjectAfterCurrent);
    if (!f_eq()) return;
    uint32_t a0 = A[0], a1 = A[1];
    mv8(a1 + o_id, 0x98);
    mv8(a1 + o_mapping_frame, 3);
    mv8(a1 + o_subtype, 0x8E);
    mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
    mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
    A[2] = Obj98_WallTurretShotMove;
    mv32(a1 + o_move, A[2]);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_mapping_frame));
    lsl_w(D(0), 2);
    A[2] = byte_3BA2A + idx(M68K.d[0]);
    move_b(D(0), m68k_rd8(A[2]));
    ext_w(D(0));
    add_m16(a1 + o_x_pos, lo_w(M68K.d[0]));
    move_b(D(0), m68k_rd8(A[2] + 1));
    ext_w(D(0));
    add_m16(a1 + o_y_pos, lo_w(M68K.d[0]));
    mv8(a1 + o_x_vel, m68k_rd8(A[2] + 2));
    mv8(a1 + o_y_vel, m68k_rd8(A[2] + 3));
    A[2] += 4;
}

void abi_ObjB8(void)
{
    uint32_t t = indexed(ObjB8_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x03B97C: jump_routine(LoadSubObject); return;
    case 0x03B980:
        if (!on_screen(a0)) break;
        call_routine(Obj_GetOrientationToPlayer);
        tst_w(M68K.d[1]);
        if (f_eq()) break;
        add_w(D(2), 0x60);
        cmp_w(M68K.d[2], 0xC0);
        if (!f_cs()) break;
        addi_m8(a0 + o_routine, 2);
        mv16(a0 + o_timer, 2);
        break;
    case 0x03B9AA:
        call_routine(Obj_GetOrientationToPlayer);
        moveq(D(6), 0);
        add_w(D(2), 0x20);
        cmp_w(M68K.d[2], 0x40);
        if (!f_cs()) {
            move_w(D(6), M68K.d[0]);
            lsr_w(D(6), 1);
            add_w(D(6), 1);
        }
        mv8(a0 + o_mapping_frame, lo_b(M68K.d[6]));
        sub_m16(a0 + o_timer, 1);
        if (f_eq()) {
            mv16(a0 + o_timer, 0x60);
            shoot();
        }
        break;
    default: jump_routine(t); return;
    }
    jump_routine(S2_MarkObjGone);
}
