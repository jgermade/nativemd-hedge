/*
 * mtzboss.c - Sonic 2's object 54: Metropolis' boss, with a laser; and 53: the seven balls
 * around it, one lost at each hit (s2disasm Obj54, Obj53; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 32288-32D7A).
 */
#include "boss.h"

#define Obj54_Index             0x032296u
#define Obj54_States            0x0323C8u
#define Obj54_AttackStates      0x03264Au
#define Obj54_LaserStates       0x032CBCu
#define Obj53_Index             0x03294Eu
#define Obj53_Angles            0x0329CCu
#define Obj53_Tilts             0x0329D3u
#define Ani_obj53               0x032D7Au
#define Obj54_MapUnc_32DC6      0x032DC6u

/* The boss; o_turns: bit 7 to the right, 6 turned once; o_flat: FF the orbit folds, 80 opens */
enum { o_turns = 0x2B, o_loose = 0x2C, o_lasers = 0x2D, o_attack = 0x2E, o_wait = 0x2F, o_radius = 0x33,
       o_lose = 0x38, o_radius_y = 0x39, o_flat = 0x3A, o_left = 0x3E };
/* The laser and its shooter */
enum { o_boss = 0x34 };
/* A ball: around the boss; then on its own */
enum { o_ball_angle = 0x28, o_ball_tilt = 0x29, o_center_y = 0x2A, o_depth = 0x30, o_center_x = 0x38,
       o_ball_angle_y = 0x3B, o_ball_flat = 0x3C, o_bounce = 0x2C, o_ground = 0x2E, o_harmless = 0x32 };

static void init(void)
{
    uint32_t a0 = A[0];
    mv32(a0 + o_mappings, Obj54_MapUnc_32DC6);
    mv16(a0 + o_art_tile, 0x37C);
    ori_m8(a0 + o_render_flags, 4);
    mv8(a0 + o_priority, 3);
    mv16(a0 + o_x_pos, 0x2B50);
    mv16(a0 + o_y_pos, 0x380);
    mv8(a0 + m_frame, 2);
    addi_m8(a0 + o_boss_subtype, 2);
    bset_m8(a0 + o_render_flags, 6);
    mv8(a0 + m_children, 2);
    mv8(a0 + o_collision_flags, 0x0F);
    mv8(a0 + o_hits, 8);
    mv8(a0 + o_left, 7);
    mv16(Boss_X_pos, m68k_rd16(a0 + o_x_pos));
    mv16(Boss_Y_pos, m68k_rd16(a0 + o_y_pos));
    mv16(Boss_X_vel, 0);
    mv16(Boss_Y_vel, 0x100);
    mv8(a0 + m_width, 0x20);
    clr8(a0 + o_turns);
    clr8(a0 + o_loose);
    mv8(a0 + o_mapping_frame, 0x40);
    mv8(a0 + o_radius, 0x27);
    mv8(a0 + o_radius_y, 0x27);
    mv16(a0 + m_sub2_x, m68k_rd16(a0 + o_x_pos));
    mv16(a0 + m_sub2_y, m68k_rd16(a0 + o_y_pos));
    mv8(a0 + m_sub2_frame, 0x0C);
    mv16(a0 + m_sub3_x, m68k_rd16(a0 + o_x_pos));
    mv16(a0 + m_sub3_y, m68k_rd16(a0 + o_y_pos));
    mv8(a0 + m_sub3_frame, 0);
    call_routine(S2_AllocateObject);
    if (f_eq()) {                                   /* the laser's shooter */
        uint32_t a1 = A[1];
        mv8(a1 + o_id, 0x54);
        mv8(a1 + o_boss_subtype, 6);
        mv8(a1 + o_mapping_frame, 0x13);
        mv32(a1 + o_mappings, Obj54_MapUnc_32DC6);
        mv16(a1 + o_art_tile, 0x37C);
        ori_m8(a1 + o_render_flags, 4);
        mv8(a1 + o_priority, 6);
        mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
        mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
        mv32(a1 + o_boss, a0);
        mv8(a1 + o_width_pixels, 0x20);
        call_routine(S2_AllocateObject);
        if (f_eq()) {                               /* the balls */
            mv8(A[1] + o_id, 0x53);
            mv32(A[1] + o_boss, a0);
        }
    }
    static const uint8_t anim[6] = { 0x10, 0, 3, 0, 1, 0 };
    A[2] = Boss_AnimationArray;
    for (int i = 0; i < 6; i++) {
        mv8(A[2], anim[i]);
        A[2] += 1;
    }
}

