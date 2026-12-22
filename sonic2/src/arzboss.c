/*
 * arzboss.c - Sonic 2's object 89: Aquatic Ruin's boss: a hammer on two totem poles that shoot
 * arrows (s2disasm Obj89; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 30480-30D68).
 */
#include "boss.h"

#define Obj89_Index             0x03048Eu
#define Obj89_States            0x03062Eu
#define Obj89_PillarStates      0x0309C8u
#define Obj89_ShakeOffsets      0x030AB0u
#define Obj89_ArrowOffsets      0x030B42u
#define Obj89_ArrowStates       0x030BBEu
#define Ani_obj89_Arrow         0x030D2Cu
#define Obj89_MapUnc_30D68      0x030D68u
#define Ani_obj89               0x030DC8u
#define Obj89_MapUnc_30E04      0x030E04u
#define Plc_Buffer              W(0xF680)
#define Player_mode             W(0xFF70)

/* The boss */
enum { o_defeated = 0x2C, o_hammer_vel = 0x2E, o_left = 0x38, o_hammer_y = 0x3A, o_shoot = 0x3E };
/* The poles and arrows */
enum { o_boss = 0x2A, o_arrow_routine = 0x2A, o_timer = 0x30, o_eyes = 0x34, o_shaking = 0x38, o_parent = 0x38 };

static void write_animations(void)
{
    static const uint8_t anim[8] = { 4, 0, 0, 0, 2, 0, 1, 0 };
    A[2] = Boss_AnimationArray;
    for (int i = 0; i < 8; i++) {
        mv8(A[2], anim[i]);
        A[2] += 1;
    }
}

/* Between the poles? */
static bool inside(uint32_t player)
{
    move_w(D(0), m68k_rd16(player + o_x_pos));
    cmp_w(M68K.d[0], 0x2A60);
    if (f_lt()) return false;
    cmp_w(M68K.d[0], 0x2B60);
    return !f_gt();
}

static bool everyone_in(void)
{
    if (tst16(Player_mode) != 0) return true;
    if (!inside(MainCharacter)) return false;
    cmp_m8(Sidekick + 0x2A, 0x81);
    return f_eq() || inside(Sidekick);
}

/* With both players between them, the poles rise */
static void raise_pillars(void)
{
    uint32_t a0 = A[0];
    mv8(Screen_Shaking_Flag, 1);
    mv16(a0 + o_art_tile, 0x3E0);
    mv32(a0 + o_mappings, Obj89_MapUnc_30E04);
    ori_m8(a0 + o_render_flags, 4);
    mv8(a0 + m_width, 0x20);
    mv8(a0 + o_priority, 2);
    mv8(a0 + o_boss_subtype, 2);
    mv16(a0 + o_x_pos, 0x2AE0);
    mv16(a0 + o_y_pos, 0x388);
    mv16(Boss_X_pos, 0x2AE0);
    mv16(Boss_Y_pos, 0x388);
    bset_m8(a0 + o_render_flags, 6);
    mv8(a0 + m_children, 3);
    mv8(a0 + o_collision_flags, 0x0F);
    mv8(a0 + o_hits, 8);
    mv8(a0 + m_frame, 8);
    mv16(a0 + o_hammer_vel, 0xFC80);
    clr8(Boss_CollisionRoutine);
    mv16(a0 + m_sub2_x, 0x2AE0);
    mv16(a0 + m_sub2_y, 0x488);
    mv8(a0 + m_sub2_frame, 0);
    mv16(a0 + m_sub3_x, 0x2AE0);
    mv16(a0 + m_sub3_y, 0x488);
    mv8(a0 + m_sub3_frame, 9);
    mv16(a0 + m_sub4_x, 0x2AE0);
    mv16(a0 + m_sub4_y, 0x488);
    mv8(a0 + m_sub4_frame, 6);
    mv16(Boss_Y_vel, 0x100);
    call_routine(S2_AllocateObject);
    if (!f_eq()) return;
    uint32_t a1 = A[1];
    mv8(a1 + o_id, 0x89);
    mv32(a1 + o_mappings, Obj89_MapUnc_30D68);
    ori_m8(a1 + o_render_flags, 4);
    mv16(a1 + o_art_tile, 0x3E0);
    mv8(a1 + o_width_pixels, 0x10);
    mv8(a1 + o_priority, 4);
    mv16(a1 + o_x_pos, 0x2A50);
    mv16(a1 + o_y_pos, 0x510);
    addi_m8(a1 + o_boss_subtype, 4);
    mv32(a1 + o_boss, a0);
    mv8(a1 + o_mapping_frame, 0);
    mv8(a1 + o_priority, 2);
    mv8(a1 + o_y_radius, 0x20);
    A[2] = a1;
    call_routine(S2_AllocateObjectAfterCurrent);
    if (!f_eq()) return;
    boss_copy(A[2]);                                /* the right one */
    bset_m8(A[1] + o_render_flags, 0);
    mv16(A[1] + o_x_pos, 0x2B70);
}

