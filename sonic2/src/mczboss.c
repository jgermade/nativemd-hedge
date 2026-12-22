/*
 * mczboss.c - Sonic 2's object 57: Mystic Cave's boss: digs through the ceiling, brings down
 * stones and spikes, and charges with its drills (s2disasm Obj57; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 30FA4-3160A).
 */
#include "boss.h"

#define Obj57_Index             0x030FB2u
#define Obj57_States            0x0310CCu
#define Ani_obj57               0x03160Au
#define Obj57_MapUnc_316EC      0x0316ECu

enum { o_apart = 0x2C, o_drill1_vel = 0x2E, o_drill2_vel = 0x30, o_drill2_y = 0x34, o_blocked = 0x38,
       o_drill1_y = 0x3A };

static void init(void)
{
    uint32_t a0 = A[0];
    mv32(a0 + o_mappings, Obj57_MapUnc_316EC);
    mv16(a0 + o_art_tile, 0x3C0);
    ori_m8(a0 + o_render_flags, 4);
    mv8(a0 + o_priority, 3);
    mv16(a0 + o_x_pos, 0x21A0);
    mv16(a0 + o_y_pos, 0x560);
    mv8(a0 + m_frame, 5);
    addi_m8(a0 + o_boss_subtype, 2);
    mv8(a0 + o_boss_routine, 2);
    bset_m8(a0 + o_render_flags, 6);
    mv8(a0 + m_children, 4);
    mv8(a0 + o_collision_flags, 0x0F);
    mv8(a0 + o_hits, 8);
    mv16(Boss_X_pos, m68k_rd16(a0 + o_x_pos));
    mv16(Boss_Y_pos, m68k_rd16(a0 + o_y_pos));
    mv16(Boss_Y_vel, 0xC0);
    mv8(Boss_CollisionRoutine, 0);
    mv8(Screen_Shaking_Flag, 1);
    mv8(a0 + m_width, 0x40);
    static const uint8_t parts[4][3] = {
        { m_sub2_x, m_sub2_frame, 2 }, { m_sub3_x, m_sub3_frame, 1 },
        { m_sub4_x, m_sub4_frame, 0x0E }, { m_sub5_x, m_sub5_frame, 2 } };
    for (int i = 0; i < 4; i++) {
        mv16(a0 + parts[i][0], m68k_rd16(a0 + o_x_pos));
        mv16(a0 + parts[i][0] + 2, m68k_rd16(a0 + o_y_pos));
        mv8(a0 + parts[i][1], parts[i][2]);
    }
    sub_m16(a0 + m_sub5_x, 0x28);
    mv16(Boss_Countdown, 0x28);
    mv16(a0 + o_drill1_vel, 0xFC80);
    mv16(a0 + o_drill2_vel, 0xFC80);
    static const uint8_t anim[10] = { 2, 0, 3, 0, 0x10, 0, 0x0D, 0, 3, 0 };
    A[2] = Boss_AnimationArray;
    for (int i = 0; i < 10; i++) {
        mv8(A[2], anim[i]);
        A[2] += 1;
    }
}

/* ---- Its parts ---- */

/* Obj57_TransferPositions: the four at its place; once defeated, the drills fall apart */
static void place_parts(void)
{
    uint32_t a0 = A[0];
    move_w(D(0), m68k_rd16(a0 + o_x_pos));
    move_w(D(1), m68k_rd16(a0 + o_y_pos));
    mv16(a0 + m_sub3_x, lo_w(M68K.d[0]));
    mv16(a0 + m_sub3_y, lo_w(M68K.d[1]));
    mv16(a0 + m_sub4_x, lo_w(M68K.d[0]));
    mv16(a0 + m_sub4_y, lo_w(M68K.d[1]));
    if (tst8(a0 + o_apart) == 0) {
        mv16(a0 + m_sub5_x, lo_w(M68K.d[0]));
        mv16(a0 + m_sub5_y, lo_w(M68K.d[1]));
        mv16(a0 + m_sub2_x, lo_w(M68K.d[0]));
        mv16(a0 + m_sub2_y, lo_w(M68K.d[1]));
        mv16(a0 + o_drill1_y, lo_w(M68K.d[1]));
        mv16(a0 + o_drill2_y, lo_w(M68K.d[1]));
        if (btst(m68k_rd8(a0 + o_render_flags), 0)) add_m16(a0 + m_sub5_x, 0x28);
        else sub_m16(a0 + m_sub5_x, 0x28);
        return;
    }
    cmp_m16(Boss_Countdown, 0x78);
    if (f_gt()) return;
    sub_m16(a0 + m_sub5_x, 1);
    boss_part_falls(a0 + o_drill1_y, a0 + o_drill1_vel, a0 + m_sub5_y, 0x6F0);
    add_m16(a0 + m_sub2_x, 1);
    boss_part_falls(a0 + o_drill2_y, a0 + o_drill2_vel, a0 + m_sub2_y, 0x6F0);
}

