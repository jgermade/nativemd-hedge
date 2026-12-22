/*
 * aquis.c - Sonic 2's object 50: Aquis, Oil Ocean's seahorse, its wing and its shots (s2disasm
 * Obj50; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 2CCC8-2CF6C).
 */
#include "objops.h"

#define Obj50_Index             0x02CCD6u
#define Obj50_States            0x02CDC2u
#define Obj50_Speeds            0x02CEE6u
#define Ani_obj50               0x02CF6Cu
#define Obj50_MapUnc_2CF94      0x02CF94u
#define Water_Level_1           W(0xF646)

enum { o_y_start = 0x2A, o_shot = 0x2D, o_shots = 0x2E, o_first = 0x30, o_time_a = 0x32, o_time_b = 0x34,
       o_other = 0x36, o_water = 0x3A, o_timer = 0x3C };

/* A part of it at its place, in a1 */
static void part(uint8_t routine)
{
    uint32_t a0 = A[0], a1 = A[1];
    mv8(a1 + o_id, 0x50);
    mv8(a1 + o_routine, routine);
    mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
    mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
}

static void part_look(uint8_t priority)
{
    uint32_t a1 = A[1];
    mv32(a1 + o_mappings, Obj50_MapUnc_2CF94);
    mv16(a1 + o_art_tile, 0x2500);
    ori_m8(a1 + o_render_flags, 4);
    mv8(a1 + o_priority, priority);
}

static void init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv32(a0 + o_mappings, Obj50_MapUnc_2CF94);
    mv16(a0 + o_art_tile, 0x2500);
    ori_m8(a0 + o_render_flags, 4);
    mv8(a0 + o_collision_flags, 0x0A);
    mv8(a0 + o_priority, 4);
    mv8(a0 + o_width_pixels, 0x10);
    mv16(a0 + o_x_vel, 0xFF00);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    move_b(D(1), M68K.d[0]);
    and_w(D(1), 0xF0);
    lsl_w(D(1), 4);
    mv16(a0 + o_shots, lo_w(M68K.d[1]));
    mv16(a0 + o_first, lo_w(M68K.d[1]));
    and_w(D(0), 0x0F);
    lsl_w(D(0), 4);
    sub_w(D(0), 1);
    mv16(a0 + o_time_a, lo_w(M68K.d[0]));
    mv16(a0 + o_time_b, lo_w(M68K.d[0]));
    mv16(a0 + o_y_start, m68k_rd16(a0 + o_y_pos));
    mv16(a0 + o_water, m68k_rd16(Water_Level_1));
    mv8(a0 + o_shots, 3);
    call_routine(S2_AllocateObject);
    if (!f_eq()) return;
    uint32_t a1 = A[1];
    part(4);
    add_m16(a1 + o_x_pos, 0x0A);
    add_m16(a1 + o_y_pos, 0xFFFA);
    part_look(3);
    mv8(a1 + o_status, m68k_rd8(a0 + o_status));
    mv8(a1 + o_anim, 3);
    mv32(a0 + o_other, a1);
    mv32(a1 + o_other, a0);
    bset_m8(a0 + o_status, 6);
}

/* Obj50_FollowPlayer: after the player for a time, then still */
static void follow(void)
{
    uint32_t a0 = A[0];
    subi_m8(a0 + o_timer, 1);
    if (f_mi()) {
        addi_m8(a0 + o_routine_secondary, 2);
        mv8(a0 + o_timer, 0x20);
        jump_routine(Obj_MoveStop);
        return;
    }
    call_routine(Obj_GetOrientationToPlayer);
    bclr_m8(a0 + o_status, 0);
    tst_w(M68K.d[0]);
    if (!f_eq()) bset_m8(a0 + o_status, 0);
    move_w(D(2), m68k_rd16(Obj50_Speeds + idx(M68K.d[0])));
    add_m16(a0 + o_x_vel, lo_w(M68K.d[2]));
    move_w(D(2), m68k_rd16(Obj50_Speeds + idx(M68K.d[1])));
    add_m16(a0 + o_y_vel, lo_w(M68K.d[2]));
    move_w(D(0), 0x100);
    move_w(D(1), M68K.d[0]);
    call_routine(Obj_CapSpeed);
    jump_routine(S2_ObjectMove);
}