/* ---- What each state does ---- */

/* Obj54_CheckHit */
static void hits(void)
{
    if (!boss_hits(0x10, 0x40, 0x0F)) return;
    moveq(D(0), 0x64);
    call_routine(S2_AddPoints);
    mv16(Boss_Countdown, 0xEF);
    mv8(A[0] + o_boss_routine, 0x10);
    boss_capsule_art();
}

/* Robotnik's face in the second entry */
static void set_face(uint8_t anim)
{
    andi_m8(A[1] + 2, 0xF0);
    ori_m8(A[1] + 2, anim);
}

/* Obj54_AnimateFace: hit, it loses a ball and flies up; or it laughs at a player hurt */
static void hits_face(void)
{
    uint32_t a0 = A[0];
    hits();
    cmp_m8(a0 + o_flash, 0x3F);
    if (f_eq()) {
        st8(a0 + o_lose);
        A[1] = Boss_AnimationArray;
        set_face(5);
        if (tst8(a0 + o_left) != 0) {
            mv8(a0 + o_boss_routine, 0x0A);
            mv16(Boss_Y_vel, 0xFE80);
            subi_m8(a0 + o_left, 1);
            mv16(Boss_X_vel, 0);
        }
        mv16(Boss_X_vel, 0);
        return;
    }
    cmp_m8(MainCharacter + o_routine, 4);
    if (!f_eq()) {
        cmp_m8(Sidekick + o_routine, 4);
        if (!f_eq()) return;
    }
    A[1] = Boss_AnimationArray;
    move_b(D(0), m68k_rd8(A[1] + 2));
    and_b(D(0), 0x0F);
    cmp_b(M68K.d[0], 4);
    if (!f_eq()) set_face(4);
}

/* Obj54_AlignSprites */
static void place_parts(void)
{
    uint32_t a0 = A[0];
    move_w(D(0), m68k_rd16(a0 + o_x_pos));
    move_w(D(1), m68k_rd16(a0 + o_y_pos));
    mv16(a0 + m_sub2_x, lo_w(M68K.d[0]));
    mv16(a0 + m_sub2_y, lo_w(M68K.d[1]));
    mv16(a0 + m_sub3_x, lo_w(M68K.d[0]));
    mv16(a0 + m_sub3_y, lo_w(M68K.d[1]));
}

static void animate_and_display(void)
{
    animate_boss(Ani_obj53);
    place_parts();
    jump_routine(S2_DisplaySprite);
}

/* Obj54_Display */
static void show(void)
{
    hits_face();
    animate_and_display();
}

/* Obj54_MoveAndShow: up and down on a sine */
static void float_and_show(void)
{
    uint32_t a0 = A[0];
    mv16(a0 + o_x_pos, m68k_rd16(Boss_X_pos));
    move_b(D(0), m68k_rd8(a0 + o_mapping_frame));
    call_routine(S2_CalcSine);
    asr_w(D(0), 6);
    add_w(D(0), m68k_rd16(Boss_Y_pos));
    mv16(a0 + o_y_pos, lo_w(M68K.d[0]));
    addi_m8(a0 + o_mapping_frame, 4);
    show();
}

/* ---- Its states ---- */

/* Down to its height, then to the player's side */
static void descend(void)
{
    uint32_t a0 = A[0];
    abi_Boss_MoveObject();
    mv16(a0 + o_y_pos, m68k_rd16(Boss_Y_pos));
    cmp_m16(Boss_Y_pos, 0x4A0);
    if (!f_cs()) {
        addi_m8(a0 + o_boss_routine, 2);
        mv16(Boss_Y_vel, 0);
        mv16(Boss_X_vel, 0xFF00);
        bclr_m8(a0 + o_turns, 7);
        bclr_m8(a0 + o_render_flags, 0);
        move_w(D(0), m68k_rd16(MainCharacter + o_x_pos));
        cmp_w(M68K.d[0], m68k_rd16(Boss_X_pos));
        if (!f_cs()) {
            mv16(Boss_X_vel, 0x100);
            bset_m8(a0 + o_turns, 7);
            bset_m8(a0 + o_render_flags, 0);
        }
    }
    show();
}

