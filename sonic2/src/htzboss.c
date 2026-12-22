/*
 * htzboss.c - Sonic 2's object 52: Hill Top's boss: out of the lava on either side, a flame, two
 * lava balls (s2disasm Obj52; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 2FC50-30258).
 */
#include "boss.h"

#define Obj52_Index             0x02FC5Eu
#define Obj52_States            0x02FD0Eu
#define Obj52_FlameStates       0x02FEFEu
#define Obj52_BallStates        0x02FF74u
#define Obj52_MapUnc_30258      0x030258u
#define Ani_obj52               0x030288u
#define Obj52_MapUnc_302BC      0x0302BCu
#define Obj20_MapUnc_23294      0x023294u

enum { o_x_long = 0x2A, o_side = 0x2C, o_which = 0x2E, o_time = 0x32, o_fires = 0x36, o_ball_made = 0x38,
       o_wait = 0x3E };

static void init(void)
{
    uint32_t a0 = A[0];
    mv32(a0 + o_mappings, Obj52_MapUnc_302BC);
    mv16(a0 + o_art_tile, 0x3C1);
    ori_m8(a0 + o_render_flags, 4);
    mv8(a0 + m_width, 0x90);
    mv8(a0 + m_height, 0x90);
    mv8(a0 + o_priority, 4);
    mv16(a0 + o_x_pos, 0x3040);
    mv16(a0 + o_y_pos, 0x580);
    mv8(a0 + o_side, 1);
    mv8(a0 + m_frame, 1);
    addi_m8(a0 + o_boss_subtype, 2);
    bset_m8(a0 + o_render_flags, 6);
    mv8(a0 + o_collision_flags, 0x32);
    mv8(a0 + o_hits, 8);
    mv16(Boss_Y_vel, 0xFF20);
    mv16(Boss_X_pos, m68k_rd16(a0 + o_x_pos));
    mv16(Boss_Y_pos, m68k_rd16(a0 + o_y_pos));
    clr8(a0 + o_flash);
    mv16(a0 + m_sub2_x, m68k_rd16(a0 + o_x_pos));
    mv16(a0 + m_sub2_y, m68k_rd16(a0 + o_y_pos));
    mv8(a0 + m_sub2_frame, 2);
    static const uint8_t anim[4] = { 6, 0, 0x10, 0 };
    A[2] = Boss_AnimationArray;
    for (int i = 0; i < 4; i++) {
        mv8(A[2], anim[i]);
        A[2] += 1;
    }
}

/* loc_300A4 */
static void hits(void)
{
    if (!boss_hits(8, 0x20, 0x32)) return;
    boss_defeat(8);
    boss_capsule_art();
}

/* loc_2FEDE: the child sprite at its place */
static void align(void)
{
    uint32_t a0 = A[0];
    move_w(D(0), m68k_rd16(a0 + o_x_pos));
    move_w(D(1), m68k_rd16(a0 + o_y_pos));
    mv16(a0 + m_sub2_x, lo_w(M68K.d[0]));
    mv16(a0 + m_sub2_y, lo_w(M68K.d[1]));
}

/* ---- The boss ---- */

static void raise(void)
{
    uint32_t a0 = A[0];
    mv8(Boss_CollisionRoutine, 0);
    abi_Boss_MoveObject();
    cmp_m16(Boss_Y_pos, tst8(a0 + o_side) == 0 ? 0x518 : 0x4FC);
    if (!f_gt()) {
        mv16(Boss_Y_vel, 0);
        mv8(a0 + o_mapping_frame, 4);
        addi_m8(a0 + o_boss_routine, 2);
        mv8(a0 + o_wait, 0x3C);
    }
    mv16(a0 + o_y_pos, m68k_rd16(Boss_Y_pos));
    hits();
}

static void hover_tail(void)
{
    hits();
    align();
    animate_boss(Ani_obj52);
}

static void hover(void)
{
    uint32_t a0 = A[0];
    move_b(D(0), m68k_rd8(a0 + o_mapping_frame));
    call_routine(S2_CalcSine);
    asr_w(D(1), 7);
    add_w(D(1), m68k_rd16(Boss_Y_pos));
    mv16(a0 + o_y_pos, lo_w(M68K.d[1]));
    addi_m8(a0 + o_mapping_frame, 4);
    hover_tail();
}