/* ---- The boss ---- */

static void float_and_hits(void)
{
    boss_float();
    if (!boss_hits(8, 0x40, 0x0F)) return;
    boss_defeat(8);
    A[1] = Boss_AnimationArray;
    mv8(A[1] + 2, 5);
    mv8(A[1] + 3, 0);
    boss_capsule_art();
    mv8(A[0] + m_sub2_frame, 5);
}

/* Obj89_Main_HandleFace: it laughs at a player hurt, and looks hurt when hit */
static void face(void)
{
    uint32_t a0 = A[0];
    float_and_hits();
    cmp_m8(MainCharacter + o_routine, 4);
    if (!f_eq()) cmp_m8(Sidekick + o_routine, 4);
    if (f_eq()) {
        A[1] = Boss_AnimationArray;
        mv8(A[1] + 3, 0x31);
    }
    cmp_m8(a0 + o_flash, 0x3F);
    if (!f_eq()) return;
    A[1] = Boss_AnimationArray;
    mv8(A[1] + 3, 0xC0);
}

/* The parts at its place; once defeated, the hammer falls */
static void align_parts(void)
{
    uint32_t a0 = A[0];
    move_w(D(0), m68k_rd16(a0 + o_x_pos));
    move_w(D(1), m68k_rd16(a0 + o_y_pos));
    mv16(a0 + m_sub2_x, lo_w(M68K.d[0]));
    mv16(a0 + m_sub2_y, lo_w(M68K.d[1]));
    mv16(a0 + m_sub4_x, lo_w(M68K.d[0]));
    mv16(a0 + m_sub4_y, lo_w(M68K.d[1]));
    if (tst8(a0 + o_defeated) == 0) {
        mv16(a0 + m_sub3_x, lo_w(M68K.d[0]));
        mv16(a0 + m_sub3_y, lo_w(M68K.d[1]));
        mv16(a0 + o_hammer_y, lo_w(M68K.d[1]));
        return;
    }
    cmp_m16(Boss_Countdown, 0x78);
    if (f_gt()) return;
    sub_m16(a0 + m_sub3_x, 1);
    boss_part_falls(a0 + o_hammer_y, a0 + o_hammer_vel, a0 + m_sub3_y, 0x540);
}

static void move_and_face(void)
{
    abi_Boss_MoveObject();
    face();
    align_parts();
}

static void show(void)
{
    animate_boss(Ani_obj89);
    jump_routine(S2_DisplaySprite);
}

static void descend(void)
{
    uint32_t a0 = A[0];
    move_and_face();
    cmp_m16(Boss_Y_pos, 0x430);
    if (!f_lt()) {
        mv16(Boss_Y_pos, 0x430);
        addi_m8(a0 + o_boss_routine, 2);
        mv16(Boss_Y_vel, 0);
        mv16(Boss_X_vel, 0xFF38);
        st8(a0 + o_left);
    }
    show();
}

