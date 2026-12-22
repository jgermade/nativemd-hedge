/*
 * oozboss.c - Sonic 2's object 55: Oil Ocean's boss: out of the oil in turn itself, a laser
 * shooter on a stalk and a chain of spikes (s2disasm Obj55; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 32F90-33712).
 */
#include "boss.h"

#define Obj55_Index             0x032F9Eu
#define Obj55_MainStates        0x032FF4u
#define Obj55_ShooterStates     0x033218u
#define Obj55_LaserTargets      0x03331Cu
#define Obj55_ChainStates       0x033464u
#define Obj55_LaserStates       0x03357Eu
#define Ani_obj55               0x033712u
#define Obj55_MapUnc_33756      0x033756u
#define Normal_palette_line2_1  W(0xFB22)

/* The boss; o_done: bit 7 hit, 6 it has been down */
enum { o_done = 0x2A, o_recoil = 0x2C, o_shots = 0x38, o_targets = 0x3E };
/* The laser; the wave */
enum { o_boss = 0x34, o_wait = 0x32, o_waves = 0x36 };

static void init(void)
{
    uint32_t a0 = A[0];
    mv32(a0 + o_mappings, Obj55_MapUnc_33756);
    mv16(a0 + o_art_tile, 0x38C);
    ori_m8(a0 + o_render_flags, 4);
    mv8(a0 + o_priority, 3);
    bset_m8(a0 + o_render_flags, 6);
    mv8(a0 + m_children, 0);
    addi_m8(a0 + o_boss_subtype, 2);
    mv8(a0 + o_collision_flags, 0x0F);
    mv8(a0 + o_hits, 8);
    mv8(a0 + m_width, 0x40);
}

/* ---- Itself ---- */

static void main_init(void)
{
    uint32_t a0 = A[0];
    mv16(Boss_X_pos, 0x2940);
    bclr_m8(a0 + o_render_flags, 0);
    move_w(D(1), m68k_rd16(MainCharacter + o_x_pos));
    cmp_w(M68K.d[1], 0x293A);
    if (f_cs()) bchg_m8(a0 + o_render_flags, 0);
    mv16(a0 + o_y_pos, 0x2D0);
    mv16(Boss_Y_pos, 0x2D0);
    mv8(a0 + m_frame, 8);
    mv8(a0 + m_children, 1);
    addi_m8(a0 + o_boss_routine, 2);
    mv16(Boss_Y_vel, 0xFF80);
    mv8(a0 + o_collision_flags, 0x0F);
    mv16(a0 + m_sub2_x, m68k_rd16(a0 + o_x_pos));
    mv16(a0 + m_sub2_y, m68k_rd16(a0 + o_y_pos));
    clr8(a0 + o_mapping_frame);
    clr8(a0 + o_done);
    mv8(a0 + m_sub2_frame, 8);
    A[2] = Boss_AnimationArray;
    mv8(A[2], 5);
    mv8(A[2] + 1, 0);
    mv8(A[2] + 2, 1);
    A[2] += 3;
    mv8(A[2], 0);
    mv8(Boss_CollisionRoutine, 0);
}

/* Obj55_AlignSprites */
static void place_parts(void)
{
    uint32_t a0 = A[0];
    move_w(D(0), m68k_rd16(a0 + o_x_pos));
    move_w(D(1), m68k_rd16(a0 + o_y_pos));
    mv16(a0 + m_sub2_x, lo_w(M68K.d[0]));
    mv16(a0 + m_sub2_y, lo_w(M68K.d[1]));
}

/* Obj55_HoverPos */
static void hover(void)
{
    uint32_t a0 = A[0];
    move_b(D(0), m68k_rd8(a0 + o_mapping_frame));
    call_routine(S2_CalcSine);
    asr_w(D(1), 7);
    add_w(D(1), m68k_rd16(Boss_Y_pos));
    mv16(a0 + o_y_pos, lo_w(M68K.d[1]));
    addi_m8(a0 + o_mapping_frame, 4);
}

/* The first entry's animation, from its start */
static void set_animation(uint8_t anim)
{
    A[2] = Boss_AnimationArray;
    mv8(A[2], anim);
    A[2] += 1;
    mv8(A[2], 0);
}

