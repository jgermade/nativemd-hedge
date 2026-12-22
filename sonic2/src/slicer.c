/*
 * slicer.c - Sonic 2's objects A1 and A2: Metropolis' Slicer and its two pincers, thrown at
 * the player and following them for two seconds (s2disasm ObjA1 / ObjA2; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 383B4-385BC).
 */
#include "objops.h"

#define ObjA1_Index             0x0383C2u
#define ObjA2_Index             0x0384B0u
#define ObjA2_StateIndex        0x0384F6u
#define ObjA2_acceleration      0x038516u
#define ObjA1_Pincer_Offsets    0x0385BCu
#define Ani_objA1               0x0385D4u
#define Ani_objA2               0x0385DAu

enum { o_time = 0x2A, o_parent = 0x2C, o_pincers = 0x3C };

static void init(void)
{
    call_routine(LoadSubObject);
    uint32_t a0 = A[0];
    move_w(D(0), 0xFFC0);
    if (btst(m68k_rd8(a0 + o_render_flags), 0)) neg_w(D(0));
    mv16(a0 + o_x_vel, lo_w(M68K.d[0]));
    mv8(a0 + o_y_radius, 0x10);
    mv8(a0 + o_x_radius, 0x10);
}

/* A player in front, within 128 pixels, not much above or below */
static bool sees_player(void)
{
    uint32_t a0 = A[0];
    if (!on_screen(a0)) return false;
    call_routine(Obj_GetOrientationToPlayer);
    if (btst(m68k_rd8(a0 + o_render_flags), 0)) sub_w(D(0), 2);
    tst_w(M68K.d[0]);
    if (!f_eq()) return false;
    add_w(D(2), 0x80);
    cmp_w(M68K.d[2], 0x100);
    if (!f_cs()) return false;
    add_w(D(3), 0x40);
    cmp_w(M68K.d[3], 0x80);
    return f_cs();
}

static void walk(void)
{
    uint32_t a0 = A[0];
    if (sees_player()) {
        addi_m8(a0 + o_routine, 4);
        mv8(a0 + o_mapping_frame, 3);
        mv8(a0 + o_time, 8);
        return;
    }
    call_routine(S2_ObjectMove);
    call_routine(S2_ObjCheckFloorDist);
    cmp_w(M68K.d[1], 0xFFF8);
    if (!f_lt()) {
        cmp_w(M68K.d[1], 0x0C);
        if (f_lt()) {
            add_m16(a0 + o_y_pos, lo_w(M68K.d[1]));
            animate(Ani_objA1);
            return;
        }
    }
    addi_m8(a0 + o_routine, 2);
    mv8(a0 + o_time, 0x3B);
}

static void load_pincers(void)
{
    A[2] = A[0] + o_pincers;
    moveq(D(1), 0);
    moveq(D(6), 1);
    do {
        call_routine(S2_AllocateObjectAfterCurrent);
        if (!f_eq()) return;
        uint32_t a0 = A[0], a1 = A[1];
        mv8(a1 + o_id, 0xA2);
        mv8(a1 + o_subtype, 0x2A);
        mv8(a1 + o_render_flags, m68k_rd8(a0 + o_render_flags));
        mv8(a1 + o_mapping_frame, 5);
        mv8(a1 + o_priority, 4);
        mv16(a1 + o_time, 0x78);
        mv16(a1 + o_parent, lo_w(a0));
        mv16(A[2], lo_w(a1));
        A[2] += 2;
        move_w(D(0), 0xFE00);
        if (btst(m68k_rd8(a1 + o_render_flags), 0)) {
            neg_w(D(0));
            bset_m8(a1 + o_status, 0);
        }
        mv16(a1 + o_x_vel, lo_w(M68K.d[0]));
        A[3] = ObjA1_Pincer_Offsets + idx(M68K.d[1]);
        move_b(D(0), m68k_rd8(A[3]));
        A[3] += 1;
        ext_w(D(0));
        if (btst(m68k_rd8(a1 + o_render_flags), 0)) neg_w(D(0));
        add_w(D(0), m68k_rd16(a0 + o_x_pos));
        mv16(a1 + o_x_pos, lo_w(M68K.d[0]));
        move_b(D(0), m68k_rd8(A[3]));
        A[3] += 1;
        ext_w(D(0));
        add_w(D(0), m68k_rd16(a0 + o_y_pos));
        mv16(a1 + o_y_pos, lo_w(M68K.d[0]));
        add_w(D(1), 2);
    } while (dbra(D(6)));
}

void abi_ObjA1(void)
{
    uint32_t t = indexed(ObjA1_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x0383CC: init(); return;
    case 0x0383F0: walk(); break;
    case 0x038466:                                  /* at the edge: waiting, then back */
        subi_m8(a0 + o_time, 1);
        if (!f_mi()) break;
        subi_m8(a0 + o_routine, 2);
        neg_m16(a0 + o_x_vel);
        bchg_m8(a0 + o_status, 0);
        break;
    case 0x038482:
        subi_m8(a0 + o_time, 1);
        if (!f_mi()) break;
        addi_m8(a0 + o_routine, 2);
        mv8(a0 + o_mapping_frame, 4);
        load_pincers();
        break;
    case 0x03849E: break;
    default: jump_routine(t); return;
    }
    jump_routine(S2_MarkObjGone);
}

/* Toward the player, no faster than 2 pixels a frame */
static void follow(void)
{
    uint32_t a0 = A[0];
    call_routine(Obj_GetOrientationToPlayer);
    move_w(D(2), m68k_rd16(ObjA2_acceleration + idx(M68K.d[0])));
    add_m16(a0 + o_x_vel, lo_w(M68K.d[2]));
    move_w(D(2), m68k_rd16(ObjA2_acceleration + idx(M68K.d[1])));
    add_m16(a0 + o_y_vel, lo_w(M68K.d[2]));
    move_w(D(0), 0x200);
    move_w(D(1), M68K.d[0]);
    jump_routine(Obj_CapSpeed);
}

static void finish_pincer(void)
{
    animate(Ani_objA2);
    jump_routine(S2_MarkObjGone);
}

static void fall(void)
{
    sub_m16(A[0] + o_time, 1);
    if (f_mi()) {
        jump_routine(S2_DeleteObject);
        return;
    }
    call_routine(S2_ObjectMoveAndFall);
    finish_pincer();
}

void abi_ObjA2(void)
{
    uint32_t t = indexed(ObjA2_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x0384B6:
        call_routine(LoadSubObject);
        jump_routine(S2_MarkObjGone);
        break;
    case 0x0384BE:
        if (!on_screen(a0)) {
            jump_routine(S2_DeleteObject);
            break;
        }
        sub_m16(a0 + o_time, 1);
        if (!f_mi()) {
            movea_w(1, m68k_rd16(a0 + o_parent));
            cmp_m8(A[1], 0xA1);
            if (f_eq()) {
                t = indexed(ObjA2_StateIndex, a0 + o_routine_secondary);
                if (t == 0x0384F8) follow();
                else call_routine(t);
                call_routine(S2_ObjectMove);
                finish_pincer();
                break;
            }
        }
        addi_m8(a0 + o_routine, 2);                 /* the time over, or Slicer gone */
        mv16(a0 + o_time, 0x60);
        /* fall through */
    case 0x038524: fall(); break;
    default: jump_routine(t); break;
    }
}