static void to_pillar(void)
{
    uint32_t a0 = A[0];
    move_and_face();
    bool there;
    if (tst8(a0 + o_left) == 0) {
        cmp_m16(Boss_X_pos, 0x2B10);
        there = !f_lt();
    } else {
        cmp_m16(Boss_X_pos, 0x2AB0);
        there = !f_gt();
    }
    if (there) {
        addi_m8(a0 + o_boss_routine, 2);
        mv16(Boss_X_vel, 0);
    }
    show();
}

static void aim(void)
{
    uint32_t a0 = A[0];
    move_and_face();
    cmp_m8(a0 + o_mapping_frame, 0xC0);
    if (f_eq()) {
        A[1] = Boss_AnimationArray;
        andi_m8(A[1] + 4, 0xF0);
        ori_m8(A[1] + 4, 3);
        addi_m8(a0 + o_boss_routine, 2);
        if (btst(m68k_rd8(a0 + o_render_flags), 0)) st8(a0 + o_left);
        else sf8(a0 + o_left);
        mv16(Boss_Countdown, 0x1E);
        move_b(D(0), 0xBD);
        call_routine(S2_PlaySound);
    }
    show();
}

static void strike(void)
{
    uint32_t a0 = A[0];
    cmp_m16(Boss_Countdown, 0x14);
    if (f_eq()) {
        bset_m8(a0 + o_shoot, 0);
        mv8(Boss_CollisionRoutine, 1);
    }
    sub_m16(Boss_Countdown, 1);
    if (f_mi()) {
        clr8(Boss_CollisionRoutine);
        mv8(a0 + o_boss_routine, 2);
        mv16(Boss_X_vel, bchg_m8(a0 + o_render_flags, 0) ? 0xFF38 : 0xC8);
    }
    move_and_face();
    show();
}

static void explode(void)
{
    uint32_t a0 = A[0];
    st8(a0 + o_defeated);
    sub_m16(Boss_Countdown, 1);
    if (!f_mi()) {
        abi_Boss_LoadExplosion();
    } else {
        mv8(a0 + m_children, 3);
        A[2] = Boss_AnimationArray;
        mv8(A[2] + 4, 1);
        mv8(A[2] + 5, 0);
        mv8(A[2] + 2, 0);
        mv8(A[2] + 3, 0);
        bset_m8(a0 + o_render_flags, 0);
        clr16(Boss_X_vel);
        clr16(Boss_Y_vel);
        addi_m8(a0 + o_boss_routine, 2);
        mv16(Boss_Countdown, 0xFFEE);
    }
    boss_place();
    animate_boss(Ani_obj89);
    align_parts();
    jump_routine(S2_DisplaySprite);
}

static void leave_tail(void)
{
    abi_Boss_MoveObject();
    float_and_hits();
    boss_place();
    animate_boss(Ani_obj89);
    align_parts();
    jump_routine(S2_DisplaySprite);
}

/* Falls 18 frames, rises 24, and the music is the zone's again */
static void recover(void)
{
    add_m16(Boss_Countdown, 1);
    if (f_eq()) {
        clr16(Boss_Y_vel);
    } else if (f_mi()) {
        add_m16(Boss_Y_vel, 0x18);
    } else {
        cmp_m16(Boss_Countdown, 0x18);
        if (f_cs()) {
            sub_m16(Boss_Y_vel, 8);
        } else if (f_eq()) {
            clr16(Boss_Y_vel);
            boss_music_back();
        } else {
            cmp_m16(Boss_Countdown, 0x20);
            if (!f_cs()) addi_m8(A[0] + o_boss_routine, 2);
        }
    }
    leave_tail();
}

static void escape(void)
{
    mv16(Boss_X_vel, 0x400);
    mv16(Boss_Y_vel, 0xFFC0);
    cmp_m16(Camera_Max_X_pos, 0x2C00);
    if (f_cs()) {
        add_m16(Camera_Max_X_pos, 2);
    } else if (!on_screen(A[0])) {
        jump_routine(S2_DeleteObject);
        return;
    }
    leave_tail();
}

