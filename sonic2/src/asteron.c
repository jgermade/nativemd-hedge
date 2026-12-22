/*
 * asteron.c - Sonic 2's object A4: Asteron, Metropolis' exploding star (s2disasm ObjA4;
 * REV01). Init, waiting for a player within $60 x $40 pixels, choosing its way, moving $40
 * frames and exploding in five spikes (objects 98).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 3899C-38A90).
 */
#include "objops.h"

#define ObjA4_Index             0x0389AAu
#define word_38A1A              0x038A1Au
#define word_38A68              0x038A68u
#define Ani_objA4               0x038A90u

enum { o_timer = 0x2A };

/* The speed toward the player if between $10 and $60 pixels away (d), by its side (d0 / d1) */
static void toward(uint32_t *d, const uint32_t *side, uint32_t speed)
{
    tst_w(*d);
    if (f_mi()) neg_w(d);
    cmp_w(*d, 0x10);
    if (f_cs()) return;
    cmp_w(*d, 0x60);
    if (!f_cs()) return;
    mv16(speed, m68k_rd16(word_38A1A + idx(*side)));
    mv8(A[0] + o_routine, 6);
    mv8(A[0] + o_timer, 0x40);
}

void abi_ObjA4(void)
{
    uint32_t t = indexed(ObjA4_Index, A[0] + o_routine);
    switch (t) {
    case 0x0389B2: jump_routine(LoadSubObject); return;
    case 0x0389B6:
        call_routine(Obj_GetOrientationToPlayer);
        add_w(D(2), 0x60);
        cmp_w(M68K.d[2], 0xC0);
        if (!f_cs()) break;
        add_w(D(3), 0x40);
        cmp_w(M68K.d[3], 0x80);
        if (f_cs()) addi_m8(A[0] + o_routine, 2);
        break;
    case 0x0389DA:
        call_routine(Obj_GetOrientationToPlayer);
        toward(D(2), D(0), A[0] + o_x_vel);
        toward(D(3), D(1), A[0] + o_y_vel);
        break;
    case 0x038A2C:
        subi_m8(A[0] + o_timer, 1);
        if (!f_mi()) {
            call_routine(S2_ObjectMove);
            animate(Ani_objA4);
        } else {
            mv8(A[0] + o_id, 0x27);
            mv8(A[0] + o_routine, 2);
            move_b(D(2), 0x30);
            moveq(D(6), 4);
            A[2] = word_38A68;
            call_routine(Obj_CreateProjectiles);
        }
        break;
    default: jump_routine(t); return;
    }
    jump_routine(S2_MarkObjGone);
}
