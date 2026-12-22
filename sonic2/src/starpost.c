/*
 * starpost.c - Sonic 2's object 79: the star post, its turning ball, what it saves and loads
 * (Obj79_LoadData), and the stars to the special stage (s2disasm Obj79; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 1F0B4-1F414, 1F4C4-1F616).
 */
#include "objops.h"

#define Obj79_Index             0x01F0C2u
#define Ani_obj79               0x01F414u
#define Obj79_MapUnc_1F424      0x01F424u
#define Obj79_MapUnc_1F4A0      0x01F4A0u
#define Object_Respawn_Table    W(0xFC00)
#define Game_Mode               W(0xF600)
#define Water_Level_1           W(0xF646)
#define Water_Level_2           W(0xF648)
#define Water_routine           W(0xF64D)
#define Water_fullscreen_flag   W(0xF64E)
#define Water_flag              W(0xF730)
#define SpecialStage_flag       W(0xF7CD)
#define Emerald_count           W(0xFFB1)
#define Extra_life_flags        W(0xFE1B)
#define Ring_count              W(0xFE20)
#define Timer                   W(0xFE22)
#define Last_star_pole_hit      W(0xFE30)
#define Saved_x_pos             W(0xFE32)
#define Saved_y_pos             W(0xFE34)
#define Saved_Water_Level       W(0xFE50)
#define Saved_Water_routine     W(0xFE52)
#define Saved_Water_move        W(0xFE53)
#define Saved_Camera_Max_Y_pos  W(0xFE56)
#define Ring_count_2P           W(0xFED0)
#define Last_star_pole_hit_2P   W(0xFEE0)
#define Camera_Min_X_pos        W(0xEEC8)
#define Camera_Max_Y_pos_target W(0xEEC6)
#define Camera_Max_Y_pos        W(0xEECE)

enum { o_x_center = 0x30, o_y_center = 0x32, o_star_angle = 0x34, o_time = 0x36, o_post = 0x3E, o_swing = 0x26,
       o_frame_count = 0x1B, p_layer = 0x3E };

/* The camera's and backgrounds' positions, saved from FE40 on */
static const uint16_t cameras[] = { 0xEE00, 0xEE04, 0xEE08, 0xEE0C, 0xEE10, 0xEE14, 0xEE18, 0xEE1C };

static void copy8(uint32_t to, uint32_t from)  { mv8(to, m68k_rd8(from)); }
static void copy16(uint32_t to, uint32_t from) { mv16(to, m68k_rd16(from)); }
static void copy32(uint32_t to, uint32_t from) { mv32(to, m68k_rd32(from)); }

static void save_data(void)
{
    uint32_t a0 = A[0];
    cmpa_w(3, 0xB000);
    if (!f_eq()) {                                  /* the second player's */
        copy8(Last_star_pole_hit_2P, a0 + o_subtype);
        copy8(W(0xFEE1), Last_star_pole_hit_2P);
        copy16(W(0xFEE2), a0 + o_x_pos);
        copy16(W(0xFEE4), a0 + o_y_pos);
        copy16(W(0xFEEC), Sidekick + o_art_tile);
        copy16(W(0xFEEE), Sidekick + p_layer);
        copy16(W(0xFEE6), Ring_count_2P);
        copy8(W(0xFE55), W(0xFEC7));
        copy32(W(0xFEE8), W(0xFED2));
        return;
    }
    copy8(Last_star_pole_hit, a0 + o_subtype);
    copy8(W(0xFE31), Last_star_pole_hit);
    copy16(Saved_x_pos, a0 + o_x_pos);
    copy16(Saved_y_pos, a0 + o_y_pos);
    copy16(W(0xFE3C), MainCharacter + o_art_tile);
    copy16(W(0xFE3E), MainCharacter + p_layer);
    copy16(W(0xFE36), Ring_count);
    copy8(W(0xFE54), Extra_life_flags);
    copy32(W(0xFE38), Timer);
    copy8(W(0xFE58), W(0xEEDF));
    copy16(Saved_Camera_Max_Y_pos, Camera_Max_Y_pos);
    for (unsigned i = 0; i < 8; i++) copy16(W(0xFE40) + 2 * i, W(cameras[i]));
    copy16(Saved_Water_Level, Water_Level_2);
    copy8(Saved_Water_routine, Water_routine);
    copy8(Saved_Water_move, Water_fullscreen_flag);
}

