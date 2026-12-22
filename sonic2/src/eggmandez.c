/*
 * eggmandez.c - Sonic 2's object C6: Eggman in Death Egg, waiting, running away and jumping
 * into the robot, the wall in his way, and what he sheds as he runs (s2disasm ObjC6; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 3CED0-3D0B2).
 */
#include "objops.h"

#define ObjC6_Index             0x03CEDEu
#define ObjC6_State2_States     0x03CF06u
#define ObjC6_State3_States     0x03D044u
#define ObjC6_Child             0x03D0D0u
#define ObjC6_Child2            0x03D0D4u
#define Ani_objC6               0x03D0D8u
#define Ani_objC6_b             0x03D0E6u
#define DEZ_Eggman              W(0xF660)

enum { o_timer = 0x2A, o_parent = 0x2C };

/* loc_3D00C */
static void shed(void)
{
    A[2] = ObjC6_Child2;
    call_routine(LoadChildObject);
    uint32_t a1 = A[1];
    mv8(a1 + o_subtype, 0xAA);
    mv8(a1 + o_mapping_frame, 5);
    mv16(a1 + o_x_vel, 0xFF00);
    sub_m16(a1 + o_y_pos, 0x18);
    mv16(a1 + o_timer, 8);
}

static void run(void)
{
    uint32_t a0 = A[0];
    cmp_m16(a0 + o_x_pos, 0x810);
    if (f_cs()) {
        call_routine(Obj_GetOrientationToPlayer);
        add_w(D(2), 0x50);
        cmp_w(M68K.d[2], 0xA0);
        if (f_cs()) {
            move_w(D(0), m68k_rd16(A[1] + o_x_pos));
            add_w(D(0), 0x50);
            mv16(a0 + o_x_pos, lo_w(M68K.d[0]));
        }
        sub_m16(a0 + o_timer, 1);
        if (f_mi()) {
            mv16(a0 + o_timer, 0x20);
            shed();
        }
        call_routine(S2_ObjectMove);
        animate(Ani_objC6);
        return;
    }
    mv8(a0 + o_mapping_frame, 2);
    clr16(a0 + o_x_vel);
    if (!on_screen(a0)) return;
    addi_m8(a0 + o_routine_secondary, 2);
    mv16(a0 + o_x_vel, 0x80);
    mv16(a0 + o_y_vel, 0xFE00);
    mv8(a0 + o_mapping_frame, 2);
    mv16(a0 + o_timer, 0x50);
    bset_m8(a0 + o_status, 3);
}

static void eggman(void)
{
    uint32_t t = indexed(ObjC6_State2_States, A[0] + o_routine_secondary);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x03CF10:
        addi_m8(a0 + o_routine_secondary, 2);
        A[2] = ObjC6_Child;
        call_routine(LoadChildObject);
        mv16(A[1] + o_x_pos, 0x3F8);
        mv16(A[1] + o_y_pos, 0x160);
        mv16(DEZ_Eggman, lo_w(a0));
        break;
    case 0x03CF32:
        call_routine(Obj_GetOrientationToPlayer);
        add_w(D(2), 0x5C);
        cmp_w(M68K.d[2], 0xB8);
        if (!f_cs()) break;
        addi_m8(a0 + o_routine_secondary, 2);
        mv16(a0 + o_timer, 0x18);
        mv8(a0 + o_mapping_frame, 1);
        break;
    case 0x03CF58:
        sub_m16(a0 + o_timer, 1);
        if (!f_mi()) break;
        addi_m8(a0 + o_routine_secondary, 2);
        bset_m8(a0 + o_status, 2);
        mv16(a0 + o_x_vel, 0x200);
        mv16(a0 + o_timer, 0x10);
        break;
    case 0x03CF7C: run(); break;
    case 0x03CFF6:
        sub_m16(a0 + o_timer, 1);
        if (f_mi()) {
            jump_routine(S2_DeleteObject);
            return;
        }
        add_m16(a0 + o_y_vel, 0x10);
        call_routine(S2_ObjectMove);
        break;
    default: jump_routine(t); return;
    }
    jump_routine(S2_DisplaySprite);
}

/* loc_3D086 */
static void solid(void)
{
    uint16_t x = m68k_rd16(A[0] + o_x_pos);
    move_w(D(1), 0x13);
    move_w(D(2), 0x20);
    move_w(D(3), 0x20);
    move_w(D(4), x);
    call_routine(S2_SolidObject);
}

static void wall(void)
{
    uint32_t t = indexed(ObjC6_State3_States, A[0] + o_routine_secondary);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x03D04A:
        movea_w(1, m68k_rd16(a0 + o_parent));
        if (!btst(m68k_rd8(A[1] + o_status), 2)) solid();
        else addi_m8(a0 + o_routine_secondary, 2);
        break;
    case 0x03D066:
        solid();
        animate(Ani_objC6_b);
        break;
    case 0x03D078:
        A[1] = MainCharacter;
        bclr_m8(A[1] + o_status, 5);
        jump_routine(S2_DeleteObject);
        return;
    default: jump_routine(t); return;
    }
    jump_routine(S2_DisplaySprite);
}

void abi_ObjC6(void)
{
    uint32_t t = indexed(ObjC6_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x03CEE6:
        call_routine(LoadSubObject);
        move_b(D(0), m68k_rd8(a0 + o_subtype));
        sub_b(D(0), 0xA4);
        mv8(a0 + o_routine, lo_b(M68K.d[0]));
        break;
    case 0x03CEF8: eggman(); break;
    case 0x03D036: wall(); break;
    case 0x03D09C:
        sub_m16(a0 + o_timer, 1);
        if (f_mi()) {
            jump_routine(S2_DeleteObject);
            break;
        }
        add_m16(a0 + o_y_vel, 0x10);
        call_routine(S2_ObjectMove);
        jump_routine(S2_MarkObjGone);
        break;
    default: jump_routine(t); break;
    }
}
