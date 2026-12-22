/*
 * seesaw.c - Sonic 2's object 14: Hill Top's seesaw and the Sol that rides it (s2disasm Obj14;
 * REV01): tilted by where the players stand, throwing the ball up, thrown back by it.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 21928-21C8E).
 */
#include "objops.h"

#define Obj14_Index             0x02193Eu
#define Obj14_YOffsets          0x021C5Cu
#define Obj14_SlopeData_Tilted  0x021C8Eu
#define Obj14_SlopeData_Flat    0x021CBFu
#define Obj14_MapUnc_21CF0      0x021CF0u
#define Obj14_Ball_MapUnc_21D7C 0x021D7Cu

enum { o_x_home = 0x30, o_y_home = 0x34, o_fall_speed = 0x38, o_tilt = 0x3A, o_seesaw = 0x3C,
       p_jumping = 0x3C };

/* Obj14_SetMapping: a frame nearer to the tilt in d1 */
static void set_mapping(void)
{
    uint32_t a0 = A[0];
    move_b(D(0), m68k_rd8(a0 + o_mapping_frame));
    cmp_b(M68K.d[0], M68K.d[1]);
    if (f_eq()) return;
    if (f_cs()) add_b(D(0), 2);
    sub_b(D(0), 1);
    mv8(a0 + o_mapping_frame, lo_b(M68K.d[0]));
    mv8(a0 + o_tilt, lo_b(M68K.d[1]));
    bclr_m8(a0 + o_render_flags, 0);
    if (btst(m68k_rd8(a0 + o_mapping_frame), 1)) bset_m8(a0 + o_render_flags, 0);
}

/* dn: 2, 1 or 0, the player at the left, in the middle or at the right */
static void side(unsigned n, uint32_t player)
{
    uint32_t a0 = A[0];
    moveq(D(n), 2);
    A[1] = player;
    move_w(D(0), m68k_rd16(a0 + o_x_pos));
    sub_w(D(0), m68k_rd16(player + o_x_pos));
    if (f_cs()) {
        neg_w(D(0));
        moveq(D(n), 0);
    }
    cmp_w(M68K.d[0], 8);
    if (f_cs()) moveq(D(n), 1);
}

static void seesaw(void)
{
    uint32_t a0 = A[0];
    move_b(D(1), m68k_rd8(a0 + o_tilt));
    if (btst(m68k_rd8(a0 + o_status), 3)) {
        side(1, MainCharacter);
        if (btst(m68k_rd8(a0 + o_status), 4)) {
            side(2, Sidekick);
            add_w(D(1), M68K.d[2]);
            cmp_w(M68K.d[1], 3);
            if (f_eq()) add_w(D(1), 1);
            lsr_w(D(1), 1);
        }
    } else if (btst(m68k_rd8(a0 + o_status), 4)) {
        side(1, Sidekick);
    } else {                                        /* nobody on it: the faster fall's speed */
        move_w(D(0), m68k_rd16(MainCharacter + o_y_vel));
        move_w(D(2), m68k_rd16(Sidekick + o_y_vel));
        cmp_w(M68K.d[2], M68K.d[0]);
        if (!f_lt()) move_w(D(0), M68K.d[2]);
        mv16(a0 + o_fall_speed, lo_w(M68K.d[0]));
    }
    set_mapping();
    A[2] = Obj14_SlopeData_Tilted;
    if (btst(m68k_rd8(a0 + o_mapping_frame), 0)) A[2] = Obj14_SlopeData_Flat;
    uint16_t x = m68k_rd16(a0 + o_x_pos);
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a0 + o_width_pixels));
    moveq(D(3), 8);
    move_w(D(4), x);
    call_routine(S2_SlopedPlatform);
}