static void surface(void)
{
    uint32_t a0 = A[0];
    abi_Boss_MoveObject();
    mv16(a0 + o_x_pos, m68k_rd16(Boss_X_pos));
    hover();
    cmp_m16(Boss_Y_pos, 0x290);
    if (!f_cs()) return;
    mv16(Boss_Y_pos, 0x290);
    addi_m8(a0 + o_boss_routine, 2);
    mv16(Boss_Countdown, 0xA8);
    if (!btst(m68k_rd8(a0 + o_done), 7)) set_animation(0x10);
}

static void wait(void)
{
    uint32_t a0 = A[0];
    if (!btst(m68k_rd8(a0 + o_done), 7)) {
        hover();
        sub_m16(Boss_Countdown, 1);
        if (!f_mi()) return;
        set_animation(5);
    }
    addi_m8(a0 + o_boss_routine, 2);
    mv16(Boss_Y_vel, 0xFFC0);
}

/* A little up, then under; the shooter next, or if it was hit the chain */
static void dive(void)
{
    uint32_t a0 = A[0];
    abi_Boss_MoveObject();
    boss_place();
    if (!btst(m68k_rd8(a0 + o_done), 6)) {
        cmp_m16(Boss_Y_pos, 0x28C);
        if (!f_cs()) return;
        mv16(Boss_Y_pos, 0x28C);
        mv16(Boss_Y_vel, 0x80);
        ori_m8(a0 + o_done, 0x40);
        return;
    }
    cmp_m16(Boss_Y_pos, 0x2D0);
    if (f_cs()) return;
    mv16(Boss_Y_pos, 0x2D0);
    clr8(a0 + o_boss_routine);
    addi_m8(a0 + o_boss_subtype, 2);
    if (btst(m68k_rd8(a0 + o_done), 7)) addi_m8(a0 + o_boss_subtype, 2);
}

/* Obj55_Main_End */
static void main_end(void)
{
    uint32_t a0 = A[0];
    abi_Boss_HandleHits();
    cmp_m8(a0 + o_flash, 0x1F);
    if (f_eq()) {
        A[1] = Boss_AnimationArray;
        andi_m8(A[1], 0xF0);
        ori_m8(A[1], 3);
        ori_m8(a0 + o_done, 0x80);
    }
    animate_boss(Ani_obj55);
    place_parts();
    jump_routine(S2_DisplaySprite);
}

static void defeated(void)
{
    uint32_t a0 = A[0];
    clr16(Normal_palette_line2_1);
    sub_m16(Boss_Countdown, 1);
    if (!f_mi()) {
        cmp_m16(Boss_Countdown, 0x1E);
        if (f_cs()) mv8(a0 + m_frame, 0x0B);
        else abi_Boss_LoadExplosion();
        jump_routine(S2_DisplaySprite);
        return;
    }
    if (tst8(Boss_defeated_flag) == 0) {
        boss_music_back();
        mv8(Boss_defeated_flag, 1);
    }
    cmp_m16(Camera_Max_X_pos, 0x2A20);
    if (f_cs()) {
        add_m16(Camera_Max_X_pos, 2);
    } else {
        mv16(Camera_Max_X_pos, 0x2A20);
        cmp_m16(a0 + o_y_pos, 0x2D0);
        if (!f_cs()) {
            jump_routine(S2_DeleteObject);
            return;
        }
    }
    add_m16(a0 + o_y_pos, 1);
    place_parts();
    jump_routine(S2_DisplaySprite);
}

static void main_part(void)
{
    uint32_t t = indexed(Obj55_MainStates, A[0] + o_boss_routine);
    switch (t) {
    case 0x032FFE: main_init(); break;
    case 0x033078: surface(); main_end(); break;
    case 0x0330BA: wait(); main_end(); break;
    case 0x033104: dive(); main_end(); break;
    case 0x0331A6: defeated(); break;
    default: jump_routine(t); break;
    }
}

/* ---- The laser shooter ---- */