/* Waits, opens and, 24 frames later, throws the flame */
static void flamethrower(void)
{
    uint32_t a0 = A[0];
    subi_m8(a0 + o_wait, 1);
    if (f_mi()) {
        mv8(Boss_CollisionRoutine, 1);
        mv8(a0 + m_children, 1);
        cmp_m8(a0 + o_wait, 0xE8);
        if (f_eq()) {
            call_routine(S2_AllocateObject);
            if (f_eq()) {
                uint32_t a1 = A[1];
                mv8(a1 + o_id, 0x52);
                mv8(a1 + o_boss_subtype, 4);
                mv8(a1 + o_render_flags, m68k_rd8(a0 + o_render_flags));
                andi_m8(a1 + o_render_flags, 1);
                mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
                mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
                mv8(a0 + o_wait, 0x2F);
            }
            hover_tail();
            return;
        }
    }
    hover();
}

static void begin_lower(void)
{
    uint32_t a0 = A[0];
    mv8(Boss_CollisionRoutine, 0);
    mv8(a0 + m_children, 0);
    mv8(Boss_AnimationArray + 2, 0x10);
    mv8(Boss_AnimationArray + 3, 0);
    subi_m8(a0 + o_wait, 1);
    if (!f_eq()) {
        hover();
        return;
    }
    mv16(Boss_Y_vel, 0xE0);
    addi_m8(a0 + o_boss_routine, 2);
    align();
}

/* Down into the lava with a ball; at the bottom, to the player's side */
static void lower(void)
{
    uint32_t a0 = A[0];
    abi_Boss_MoveObject();
    cmp_m16(Boss_Y_pos, tst8(a0 + o_side) == 0 ? 0x538 : 0x548);
    if (!f_lt() && tst8(a0 + o_ball_made) == 0) {
        st8(a0 + o_ball_made);
        call_routine(S2_AllocateObject);
        if (f_eq()) {
            uint32_t a1 = A[1];
            mv8(a1 + o_id, 0x52);
            mv8(a1 + o_boss_subtype, 6);
            mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
            mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
            move_b(D(0), 0xAE);
            call_routine(S2_PlaySound);
        }
    }
    uint16_t bottom = tst8(a0 + o_side) == 0 ? 0x5A0 : 0x580;
    cmp_m16(Boss_Y_pos, bottom);
    if (!f_lt()) {
        mv16(Boss_Y_pos, bottom);
        mv16(Boss_Y_vel, 0xFF20);
        mv8(a0 + o_boss_routine, 0);
        sf8(a0 + o_ball_made);
        move_w(D(0), m68k_rd16(MainCharacter + o_x_pos));
        sub_w(D(0), 0x2FC0);
        if (f_mi()) {
            mv16(a0 + o_x_pos, 0x2F40);
            mv16(Boss_Y_pos, 0x5A0);
            sf8(a0 + o_side);
        } else {
            mv16(Boss_Y_pos, 0x580);
            mv16(a0 + o_x_pos, 0x3040);
            st8(a0 + o_side);
        }
        move_w(D(0), m68k_rd16(a0 + o_x_pos));
        cmp_w(M68K.d[0], m68k_rd16(MainCharacter + o_x_pos));
        if (f_gt()) bclr_m8(a0 + o_render_flags, 0);
        else bset_m8(a0 + o_render_flags, 0);
    }
    mv16(a0 + o_y_pos, m68k_rd16(Boss_Y_pos));
    hits();
}

/* loc_301B4: a puff of smoke */
static void smoke(void)
{
    uint32_t a0 = A[0];
    call_routine(S2_AllocateObject);
    if (!f_eq()) return;
    uint32_t a1 = A[1];
    mv8(a1 + o_id, 0x52);
    mv8(a1 + o_boss_subtype, 8);
    mv32(a1 + o_mappings, Obj52_MapUnc_30258);
    mv16(a1 + o_art_tile, 0x5E4);
    ori_m8(a1 + o_render_flags, 4);
    mv8(a1 + o_priority, 1);
    mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
    mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
    mv16(a1 + o_x_long, m68k_rd16(a0 + o_x_pos));
    sub_m16(a1 + o_y_pos, 0x28);
    mv16(a1 + o_x_vel, 0xFFA0);
    mv16(a1 + o_y_vel, 0xFF40);
    mv8(a1 + o_mapping_frame, 0);
    mv8(a1 + o_anim_frame_duration, 0x11);
}

static void smoke_every_32(void)
{
    move_b(D(0), m68k_rd8(Vint_runcount_low));
    and_b(D(0), 0x1F);
    if (f_eq()) smoke();
}