/* To an end and to the other; there, up */
static void cross(void)
{
    uint32_t a0 = A[0];
    abi_Boss_MoveObject();
    bool turn = false;
    if (!btst(m68k_rd8(a0 + o_turns), 7)) {
        cmp_m16(Boss_X_pos, 0x2AD0);
        if (f_cs()) {
            bchg_m8(a0 + o_turns, 7);
            mv16(Boss_X_vel, 0x100);
            bset_m8(a0 + o_render_flags, 0);
            turn = true;
        }
    } else {
        cmp_m16(Boss_X_pos, 0x2BD0);
        if (!f_cs()) {
            bchg_m8(a0 + o_turns, 7);
            mv16(Boss_X_vel, 0xFF00);
            bclr_m8(a0 + o_render_flags, 0);
            turn = true;
        }
    }
    if (turn && bset_m8(a0 + o_turns, 6)) {
        addi_m8(a0 + o_boss_routine, 2);
        mv16(Boss_Y_vel, 0xFF00);
    }
    float_and_show();
}

/* To the middle, higher */
static void to_middle(void)
{
    uint32_t a0 = A[0];
    abi_Boss_MoveObject();
    cmp_m16(Boss_Y_pos, 0x470);
    if (f_cs()) mv16(Boss_Y_vel, 0);
    if (!btst(m68k_rd8(a0 + o_turns), 7)) {
        cmp_m16(Boss_X_pos, 0x2B50);
        if (f_cs()) mv16(Boss_X_vel, 0);
    } else {
        cmp_m16(Boss_X_pos, 0x2B50);
        if (!f_cs()) mv16(Boss_X_vel, 0);
    }
    move_w(D(0), m68k_rd16(Boss_X_vel));
    move_w(D(0), (uint32_t)(lo_w(M68K.d[0]) | m68k_rd16(Boss_Y_vel)));
    if (f_eq()) addi_m8(a0 + o_boss_routine, 2);
    float_and_show();
}

/* The balls' orbit wider, then flat */
static void open_orbit(void)
{
    uint32_t a0 = A[0];
    cmp_m8(a0 + o_radius, 0x68);
    if (f_cs()) {
        addi_m8(a0 + o_radius, 1);
        addi_m8(a0 + o_radius_y, 1);
    } else {
        subi_m8(a0 + o_radius_y, 1);
        if (f_eq()) addi_m8(a0 + o_boss_routine, 2);
    }
    float_and_show();
}

/* And back; then down again */
static void close_orbit(void)
{
    uint32_t a0 = A[0];
    cmp_m8(a0 + o_radius, 0x27);
    if (!f_cs()) {
        subi_m8(a0 + o_radius, 1);
    } else {
        addi_m8(a0 + o_radius_y, 1);
        cmp_m8(a0 + o_radius_y, 0x27);
        if (!f_cs()) {
            mv16(Boss_Y_vel, 0x100);
            mv8(a0 + o_boss_routine, 0);
            bclr_m8(a0 + o_turns, 6);
        }
    }
    float_and_show();
}

/* Hit: up, the balls close, until the lost one is gone */
static void retreat(void)
{
    uint32_t a0 = A[0];
    if (tst8(a0 + o_radius_y) != 0) subi_m8(a0 + o_radius_y, 1);
    else mv8(a0 + o_flat, 0xFF);
    cmp_m8(a0 + o_radius, 0x27);
    if (!f_cs()) subi_m8(a0 + o_radius, 1);
    abi_Boss_MoveObject();
    cmp_m16(Boss_Y_pos, 0x420);
    if (f_cs()) mv16(Boss_Y_vel, 0);
    if (tst8(a0 + o_loose) == 0) {
        if (tst8(a0 + o_flat) != 0) mv8(a0 + o_flat, 0x80);
        addi_m8(a0 + o_boss_routine, 2);
    }
    float_and_show();
}