static void boss(void)
{
    uint32_t t = indexed(Obj89_States, A[0] + o_boss_routine);
    switch (t) {
    case 0x03063C: descend(); break;
    case 0x03067A: to_pillar(); break;
    case 0x0306B8: aim(); break;
    case 0x030706: strike(); break;
    case 0x03088C: explode(); break;
    case 0x0308F4: recover(); break;
    case 0x03095C: escape(); break;
    default: jump_routine(t); break;
    }
}

/* ---- The poles ---- */

/* Obj89_Pillar_SolidObject: solid 4 pixels lower */
static void solid(void)
{
    uint32_t a0 = A[0];
    move_w(D(1), 0x23);
    move_w(D(2), 0x44);
    move_w(D(3), 0x45);
    move_w(D(4), m68k_rd16(a0 + o_x_pos));
    uint16_t y = m68k_rd16(a0 + o_y_pos);
    add_m16(a0 + o_y_pos, 4);
    call_routine(S2_SolidObject);
    mv16(a0 + o_y_pos, y);
}

/* The boss's (a3) blow: a pair of eyes, and an arrow from them */
static void shoot(void)
{
    call_routine(S2_AllocateObject);
    if (!f_eq()) return;
    uint32_t a1 = A[1], a3 = A[3];
    mv8(a1 + o_id, 0x89);
    mv8(a1 + o_boss_subtype, 4);
    mv8(a1 + o_routine_secondary, 8);
    mv32(a1 + o_mappings, Obj89_MapUnc_30D68);
    mv16(a1 + o_art_tile, 0x3E0);
    ori_m8(a1 + o_render_flags, 4);
    moveq(D(6), 0);
    mv8(a1 + o_mapping_frame, 2);
    mv16(a1 + o_x_pos, 0x2A6A);
    if (tst8(a3 + o_left) != 0) {
        *D(6) = set_b(M68K.d[6], 0xFF);
        mv16(a1 + o_x_pos, 0x2B56);
        bset_m8(a1 + o_render_flags, 0);
    }
    mv16(a1 + o_timer, 0x28);
    call_routine(S2_RandomNumber);
    and_w(D(0), 3);
    add_w(D(0), M68K.d[0]);
    mv16(a1 + o_y_pos, m68k_rd16(Obj89_ArrowOffsets + idx(M68K.d[0])));
    A[2] = a1;
    call_routine(S2_AllocateObject);
    if (!f_eq()) return;
    a1 = A[1];
    mv8(a1 + o_id, 0x89);
    mv8(a1 + o_boss_subtype, 4);
    mv8(a1 + o_routine_secondary, 6);
    mv32(a1 + o_eyes, A[2]);
    mv8(a1 + o_subtype, lo_b(M68K.d[6]));
    mv32(a1 + o_parent, a3);
}

/* Obj89_Pillar_ChkShake: 31 frames */
static void shake(void)
{
    uint32_t a0 = A[0], a3 = A[3];
    if (tst8(a0 + o_shaking) == 0) return;
    tst16(a0 + o_timer);
    if (!f_gt()) mv16(a0 + o_timer, 0x1F);
    sub_m16(a0 + o_timer, 1);
    if (!f_gt()) {
        sf8(a0 + o_shaking);
        mv16(a0 + o_timer, 0);
        mv16(a0 + o_x_pos, tst8(a3 + o_left) == 0 ? 0x2A50 : 0x2B70);
        mv16(a0 + o_y_pos, 0x488);
        return;
    }
    move_w(D(1), 0x2A50);
    if (tst8(a3 + o_left) != 0) move_w(D(1), 0x2B70);
    move_b(D(0), m68k_rd8(Vint_runcount_low));
    and_w(D(0), 1);
    add_w(D(0), M68K.d[0]);
    add_w(D(1), m68k_rd16(Obj89_ShakeOffsets + idx(M68K.d[0])));
    mv16(a0 + o_x_pos, lo_w(M68K.d[1]));
    move_w(D(1), 0x488);
    add_w(D(1), m68k_rd16(Obj89_ShakeOffsets + idx(M68K.d[0])));
    mv16(a0 + o_y_pos, lo_w(M68K.d[1]));
}