static void defeated(void)
{
    uint32_t a0 = A[0];
    mv8(a0 + m_children, 0);
    sub_m16(Boss_Countdown, 1);
    if (!f_mi()) {
        cmp_m16(Boss_Countdown, 0x1E);
        if (f_gt()) {
            abi_Boss_LoadExplosion();
        } else {
            mv8(a0 + m_frame, 0x10);
            abi_Boss_LoadExplosion();
            smoke_every_32();
        }
        jump_routine(S2_DisplaySprite);
        return;
    }
    smoke_every_32();
    cmp_m16(Boss_Countdown, 0xFFC4);
    if (f_gt()) {
        jump_routine(S2_DisplaySprite);
        return;
    }
    if (tst8(Boss_defeated_flag) == 0) {
        boss_music_back();
        mv8(Boss_defeated_flag, 1);
    }
    add_m16(a0 + o_y_pos, 2);                       /* sinks, and the camera is free */
    cmp_m16(Camera_Max_X_pos, 0x3160);
    if (f_cs()) {
        add_m16(Camera_Max_X_pos, 2);
        jump_routine(S2_DisplaySprite);
        return;
    }
    if (on_screen(a0)) {
        cmp_m16(a0 + o_y_pos, tst8(a0 + o_side) == 0 ? 0x578 : 0x588);
        if (!f_gt()) {
            jump_routine(S2_DisplaySprite);
            return;
        }
    }
    mv16(Camera_Max_X_pos, 0x3160);
    jump_routine(S2_DeleteObject);
}

static void mobile(void)
{
    uint32_t t = indexed(Obj52_States, A[0] + o_boss_routine);
    switch (t) {
    case 0x02FD18: raise(); break;
    case 0x02FD5E: flamethrower(); break;
    case 0x02FDDA: begin_lower(); break;
    case 0x02FE0E: lower(); break;
    case 0x030106: defeated(); return;
    default: jump_routine(t); return;
    }
    jump_routine(S2_DisplaySprite);
}

/* ---- Its flame ---- */

static void flame(void)
{
    uint32_t t = indexed(Obj52_FlameStates, A[0] + o_routine_secondary);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x02FF02:
        mv32(a0 + o_mappings, Obj52_MapUnc_302BC);
        mv16(a0 + o_art_tile, 0x421);
        ori_m8(a0 + o_render_flags, 4);
        mv8(a0 + o_priority, 4);
        addi_m8(a0 + o_routine_secondary, 2);
        mv8(a0 + o_anim, 5);
        mv8(a0 + o_collision_flags, 0x98);
        sub_m16(a0 + o_y_pos, 0x1C);
        move_w(D(0), 0xFF90);
        move_w(D(1), 0xFFFC);
        if (btst(m68k_rd8(a0 + o_render_flags), 0)) {
            neg_w(D(0));
            neg_w(D(1));
        }
        add_m16(a0 + o_x_pos, lo_w(M68K.d[0]));
        mv16(a0 + o_x_vel, lo_w(M68K.d[1]));
        break;
    case 0x02FF50:
        move_w(D(1), m68k_rd16(a0 + o_x_vel));
        add_m16(a0 + o_x_pos, lo_w(M68K.d[1]));
        animate(Ani_obj52);
        jump_routine(S2_MarkObjGone);
        break;
    default: jump_routine(t); break;
    }
}

/* ---- Its lava balls ---- */

static void make_balls(void)
{
    uint32_t a0 = A[0];
    A[1] = a0;
    moveq(D(2), 0);
    moveq(D(1), 1);
    bool first = true;
    do {
        if (!first) {
            call_routine(S2_AllocateObject);
            if (!f_eq()) return;
            mv16(A[1] + o_x_pos, m68k_rd16(a0 + o_x_pos));
            mv16(A[1] + o_y_pos, m68k_rd16(a0 + o_y_pos));
        }
        first = false;
        uint32_t a1 = A[1];
        mv8(a1 + o_id, 0x52);
        mv8(a1 + o_boss_subtype, 6);
        mv32(a1 + o_mappings, Obj52_MapUnc_302BC);
        mv16(a1 + o_art_tile, 0x421);
        ori_m8(a1 + o_render_flags, 4);
        mv8(a1 + o_priority, 3);
        addi_m8(a1 + o_routine_secondary, 2);
        mv8(a1 + o_anim, 7);
        mv8(a1 + o_collision_flags, 0x8B);
        mv8(a1 + o_which, lo_b(M68K.d[2]));
        mv8(a1 + o_y_radius, 8);
        mv8(a1 + o_x_radius, 8);
        mv16(a1 + o_x_long, m68k_rd16(a1 + o_x_pos));
        move_w(D(0), 0x1C00);
        tst_w(M68K.d[2]);
        if (f_eq()) neg_w(D(0));
        mv16(a1 + o_x_vel, lo_w(M68K.d[0]));
        mv16(a1 + o_y_vel, 0xAC00);
        cmp_m16(a1 + o_x_pos, 0x2F40);
        if (!f_eq()) mv16(a1 + o_y_vel, 0x9C00);
        add_w(D(2), 1);
    } while (dbra(D(1)));
}