/* The orbit again, or with no balls left its laser */
static void return_or_attack(void)
{
    uint32_t a0 = A[0];
    if (tst8(a0 + o_left) != 0) {
        if (tst8(a0 + o_flat) == 0) {
            cmp_m8(a0 + o_radius_y, 0x27);
            if (f_cs()) {
                addi_m8(a0 + o_radius_y, 1);
            } else {
                mv16(Boss_Y_vel, 0x100);
                mv8(a0 + o_boss_routine, 0);
                bclr_m8(a0 + o_turns, 6);
            }
        }
    } else {
        mv16(Boss_Y_vel, 0xFE80);
        mv16(Boss_X_vel, 0xFF00);
        bclr_m8(a0 + o_render_flags, 0);
        if (btst(m68k_rd8(a0 + o_turns), 7)) {
            mv16(Boss_X_vel, 0x100);
            bset_m8(a0 + o_render_flags, 0);
        }
        mv8(a0 + o_boss_routine, 0x0E);
        mv8(a0 + o_attack, 0);
        bclr_m8(a0 + o_turns, 6);
        mv8(a0 + o_wait, 0);
    }
    float_and_show();
}

/* Obj54_FireLaser: three, 30 frames apart */
static void fire(void)
{
    uint32_t a0 = A[0];
    sub_m16(Boss_Countdown, 1);
    if (!f_eq()) return;
    if (tst8(a0 + o_lasers) == 0) return;
    subi_m8(a0 + o_lasers, 1);
    call_routine(S2_AllocateObject);
    if (!f_eq()) return;
    mv8(A[1] + o_id, 0x54);
    mv8(A[1] + o_boss_subtype, 4);
    mv32(A[1] + o_boss, a0);
    mv16(Boss_Countdown, 0x1E);
    mv8(a0 + o_wait, 0x10);
}

/* At an end of its way up there: down, facing back */
static void start_dive(bool right)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_attack, 2);
    mv16(Boss_Y_vel, 0x180);
    mv8(a0 + o_lasers, 3);
    mv16(Boss_Countdown, 0x1E);
    if (right) bclr_m8(a0 + o_render_flags, 0);
    else bset_m8(a0 + o_render_flags, 0);
}

/* Side to side, high; at each end down and up, shooting */
static void attack(void)
{
    uint32_t a0 = A[0];
    if (tst8(a0 + o_wait) != 0) {
        subi_m8(a0 + o_wait, 1);
        show();
        return;
    }
    uint32_t t = indexed(Obj54_AttackStates, a0 + o_attack);
    switch (t) {
    case 0x032650:
        abi_Boss_MoveObject();
        cmp_m16(Boss_Y_pos, 0x420);
        if (f_cs()) mv16(Boss_Y_vel, 0);
        if (!btst(m68k_rd8(a0 + o_turns), 7)) {
            cmp_m16(Boss_X_pos, 0x2AF0);
            if (f_cs()) start_dive(false);
        } else {
            cmp_m16(Boss_X_pos, 0x2BB0);
            if (!f_cs()) start_dive(true);
        }
        break;
    case 0x0326B8:
        abi_Boss_MoveObject();
        cmp_m16(Boss_Y_pos, 0x4A0);
        if (!f_cs()) {
            mv16(Boss_Y_vel, 0xFE80);
            addi_m8(a0 + o_attack, 2);
            bchg_m8(a0 + o_turns, 7);
        } else if (!btst(m68k_rd8(a0 + o_turns), 7)) {
            cmp_m16(Boss_X_pos, 0x2AD0);
            if (f_cs()) mv16(Boss_X_vel, 0);
        } else {
            cmp_m16(Boss_X_pos, 0x2BD0);
            if (!f_cs()) mv16(Boss_X_vel, 0);
        }
        fire();
        break;
    case 0x032704:
        abi_Boss_MoveObject();
        cmp_m16(Boss_Y_pos, 0x470);
        if (f_cs()) {
            mv16(Boss_X_vel, 0x100);
            if (!btst(m68k_rd8(a0 + o_turns), 7)) mv16(Boss_X_vel, 0xFF00);
        }
        cmp_m16(Boss_Y_pos, 0x420);
        if (f_cs()) {
            mv16(Boss_Y_vel, 0);
            mv8(a0 + o_attack, 0);
        }
        fire();
        break;
    default: jump_routine(t); return;
    }
    float_and_show();
}