static void shooter_init(void)
{
    uint32_t a0 = A[0];
    clr16(Normal_palette_line2_1);
    mv16(Boss_X_pos, 0x2940);
    bclr_m8(a0 + o_render_flags, 0);
    move_w(D(1), m68k_rd16(MainCharacter + o_x_pos));
    cmp_w(M68K.d[1], 0x293A);
    if (!f_cs()) bchg_m8(a0 + o_render_flags, 0);
    mv16(Boss_Y_pos, 0x2B0);
    mv16(a0 + o_y_pos, 0x2B0);
    mv8(a0 + o_boss_routine, 2);
    mv8(a0 + o_collision_flags, 0x8A);
    mv8(a0 + m_frame, 5);
    moveq(D(0), 7);
    moveq(D(2), 7);
    moveq(D(4), 0);
    move_w(D(5), m68k_rd16(Boss_Y_pos));
    do {
        add_w(D(5), 0x0F);
        mv8(a0 + m_sub2_frame + idx(M68K.d[4]), lo_b(M68K.d[0]));
        mv16(a0 + m_sub2_y + idx(M68K.d[4]), lo_w(M68K.d[5]));
        add_w(D(4), 6);
    } while (dbra(D(2)));
    mv8(a0 + m_children, 8);
    mv16(Boss_Y_vel, 0xFF80);
    mv8(a0 + o_targets, 0);
    mv8(Boss_CollisionRoutine, 1);
}

/* Obj55_LaserShooter_FacePlayer */
static void face_player(void)
{
    uint32_t a0 = A[0];
    move_w(D(0), m68k_rd16(MainCharacter + o_x_pos));
    sub_w(D(0), m68k_rd16(a0 + o_x_pos));
    if (!f_lt()) {
        sub_w(D(0), 8);
        if (!f_lt()) bset_m8(a0 + o_render_flags, 0);
    } else {
        add_w(D(0), 8);
        if (!f_gt()) bclr_m8(a0 + o_render_flags, 0);
    }
}

/* The place on the winding stalk at the angle d3, about d5, d6: x in d1, y in d0 */
static void wind_at(void)
{
    move_b(D(0), M68K.d[3]);
    call_routine(S2_CalcSine);
    asr_w(D(1), 4);
    add_w(D(1), M68K.d[5]);
    asr_w(D(0), 6);
    add_w(D(0), M68K.d[6]);
}

/* Obj55_LaserShooter_Wind */
static void wind(void)
{
    uint32_t a0 = A[0];
    move_w(D(5), m68k_rd16(Boss_X_pos));
    move_w(D(6), m68k_rd16(Boss_Y_pos));
    move_b(D(3), m68k_rd8(a0 + o_mapping_frame));
    wind_at();
    mv16(a0 + o_x_pos, lo_w(M68K.d[1]));
    mv16(a0 + o_y_pos, lo_w(M68K.d[0]));
    addi_m8(a0 + o_mapping_frame, 2);
    moveq(D(2), 7);
    moveq(D(4), 0);
    do {
        add_w(D(6), 0x0F);
        sub_b(D(3), 0x10);
        wind_at();
        mv16(a0 + m_sub2_x + idx(M68K.d[4]), lo_w(M68K.d[1]));
        mv16(a0 + m_sub2_y + idx(M68K.d[4]), lo_w(M68K.d[0]));
        add_w(D(4), 6);
    } while (dbra(D(2)));
}

static void rise(void)
{
    abi_Boss_MoveObject();
    cmp_m16(Boss_Y_pos, 0x240);
    if (!f_cs()) return;
    mv16(Boss_Y_pos, 0x240);
    mv16(Boss_Y_vel, 0);
    addi_m8(A[0] + o_boss_routine, 2);
    mv16(Boss_Countdown, 0x80);
    mv8(A[0] + o_shots, 3);
}

/* Its muzzle back from the shot */
static void end_recoil(void)
{
    subi_m8(A[0] + o_recoil, 1);
    if (f_eq()) mv8(A[0] + m_frame, 5);
}

