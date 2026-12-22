/*
 * clucker.c - Sonic 2's object AE: Wing Fortress' Clucker, the chicken turret on a cloud
 * (s2disasm ObjAE; REV01): out when a player comes near, then a shot (object 98) every
 * 64 frames and its animations.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 39452-39576).
 */
#include "objops.h"

#define ObjAE_Index             0x039460u
#define Ani_objAE_a             0x03958Au
#define Ani_objAE_b             0x039596u
#define Ani_objAE_c             0x0395A2u
#define Obj98_CluckerShotMove   0x037734u

enum { o_time = 0x2A };

/* The frame, the animation and its times at once */
static void start_frame(uint8_t frame)
{
    A[1] = A[0] + o_mapping_frame;
    clr32(A[1]);
    clr16(A[1] + 4);
    mv8(A[1], frame);
}

static void shoot(void)
{
    call_routine(S2_AllocateObjectAfterCurrent);
    if (!f_eq()) return;
    uint32_t a0 = A[0], a1 = A[1];
    mv8(a1 + o_id, 0x98);
    mv8(a1 + o_mapping_frame, 0x0D);
    mv8(a1 + o_subtype, 0x46);
    mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
    mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
    add_m16(a1 + o_y_pos, 0x0B);
    move_w(D(0), 0xFE00);
    move_w(D(1), 0xFFF8);
    if (btst(m68k_rd8(a0 + o_render_flags), 0)) {
        neg_w(D(0));
        neg_w(D(1));
    }
    mv16(a1 + o_x_vel, lo_w(M68K.d[0]));
    add_m16(a1 + o_x_pos, lo_w(M68K.d[1]));
    A[2] = Obj98_CluckerShotMove;
    mv32(a1 + o_time, A[2]);
}

void abi_ObjAE(void)
{
    uint32_t t = indexed(ObjAE_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x03946E:
        call_routine(LoadSubObject);
        mv8(a0 + o_mapping_frame, 0x15);
        if (btst(m68k_rd8(a0 + o_render_flags), 0)) bset_m8(a0 + o_status, 0);
        return;
    case 0x039488:
        call_routine(Obj_GetOrientationToPlayer);
        add_w(D(2), 0x80);
        cmp_w(M68K.d[2], 0x100);
        if (f_cs()) addi_m8(a0 + o_routine, 2);
        break;
    case 0x0394A2:                                  /* out of the cloud */
        move_b(D(2), m68k_rd8(a0 + o_routine));
        animate(Ani_objAE_a);
        cmp_b(M68K.d[2], m68k_rd8(a0 + o_routine));
        if (f_eq()) break;
        start_frame(8);
        mv8(a0 + o_collision_flags, 6);
        break;
    case 0x0394D2: animate(Ani_objAE_b); break;
    case 0x0394E0:
        if (tst8(a0 + o_time) != 0) {
            subi_m8(a0 + o_time, 1);
            break;
        }
        addi_m8(a0 + o_routine, 2);
        start_frame(0x0B);
        shoot();
        break;
    case 0x039508: animate(Ani_objAE_c); break;
    case 0x039516:
        mv8(a0 + o_routine, 8);
        mv8(a0 + o_time, 0x40);
        break;
    default: jump_routine(t); return;
    }
    jump_routine(S2_MarkObjGone);
}