static void explode(void)
{
    uint32_t a0 = A[0];
    sub_m16(Boss_Countdown, 1);
    cmp_m16(Boss_Countdown, 0x3C);
    if (!f_cs()) {
        if (!f_mi()) {
            abi_Boss_LoadExplosion();
            A[1] = Boss_AnimationArray;
            mv8(A[1] + 2, 7);
        } else {
            bset_m8(a0 + o_render_flags, 0);
            clr16(Boss_X_vel);
            clr16(Boss_Y_vel);
            addi_m8(a0 + o_boss_routine, 2);
            mv16(Boss_Countdown, 0xFFEE);
            A[1] = Boss_AnimationArray;
            mv8(A[1] + 2, 3);
            call_routine(PlayLevelMusic);
        }
    }
    boss_place();
    animate_and_display();
}

static void escape(void)
{
    uint32_t a0 = A[0];
    mv16(Boss_X_vel, 0x400);
    mv16(Boss_Y_vel, 0xFFC0);
    cmp_m16(Camera_Max_X_pos, 0x2BF0);
    if (f_cs()) {
        add_m16(Camera_Max_X_pos, 2);
    } else if (!on_screen(a0)) {
        jump_routine(S2_DeleteObject);
        return;
    }
    if (tst8(Boss_defeated_flag) == 0) {
        mv8(Boss_defeated_flag, 1);
        call_routine(LoadPLC_AnimalExplosion);
    }
    abi_Boss_MoveObject();
    boss_float();
    hits();
    boss_place();
    animate_and_display();
}

static void boss(void)
{
    uint32_t t = indexed(Obj54_States, A[0] + o_boss_routine);
    switch (t) {
    case 0x0323DC: descend(); break;
    case 0x032456: cross(); break;
    case 0x0324DC: to_middle(); break;
    case 0x032524: open_orbit(); break;
    case 0x032544: close_orbit(); break;
    case 0x032574: retreat(); break;
    case 0x0325BE: return_or_attack(); break;
    case 0x03262E: attack(); break;
    case 0x032802: explode(); break;
    case 0x032864: escape(); break;
    default: jump_routine(t); break;
    }
}

/* ---- The laser, and what shoots it ---- */

static void laser(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_routine_secondary));
    move_w(D(0), m68k_rd16(Obj54_LaserStates + idx(M68K.d[0])));
    uint32_t t = Obj54_LaserStates + idx(M68K.d[0]);
    switch (t) {
    case 0x032CC0: {
        mv32(a0 + o_mappings, Obj54_MapUnc_32DC6);
        mv16(a0 + o_art_tile, 0x37C);
        ori_m8(a0 + o_render_flags, 4);
        mv8(a0 + o_priority, 5);
        mv8(a0 + o_mapping_frame, 0x12);
        addi_m8(a0 + o_routine_secondary, 2);
        A[1] = m68k_rd32(a0 + o_boss);
        uint32_t a1 = A[1];
        mv8(a0 + o_width_pixels, 0x50);
        mv16(a0 + o_x_pos, m68k_rd16(a1 + o_x_pos));
        mv16(a0 + o_y_pos, m68k_rd16(a1 + o_y_pos));
        add_m16(a0 + o_y_pos, 7);
        sub_m16(a0 + o_x_pos, 4);
        move_w(D(0), 0xFC00);
        if (btst(m68k_rd8(a1 + o_render_flags), 0)) {
            neg_w(D(0));
            add_m16(a0 + o_x_pos, 8);
        }
        mv16(a0 + o_x_vel, lo_w(M68K.d[0]));
        mv8(a0 + o_collision_flags, 0x99);
        move_b(D(0), 0xEA);
        call_routine(S2_PlaySound);
        break;
    }
    case 0x032D2C: break;
    default: jump_routine(t); return;
    }
    call_routine(S2_ObjectMove);
    cmp_m16(a0 + o_x_pos, 0x2AB0);
    if (!f_cs()) {
        cmp_m16(a0 + o_x_pos, 0x2BF0);
        if (f_cs()) {
            jump_routine(S2_DisplaySprite);
            return;
        }
    }
    jump_routine(S2_DeleteObject);
}