static void init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv32(a0 + o_mappings, Obj14_MapUnc_21CF0);
    mv16(a0 + o_art_tile, 0x03C6);
    call_routine(Adjust2PArtPointer);
    ori_m8(a0 + o_render_flags, 4);
    mv8(a0 + o_priority, 4);
    mv8(a0 + o_width_pixels, 0x30);
    mv16(a0 + o_x_home, m68k_rd16(a0 + o_x_pos));
    if (tst8(a0 + o_subtype) == 0) {
        call_routine(S2_AllocateObjectAfterCurrent);
        if (f_eq()) {
            uint32_t a1 = A[1];
            mv8(a1 + o_id, 0x14);
            addi_m8(a1 + o_routine, 6);
            mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
            mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
            mv8(a1 + o_status, m68k_rd8(a0 + o_status));
            mv32(a1 + o_seesaw, a0);
        }
    }
    if (btst(m68k_rd8(a0 + o_status), 0)) mv8(a0 + o_mapping_frame, 2);
    mv8(a0 + o_tilt, m68k_rd8(a0 + o_mapping_frame));
    seesaw();
}

/* Obj14_Animate: blinking, and facing Sonic */
static void animate_sol(void)
{
    uint32_t a0 = A[0];
    move_b(D(0), m68k_rd8(Level_frame_counter + 1));
    and_b(D(0), 3);
    if (f_eq()) bchg_m8(a0 + o_art_tile, 5);
    andi_m8(a0 + o_render_flags, 0xFE);
    move_w(D(0), m68k_rd16(MainCharacter + o_x_pos));
    sub_w(D(0), m68k_rd16(a0 + o_x_pos));
    if (!f_cs()) ori_m8(a0 + o_render_flags, 1);
}

/* Obj14_LaunchCharacter: the player at a2, as fast up as the ball fell */
static void launch(void)
{
    uint32_t a2 = A[2];
    mv16(a2 + o_y_vel, m68k_rd16(A[0] + o_y_vel));
    neg_m16(a2 + o_y_vel);
    bset_m8(a2 + o_status, 1);
    bclr_m8(a2 + o_status, 3);
    clr8(a2 + p_jumping);
    mv8(a2 + o_anim, 0x10);
    mv8(a2 + o_routine, 2);
    move_w(D(0), 0xCC);
    call_routine(S2_PlaySound);
}

static void fly(void)
{
    animate_sol();
    uint32_t a0 = A[0];
    if ((tst16(a0 + o_y_vel) & 0x8000) != 0) {
        call_routine(S2_ObjectMoveAndFall);
        move_w(D(0), m68k_rd16(a0 + o_y_home));
        sub_w(D(0), 0x2F);
        cmp_w(M68K.d[0], m68k_rd16(a0 + o_y_pos));
        if (!f_gt()) call_routine(S2_ObjectMoveAndFall);
        return;
    }
    call_routine(S2_ObjectMoveAndFall);
    A[1] = m68k_rd32(a0 + o_seesaw);
    A[2] = Obj14_YOffsets;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[1] + o_mapping_frame));
    move_w(D(1), m68k_rd16(a0 + o_x_pos));
    sub_w(D(1), m68k_rd16(a0 + o_x_home));
    if (f_cs()) add_w(D(0), 2);
    add_w(D(0), M68K.d[0]);
    move_w(D(1), m68k_rd16(a0 + o_y_home));
    add_w(D(1), m68k_rd16(A[2] + idx(M68K.d[0])));
    cmp_w(M68K.d[1], m68k_rd16(a0 + o_y_pos));
    if (f_gt()) return;
    uint32_t a1 = A[1] = m68k_rd32(a0 + o_seesaw);  /* landed */
    moveq(D(1), 2);
    tst16(a0 + o_x_vel);
    if (!f_mi()) moveq(D(1), 0);
    mv8(a1 + o_tilt, lo_b(M68K.d[1]));
    mv8(a0 + o_tilt, lo_b(M68K.d[1]));
    cmp_b(M68K.d[1], m68k_rd8(a1 + o_mapping_frame));
    if (!f_eq()) {
        A[2] = MainCharacter;
        if (bclr_m8(a1 + o_status, 3)) launch();
        A[2] = Sidekick;
        if (bclr_m8(a1 + o_status, 4)) launch();
    }
    clr16(a0 + o_x_vel);
    clr16(a0 + o_y_vel);
    subi_m8(a0 + o_routine, 2);
}

