/*
 * projectile.c - Sonic 2's object 98: the badniks' projectiles (s2disasm Obj98; REV01), its
 * data by the subtype and its movement by a pointer: Nebula's bomb, Turtloid's shot, Coconuts'
 * coconut, Clucker's shot, Spiny's, Wing Fortress' turrets'.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 376E8-37764).
 */
#include "objops.h"

#define Obj98_Index             0x0376F6u
#define Ani_TurtloidShot        0x037B50u
#define Ani_CluckerShot         0x0395A8u
#define Ani_SpinyShot           0x038CC4u
#define Ani_WallTurretShot      0x03BA40u

enum { o_move = 0x2A };

static void move_animated(uint32_t scripts)
{
    call_routine(S2_ObjectMove);
    animate(scripts);
}

void abi_Obj98(void)
{
    uint32_t t = indexed(Obj98_Index, A[0] + o_routine);
    switch (t) {
    case 0x0376FA: jump_routine(LoadSubObject); return;
    case 0x0376FE: break;
    default: jump_routine(t); return;
    }
    if (!on_screen(A[0])) {
        jump_routine(S2_DeleteObject);
        return;
    }
    A[1] = m68k_rd32(A[0] + o_move);
    t = A[1] & 0xFFFFFFu;
    switch (t) {
    case 0x037710:                                  /* Obj98_NebulaBombFall */
        bchg_m8(A[0] + o_art_tile, 5);
        call_routine(S2_ObjectMoveAndFall);
        break;
    case 0x03771A: move_animated(Ani_TurtloidShot); break;
    case 0x037728:                                  /* Obj98_CoconutFall */
        add_m16(A[0] + o_y_vel, 0x20);
        call_routine(S2_ObjectMove);
        break;
    case 0x037734: move_animated(Ani_CluckerShot); break;
    case 0x037742:                                  /* Obj98_SpinyShotFall */
        add_m16(A[0] + o_y_vel, 0x20);
        move_animated(Ani_SpinyShot);
        break;
    case 0x037756: move_animated(Ani_WallTurretShot); break;
    default: call_routine(t); break;
    }
    jump_routine(S2_MarkObjGone);
}
