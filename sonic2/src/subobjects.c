/*
 * subobjects.c - Sonic 2's routines shared by the badniks from object 8C on (s2disasm; REV01):
 * the object's data by its subtype, where the nearest player is, the speed's limits, the
 * children and projectiles, the checked animation and the deletion off screen.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 365F4-36628, 366D6-36924).
 */
#include "objops.h"

#define SubObjData_Index    0x036628u
#define Camera_X_pos_diff   W(0xF736)       /* as the scrolling levels keep it (Tornado_Velocity) */
#define Tornado_Velocity_Y  W(0xF738)

void abi_LoadSubObject(void)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[0] + o_subtype));
    abi_LoadSubObject_Part2();
}

/* d0: the offset in the index */
void abi_LoadSubObject_Part2(void)
{
    move_w(D(0), m68k_rd16(SubObjData_Index + idx(M68K.d[0])));
    A[1] = SubObjData_Index + idx(M68K.d[0]);
    abi_LoadSubObject_Part3();
}

/* a1: the data */
void abi_LoadSubObject_Part3(void)
{
    mv32(A[0] + o_mappings, m68k_rd32(A[1]));
    A[1] += 4;
    mv16(A[0] + o_art_tile, m68k_rd16(A[1]));
    A[1] += 2;
    call_routine(Adjust2PArtPointer);
    uint32_t a0 = A[0];
    move_b(D(0), m68k_rd8(A[1]));
    A[1] += 1;
    ori_m8(a0 + o_render_flags, lo_b(M68K.d[0]));
    mv8(a0 + o_priority, m68k_rd8(A[1]));
    A[1] += 1;
    mv8(a0 + o_width_pixels, m68k_rd8(A[1]));
    A[1] += 1;
    mv8(a0 + o_collision_flags, m68k_rd8(A[1]));
    addi_m8(a0 + o_routine, 2);
}

/* a1, a2: the players; the nearest to a1. d2, d3: how far left of and above the object; d0,
 * d1: 2 when it is right of it, below it; d4, d5: the distances */
void abi_Obj_GetOrientationToPlayer(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0);
    moveq(D(1), 0);
    A[1] = MainCharacter;
    move_w(D(2), m68k_rd16(a0 + o_x_pos));
    sub_w(D(2), m68k_rd16(A[1] + o_x_pos));
    move_w(D(4), M68K.d[2]);
    if (f_mi()) neg_w(D(4));
    A[2] = Sidekick;
    move_w(D(3), m68k_rd16(a0 + o_x_pos));
    sub_w(D(3), m68k_rd16(A[2] + o_x_pos));
    move_w(D(5), M68K.d[3]);
    if (f_mi()) neg_w(D(5));
    cmp_w(M68K.d[4], M68K.d[5]);
    if (f_hi()) {
        A[1] = A[2];
        move_w(D(2), M68K.d[3]);
    }
    tst_w(M68K.d[2]);
    if (f_mi()) add_w(D(0), 2);
    move_w(D(3), m68k_rd16(a0 + o_y_pos));
    sub_w(D(3), m68k_rd16(A[1] + o_y_pos));
    if (f_cs()) add_w(D(1), 2);
}

/* v within the limit either way */
static void cap(uint32_t *v, uint32_t *limit, uint32_t speed)
{
    move_w(v, m68k_rd16(speed));
    if (f_mi()) {
        neg_w(limit);
        cmp_w(*v, *limit);
        if (f_cs()) move_w(v, *limit);
    } else {
        cmp_w(*v, *limit);
        if (f_hi()) move_w(v, *limit);
    }
}

/* The speeds to d0 and d1 at most, either way */
void abi_Obj_CapSpeed(void)
{
    cap(D(2), D(0), A[0] + o_x_vel);
    cap(D(3), D(1), A[0] + o_y_vel);
    mv16(A[0] + o_x_vel, lo_w(M68K.d[2]));
    mv16(A[0] + o_y_vel, lo_w(M68K.d[3]));
}

void abi_Obj_MoveStop(void)
{
    moveq(D(0), 0);
    mv16(A[0] + o_x_vel, lo_w(M68K.d[0]));
    mv16(A[0] + o_y_vel, lo_w(M68K.d[0]));
}

/* The child a1 at d0, d1 from the object */
void abi_Obj_AlignChildXY(void)
{
    move_w(D(2), m68k_rd16(A[0] + o_x_pos));
    add_w(D(2), M68K.d[0]);
    mv16(A[1] + o_x_pos, lo_w(M68K.d[2]));
    move_w(D(3), m68k_rd16(A[0] + o_y_pos));
    add_w(D(3), M68K.d[1]);
    mv16(A[1] + o_y_pos, lo_w(M68K.d[3]));
}

/* Moving with the scrolling (Sky Chase, Wing Fortress) */
void abi_loc_36776(void)
{
    move_w(D(0), m68k_rd16(Camera_X_pos_diff));
    add_m16(A[0] + o_x_pos, lo_w(M68K.d[0]));
    move_w(D(0), m68k_rd16(Tornado_Velocity_Y));
    add_m16(A[0] + o_y_pos, lo_w(M68K.d[0]));
}

void abi_Obj_DeleteBehindScreen(void)
{
    if (tst16(Two_player_mode) == 0) {
        move_w(D(0), m68k_rd16(A[0] + o_x_pos));
        and_w(D(0), 0xFF80);
        sub_w(D(0), m68k_rd16(Camera_X_pos_coarse));
        if (f_mi()) {
            jump_routine(S2_DeleteObject);
            return;
        }
    }
    jump_routine(S2_DisplaySprite);
}