/* At a level's start after a post: what it saved, without the rings */
void abi_Obj79_LoadData(void)
{
    copy8(Last_star_pole_hit, W(0xFE31));
    copy16(MainCharacter + o_x_pos, Saved_x_pos);
    copy16(MainCharacter + o_y_pos, Saved_y_pos);
    copy16(Ring_count, W(0xFE36));
    copy8(Extra_life_flags, W(0xFE54));
    clr16(Ring_count);
    clr8(Extra_life_flags);
    copy32(Timer, W(0xFE38));
    mv8(Timer + 3, 0x3B);
    subi_m8(Timer + 2, 1);
    copy16(MainCharacter + o_art_tile, W(0xFE3C));
    copy16(MainCharacter + p_layer, W(0xFE3E));
    copy8(W(0xEEDF), W(0xFE58));
    copy8(Water_routine, Saved_Water_routine);
    copy16(Camera_Max_Y_pos, Saved_Camera_Max_Y_pos);
    copy16(Camera_Max_Y_pos_target, Saved_Camera_Max_Y_pos);
    for (unsigned i = 0; i < 8; i++) copy16(W(cameras[i]), W(0xFE40) + 2 * i);
    if (tst8(Water_flag) != 0) {
        copy16(Water_Level_2, Saved_Water_Level);
        copy8(Water_routine, Saved_Water_routine);
        copy8(Water_fullscreen_flag, Saved_Water_move);
    }
    tst8(Last_star_pole_hit);
    if (!f_mi()) return;
    move_w(D(0), m68k_rd16(Saved_x_pos));
    sub_w(D(0), 0xA0);
    mv16(Camera_Min_X_pos, lo_w(M68K.d[0]));
}

/* Four stars, with 50 rings and an emerald missing */
static void make_stars(void)
{
    uint32_t a0 = A[0];
    moveq(D(1), 3);
    moveq(D(2), 0);
    do {
        call_routine(S2_AllocateObjectAfterCurrent);
        if (!f_eq()) return;
        uint32_t a1 = A[1];
        copy8(a1 + o_id, a0 + o_id);
        mv32(a1 + o_mappings, Obj79_MapUnc_1F4A0);
        mv16(a1 + o_art_tile, 0x47C);
        mv8(a1 + o_render_flags, 4);
        mv8(a1 + o_routine, 8);
        move_w(D(0), m68k_rd16(a0 + o_x_pos));
        mv16(a1 + o_x_pos, lo_w(M68K.d[0]));
        mv16(a1 + o_x_center, lo_w(M68K.d[0]));
        move_w(D(0), m68k_rd16(a0 + o_y_pos));
        sub_w(D(0), 0x30);
        mv16(a1 + o_y_pos, lo_w(M68K.d[0]));
        mv16(a1 + o_y_center, lo_w(M68K.d[0]));
        copy8(a1 + o_priority, a0 + o_priority);
        mv8(a1 + o_width_pixels, 8);
        mv8(a1 + o_mapping_frame, 1);
        mv16(a1 + o_x_vel, 0xFC00);
        mv16(a1 + o_y_vel, 0);
        mv16(a1 + o_star_angle, lo_w(M68K.d[2]));
        add_w(D(2), 0x40);
    } while (dbra(D(1)));
}

