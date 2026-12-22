/*
 * coconuts.c - Sonic 2's object 9D: Coconuts, Emerald Hill's monkey (s2disasm Obj9D; REV01,
 * fixBugs = 0). Init (the sub-object data), idle (facing the nearer player; one within $60
 * pixels for its attack count makes it throw, else it climbs when its timer ends), climbing
 * (the speed and time from a table of six steps), and throwing: the hand up for 8 frames, the
 * coconut (object 98) made and the hand down for 8 more, then climbing again.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 37BFA-37D7E).
 */
#include "objops.h"

#define Obj9D_Index                 0x037C08u
#define Obj9D_ClimbData             0x037CA2u
#define Obj9D_ThrowingStates        0x037CE6u
#define Obj9D_ThrowData             0x037D76u
#define Ani_obj09                   0x037D88u
#define Obj98_CoconutFall           0x037728u
#define LoadSubObject               0x0365F4u
#define Obj_GetOrientationToPlayer  0x0366D6u
#define JmpTo19_AllocateObject      0x03EA4Eu
#define JmpTo39_MarkObjGone         0x03EA54u
#define JmpTo25_AnimateSprite       0x03EA6Cu
#define JmpTo26_ObjectMove          0x03EAC0u

enum { o_timer = 0x2A, o_climb_index = 0x2C, o_attack_timer = 0x2E };

/* Obj9D_SetClimbingDirection: the next step's speed and time */
static void set_climbing(void)
{
    uint32_t a0 = A[0];
    move_w(D(0), m68k_rd16(a0 + o_climb_index));
    cmp_w(M68K.d[0], 0x0C);
    if (!f_cs()) moveq(D(0), 0);
    A[1] = Obj9D_ClimbData + idx(M68K.d[0]);
    add_w(D(0), 2);
    mv16(a0 + o_climb_index, lo_w(M68K.d[0]));
    mv8(a0 + o_y_vel, m68k_rd8(A[1]++));
    mv8(a0 + o_timer, m68k_rd8(A[1]++));
}

static void idle(void)
{
    call_routine(Obj_GetOrientationToPlayer);
    uint32_t a0 = A[0];
    bclr_m8(a0 + o_render_flags, 0);
    bclr_m8(a0 + o_status, 0);
    tst_w(M68K.d[0]);
    if (!f_eq()) {
        bset_m8(a0 + o_render_flags, 0);
        bset_m8(a0 + o_status, 0);
    }
    add_w(D(2), 0x60);
    cmp_w(M68K.d[2], 0xC0);
    if (f_cs()) {                                   /* a player near */
        if (tst8(a0 + o_attack_timer) == 0) {       /* Obj9D_StartThrowing */
            mv8(a0 + o_routine, 6);
            mv8(a0 + o_mapping_frame, 1);
            mv8(a0 + o_timer, 8);
            mv8(a0 + o_attack_timer, 0x20);
            jump_routine(JmpTo39_MarkObjGone);
            return;
        }
        subi_m8(a0 + o_attack_timer, 1);
    }
    subi_m8(a0 + o_timer, 1);
    if (f_mi()) {                                   /* Obj9D_StartClimbing */
        addi_m8(a0 + o_routine, 2);
        set_climbing();
    }
    jump_routine(JmpTo39_MarkObjGone);
}

static void climbing(void)
{
    uint32_t a0 = A[0];
    subi_m8(a0 + o_timer, 1);
    if (f_eq()) {                                   /* Obj9D_StopClimbing */
        subi_m8(a0 + o_routine, 2);
        mv8(a0 + o_timer, 0x10);
    } else {
        call_routine(JmpTo26_ObjectMove);
        A[1] = Ani_obj09;
        call_routine(JmpTo25_AnimateSprite);
    }
    jump_routine(JmpTo39_MarkObjGone);
}

/* Obj9D_CreateCoconut */
static void create_coconut(void)
{
    call_routine(JmpTo19_AllocateObject);
    if (!f_eq()) return;
    uint32_t a0 = A[0], a1 = A[1];
    mv8(a1 + o_id, 0x98);
    mv8(a1 + o_mapping_frame, 3);
    mv8(a1 + o_subtype, 0x20);
    mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
    mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
    add_m16(a1 + o_y_pos, 0xFFF3);
    moveq(D(0), 0);
    if (!btst(m68k_rd8(a0 + o_render_flags), 0)) moveq(D(0), 4);
    A[2] = Obj9D_ThrowData + idx(M68K.d[0]);
    move_w(D(0), m68k_rd16(A[2]));
    A[2] += 2;
    add_m16(a1 + o_x_pos, lo_w(M68K.d[0]));
    mv16(a1 + o_x_vel, m68k_rd16(A[2]));
    mv16(a1 + o_y_vel, 0xFF00);
    A[2] = Obj98_CoconutFall;
    mv32(a1 + 0x2A, A[2]);
}

static void throwing(void)
{
    uint32_t a0 = A[0], t = indexed(Obj9D_ThrowingStates, a0 + o_routine_secondary);
    switch (t) {
    case 0x037CEA:                                  /* the hand raised */
        subi_m8(a0 + o_timer, 1);
        if (!f_mi()) break;
        addi_m8(a0 + o_routine_secondary, 2);
        mv8(a0 + o_timer, 8);
        mv8(a0 + o_mapping_frame, 2);
        create_coconut();
        break;
    case 0x037D06:                                  /* lowered */
        subi_m8(a0 + o_timer, 1);
        if (!f_mi()) break;
        clr8(a0 + o_routine_secondary);
        mv8(a0 + o_routine, 4);
        mv8(a0 + o_timer, 8);
        set_climbing();
        break;
    default: call_routine(t); break;
    }
    jump_routine(JmpTo39_MarkObjGone);
}

void abi_Obj9D(void)
{
    uint32_t t = indexed(Obj9D_Index, A[0] + o_routine);
    switch (t) {
    case 0x037C10:                                  /* Init */
        call_routine(LoadSubObject);
        mv8(A[0] + o_timer, 0x10);
        break;
    case 0x037C1C: idle(); break;
    case 0x037CAE: climbing(); break;
    case 0x037CD4: throwing(); break;
    default: jump_routine(t); break;
    }
}