/* Obj57_SpawnStoneSpike: a stone every 32 frames, a spike every 8 */
static void drop_stone(void)
{
    move_b(D(1), m68k_rd8(Vint_runcount_low));
    *D(2) = set_b(M68K.d[2], 0);
    and_b(D(1), 0x1F);
    if (!f_eq()) {
        and_b(D(1), 7);
        if (!f_eq()) return;
        *D(2) = set_b(M68K.d[2], 0xFF);
    }
    do {
        call_routine(S2_RandomNumber);
        swap_l(D(1));
        and_w(D(1), 0x1FF);
        add_w(D(1), 0x20F0);
        cmp_w(M68K.d[1], 0x2230);
    } while (f_gt());
    call_routine(S2_AllocateObject);
    if (!f_eq()) return;
    uint32_t a1 = A[1];
    mv8(a1 + o_id, 0x57);
    mv8(a1 + o_boss_subtype, 4);
    mv16(a1 + o_x_pos, lo_w(M68K.d[1]));
    mv16(a1 + o_y_pos, 0x5F0);
    mv32(a1 + o_mappings, Obj57_MapUnc_316EC);
    mv16(a1 + o_art_tile, 0x560);
    ori_m8(a1 + o_render_flags, 4);
    mv8(a1 + o_priority, 3);
    mv8(a1 + o_mapping_frame, 0x0D);
    tst_b(M68K.d[2]);
    if (!f_eq()) return;
    mv8(a1 + o_mapping_frame, 0x14);
    mv8(a1 + o_collision_flags, 0xB1);
}

static void hits(void)
{
    if (!boss_hits(8, 0x20, 0x0F)) return;
    boss_defeat(8);
    boss_capsule_art();
}

/* Obj57_HandleHits: and its face when hit */
static void hits_face(void)
{
    hits();
    cmp_m8(A[0] + o_flash, 0x1F);
    if (!f_eq()) return;
    A[1] = Boss_AnimationArray;
    mv8(A[1] + 7, 0xC0);
}

static void show(void)
{
    boss_place();
    hits_face();
    animate_boss(Ani_obj57);
    place_parts();
    jump_routine(S2_DisplaySprite);
}

/* The low nibble (animation) of an entry */
static void set_animation(unsigned entry, uint8_t anim)
{
    andi_m8(A[1] + entry, 0xF0);
    ori_m8(A[1] + entry, anim);
}

static void face_player(void)
{
    uint32_t a0 = A[0];
    bclr_m8(a0 + o_render_flags, 0);
    move_w(D(0), m68k_rd16(MainCharacter + o_x_pos));
    sub_w(D(0), m68k_rd16(Boss_X_pos));
    if (!f_mi()) bset_m8(a0 + o_render_flags, 0);
}

/* ---- Its states ---- */

/* Up through the ceiling; there, over the player's other side */
static void ascend(void)
{
    uint32_t a0 = A[0];
    sub_m16(Boss_Countdown, 1);
    if (f_mi()) {
        mv8(Boss_AnimationArray + 5, 0);
        abi_Boss_MoveObject();
        cmp_m16(Boss_Y_pos, 0x560);
        if (!f_gt()) {
            mv16(Boss_Y_vel, 0x100);
            move_w(D(3), m68k_rd16(MainCharacter + o_x_pos));
            cmp_w(M68K.d[3], 0x2190);
            if (f_cs()) move_w(D(3), 0x2200);
            else move_w(D(3), 0x2120);
            mv16(Boss_X_pos, lo_w(M68K.d[3]));
            addi_m8(a0 + o_boss_routine, 2);
            face_player();
        }
    }
    cmp_m16(Boss_Countdown, 0x28);
    if (f_eq()) mv8(Boss_CollisionRoutine, 0);
    cmp_m16(Boss_Y_pos, 0x620);
    if (f_lt()) {
        mv8(Screen_Shaking_Flag, 1);
        drop_stone();
    }
    show();
}

static void descend(void)
{
    abi_Boss_MoveObject();
    drop_stone();
    cmp_m16(Boss_Y_pos, 0x620);
    if (!f_lt()) {
        addi_m8(A[0] + o_boss_routine, 2);
        mv8(Screen_Shaking_Flag, 0);
    }
    show();
}

/* To the floor; then it turns to the player with its drills forward */
static void land(void)
{
    uint32_t a0 = A[0];
    abi_Boss_MoveObject();
    cmp_m16(Boss_Y_pos, 0x660);
    if (!f_lt()) {
        mv16(Boss_Y_pos, 0x660);
        addi_m8(a0 + o_boss_routine, 2);
        A[1] = Boss_AnimationArray;
        set_animation(2, 6);
        set_animation(8, 6);
        set_animation(6, 0x0D);
        mv8(A[1] + 5, 0x20);
        mv16(Boss_Countdown, 0x64);
        mv8(A[1] + 1, 0x30);
        face_player();
        mv16(Boss_X_vel, 0xFE00);
        mv16(Boss_Y_vel, 0);
        if (btst(m68k_rd8(a0 + o_render_flags), 0)) neg_m16(Boss_X_vel);
    }
    show();
}