/* d1: the last post hit by the player at a3 */
static void check_activation(void)
{
    uint32_t a0 = A[0];
    and_b(D(1), 0x7F);
    move_b(D(2), m68k_rd8(a0 + o_subtype));
    and_b(D(2), 0x7F);
    cmp_b(M68K.d[1], M68K.d[2]);
    if (!f_cs()) {                                  /* this one or a later: it's lit */
        if (tst8(a0 + o_anim) == 0) mv8(a0 + o_anim, 2);
        return;
    }
    move_w(D(0), m68k_rd16(A[3] + o_x_pos));
    sub_w(D(0), m68k_rd16(a0 + o_x_pos));
    add_w(D(0), 8);
    cmp_w(M68K.d[0], 0x10);
    if (!f_cs()) return;
    move_w(D(0), m68k_rd16(A[3] + o_y_pos));
    sub_w(D(0), m68k_rd16(a0 + o_y_pos));
    add_w(D(0), 0x40);
    cmp_w(M68K.d[0], 0x68);
    if (!f_cs()) return;
    move_w(D(0), 0xA1);
    call_routine(S2_PlaySound);
    call_routine(S2_AllocateObject);
    if (f_eq()) {                                   /* the ball that turns */
        uint32_t a1 = A[1];
        mv8(a1 + o_id, 0x79);
        mv8(a1 + o_routine, 6);
        copy16(a1 + o_x_center, a0 + o_x_pos);
        copy16(a1 + o_y_center, a0 + o_y_pos);
        sub_m16(a1 + o_y_center, 0x14);
        copy32(a1 + o_mappings, a0 + o_mappings);
        copy16(a1 + o_art_tile, a0 + o_art_tile);
        mv8(a1 + o_render_flags, 4);
        mv8(a1 + o_width_pixels, 8);
        mv8(a1 + o_priority, 4);
        mv8(a1 + o_mapping_frame, 2);
        mv16(a1 + o_time, 0x20);
        mv16(a1 + o_post, lo_w(a0));
        if (tst16(Two_player_mode) == 0) {
            cmp_m8(Emerald_count, 7);
            if (!f_eq()) {
                cmp_m16(Ring_count, 50);
                if (!f_cs()) make_stars();
            }
        }
    }
    mv8(a0 + o_anim, 1);
    save_data();
    A[2] = Object_Respawn_Table;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_respawn_index));
    bset_m8(A[2] + 2 + idx(M68K.d[0]), 0);
}

static void init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv32(a0 + o_mappings, Obj79_MapUnc_1F424);
    mv16(a0 + o_art_tile, 0x47C);
    call_routine(Adjust2PArtPointer);
    mv8(a0 + o_render_flags, 4);
    mv8(a0 + o_width_pixels, 8);
    mv8(a0 + o_priority, 5);
    A[2] = Object_Respawn_Table;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_respawn_index));
    uint32_t entry = A[2] + 2 + idx(M68K.d[0]);
    bclr_m8(entry, 7);
    if (!btst(m68k_rd8(entry), 0)) {
        move_b(D(1), m68k_rd8(Last_star_pole_hit));
        and_b(D(1), 0x7F);
        move_b(D(2), m68k_rd8(a0 + o_subtype));
        and_b(D(2), 0x7F);
        cmp_b(M68K.d[1], M68K.d[2]);
        if (f_cs()) return;
    }
    bset_m8(entry, 0);
    mv8(a0 + o_anim, 2);
}

static void post(void)
{
    if (tst16(Debug_placement_mode) == 0) {
        A[3] = MainCharacter;
        move_b(D(1), m68k_rd8(Last_star_pole_hit));
        check_activation();
        if (tst16(Two_player_mode) != 0) {
            A[3] = Sidekick;
            move_b(D(1), m68k_rd8(Last_star_pole_hit_2P));
            check_activation();
        }
    }
    animate(Ani_obj79);
    jump_routine(S2_MarkObjGone);
}

static void swinging_ball(void)
{
    uint32_t a0 = A[0];
    sub_m16(a0 + o_time, 1);
    if (f_mi()) {
        uint32_t a1 = A[1] = sext_w(m68k_rd16(a0 + o_post));
        cmp_m8(a1, 0x79);
        if (f_eq()) {
            mv8(a1 + o_anim, 2);
            mv8(a1 + o_mapping_frame, 0);
        }
        jump_routine(S2_DeleteObject);
        return;
    }
    move_b(D(0), m68k_rd8(a0 + o_swing));
    subi_m8(a0 + o_swing, 0x10);
    sub_b(D(0), 0x40);
    call_routine(S2_CalcSine);
    muls_w(D(1), 0xC00);
    swap_l(D(1));
    add_w(D(1), m68k_rd16(a0 + o_x_center));
    mv16(a0 + o_x_pos, lo_w(M68K.d[1]));
    muls_w(D(0), 0xC00);
    swap_l(D(0));
    add_w(D(0), m68k_rd16(a0 + o_y_center));
    mv16(a0 + o_y_pos, lo_w(M68K.d[0]));
    jump_routine(S2_MarkObjGone);
}