/* Obj52_LavaBall_Move: 12.20 speeds */
static void move_ball(void)
{
    uint32_t a0 = A[0];
    M68K.d[2] = m68k_rd32(a0 + o_x_long);
    M68K.d[3] = m68k_rd32(a0 + o_y_pos);
    move_w(D(0), m68k_rd16(a0 + o_x_vel));
    ext_l(D(0));
    asl_l(D(0), 4);
    add_l(D(2), M68K.d[0]);
    move_w(D(0), m68k_rd16(a0 + o_y_vel));
    add_m16(a0 + o_y_vel, 0x380);
    ext_l(D(0));
    asl_l(D(0), 4);
    add_l(D(3), M68K.d[0]);
    mv32(a0 + o_x_long, M68K.d[2]);
    mv32(a0 + o_y_pos, M68K.d[3]);
    mv16(a0 + o_x_pos, m68k_rd16(a0 + o_x_long));
}

/* On the floor it turns into the fire that spreads (object 20) */
static void ball(void)
{
    uint32_t t = indexed(Obj52_BallStates, A[0] + o_routine_secondary);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x02FF78: make_balls(); break;
    case 0x030008:
        move_ball();
        call_routine(S2_ObjCheckFloorDist);
        tst_w(M68K.d[1]);
        if (!f_mi()) {
            animate(Ani_obj52);
            jump_routine(S2_MarkObjGone);
            break;
        }
        add_m16(a0 + o_y_pos, lo_w(M68K.d[1]));
        mv8(a0 + o_id, 0x20);
        mv8(a0 + o_routine, 0x0A);
        mv8(a0 + o_anim, 2);
        mv8(a0 + o_mapping_frame, 4);
        mv16(a0 + o_y_vel, 0);
        mv32(a0 + o_mappings, Obj20_MapUnc_23294);
        mv16(a0 + o_art_tile, 0x839E);
        call_routine(Adjust2PArtPointer);
        mv8(a0 + o_mapping_frame, 0);
        mv16(a0 + o_time, 9);
        mv8(a0 + o_fires, 3);
        move_b(D(0), 0xB3);
        call_routine(S2_PlaySound);
        jump_routine(S2_Obj20);
        break;
    default: jump_routine(t); break;
    }
}

/* ---- Its smoke ---- */

static void puff(void)
{
    uint32_t a0 = A[0];
    subi_m8(a0 + o_anim_frame_duration, 1);
    if (f_mi()) {
        mv8(a0 + o_anim_frame_duration, 0x11);
        addi_m8(a0 + o_mapping_frame, 1);
        cmp_m8(a0 + o_mapping_frame, 4);
        if (f_eq()) {
            jump_routine(S2_DeleteObject);
            return;
        }
    }
    M68K.d[2] = m68k_rd32(a0 + o_x_long);
    M68K.d[3] = m68k_rd32(a0 + o_y_pos);
    move_w(D(0), m68k_rd16(a0 + o_x_vel));
    ext_l(D(0));
    asl_l(D(0), 8);
    add_l(D(2), M68K.d[0]);
    move_w(D(0), m68k_rd16(a0 + o_y_vel));
    ext_l(D(0));
    asl_l(D(0), 8);
    add_l(D(3), M68K.d[0]);
    mv32(a0 + o_x_long, M68K.d[2]);
    mv16(a0 + o_x_pos, m68k_rd16(a0 + o_x_long));
    mv32(a0 + o_y_pos, M68K.d[3]);
    jump_routine(S2_DisplaySprite);
}

void abi_Obj52(void)
{
    uint32_t t = indexed(Obj52_Index, A[0] + o_boss_subtype);
    switch (t) {
    case 0x02FC68: init(); break;
    case 0x02FD00: mobile(); break;
    case 0x02FEF0: flame(); break;
    case 0x02FF66: ball(); break;
    case 0x030210: puff(); break;
    default: jump_routine(t); break;
    }
}