/* Once shot, waits for the next; after three it goes away */
static void wait_shot(void)
{
    uint32_t a0 = A[0];
    subi_m8(a0 + o_timer, 1);
    if (!f_mi()) return;
    subi_m8(a0 + o_shots, 1);
    if (f_mi()) {
        mv8(a0 + o_routine_secondary, 6);
        mv16(a0 + o_x_vel, 0xFE00);
        clr16(a0 + o_y_vel);
        return;
    }
    subi_m8(a0 + o_routine_secondary, 2);
    mv16(a0 + o_y_vel, 0xFF00);
    mv8(a0 + o_timer, 0x80);
    clr8(a0 + o_shot);
}

/* At a player below it */
static void shoot(void)
{
    uint32_t a0 = A[0];
    if (tst8(a0 + o_shot) != 0) return;
    st8(a0 + o_shot);
    call_routine(Obj_GetOrientationToPlayer);
    tst_w(M68K.d[1]);
    if (f_eq()) return;
    cmp_w(M68K.d[1], 0xFFF0);
    if (!f_cs()) return;
    call_routine(S2_AllocateObject);
    if (!f_eq()) return;
    uint32_t a1 = A[1];
    part(6);
    part_look(3);
    mv8(a1 + o_collision_flags, 0x98);
    mv8(a1 + o_anim, 2);
    move_w(D(0), 0x0A);
    move_w(D(1), 0x10);
    move_w(D(2), 0xFD00);
    if (btst(m68k_rd8(a0 + o_status), 0)) {
        neg_w(D(1));
        neg_w(D(2));
    }
    sub_m16(a1 + o_y_pos, lo_w(M68K.d[0]));
    sub_m16(a1 + o_x_pos, lo_w(M68K.d[1]));
    mv16(a1 + o_x_vel, lo_w(M68K.d[2]));
    mv16(a1 + o_y_vel, 0x200);
}

/* Obj50_ControlWing */
static void place_wing(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0x0A);
    moveq(D(1), -6);
    A[1] = m68k_rd32(a0 + o_other);
    uint32_t a1 = A[1];
    mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
    mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
    mv8(a1 + o_status, m68k_rd8(a0 + o_status));
    mv8(a1 + o_respawn_index, m68k_rd8(a0 + o_respawn_index));
    mv8(a1 + o_render_flags, m68k_rd8(a0 + o_render_flags));
    if (btst(m68k_rd8(a1 + o_status), 0)) neg_w(D(0));
    add_m16(a1 + o_x_pos, lo_w(M68K.d[0]));
    add_m16(a1 + o_y_pos, lo_w(M68K.d[1]));
}

static void wing(void)
{
    A[1] = m68k_rd32(A[0] + o_other);
    if (tst8(A[1]) != 0) {
        cmp_m8(A[1], 0x50);
        if (f_eq() && !btst(m68k_rd8(A[1] + o_status), 7)) {
            animate(Ani_obj50);
            jump_routine(S2_DisplaySprite);
            return;
        }
    }
    jump_routine(S2_DeleteObject);
}

void abi_Obj50(void)
{
    uint32_t t = indexed(Obj50_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x02CCDE: init(); /* fall through */
    case 0x02CDA2: {
        animate(Ani_obj50);
        uint32_t s = indexed(Obj50_States, a0 + o_routine_secondary);
        switch (s) {
        case 0x02CE06:
            if (on_screen(a0)) addi_m8(a0 + o_routine_secondary, 2);
            break;
        case 0x02CE14: follow(); break;
        case 0x02CE1A:
            wait_shot();
            shoot();
            break;
        case 0x02CF2E: call_routine(S2_ObjectMove); break;
        default: call_routine(s); break;
        }
        place_wing();
        jump_routine(S2_MarkObjGone);
        break;
    }
    case 0x02CDCA: wing(); break;
    case 0x02CDF4:
        call_routine(S2_ObjectMove);
        animate(Ani_obj50);
        jump_routine(S2_MarkObjGone);
        break;
    default: jump_routine(t); break;
    }
}