static void laser_shooter(void)
{
    uint32_t a0 = A[0];
    A[1] = m68k_rd32(a0 + o_boss);
    uint32_t a1 = A[1];
    cmp_m8(a1 + o_id, 0x54);
    if (!f_eq()) {
        jump_routine(S2_DeleteObject);
        return;
    }
    mv16(a0 + o_x_pos, m68k_rd16(a1 + o_x_pos));
    mv16(a0 + o_y_pos, m68k_rd16(a1 + o_y_pos));
    bclr_m8(a0 + o_render_flags, 0);
    if (btst(m68k_rd8(a1 + o_render_flags), 0)) bset_m8(a0 + o_render_flags, 0);
    jump_routine(S2_DisplaySprite);
}

void abi_Obj54(void)
{
    uint32_t t = indexed(Obj54_Index, A[0] + o_boss_subtype);
    switch (t) {
    case 0x03229E: init(); break;
    case 0x0323BA: boss(); break;
    case 0x032CAE: laser(); break;
    case 0x032D48: laser_shooter(); break;
    default: jump_routine(t); break;
    }
}

/* ---- Object 53: a ball ---- */

static void init_balls(void)
{
    uint32_t a0 = A[0];
    A[1] = a0;
    moveq(D(3), 6);
    moveq(D(2), 0);
    for (;;) {
        uint32_t a1 = A[1];
        mv8(a1 + o_width_pixels, 0x20);
        mv32(a1 + o_boss, m68k_rd32(a0 + o_boss));
        mv8(a1 + o_id, 0x53);
        mv32(a1 + o_mappings, Obj54_MapUnc_32DC6);
        mv16(a1 + o_art_tile, 0x37C);
        ori_m8(a1 + o_render_flags, 4);
        mv8(a1 + o_priority, 3);
        addi_m8(a1 + o_routine, 2);
        mv8(a1 + o_mapping_frame, 5);
        mv8(a1 + o_ball_angle, m68k_rd8(Obj53_Angles + idx(M68K.d[2])));
        mv8(a1 + o_ball_angle_y, m68k_rd8(Obj53_Angles + idx(M68K.d[2])));
        mv8(a1 + o_flat, m68k_rd8(Obj53_Tilts + idx(M68K.d[2])));
        mv8(a1 + o_ball_tilt, 0x40);
        mv8(a1 + o_collision_flags, 0x87);
        mv8(a1 + o_collision_property, 2);
        mv8(a1 + o_ball_flat, 0);
        add_w(D(2), 1);
        if (!dbra(D(3))) return;
        call_routine(S2_AllocateObject);
        if (!f_eq()) return;
    }
}