/* Three shots, at three of the four heights; then down */
static void choose_target(void)
{
    uint32_t a0 = A[0];
    end_recoil();
    sub_m16(Boss_Countdown, 1);
    if (!f_eq()) return;
    subi_m8(a0 + o_shots, 1);
    if (f_mi()) {
        mv16(Boss_Y_vel, 0x80);
        mv8(a0 + o_boss_routine, 8);
        return;
    }
    call_routine(S2_RandomNumber);
    do {
        addi_b(D(0), 1);
        and_w(D(0), 3);
    } while (btst(m68k_rd8(a0 + o_targets), M68K.d[0] & 7));
    bset_m8(a0 + o_targets, M68K.d[0] & 7);
    add_w(D(0), M68K.d[0]);
    mv16(Boss_Countdown, m68k_rd16(Obj55_LaserTargets + idx(M68K.d[0])));
    addi_m8(a0 + o_boss_routine, 2);
    move_w(D(0), m68k_rd16(Boss_Countdown));        /* Obj55_MoveTowardTarget */
    sub_w(D(0), m68k_rd16(Boss_Y_pos));
    mv16(Boss_Y_vel, f_mi() ? 0xFF80 : 0x80);
}

static void aim(void)
{
    uint32_t a0 = A[0];
    abi_Boss_MoveObject();
    move_w(D(0), m68k_rd16(Boss_Countdown));
    tst16(Boss_Y_vel);
    bool up = f_mi();
    cmp_w(M68K.d[0], m68k_rd16(Boss_Y_pos));
    if (f_cs() == up) return;
    mv16(Boss_Y_vel, 0);
    mv8(a0 + o_recoil, 8);
    mv8(a0 + m_frame, 6);
    call_routine(S2_AllocateObject);
    if (!f_eq()) return;
    mv8(A[1] + o_id, 0x55);
    mv8(A[1] + o_boss_subtype, 8);
    mv32(A[1] + o_boss, a0);
    move_b(D(0), 0xEA);
    call_routine(S2_PlaySound);
    mv8(a0 + o_boss_routine, 4);
    mv16(Boss_Countdown, 0x28);
    mv16(Boss_Y_vel, 0xFF80);
}

/* Under the oil: false there, the boss itself next */
static bool lower(void)
{
    uint32_t a0 = A[0];
    end_recoil();
    abi_Boss_MoveObject();
    cmp_m16(Boss_Y_pos, 0x2B0);
    if (f_cs()) return true;
    mv16(Boss_Y_pos, 0x2B0);
    mv16(Boss_Y_vel, 0);
    mv8(a0 + o_boss_routine, 0);
    mv8(a0 + o_boss_subtype, 2);
    return false;
}

static void shooter(void)
{
    uint32_t t = indexed(Obj55_ShooterStates, A[0] + o_boss_routine);
    switch (t) {
    case 0x033222: shooter_init(); return;
    case 0x033296: rise(); break;
    case 0x0332C6: choose_target(); break;
    case 0x033324: aim(); break;
    case 0x033388:
        if (!lower()) return;
        break;
    default: jump_routine(t); return;
    }
    face_player();
    wind();
    jump_routine(S2_DisplaySprite);
}

/* ---- The chain of spikes ---- */

static void chain_init(void)
{
    uint32_t a0 = A[0];
    clr16(Normal_palette_line2_1);
    mv16(Boss_X_pos, 0x28C0);
    bclr_m8(a0 + o_render_flags, 0);
    move_w(D(1), m68k_rd16(MainCharacter + o_x_pos));
    cmp_w(M68K.d[1], 0x293A);
    if (!f_cs()) {
        mv16(Boss_X_pos, 0x29C0);
        bset_m8(a0 + o_render_flags, 0);
    }
    mv16(Boss_Y_pos, 0x2A0);
    mv8(a0 + m_frame, 2);
    mv8(a0 + o_collision_flags, 0x8A);
    addi_m8(a0 + o_boss_routine, 2);
    mv8(a0 + m_width, 0x80);
    clr8(a0 + o_mapping_frame);
    moveq(D(0), 7);
    moveq(D(1), 7);
    moveq(D(2), 0);
    do {
        mv8(a0 + m_sub2_frame + idx(M68K.d[2]), lo_b(M68K.d[1]));
        add_w(D(2), 6);
    } while (dbra(D(0)));
    mv8(a0 + m_children, 8);
    mv8(Boss_CollisionRoutine, 2);
}