/* Charges to a wall, or until it hits a player; then up again */
static void charge(void)
{
    uint32_t a0 = A[0];
    sub_m16(Boss_Countdown, 1);
    cmp_m16(Boss_Countdown, 0x28);
    if (!f_gt()) {
        mv8(Boss_CollisionRoutine, 1);
        tst16(Boss_Countdown);
        if (f_mi()) {
            bool stop = false;
            if (tst8(a0 + o_blocked) != 0) {
                sf8(a0 + o_blocked);
                A[1] = Boss_AnimationArray;
                mv8(A[1] + 7, 0x30);
                stop = true;
            } else {
                abi_Boss_MoveObject();
                cmp_m16(Boss_X_pos, 0x2120);
                if (!f_gt()) {
                    mv16(Boss_X_pos, 0x2120);
                    stop = true;
                } else {
                    cmp_m16(Boss_X_pos, 0x2200);
                    if (!f_lt()) {
                        mv16(Boss_X_pos, 0x2200);
                        stop = true;
                    }
                }
            }
            if (stop) {
                mv16(Boss_X_vel, 0);
                mv8(a0 + o_boss_routine, 0);
                A[1] = Boss_AnimationArray;
                set_animation(2, 0x0B);
                set_animation(8, 0x0B);
                mv8(A[1] + 1, 0);
                set_animation(6, 0x0D);
                mv16(Boss_Countdown, 0x64);
                mv16(Boss_Y_vel, 0xFF40);
            }
        }
    }
    show();
}

static void explode(void)
{
    uint32_t a0 = A[0];
    st8(a0 + o_apart);
    mv8(Screen_Shaking_Flag, 0);
    sub_m16(Boss_Countdown, 1);
    if (!f_mi()) {
        mv8(a0 + m_sub4_frame, 0x13);
        mv8(a0 + m_frame, 7);
        abi_Boss_LoadExplosion();
    } else {
        bset_m8(a0 + o_render_flags, 0);
        clr16(Boss_X_vel);
        clr16(Boss_Y_vel);
        addi_m8(a0 + o_boss_routine, 2);
        mv8(a0 + m_sub4_frame, 0x12);
        mv16(Boss_Countdown, 0xFFEE);
    }
    boss_place();
    place_parts();
    jump_routine(S2_DisplaySprite);
}

static void float_away(void)
{
    abi_Boss_MoveObject();
    boss_float();
    hits();
    boss_place();
}

static void recover(void)
{
    add_m16(Boss_Countdown, 1);
    if (f_eq()) {
        clr16(Boss_Y_vel);
    } else if (f_mi()) {
        cmp_m16(Boss_Y_pos, 0x620);                 /* keeps falling to there */
        if (f_cs()) sub_m16(Boss_Countdown, 1);
        add_m16(Boss_Y_vel, 0x10);
    } else {
        cmp_m16(Boss_Countdown, 0x18);
        if (f_cs()) {
            sub_m16(Boss_Y_vel, 8);
        } else if (f_eq()) {
            clr16(Boss_Y_vel);
            boss_music_back();
        } else {
            cmp_m16(Boss_Countdown, 0x20);
            if (!f_cs()) {
                A[1] = Boss_AnimationArray;
                mv8(A[1] + 7, 0x0D);
                mv8(A[2], 2);                       /* a2, not a1: the original's slip */
                mv8(A[1] + 1, 0);
                addi_m8(A[0] + o_boss_routine, 2);
            }
        }
    }
    float_away();
    place_parts();
    jump_routine(S2_DisplaySprite);
}

static void escape(void)
{
    mv16(Boss_X_vel, 0x400);
    mv16(Boss_Y_vel, 0xFFC0);
    cmp_m16(Camera_Max_X_pos, 0x2240);
    if (!f_eq()) {
        add_m16(Camera_Max_X_pos, 2);
    } else if (!on_screen(A[0])) {
        jump_routine(S2_DeleteObject);
        return;
    }
    float_away();
    animate_boss(Ani_obj57);
    place_parts();
    jump_routine(S2_DisplaySprite);
}

static void boss(void)
{
    uint32_t t = indexed(Obj57_States, A[0] + o_boss_routine);
    switch (t) {
    case 0x0310DA: ascend(); break;
    case 0x03116E: descend(); break;
    case 0x0311AA: land(); break;
    case 0x03124A: charge(); break;
    case 0x0314D2: explode(); break;
    case 0x031526: recover(); break;
    case 0x0315A6: escape(); break;
    default: jump_routine(t); break;
    }
}

void abi_Obj57(void)
{
    uint32_t t = indexed(Obj57_Index, A[0] + o_boss_subtype);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x030FB8: init(); break;
    case 0x0310BE: boss(); break;
    case 0x0315F2:                                  /* a stone or a spike */
        call_routine(S2_ObjectMoveAndFall);
        sub_m16(a0 + o_y_vel, 0x28);
        cmp_m16(a0 + o_y_pos, 0x6F0);
        jump_routine(f_gt() ? S2_DeleteObject : S2_DisplaySprite);
        break;
    default: jump_routine(t); break;
    }
}
