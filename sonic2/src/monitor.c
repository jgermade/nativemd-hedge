/*
 * monitor.c - Sonic 2's object 26: the monitors (s2disasm Obj26 and SolidObject_Monitor;
 * REV01): falling when hit from below, solid to who isn't rolling, broken by the touch code
 * (its icon an object 2E).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 12670-12854).
 */
#include "objops.h"

#define Obj26_Index             0x01267Eu
#define Ani_obj26               0x012CCEu
#define Obj26_MapUnc_12D36      0x012D36u
#define Object_Respawn_Table    W(0xFC00)
#define Two_player_mode         W(0xFFD8)

enum { o_parent = 0x3E };

/* Obj26_ChkOverEdge / Obj26_CharStandOn: the player at a1 on it, its bit in d6 */
static void ride(void)
{
    uint32_t a0 = A[0], a1 = A[1];
    move_w(D(2), M68K.d[1]);
    add_w(D(2), M68K.d[2]);
    if (!btst(m68k_rd8(a1 + o_status), 1)) {
        move_w(D(0), m68k_rd16(a1 + o_x_pos));
        sub_w(D(0), m68k_rd16(a0 + o_x_pos));
        add_w(D(0), M68K.d[1]);
        if (!f_mi()) {
            cmp_w(M68K.d[0], M68K.d[2]);
            if (f_cs()) {
                move_w(D(2), M68K.d[4]);
                call_routine(S2_MvSonicOnPtfm);
                moveq(D(4), 0);
                return;
            }
        }
    }
    bclr_m8(a1 + o_status, 3);
    bset_m8(a1 + o_status, 1);
    bclr_m8(a0 + o_status, M68K.d[6] & 7);
    moveq(D(4), 0);
}

/* SolidObject_Monitor_Sonic / _Tails: Tails goes through only against another player */
static void solid(bool tails)
{
    if (btst(m68k_rd8(A[0] + o_status), M68K.d[6] & 7)) {
        ride();
        return;
    }
    if (tails && tst16(Two_player_mode) == 0) {
        call_routine(S2_SolidObject_cont);
        return;
    }
    cmp_m8(A[1] + o_anim, 2);
    if (!f_eq()) call_routine(S2_SolidObject_cont);
}

static void monitor(void)
{
    uint32_t a0 = A[0];
    move_b(D(0), m68k_rd8(a0 + o_routine_secondary));
    if (!f_eq()) {
        call_routine(S2_ObjectMoveAndFall);
        call_routine(S2_ObjCheckFloorDist);
        tst_w(M68K.d[1]);
        if (f_mi()) {
            add_m16(a0 + o_y_pos, lo_w(M68K.d[1]));
            clr16(a0 + o_y_vel);
            clr8(a0 + o_routine_secondary);
        }
    }
    move_w(D(1), 0x1A);
    move_w(D(2), 0x0F);
    move_w(D(3), M68K.d[2]);
    add_w(D(3), 1);
    move_w(D(4), m68k_rd16(a0 + o_x_pos));
    A[1] = MainCharacter;
    moveq(D(6), 3);
    uint32_t d1 = M68K.d[1], d2 = M68K.d[2], d3 = M68K.d[3], d4 = M68K.d[4];
    solid(false);
    M68K.d[1] = d1;
    M68K.d[2] = d2;
    M68K.d[3] = d3;
    M68K.d[4] = d4;
    A[1] = Sidekick;
    moveq(D(6), 4);
    solid(true);
    animate(Ani_obj26);
    jump_routine(S2_MarkObjGone);
}

static void init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv8(a0 + o_y_radius, 0x0E);
    mv8(a0 + o_x_radius, 0x0E);
    mv32(a0 + o_mappings, Obj26_MapUnc_12D36);
    mv16(a0 + o_art_tile, 0x0680);
    call_routine(Adjust2PArtPointer);
    mv8(a0 + o_render_flags, 4);
    mv8(a0 + o_priority, 3);
    mv8(a0 + o_width_pixels, 0x0F);
    A[2] = Object_Respawn_Table;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_respawn_index));
    bclr_m8(A[2] + 2 + idx(M68K.d[0]), 7);
    if (btst(m68k_rd8(A[2] + 2 + idx(M68K.d[0])), 0)) {
        mv8(a0 + o_routine, 8);
        mv8(a0 + o_mapping_frame, 0x0B);
        return;
    }
    mv8(a0 + o_collision_flags, 0x46);
    mv8(a0 + o_anim, m68k_rd8(a0 + o_subtype));
    if (tst16(Two_player_mode) != 0) mv8(a0 + o_anim, 9);
    monitor();
}

static void break_it(void)
{
    uint32_t a0 = A[0];
    move_b(D(0), m68k_rd8(a0 + o_status));
    and_b(D(0), 0x78);
    if (!f_eq()) {
        move_b(D(1), M68K.d[0]);
        and_b(D(1), 0x28);
        if (!f_eq()) {
            andi_m8(MainCharacter + o_status, 0xD7);
            ori_m8(MainCharacter + o_status, 2);
        }
        and_b(D(0), 0x50);
        if (!f_eq()) {
            andi_m8(Sidekick + o_status, 0xD7);
            ori_m8(Sidekick + o_status, 2);
        }
    }
    clr8(a0 + o_status);
    addi_m8(a0 + o_routine, 2);
    mv8(a0 + o_collision_flags, 0);
    call_routine(S2_AllocateObject);
    if (f_eq()) {
        mv8(A[1] + o_id, 0x2E);
        mv16(A[1] + o_x_pos, m68k_rd16(a0 + o_x_pos));
        mv16(A[1] + o_y_pos, m68k_rd16(a0 + o_y_pos));
        mv8(A[1] + o_anim, m68k_rd8(a0 + o_anim));
        mv16(A[1] + o_parent, m68k_rd16(a0 + o_parent));
    }
    call_routine(S2_AllocateObject);
    if (f_eq()) {
        mv8(A[1] + o_id, 0x27);
        addi_m8(A[1] + o_routine, 2);
        mv16(A[1] + o_x_pos, m68k_rd16(a0 + o_x_pos));
        mv16(A[1] + o_y_pos, m68k_rd16(a0 + o_y_pos));
    }
    A[2] = Object_Respawn_Table;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_respawn_index));
    bset_m8(A[2] + 2 + idx(M68K.d[0]), 0);
    mv8(a0 + o_anim, 0x0A);
    jump_routine(S2_DisplaySprite);
}

void abi_Obj26(void)
{
    uint32_t t = indexed(Obj26_Index, A[0] + o_routine);
    switch (t) {
    case 0x012688: init(); break;
    case 0x0126FA: monitor(); break;
    case 0x0127BC: break_it(); break;
    case 0x012748:
        animate(Ani_obj26);
        jump_routine(S2_MarkObjGone);
        break;
    case 0x012752: jump_routine(S2_MarkObjGone); break;
    default: jump_routine(t); break;
    }
}