static void pillar_up(void)
{
    uint32_t a0 = A[0];
    solid();
    move_b(D(0), m68k_rd8(Vint_runcount_low));
    and_b(D(0), 0x1F);
    if (f_eq()) {
        move_w(D(0), 0xE1);
        call_routine(S2_PlaySound);
    }
    sub_m16(a0 + o_y_pos, 1);
    cmp_m16(a0 + o_y_pos, 0x488);
    if (f_gt()) return;
    addi_m8(a0 + o_routine_secondary, 2);
    mv8(Screen_Shaking_Flag, 0);
}

static void pillar_wait(void)
{
    uint32_t a0 = A[0];
    solid();
    A[3] = m68k_rd32(a0 + o_boss);
    if (btst(m68k_rd8(A[3] + o_shoot), 0)) {
        bool boss_left = tst8(A[3] + o_left) != 0;
        if (btst(m68k_rd8(a0 + o_render_flags), 0) == boss_left) {
            bclr_m8(A[3] + o_shoot, 0);
            shoot();
            st8(a0 + o_shaking);
        }
    }
    shake();
}

/* ---- The arrows ---- */

static void arrow_init(void)
{
    uint32_t a0 = A[0];
    mv32(a0 + o_mappings, Obj89_MapUnc_30D68);
    mv16(a0 + o_art_tile, 0x3E0);
    ori_m8(a0 + o_render_flags, 4);
    mv8(a0 + m_width, 0x90);
    mv8(a0 + o_priority, 4);
    addi_m8(a0 + o_arrow_routine, 2);
    A[1] = m68k_rd32(a0 + o_eyes);
    mv16(a0 + o_x_pos, m68k_rd16(A[1] + o_x_pos));
    mv16(a0 + o_y_pos, m68k_rd16(A[1] + o_y_pos));
    mv16(a0 + o_y_vel, 4);
    mv8(a0 + o_mapping_frame, 4);
    add_m16(a0 + o_y_pos, 9);
    if (tst8(a0 + o_subtype) != 0) {
        bset_m8(a0 + o_status, 0);
        bset_m8(a0 + o_render_flags, 0);
        mv16(a0 + o_x_vel, 0xFFFD);
    } else {
        mv16(a0 + o_x_vel, 3);
    }
    mv8(a0 + o_collision_flags, 0xB0);
}

/* To the other pole */
static void arrow_fly(void)
{
    uint32_t a0 = A[0];
    if (btst(m68k_rd8(a0 + o_status), 7)) mv8(a0 + o_arrow_routine, 8);
    move_w(D(0), m68k_rd16(a0 + o_x_pos));
    add_w(D(0), m68k_rd16(a0 + o_x_vel));
    tst16(a0 + o_x_vel);
    bool stuck;
    if (f_mi()) {
        cmp_w(M68K.d[0], 0x2A77);
        stuck = !f_gt();
        if (stuck) move_w(D(0), 0x2A77);
    } else {
        cmp_w(M68K.d[0], 0x2B49);
        stuck = !f_lt();
        if (stuck) move_w(D(0), 0x2B49);
    }
    if (!stuck) {
        mv16(a0 + o_x_pos, lo_w(M68K.d[0]));
        return;
    }
    addi_m8(a0 + o_arrow_routine, 2);
    mv16(a0 + o_x_pos, lo_w(M68K.d[0]));
    move_b(D(0), 0xDD);
    call_routine(S2_PlaySound);
}