/* Obj55_SpikeChain_Rotate: the place on its arc at the angle d3: x in d1, y in d0 */
static void rotate(void)
{
    move_b(D(0), M68K.d[3]);
    call_routine(S2_CalcSine);
    muls_w(D(1), 0x68);
    asr_l(D(1), 8);
    if (!btst(m68k_rd8(A[0] + o_render_flags), 0)) neg_w(D(1));
    add_w(D(1), m68k_rd16(Boss_X_pos));
    muls_w(D(0), 0x68);
    asr_l(D(0), 8);
    add_w(D(0), m68k_rd16(Boss_Y_pos));
}

static void chain_main(void)
{
    uint32_t a0 = A[0];
    move_b(D(0), m68k_rd8(a0 + o_mapping_frame));
    addi_b(D(0), 0x40);
    move_b(D(3), M68K.d[0]);
    rotate();
    mv16(a0 + o_x_pos, lo_w(M68K.d[1]));
    mv16(a0 + o_y_pos, lo_w(M68K.d[0]));
    addi_m8(a0 + o_mapping_frame, 1);
    moveq(D(2), 7);
    moveq(D(4), 0);
    do {
        sub_b(D(3), 6);
        rotate();
        mv16(a0 + m_sub2_x + idx(M68K.d[4]), lo_w(M68K.d[1]));
        mv16(a0 + m_sub2_y + idx(M68K.d[4]), lo_w(M68K.d[0]));
        add_w(D(4), 6);
    } while (dbra(D(2)));
    cmp_m8(a0 + o_mapping_frame, 0xFE);
    if (!f_cs()) {
        mv8(a0 + o_boss_routine, 0);
        mv8(a0 + o_boss_subtype, 4);
        return;
    }
    static const uint8_t frames[3][2] = { { 0x52, 0x15 }, { 0x6B, 3 }, { 0x92, 2 } };
    move_b(D(0), m68k_rd8(a0 + o_mapping_frame));
    int i;
    for (i = 0; i < 3; i++) {
        moveq(D(1), (int8_t)frames[i][1]);
        cmp_b(M68K.d[0], frames[i][0]);
        if (f_cs()) break;
    }
    if (i == 3) moveq(D(1), 4);
    mv8(a0 + m_frame, lo_b(M68K.d[1]));
    jump_routine(S2_DisplaySprite);
}

static void chain(void)
{
    uint32_t t = indexed(Obj55_ChainStates, A[0] + o_boss_routine);
    switch (t) {
    case 0x033468: chain_init(); break;
    case 0x0334CC: chain_main(); break;
    default: jump_routine(t); break;
    }
}

/* ---- The laser, and the wave it makes on the platforms ---- */

static void laser_init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine_secondary, 2);
    mv32(a0 + o_mappings, Obj55_MapUnc_33756);
    mv16(a0 + o_art_tile, 0x38C);
    ori_m8(a0 + o_render_flags, 4);
    mv8(a0 + o_priority, 4);
    A[1] = m68k_rd32(a0 + o_boss);
    uint32_t a1 = A[1];
    mv16(a0 + o_x_pos, m68k_rd16(a1 + o_x_pos));
    mv16(a0 + o_y_pos, m68k_rd16(a1 + o_y_pos));
    mv8(a0 + o_mapping_frame, 0x0C);
    move_w(D(0), 0xFFE0);
    mv16(a0 + o_x_vel, 0xFC00);
    if (btst(m68k_rd8(a1 + o_render_flags), 0)) {
        neg_w(D(0));
        neg_m16(a0 + o_x_vel);
    }
    add_m16(a0 + o_x_pos, lo_w(M68K.d[0]));
    mv8(a0 + o_collision_flags, 0xAF);
}