/* Obj53_OrbitBoss */
static void orbit(void)
{
    uint32_t a0 = A[0], a1 = A[1];
    move_b(D(0), m68k_rd8(a0 + o_ball_tilt));
    call_routine(S2_CalcSine);
    move_w(D(3), M68K.d[0]);
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a1 + o_radius));
    muls_w(D(0), (int16_t)lo_w(M68K.d[1]));
    move_w(D(5), M68K.d[0]);
    move_w(D(4), M68K.d[0]);
    move_b(D(2), m68k_rd8(a1 + o_radius_y));
    if (tst8(a1 + o_flat) != 0) move_w(D(2), 0x10);
    muls_w(D(2), (int16_t)lo_w(M68K.d[3]));
    move_w(D(6), m68k_rd16(a0 + o_center_x));
    move_b(D(0), m68k_rd8(a0 + o_ball_angle));
    call_routine(S2_CalcSine);
    muls_w(D(5), (int16_t)lo_w(M68K.d[0]));
    swap_l(D(5));
    add_w(D(5), M68K.d[6]);
    mv16(a0 + o_x_pos, lo_w(M68K.d[5]));
    muls_w(D(4), (int16_t)lo_w(M68K.d[1]));
    swap_l(D(4));
    mv16(a0 + o_depth, lo_w(M68K.d[4]));
    move_w(D(6), m68k_rd16(a0 + o_center_y));
    move_b(D(0), m68k_rd8(a0 + o_ball_angle_y));
    if (tst8(a1 + o_flat) != 0) move_b(D(0), m68k_rd8(a0 + o_ball_flat));
    call_routine(S2_CalcSine);
    muls_w(D(2), (int16_t)lo_w(M68K.d[0]));
    swap_l(D(2));
    add_w(D(2), M68K.d[6]);
    mv16(a0 + o_y_pos, lo_w(M68K.d[2]));
    addi_m8(a0 + o_ball_angle, 4);
    if (tst8(a1 + o_flat) == 0) {
        addi_m8(a0 + o_ball_angle_y, 8);
        return;
    }
    cmp_m8(a1 + o_flat, 0xFF);
    if (f_eq()) {
        cmp_m8(a0 + o_ball_flat, 0x40);
        if (f_cs()) addi_m8(a0 + o_ball_flat, 2);
        return;
    }
    cmp_m8(a1 + o_flat, 0x80);
    if (f_eq()) {
        subi_m8(a0 + o_ball_flat, 2);
        if (!f_mi()) return;
        clr8(a0 + o_ball_flat);
    }
    mv8(a1 + o_flat, 0);
}

/* Obj53_SetAnimPriority: nearer, larger and over the boss */
static void set_depth(void)
{
    uint32_t a0 = A[0];
    uint8_t frame, priority;
    move_w(D(0), m68k_rd16(a0 + o_depth));
    if (!f_mi()) {
        cmp_w(M68K.d[0], 0x0C);
        bool far = f_lt();
        frame = far ? 4 : 3;
        priority = far ? 2 : 1;
    } else {
        cmp_w(M68K.d[0], 0xFFF4);
        bool far = f_lt();
        frame = far ? 5 : 4;
        priority = far ? 7 : 6;
    }
    mv8(a0 + o_mapping_frame, frame);
    mv8(a0 + o_priority, priority);
}

/* Around the boss, until it loses one: that one falls towards the player */
static void around(void)
{
    uint32_t a0 = A[0];
    A[1] = m68k_rd32(a0 + o_boss);
    uint32_t a1 = A[1];
    mv16(a0 + o_center_y, m68k_rd16(a1 + o_y_pos));
    sub_m16(a0 + o_center_y, 4);
    mv16(a0 + o_center_x, m68k_rd16(a1 + o_x_pos));
    if (tst8(a1 + o_lose) != 0) {
        mv8(a1 + o_lose, 0);
        addi_m8(a1 + o_loose, 1);
        addi_m8(a0 + o_routine, 2);
        mv8(a0 + o_harmless, 0x3C);
        mv8(a0 + o_anim, 2);
        mv16(a0 + o_y_vel, 0xFC00);
        move_w(D(1), 0xFF80);
        move_w(D(0), m68k_rd16(MainCharacter + o_x_pos));
        sub_w(D(0), m68k_rd16(a0 + o_x_pos));
        if (f_mi()) neg_w(D(1));
        cmp_m16(a0 + o_x_pos, 0x2AF0);
        if (f_cs()) move_w(D(1), 0x80);
        cmp_m16(a0 + o_x_pos, 0x2BB0);
        if (!f_cs()) move_w(D(1), 0xFF80);
        bclr_m8(a0 + o_render_flags, 0);
        tst_w(M68K.d[1]);
        if (!f_mi()) bset_m8(a0 + o_render_flags, 0);
        mv16(a0 + o_x_vel, lo_w(M68K.d[1]));
    } else {
        cmp_m8(a0 + o_collision_property, 2);
        if (!f_eq()) mv8(a1 + o_collision_flags, 0);
    }
    orbit();
    set_depth();
    jump_routine(S2_DisplaySprite);
}

