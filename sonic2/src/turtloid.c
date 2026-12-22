/*
 * turtloid.c - Sonic 2's objects 9A, 9B and 9C: Turtloid, Sky Chase's turtle, a platform; its
 * rider; and the flame of its jet, Balkiry's too (s2disasm Obj9A / Obj9B / Obj9C; REV01).
 * Turtloid flies until a player is within $80 pixels ahead, stops, its rider shoots, and goes
 * on.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 37936-37B32).
 */
#include "objops.h"

#define Obj9A_Index             0x037944u
#define Obj9A_Modes             0x03797Au
#define Obj9B_Index             0x037A14u
#define word_37A2C              0x037A2Cu
#define Obj9C_Index             0x037A90u
#define Ani_TurtloidJet         0x037B56u
#define Obj98_TurtloidShotMove  0x03771Au

enum { o_timer = 0x2A, o_move = 0x2A, o_other = 0x2C, o_scripts = 0x2E, o_parent_id = 0x32 };

/* loc_37A4A: the rider */
static void make_rider(void)
{
    call_routine(S2_AllocateObjectAfterCurrent);
    if (!f_eq()) return;
    uint32_t a0 = A[0], a1 = A[1];
    mv8(a1 + o_id, 0x9B);
    mv8(a1 + o_mapping_frame, 2);
    mv8(a1 + o_subtype, 0x18);
    mv16(a1 + o_other, lo_w(a0));
    mv16(a0 + o_other, lo_w(a1));
    mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
    add_m16(a1 + o_x_pos, 4);
    mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
    sub_m16(a1 + o_y_pos, 0x18);
}

/* The flame, its scripts the parent's */
void abi_loc_37ABE(void)
{
    call_routine(S2_AllocateObjectAfterCurrent);
    if (!f_eq()) return;
    uint32_t a0 = A[0], a1 = A[1];
    mv8(a1 + o_id, 0x9C);
    mv8(a1 + o_mapping_frame, 6);
    mv8(a1 + o_subtype, 0x1A);
    mv16(a1 + o_other, lo_w(a0));
    mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
    mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
    mv32(a1 + o_scripts, m68k_rd32(a0 + o_scripts));
    mv8(a1 + o_parent_id, m68k_rd8(a0 + o_id));
}

/* loc_37AF2 */
static void shoot(void)
{
    call_routine(S2_AllocateObject);
    if (!f_eq()) return;
    uint32_t a0 = A[0], a1 = A[1];
    mv8(a1 + o_id, 0x98);
    mv8(a1 + o_mapping_frame, 6);
    mv8(a1 + o_subtype, 0x1C);
    mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
    sub_m16(a1 + o_x_pos, 0x14);
    mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
    add_m16(a1 + o_y_pos, 0x0A);
    mv16(a1 + o_x_vel, 0xFF00);
    A[2] = Obj98_TurtloidShotMove;
    mv32(a1 + o_move, A[2]);
}

static void fly(void)
{
    uint32_t t = indexed(Obj9A_Modes, A[0] + o_routine_secondary);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x0379A0:
        call_routine(Obj_GetOrientationToPlayer);
        a0 = A[0];
        tst_w(M68K.d[0]);
        if (f_mi()) break;
        cmp_w(M68K.d[2], 0x80);
        if (!f_cs()) break;
        addi_m8(a0 + o_routine_secondary, 2);
        mv16(a0 + o_x_vel, 0);
        mv8(a0 + o_timer, 4);
        mv8(a0 + o_mapping_frame, 1);
        break;
    case 0x0379CA:
        subi_m8(a0 + o_timer, 1);
        if (!f_mi()) break;
        addi_m8(a0 + o_routine_secondary, 2);
        mv8(a0 + o_timer, 8);
        movea_w(1, m68k_rd16(a0 + o_other));
        mv8(A[1] + o_mapping_frame, 3);
        shoot();
        break;
    case 0x0379EA:
        subi_m8(a0 + o_timer, 1);
        if (!f_mi()) break;
        addi_m8(a0 + o_routine_secondary, 2);
        mv16(a0 + o_x_vel, 0xFF80);
        clr8(a0 + o_mapping_frame);
        movea_w(1, m68k_rd16(a0 + o_other));
        break;
    case 0x037A04: break;
    default: call_routine(t); break;
    }
    uint16_t x = m68k_rd16(A[0] + o_x_pos);         /* loc_37982 */
    call_routine(S2_ObjectMove);
    call_routine(loc_36776);
    move_w(D(1), 0x18);
    move_w(D(2), 8);
    move_w(D(3), 0x0E);
    move_w(D(4), x);
    call_routine(S2_PlatformObject);
    jump_routine(Obj_DeleteBehindScreen);
}

void abi_Obj9A(void)
{
    uint32_t t = indexed(Obj9A_Index, A[0] + o_routine);
    switch (t) {
    case 0x037948:
        call_routine(LoadSubObject);
        mv16(A[0] + o_x_vel, 0xFF80);
        make_rider();
        A[1] = Ani_TurtloidJet;
        mv32(A[0] + o_scripts, A[1]);
        abi_loc_37ABE();
        break;
    case 0x037964: fly(); break;
    default: jump_routine(t); break;
    }
}

void abi_Obj9B(void)
{
    uint32_t t = indexed(Obj9B_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x037A18: jump_routine(LoadSubObject); break;
    case 0x037A1C:
        movea_w(1, m68k_rd16(a0 + o_other));
        A[2] = word_37A2C;
        mv32(a0 + o_x_pos, m68k_rd32(A[1] + o_x_pos));
        mv32(a0 + o_y_pos, m68k_rd32(A[1] + o_y_pos));
        move_w(D(0), m68k_rd16(A[2]));
        add_m16(a0 + o_x_pos, lo_w(M68K.d[0]));
        move_w(D(0), m68k_rd16(A[2] + 2));
        A[2] += 4;
        add_m16(a0 + o_y_pos, lo_w(M68K.d[0]));
        jump_routine(Obj_DeleteBehindScreen);
        break;
    default: jump_routine(t); break;
    }
}

void abi_Obj9C(void)
{
    uint32_t t = indexed(Obj9C_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x037A94: jump_routine(LoadSubObject); break;
    case 0x037A98:
        movea_w(1, m68k_rd16(a0 + o_other));
        move_b(D(0), m68k_rd8(a0 + o_parent_id));
        cmp_b(M68K.d[0], m68k_rd8(A[1]));
        if (!f_eq()) {
            jump_routine(S2_DeleteObject);
            break;
        }
        mv32(a0 + o_x_pos, m68k_rd32(A[1] + o_x_pos));
        mv32(a0 + o_y_pos, m68k_rd32(A[1] + o_y_pos));
        animate(m68k_rd32(a0 + o_scripts));
        jump_routine(Obj_DeleteBehindScreen);
        break;
    default: jump_routine(t); break;
    }
}
