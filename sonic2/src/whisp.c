/*
 * whisp.c - Sonic 2's object 8C: Whisp, Aquatic Ruin's blowfly (s2disasm Obj8C; REV01):
 * waiting until seen, going after the nearest player four times, a rest in between, then
 * flying away.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 36924-36A3E).
 */
#include "objops.h"

#define Obj8C_Index             0x036932u
#define Obj8C_MovementDeltas    0x0369F4u
#define Ani_obj8C               0x036A48u
#define RNG_seed                W(0xF636)

enum { o_timer = 0x2A, o_attacks = 0x2B };

static void show(void)
{
    animate(Ani_obj8C);
    jump_routine(S2_MarkObjGone);
}

static void fly_away(void)
{
    call_routine(S2_ObjectMove);
    show();
}

static void chase(void)
{
    uint32_t a0 = A[0];
    subi_m8(a0 + o_timer, 1);
    if (f_mi()) {
        mv8(a0 + o_routine, 6);
        call_routine(S2_RandomNumber);
        M68K.d[0] = m68k_rd32(RNG_seed);
        and_b(D(0), 0x1F);
        mv8(a0 + o_timer, lo_b(M68K.d[0]));
        call_routine(Obj_MoveStop);
        show();
        return;
    }
    call_routine(Obj_GetOrientationToPlayer);
    bclr_m8(a0 + o_status, 0);
    tst_w(M68K.d[0]);
    if (!f_eq()) bset_m8(a0 + o_status, 0);
    move_w(D(2), m68k_rd16(Obj8C_MovementDeltas + idx(M68K.d[0])));
    add_m16(a0 + o_x_vel, lo_w(M68K.d[2]));
    move_w(D(2), m68k_rd16(Obj8C_MovementDeltas + idx(M68K.d[1])));
    add_m16(a0 + o_y_vel, lo_w(M68K.d[2]));
    move_w(D(0), 0x200);
    move_w(D(1), M68K.d[0]);
    call_routine(Obj_CapSpeed);
    call_routine(S2_ObjectMove);
    show();
}

/* loc_36970 */
static void attack(void)
{
    uint32_t a0 = A[0];
    subi_m8(a0 + o_attacks, 1);
    if (!f_mi()) {
        mv8(a0 + o_routine, 4);
        mv16(a0 + o_y_vel, 0xFF00);
        mv8(a0 + o_timer, 0x60);
        chase();
        return;
    }
    mv8(a0 + o_routine, 8);
    bclr_m8(a0 + o_status, 0);
    clr16(a0 + o_y_vel);
    mv16(a0 + o_x_vel, 0xFE00);
    mv16(a0 + o_y_vel, 0xFE00);
    fly_away();
}

void abi_Obj8C(void)
{
    uint32_t t = indexed(Obj8C_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x03693C:
        call_routine(LoadSubObject);
        mv8(a0 + o_timer, 0x10);
        mv8(a0 + o_attacks, 4);
        break;
    case 0x03694E:
        if (on_screen(a0)) attack();
        else show();
        break;
    case 0x036958:
        subi_m8(a0 + o_timer, 1);
        if (f_mi()) attack();
        else show();
        break;
    case 0x0369A8: chase(); break;
    case 0x036A26: fly_away(); break;
    default: jump_routine(t); break;
    }
}
