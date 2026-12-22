/*
 * spiny.c - Sonic 2's objects A5 and A6: Spiny, Chemical Plant's, on the floor and on a wall
 * (s2disasm ObjA5 / ObjA6; REV01). Going to and fro, and when a player is within $60 pixels
 * (and its rest is over) shooting a spike, an object 98: up toward Sonic from the floor,
 * straight from the wall.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 38AEA-38CAE).
 */
#include "objops.h"

#define ObjA5_Index             0x038AF8u
#define ObjA6_Index             0x038B94u
#define Ani_objA5               0x038CB8u
#define Ani_objA6               0x038CBEu
#define Obj98_SpinyShotFall     0x037742u

enum { o_left = 0x2A, o_rest = 0x2B, o_move = 0x2A };

/* loc_38C22 / loc_38C6E */
static void shoot(bool wall)
{
    call_routine(S2_AllocateObjectAfterCurrent);
    if (!f_eq()) return;
    uint32_t a0 = A[0], a1 = A[1];
    mv8(a1 + o_id, 0x98);
    mv8(a1 + o_mapping_frame, 6);
    mv8(a1 + o_subtype, 0x34);
    mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
    mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
    if (wall) {
        move_w(D(1), 0x300);
        if (btst(m68k_rd8(a0 + o_render_flags), 0)) neg_w(D(1));
    } else {
        mv16(a1 + o_y_vel, 0xFD00);
        move_w(D(1), 0x100);
        A[2] = MainCharacter;
        move_w(D(0), m68k_rd16(a0 + o_x_pos));
        cmp_w(M68K.d[0], m68k_rd16(A[2] + o_x_pos));
        if (!f_cs()) neg_w(D(1));
    }
    mv16(a1 + o_x_vel, lo_w(M68K.d[1]));
    A[2] = Obj98_SpinyShotFall;
    mv32(a1 + o_move, A[2]);
}

static void spiny(uint32_t index, uint32_t speed, uint8_t frame, uint32_t scripts, bool wall)
{
    uint32_t t = indexed(index, A[0] + o_routine);
    uint32_t a0 = A[0];
    bool seen = false;
    switch (t) {
    case 0x038AFE: case 0x038B9A:
        call_routine(LoadSubObject);
        mv16(A[0] + speed, 0xFFC0);
        mv16(A[0] + o_left, 0x80);
        return;
    case 0x038B10: case 0x038BAC:                   /* to and fro */
        if (tst8(a0 + o_rest) != 0) {
            subi_m8(a0 + o_rest, 1);
        } else {
            call_routine(Obj_GetOrientationToPlayer);
            add_w(D(2), 0x60);
            cmp_w(M68K.d[2], 0xC0);
            seen = f_cs();
        }
        if (seen) {
            addi_m8(a0 + o_routine, 2);
            mv8(a0 + o_rest, 0x28);
            mv8(a0 + o_mapping_frame, frame);
            break;
        }
        subi_m8(a0 + o_left, 1);
        if (f_eq()) {
            mv16(a0 + o_left, 0x80);
            neg_m16(a0 + speed);
        }
        call_routine(S2_ObjectMove);
        animate(scripts);
        break;
    case 0x038B62: case 0x038BFE:                   /* shooting */
        subi_m8(a0 + o_rest, 1);
        if (f_mi()) {
            subi_m8(a0 + o_routine, 2);
            mv8(a0 + o_rest, 0x40);
            break;
        }
        cmp_m8(a0 + o_rest, 0x14);
        if (f_eq()) shoot(wall);
        break;
    default: jump_routine(t); return;
    }
    jump_routine(S2_MarkObjGone);
}

void abi_ObjA5(void) { spiny(ObjA5_Index, o_x_vel, 2, Ani_objA5, false); }
void abi_ObjA6(void) { spiny(ObjA6_Index, o_y_vel, 5, Ani_objA6, true); }