/* Obj53_FaceLeader */
static void face_player(void)
{
    uint32_t a0 = A[0];
    move_w(D(0), m68k_rd16(MainCharacter + o_x_pos));
    sub_w(D(0), m68k_rd16(a0 + o_x_pos));
    if (!f_mi()) bset_m8(a0 + o_render_flags, 0);
    else bclr_m8(a0 + o_render_flags, 0);
}

/* It can be hit after a second */
static void arm(void)
{
    uint32_t a0 = A[0];
    tst8(a0 + o_harmless);
    if (f_mi()) return;
    subi_m8(a0 + o_harmless, 1);
    if (f_mi()) mv8(a0 + o_collision_flags, 0xDA);
}

static void pop(void)
{
    mv8(A[0] + o_mapping_frame, 0x14);
    mv8(A[0] + o_anim, 6);
}

/* Obj53_Animate */
static void animate_ball(void)
{
    uint32_t a0 = A[0];
    cmp_m8(a0 + o_collision_property, 0xFE);
    if (!f_gt()) {
        pop();
        addi_m8(a0 + o_routine, 2);
    }
    animate(Ani_obj53);
    jump_routine(S2_DisplaySprite);
}

static void fall(void)
{
    uint32_t a0 = A[0];
    arm();
    call_routine(S2_ObjectMoveAndFall);
    sub_m16(a0 + o_y_vel, 0x20);
    cmp_m16(a0 + o_y_vel, 0x180);
    if (!f_lt()) mv16(a0 + o_y_vel, 0x180);
    cmp_m16(a0 + o_y_pos, 0x4AC);
    if (!f_cs()) {
        mv16(a0 + o_y_pos, 0x4AC);
        mv16(a0 + o_ground, 0x4AC);
        mv8(a0 + o_bounce, 1);
        addi_m8(a0 + o_routine, 2);
        face_player();
    }
    animate_ball();
}

/* As a Robotnik on legs, hopping to the player; it bursts hit or having hurt one */
static void hop(void)
{
    uint32_t a0 = A[0];
    arm();
    cmp_m8(MainCharacter + o_routine, 4);
    if (!f_eq()) cmp_m8(Sidekick + o_routine, 4);
    if (f_eq()) pop();
    cmp_m8(a0 + o_collision_property, 0xFE);
    if (!f_gt()) pop();
    cmp_m8(a0 + o_mapping_frame, 0x0B);
    if (!f_eq()) {
        animate_ball();
        return;
    }
    move_b(D(0), m68k_rd8(a0 + o_bounce));
    call_routine(S2_CalcSine);
    neg_w(D(0));
    asr_w(D(0), 2);
    add_w(D(0), m68k_rd16(a0 + o_ground));
    cmp_w(M68K.d[0], 0x4AC);
    if (f_cs()) {
        mv16(a0 + o_y_pos, lo_w(M68K.d[0]));
        addi_m8(a0 + o_bounce, 1);
        if (btst(m68k_rd8(a0 + o_bounce), 0)) {
            moveq(D(0), -1);
            if (btst(m68k_rd8(a0 + o_render_flags), 0)) neg_w(D(0));
            add_m16(a0 + o_x_pos, lo_w(M68K.d[0]));
        }
    } else {
        mv16(a0 + o_y_pos, 0x4AC);
        face_player();
        mv8(a0 + o_bounce, 1);
    }
    jump_routine(S2_DisplaySprite);
}

void abi_Obj53(void)
{
    uint32_t t = indexed(Obj53_Index, A[0] + o_routine);
    switch (t) {
    case 0x032958: init_balls(); break;
    case 0x0329DA: around(); break;
    case 0x032B64: fall(); break;
    case 0x032BDC: hop(); break;
    case 0x032C98:
        move_b(D(0), 0xC4);
        call_routine(S2_PlaySound);
        A[1] = m68k_rd32(A[0] + o_boss);
        subi_m8(A[1] + o_loose, 1);
        jump_routine(S2_DeleteObject);
        break;
    default: jump_routine(t); break;
    }
}