/* A star on its tilted circle: growing for 128 frames, as many at its size, and smaller */
static void star(void)
{
    uint32_t a0 = A[0];
    move_b(D(0), m68k_rd8(a0 + o_collision_property));
    if (!f_eq()) {                                  /* touched by the main player */
        and_b(D(0), 1);
        if (!f_eq()) {
            mv8(SpecialStage_flag, 1);
            mv8(Game_Mode, 0x10);
        }
        clr8(a0 + o_collision_property);
    }
    add_m16(a0 + o_star_angle, 0x0A);
    move_w(D(0), m68k_rd16(a0 + o_star_angle));
    and_w(D(0), 0xFF);
    call_routine(S2_CalcSine);
    asr_w(D(0), 5);
    asr_w(D(1), 3);
    move_w(D(3), M68K.d[1]);
    move_w(D(2), m68k_rd16(a0 + o_star_angle));
    and_w(D(2), 0x3E0);
    lsr_w(D(2), 5);
    moveq(D(5), 2);
    moveq(D(4), 0);
    cmp_w(M68K.d[2], 0x10);
    if (f_gt()) neg_w(D(1));
    and_w(D(2), 0x0F);
    cmp_w(M68K.d[2], 8);
    if (f_gt()) {
        neg_w(D(2));
        and_w(D(2), 7);
    }
    do {
        lsr_w(D(2), 1);
        if (!f_eq()) add_w(D(4), M68K.d[1]);
        asl_w(D(1), 1);
    } while (dbra(D(5)));
    asr_w(D(4), 4);
    add_w(D(0), M68K.d[4]);
    add_m16(a0 + o_time, 1);
    move_w(D(1), m68k_rd16(a0 + o_time));
    cmp_w(M68K.d[1], 0x80);
    bool scaled = !f_eq() && !f_gt();
    if (!scaled) {
        if (f_eq()) mv8(a0 + o_collision_flags, 0xD8);
        cmp_w(M68K.d[1], 0x180);
        if (f_gt()) {
            neg_w(D(1));
            add_w(D(1), 0x200);
            if (f_mi()) {
                jump_routine(S2_DeleteObject);
                return;
            }
            scaled = true;
        }
    }
    if (scaled) {
        muls_w(D(0), (int16_t)lo_w(M68K.d[1]));
        muls_w(D(3), (int16_t)lo_w(M68K.d[1]));
        asr_w(D(0), 7);
        asr_w(D(3), 7);
    }
    move_w(D(2), m68k_rd16(a0 + o_x_center));
    add_w(D(2), M68K.d[3]);
    mv16(a0 + o_x_pos, lo_w(M68K.d[2]));
    move_w(D(2), m68k_rd16(a0 + o_y_center));
    add_w(D(2), M68K.d[0]);
    mv16(a0 + o_y_pos, lo_w(M68K.d[2]));
    addi_m8(a0 + o_frame_count, 1);
    move_b(D(0), m68k_rd8(a0 + o_frame_count));
    and_w(D(0), 6);
    lsr_w(D(0), 1);
    cmp_b(M68K.d[0], 3);
    if (f_eq()) moveq(D(0), 1);
    mv8(a0 + o_mapping_frame, lo_b(M68K.d[0]));
    jump_routine(S2_MarkObjGone);
}

void abi_Obj79(void)
{
    uint32_t t = indexed(Obj79_Index, A[0] + o_routine);
    switch (t) {
    case 0x01F0CC: init(); /* fall through */
    case 0x01F12C: post(); break;
    case 0x01F230:
        animate(Ani_obj79);
        jump_routine(S2_MarkObjGone);
        break;
    case 0x01F240: swinging_ball(); break;
    case 0x01F536: star(); break;
    default: jump_routine(t); break;
    }
}