/* A platform for 31 frames after a player is on it */
static void arrow_platform(void)
{
    uint32_t a0 = A[0];
    if (tst16(a0 + o_timer) == 0) {
        move_w(D(1), 0x1B);
        move_w(D(2), 1);
        move_w(D(3), 2);
        move_w(D(4), m68k_rd16(a0 + o_x_pos));
        call_routine(S2_PlatformObject);
        if (!btst(m68k_rd8(a0 + o_status), 3)) return;
        mv16(a0 + o_timer, 0x1F);
    }
    sub_m16(a0 + o_timer, 1);
    if (f_eq()) mv8(a0 + o_arrow_routine, 6);
}

static void drop(unsigned bit, uint32_t player)
{
    if (!bclr_m8(A[0] + o_status, bit)) return;
    A[1] = player;
    bset_m8(A[1] + o_status, 1);
    bclr_m8(A[1] + o_status, 3);
}

static void arrow(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0);
    A[1] = m68k_rd32(a0 + o_parent);
    cmp_m8(A[1] + o_boss_routine, 8);
    if (!f_lt()) mv8(a0 + o_arrow_routine, 6);
    move_b(D(0), m68k_rd8(a0 + o_arrow_routine));
    move_w(D(1), m68k_rd16(Obj89_ArrowStates + idx(M68K.d[0])));
    uint32_t t = Obj89_ArrowStates + idx(M68K.d[1]);
    switch (t) {
    case 0x030BC8: arrow_init(); return;
    case 0x030C36: arrow_fly(); break;
    case 0x030C86:
        mv8(a0 + o_collision_flags, 0);
        if (btst(m68k_rd8(a0 + o_status), 7)) addi_m8(a0 + o_arrow_routine, 2);
        arrow_platform();
        animate(Ani_obj89_Arrow);
        break;
    case 0x030CAC:                                  /* falls */
        drop(3, MainCharacter);
        drop(4, Sidekick);
        move_w(D(0), m68k_rd16(a0 + o_y_pos));
        add_w(D(0), m68k_rd16(a0 + o_y_vel));
        cmp_w(M68K.d[0], 0x4F0);
        if (f_gt()) {
            jump_routine(S2_DeleteObject);
            return;
        }
        mv16(a0 + o_y_pos, lo_w(M68K.d[0]));
        break;
    case 0x030CC8: jump_routine(S2_DeleteObject); return;
    default: jump_routine(t); return;
    }
    jump_routine(S2_DisplaySprite);
}

static void pillar(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0);
    A[1] = m68k_rd32(a0 + o_boss);
    cmp_m8(A[1] + o_boss_routine, 8);
    if (!f_lt()) mv8(a0 + o_routine_secondary, 4);
    move_b(D(0), m68k_rd8(a0 + o_routine_secondary));
    move_w(D(1), m68k_rd16(Obj89_PillarStates + idx(M68K.d[0])));
    uint32_t t = Obj89_PillarStates + idx(M68K.d[1]);
    switch (t) {
    case 0x0309D2: pillar_up(); break;
    case 0x030A04: pillar_wait(); break;
    case 0x030B4A:                                  /* down */
        mv8(Screen_Shaking_Flag, 1);
        add_m16(a0 + o_y_pos, 1);
        cmp_m16(a0 + o_y_pos, 0x510);
        if (!f_lt()) {
            mv8(Screen_Shaking_Flag, 0);
            jump_routine(S2_DeleteObject);
            return;
        }
        break;
    case 0x030B9E: arrow(); return;
    case 0x030B6C:                                  /* the eyes */
        sub_m16(a0 + o_timer, 1);
        if (f_eq()) {
            jump_routine(S2_DeleteObject);
            return;
        }
        break;
    default: jump_routine(t); return;
    }
    jump_routine(S2_DisplaySprite);
}

void abi_Obj89(void)
{
    uint32_t t = indexed(Obj89_Index, A[0] + o_boss_subtype);
    switch (t) {
    case 0x030494:
        ccr_logic(m68k_rd32(Plc_Buffer), 32);
        if (!f_eq()) return;
        if (everyone_in()) raise_pillars();
        write_animations();
        break;
    case 0x030620: boss(); break;
    case 0x0309A8: pillar(); break;
    default: jump_routine(t); break;
    }
}