/* The flips of the parent a1 */
void abi_InheritParentXYFlip(void)
{
    uint32_t a0 = A[0];
    move_b(D(0), m68k_rd8(a0 + o_render_flags));
    and_b(D(0), 0xFC);
    move_b(D(2), m68k_rd8(a0 + o_status));
    and_b(D(2), 0xFC);
    move_b(D(1), m68k_rd8(A[1] + o_render_flags));
    and_b(D(1), 3);
    or_b(D(0), M68K.d[1]);
    or_b(D(2), M68K.d[1]);
    mv8(a0 + o_render_flags, lo_b(M68K.d[0]));
    mv8(a0 + o_status, lo_b(M68K.d[2]));
}

/* a2: the field to keep the child in, its id and its subtype */
void abi_LoadChildObject(void)
{
    call_routine(S2_AllocateObjectAfterCurrent);
    if (!f_eq()) return;
    uint32_t a0 = A[0], a1 = A[1];
    move_w(D(0), m68k_rd16(A[2]));
    A[2] += 2;
    mv16(a0 + idx(M68K.d[0]), lo_w(a1));
    mv8(a1 + o_id, m68k_rd8(A[2]));
    A[2] += 1;
    mv8(a1 + o_subtype, m68k_rd8(A[2]));
    A[2] += 1;
    mv16(a1 + 0x2C, lo_w(a0));
    mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
    mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
}

/* d6 + 1 objects 98, their subtype d2, from the table a2: x and y offsets, speeds (in pixels),
 * frame and flags */
void abi_Obj_CreateProjectiles(void)
{
    moveq(D(1), 0);
    do {
        call_routine(S2_AllocateObjectAfterCurrent);
        if (!f_eq()) return;
        uint32_t a0 = A[0], a1 = A[1];
        mv8(a1 + o_id, 0x98);
        mv8(a1 + o_subtype, lo_b(M68K.d[2]));
        mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
        mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
        A[3] = S2_ObjectMove;
        mv32(a1 + 0x2A, A[3]);
        A[3] = A[2] + idx(M68K.d[1]);
        move_b(D(0), m68k_rd8(A[3]));
        ext_w(D(0));
        add_m16(a1 + o_x_pos, lo_w(M68K.d[0]));
        move_b(D(0), m68k_rd8(A[3] + 1));
        ext_w(D(0));
        add_m16(a1 + o_y_pos, lo_w(M68K.d[0]));
        mv8(a1 + o_x_vel, m68k_rd8(A[3] + 2));
        mv8(a1 + o_y_vel, m68k_rd8(A[3] + 3));
        mv8(a1 + o_mapping_frame, m68k_rd8(A[3] + 4));
        mv8(a1 + o_render_flags, m68k_rd8(A[3] + 5));
        A[3] += 6;
        add_w(D(1), 6);
    } while (dbra(D(6)));
}

static void next_frame(void)
{
    mv8(A[0] + o_mapping_frame, lo_b(M68K.d[0]));
    addi_m8(A[0] + o_anim_frame, 1);
    moveq(D(0), 0);
}

/* AnimateSprite of the scripts a1, d0 telling (1) that one ended: $FF from its start, $FE the
 * next routine, $FD the next secondary one, $FC held */
void abi_AnimateSprite_Checked(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_anim));
    cmp_b(M68K.d[0], m68k_rd8(a0 + 0x1D));
    if (!f_eq()) {
        mv8(a0 + 0x1D, lo_b(M68K.d[0]));
        mv8(a0 + o_anim_frame, 0);
        mv8(a0 + o_anim_frame_duration, 0);
    }
    subi_m8(a0 + o_anim_frame_duration, 1);
    if (!f_mi()) {
        moveq(D(0), 0);
        return;
    }
    add_w(D(0), M68K.d[0]);
    A[1] += sext_w(m68k_rd16(A[1] + idx(M68K.d[0])));
    mv8(a0 + o_anim_frame_duration, m68k_rd8(A[1]));
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a0 + o_anim_frame));
    move_b(D(0), m68k_rd8(A[1] + 1 + idx(M68K.d[1])));
    if (!f_mi()) {
        next_frame();
        return;
    }
    add_b(D(0), 1);
    if (f_eq()) {
        mv8(a0 + o_anim_frame, 0);
        move_b(D(0), m68k_rd8(A[1] + 1));
        next_frame();
        moveq(D(0), 1);
        return;
    }
    add_b(D(0), 1);
    if (f_eq()) {
        addi_m8(a0 + o_routine, 2);
        mv8(a0 + o_anim_frame_duration, 0);
        addi_m8(a0 + o_anim_frame, 1);
        moveq(D(0), 1);
        return;
    }
    add_b(D(0), 1);
    if (f_eq()) {
        addi_m8(a0 + o_routine_secondary, 2);
        moveq(D(0), 1);
        return;
    }
    add_b(D(0), 1);
    if (f_eq()) {
        mv8(a0 + o_anim_frame_duration, 1);
        moveq(D(0), 1);
    }
}

void abi_Obj_DeleteOffScreen(void)
{
    if (tst16(Two_player_mode) != 0) jump_routine(S2_DisplaySprite);
    else display_in_range(A[0] + o_x_pos);
}