/* Obj55_Laser_CreateWave: at the edge of a platform, on its other side */
static void check_ground(void)
{
    uint32_t a0 = A[0];
    cmp_m16(a0 + o_y_pos, 0x250);
    if (f_cs()) return;
    tst16(a0 + o_x_vel);
    if (!f_mi()) {
        move_w(D(0), m68k_rd16(a0 + o_x_pos));
        cmp_w(M68K.d[0], 0x2980);
        if (!f_cs()) return;
        cmp_w(M68K.d[0], 0x297C);
        if (f_cs()) return;
        move_w(D(1), 0x2988);
    } else {
        move_w(D(0), m68k_rd16(a0 + o_x_pos));
        cmp_w(M68K.d[0], 0x2900);
        if (f_cs()) return;
        cmp_w(M68K.d[0], 0x2904);
        if (!f_cs()) return;
        move_w(D(1), 0x28F8);
    }
    call_routine(S2_AllocateObject);
    if (!f_eq()) return;
    uint32_t a1 = A[1];
    mv8(a1 + o_id, 0x55);
    mv8(a1 + o_boss_subtype, 8);
    mv8(a1 + o_routine_secondary, 4);
    mv8(a1 + o_collision_flags, 0x8B);
    mv8(a1 + o_anim, 2);
    mv8(a1 + o_mapping_frame, 0x0D);
    mv16(a1 + o_y_vel, 0);
    mv32(a1 + o_mappings, Obj55_MapUnc_33756);
    mv16(a1 + o_art_tile, 0x38C);
    call_routine(Adjust2PArtPointer);               /* the laser's, not the wave's: the original's slip */
    ori_m8(a1 + o_render_flags, 4);
    mv8(a1 + o_priority, 2);
    mv16(a1 + o_wait, 5);
    mv8(a1 + o_waves, 7);
    mv16(a1 + o_x_vel, m68k_rd16(a0 + o_x_vel));
    mv16(a1 + o_x_pos, lo_w(M68K.d[1]));
    mv16(a1 + o_y_pos, 0x250);
    move_b(D(0), 0xEB);
    call_routine(S2_PlaySound);
}

/* Another ahead of it, 8 in all */
static void wave(void)
{
    uint32_t a0 = A[0];
    sub_m16(a0 + o_wait, 1);
    if (f_mi()) {
        mv16(a0 + o_wait, 0xC7);
        subi_m8(a0 + o_waves, 1);
        if (!f_mi()) {
            call_routine(S2_AllocateObjectAfterCurrent);
            if (f_eq()) {
                boss_copy(a0);
                uint32_t a1 = A[1];
                mv16(a1 + o_wait, 5);
                mv16(a1 + o_anim, 0x200);
                move_w(D(0), 0x10);
                tst16(a1 + o_x_vel);
                if (f_mi()) neg_w(D(0));
                add_m16(a1 + o_x_pos, lo_w(M68K.d[0]));
                move_b(D(0), 0xEB);
                call_routine(S2_PlaySound);
            }
        }
    }
    animate(Ani_obj55);
    jump_routine(S2_MarkObjGone);
}

static void laser(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_routine_secondary));
    move_w(D(0), m68k_rd16(Obj55_LaserStates + idx(M68K.d[0])));
    uint32_t t = Obj55_LaserStates + idx(M68K.d[0]);
    switch (t) {
    case 0x033586: laser_init(); break;
    case 0x0335DE:
        check_ground();
        call_routine(S2_ObjectMove);
        cmp_m16(a0 + o_x_pos, 0x2870);
        if (!f_cs()) {
            cmp_m16(a0 + o_x_pos, 0x2A10);
            if (f_cs()) {
                jump_routine(S2_DisplaySprite);
                break;
            }
        }
        jump_routine(S2_DeleteObject);
        break;
    case 0x0336B2: wave(); break;
    case 0x03370E: jump_routine(S2_DeleteObject); break;
    default: jump_routine(t); break;
    }
}

void abi_Obj55(void)
{
    uint32_t t = indexed(Obj55_Index, A[0] + o_boss_subtype);
    switch (t) {
    case 0x032FA8: init(); break;
    case 0x032FE6: main_part(); break;
    case 0x03320A: shooter(); break;
    case 0x033456: chain(); break;
    case 0x033570: laser(); break;
    default: jump_routine(t); break;
    }
}