/* Obj14_SetBallToRestOnSeeSaw */
static void rest(void)
{
    uint32_t a0 = A[0];
    A[2] = Obj14_YOffsets;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[1] + o_mapping_frame));
    move_w(D(2), 0x28);
    move_w(D(1), m68k_rd16(a0 + o_x_pos));
    sub_w(D(1), m68k_rd16(a0 + o_x_home));
    if (f_cs()) {
        neg_w(D(2));
        add_w(D(0), 2);
    }
    add_w(D(0), M68K.d[0]);
    move_w(D(1), m68k_rd16(a0 + o_y_home));
    add_w(D(1), m68k_rd16(A[2] + idx(M68K.d[0])));
    mv16(a0 + o_y_pos, lo_w(M68K.d[1]));
    add_w(D(2), m68k_rd16(a0 + o_x_home));
    mv16(a0 + o_x_pos, lo_w(M68K.d[2]));
    clr16(a0 + o_y_pos + 2);
    clr16(a0 + o_x_pos + 2);
}

static void ball(void)
{
    animate_sol();
    uint32_t a0 = A[0], a1 = A[1] = m68k_rd32(a0 + o_seesaw);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_tilt));
    sub_b(D(0), m68k_rd8(a1 + o_tilt));
    if (f_eq()) {
        rest();
        return;
    }
    if (f_cs()) neg_b(D(0));
    move_w(D(1), 0xF7E8);
    move_w(D(2), 0xFEEC);
    cmp_b(M68K.d[0], 1);
    if (!f_eq()) {                                  /* from one end to the other */
        move_w(D(1), 0xF510);
        move_w(D(2), 0xFF34);
        cmp_m16(a1 + o_fall_speed, 0x0A00);
        if (!f_lt()) {
            move_w(D(1), 0xF200);
            move_w(D(2), 0xFF60);
        }
    }
    mv16(a0 + o_y_vel, lo_w(M68K.d[1]));
    mv16(a0 + o_x_vel, lo_w(M68K.d[2]));
    move_w(D(0), m68k_rd16(a0 + o_x_pos));
    sub_w(D(0), m68k_rd16(a0 + o_x_home));
    if (f_cs()) neg_m16(a0 + o_x_vel);
    addi_m8(a0 + o_routine, 2);
    fly();
}

static void ball_init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv32(a0 + o_mappings, Obj14_Ball_MapUnc_21D7C);
    mv16(a0 + o_art_tile, 0x03DE);
    call_routine(Adjust2PArtPointer);
    ori_m8(a0 + o_render_flags, 4);
    mv8(a0 + o_priority, 4);
    mv8(a0 + o_collision_flags, 0x8B);
    mv8(a0 + o_width_pixels, 0x0C);
    mv16(a0 + o_x_home, m68k_rd16(a0 + o_x_pos));
    add_m16(a0 + o_x_pos, 0x28);
    add_m16(a0 + o_y_pos, 0x10);
    mv16(a0 + o_y_home, m68k_rd16(a0 + o_y_pos));
    if (btst(m68k_rd8(a0 + o_status), 0)) {
        sub_m16(a0 + o_x_pos, 0x50);
        mv8(a0 + o_tilt, 2);
    }
    ball();
}

void abi_Obj14(void)
{
    uint32_t t = indexed(Obj14_Index, A[0] + o_routine);
    switch (t) {
    case 0x02194A: init(); break;
    case 0x0219B8: seesaw(); break;
    case 0x021A74: break;
    case 0x021AA2: ball_init(); break;
    case 0x021AFC: ball(); break;
    case 0x021B94: fly(); break;
    default: call_routine(t); break;
    }
    move_w(D(0), m68k_rd16(A[0] + o_x_home));
    jump_routine(S2_MarkObjGone2);
}
