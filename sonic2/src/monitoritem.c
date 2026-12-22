/*
 * monitoritem.c - Sonic 2's object 2E: what comes out of a monitor (s2disasm Obj2E; REV01).
 * Init (the picture of the monitor's kind; with two players the kind is random, or always
 * the teleporter), rising until it stops, then its effect: Robotnik's hurt, the extra lives,
 * ten rings (with the lives at 100 and 200), the speed shoes, the shield, the invincibility,
 * the teleporter (swapping both players and everything of theirs) and the question mark;
 * then shown $1D frames more.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 12854-12CCE).
 */
#include "objops.h"

#define Obj2E_Index                 0x012862u
#define Obj2E_Types                 0x012924u
#define Obj2E_MapUnc                0x012D36u
#define Touch_ChkHurt2              0x015A90u
#define teleport_swap_table         0x012C52u

#define Camera_Y_pos                W(0xEE04)
#define Camera_Y_pos_P2             W(0xEE24)
#define Camera_Max_Y_Pos_Changing   W(0xEEDE)
#define Teleport_timer              W(0xF622)
#define Teleport_flag               W(0xF623)
#define Sonic_top_speed             W(0xF760)
#define Sonic_acceleration          W(0xF762)
#define Sonic_deceleration          W(0xF764)
#define Sonic_LastLoadedDPLC        W(0xF766)
#define Player_1_loaded_object_blocks W(0xF786)
#define Player_2_loaded_object_blocks W(0xF789)
#define Current_Boss_ID             W(0xF7AA)
#define Tails_LastLoadedDPLC        W(0xF7DE)
#define TailsTails_LastLoadedDPLC   W(0xF7DF)
#define Life_count                  W(0xFE12)
#define Super_Sonic_flag            W(0xFE19)
#define Extra_life_flags            W(0xFE1B)
#define Update_HUD_lives            W(0xFE1C)
#define Update_HUD_rings            W(0xFE1D)
#define Timer_minute_word_1         W(0xFE1E)       /* Update_HUD_timer */
#define Ring_count                  W(0xFE20)
#define Tails_top_speed             W(0xFEC0)
#define Tails_acceleration          W(0xFEC2)
#define Tails_deceleration          W(0xFEC4)
#define Life_count_2P               W(0xFEC6)
#define Extra_life_flags_2P         W(0xFEC7)
#define Update_HUD_lives_2P         W(0xFEC8)
#define Update_HUD_rings_2P         W(0xFEC9)
#define Update_HUD_timer_2P         W(0xFECA)
#define Ring_count_2P               W(0xFED0)
#define Rings_Collected             W(0xFEF0)
#define Rings_Collected_2P          W(0xFEF2)
#define Monitors_Broken             W(0xFEF4)
#define Monitors_Broken_2P          W(0xFEF6)
#define Player_mode                 W(0xFF70)
#define Two_player_items            W(0xFF74)
#define Dynamic_Object_RAM          W(0xB400)
#define Sonic_Shield                W(0xD180)
#define Tails_Shield                W(0xD1C0)
#define Sonic_InvincibilityStars    W(0xD200)
#define Tails_InvincibilityStars    W(0xD300)

enum { o_status_secondary = 0x2B, o_invincibility_time = 0x32, o_speedshoes_time = 0x34,
       o_air_left = 0x28, o_interact = 0x3D, o_parent = 0x3E, o_prev_anim = 0x1D };

static void sonic_1up(void)
{
    add_m16(Monitors_Broken, 1);
    addi_m8(Life_count, 1);
    addi_m8(Update_HUD_lives, 1);
    move_w(D(0), 0x98);
    jump_routine(S2_PlayMusic);
}

static void tails_1up(void)
{
    add_m16(Monitors_Broken_2P, 1);
    addi_m8(Life_count_2P, 1);
    addi_m8(Update_HUD_lives_2P, 1);
    move_w(D(0), 0x98);
    jump_routine(S2_PlayMusic);
}

/* Ten more at a, 999 at most */
static void ten_more(uint32_t a)
{
    add_m16(a, 10);
    cmp_m16(a, 999);
    if (!f_cs()) mv16(a, 999);
}

static void super_ring(void)
{
    add_m16(A[2], 1);
    A[2] = Ring_count;
    A[3] = Update_HUD_rings;
    A[4] = Extra_life_flags;
    A[5] = Rings_Collected;
    cmpa_w(1, 0xB000);
    if (!f_eq()) {
        A[2] = Ring_count_2P;
        A[3] = Update_HUD_rings_2P;
        A[4] = Extra_life_flags_2P;
        A[5] = Rings_Collected_2P;
    }
    ten_more(A[5]);
    ten_more(A[2]);
    ori_m8(A[3], 1);
    bool life = false;
    cmp_m16(A[2], 100);
    if (!f_cs()) {
        life = !bset_m8(A[4], 1);
        if (!life) {
            cmp_m16(A[2], 200);
            if (!f_cs()) life = !bset_m8(A[4], 2);
        }
    }
    if (!life) {
        move_w(D(0), 0xB5);
        jump_routine(S2_PlayMusic);
        return;
    }
    cmpa_w(1, 0xB000);                              /* ChkPlayer_1up */
    if (f_eq()) sonic_1up(); else tails_1up();
}

static void super_shoes(void)
{
    add_m16(A[2], 1);
    bset_m8(A[1] + o_status_secondary, 2);
    mv16(A[1] + o_speedshoes_time, 0x4B0);
    cmpa_w(1, 0xB000);
    bool sonic = f_eq();
    if (sonic) {
        cmp_m16(Player_mode, 2);
        sonic = !f_eq();
    }
    if (sonic) {
        mv16(Sonic_top_speed, 0xC00);
        mv16(Sonic_acceleration, 0x18);
        mv16(Sonic_deceleration, 0x80);
    } else {
        mv16(Tails_top_speed, 0xC00);
        mv16(Tails_acceleration, 0x18);
        mv16(Tails_deceleration, 0x80);
    }
    move_w(D(0), 0xFB);
    jump_routine(S2_PlayMusic);
}

/* An object of the kind id at a, its parent the player at a1 */
static void attach(uint32_t a, uint8_t id)
{
    mv8(a, id);
    mv16(a + o_parent, lo_w(A[1]));
}

static void shield(void)
{
    add_m16(A[2], 1);
    bset_m8(A[1] + o_status_secondary, 0);
    move_w(D(0), 0xAF);
    call_routine(S2_PlayMusic);
    attach(tst8(A[0] + o_parent + 1) == 0 ? Sonic_Shield : Tails_Shield, 0x38);
}

static void invincible(void)
{
    add_m16(A[2], 1);
    if (tst8(Super_Sonic_flag) != 0) return;
    bset_m8(A[1] + o_status_secondary, 1);
    mv16(A[1] + o_invincibility_time, 0x4B0);
    if (tst8(Current_Boss_ID) == 0) {
        cmp_m8(A[1] + o_air_left, 12);
        if (f_hi()) {
            move_w(D(0), 0x97);
            call_routine(S2_PlayMusic);
        }
    }
    attach(tst8(A[0] + o_parent + 1) == 0 ? Sonic_InvincibilityStars : Tails_InvincibilityStars, 0x35);
}

/* The bytes / longs at a and b swapped through d0 */
static void swap8(uint32_t a, uint32_t b)
{
    move_b(D(0), m68k_rd8(a));
    mv8(a, m68k_rd8(b));
    mv8(b, lo_b(M68K.d[0]));
}
static void swap32(uint32_t a, uint32_t b)
{
    M68K.d[0] = m68k_rd32(a);
    ccr_logic(M68K.d[0], 32);
    mv32(a, m68k_rd32(b));
    mv32(b, M68K.d[0]);
}

/* The player at a1 after the swap: its shield and stars, its size, the object it stands on */
static void swapped(uint32_t shield_obj, uint32_t stars, uint8_t radius, unsigned off, unsigned on)
{
    attach(shield_obj, 0x38);
    attach(stars, 0x35);
    if (!btst(m68k_rd8(A[1] + o_status), 2)) {
        mv8(A[1] + o_y_radius, radius);
        mv8(A[1] + o_x_radius, 9);
    }
    if (!btst(m68k_rd8(A[1] + o_status), 3)) return;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[1] + o_interact));
    lsl_w(D(0), 6);
    add_l(D(0), 0xFFFFB000);
    A[2] = M68K.d[0];
    bclr_m8(A[2] + o_status, off);
    bset_m8(A[2] + o_status, on);
}

static void swap_players(void)
{
    A[3] = teleport_swap_table;
    moveq(D(2), 0x11);
    do {
        movea_w(1, m68k_rd16(A[3]));
        movea_w(2, m68k_rd16(A[3] + 2));
        move_w(D(1), m68k_rd16(A[3] + 4));
        A[3] += 6;
        do {
            move_w(D(0), m68k_rd16(A[1]));
            mv16(A[1], m68k_rd16(A[2]));
            mv16(A[2], lo_w(M68K.d[0]));
            A[1] += 2;
            A[2] += 2;
        } while (dbra(D(1)));
    } while (dbra(D(2)));
    mv8(MainCharacter + o_prev_anim, 1);
    mv8(Sidekick + o_prev_anim, 1);
    mv8(MainCharacter + o_mapping_frame, 0);
    mv8(Sidekick + o_mapping_frame, 0);
    mv8(Sonic_LastLoadedDPLC, 0xFF);
    mv8(Tails_LastLoadedDPLC, 0xFF);
    mv8(TailsTails_LastLoadedDPLC, 0xFF);
    A[1] = Player_1_loaded_object_blocks;
    A[2] = Player_2_loaded_object_blocks;
    moveq(D(1), 2);
    do {
        swap8(A[1], A[2]);
        A[1]++;
        A[2]++;
    } while (dbra(D(1)));
    sub_m16(Camera_Y_pos, 0x180);
    sub_m16(Camera_Y_pos_P2, 0x180);
    move_w(D(0), m68k_rd16(MainCharacter + o_art_tile));
    mv16(MainCharacter + o_art_tile, m68k_rd16(MainCharacter + o_art_tile) & 0x7FFF);
    tst16(Sidekick + o_art_tile);
    if (f_mi()) mv16(MainCharacter + o_art_tile, m68k_rd16(MainCharacter + o_art_tile) | 0x8000);
    mv16(Sidekick + o_art_tile, m68k_rd16(Sidekick + o_art_tile) & 0x7FFF);
    tst_w(M68K.d[0]);
    if (f_mi()) mv16(Sidekick + o_art_tile, m68k_rd16(Sidekick + o_art_tile) | 0x8000);
    mv8(Camera_Max_Y_Pos_Changing, 1);
    A[1] = Dynamic_Object_RAM;
    moveq(D(1), 0x6F);
    do {                                            /* swap_loop_objects: what they keep per player */
        cmp_m8(A[1], 0x84);
        bool two = f_eq();
        if (!two) {
            cmp_m8(A[1], 0x03);
            two = f_eq();
        }
        if (two) swap8(A[1] + 0x34, A[1] + 0x35);
        cmp_m8(A[1], 0xD6);
        if (f_eq()) swap32(A[1] + 0x30, A[1] + 0x34);
        cmp_m8(A[1], 0x85);
        if (f_eq()) swap8(A[1] + 0x36, A[1] + 0x37);
        A[1] += 0x40;
    } while (dbra(D(1)));
    A[1] = MainCharacter;
    swapped(Sonic_Shield, Sonic_InvincibilityStars, 0x13, 4, 3);
    A[1] = Sidekick;
    swapped(Tails_Shield, Tails_InvincibilityStars, 0x0F, 3, 4);
    mv8(Teleport_timer, 0x40);
    mv8(Teleport_flag, 1);
    move_w(D(0), 0xEC);
    jump_routine(S2_PlayMusic);
}

static void teleport(void)
{
    add_m16(A[2], 1);
    cmp_m8(MainCharacter + o_routine, 6);
    if (!f_cs()) return;
    cmp_m8(Sidekick + o_routine, 6);
    if (f_cs()) swap_players();
}

static void effect(uint32_t t)
{
    switch (t) {
    case 0x012938:                                  /* Robotnik */
        add_m16(A[2], 1);
        jump_routine(Touch_ChkHurt2);
        break;
    case 0x01293E: sonic_1up(); break;
    case 0x012954: tails_1up(); break;
    case 0x01296A: super_ring(); break;
    case 0x0129E0: super_shoes(); break;
    case 0x012A2C: shield(); break;
    case 0x012A5C: invincible(); break;
    case 0x012AA6: teleport(); break;
    case 0x012CBE: add_m16(A[2], 1); break;         /* the question mark */
    default: call_routine(t); break;
    }
}

/* Obj2E_Raise's subroutine: up until it stops, then the effect */
static void raise(void)
{
    uint32_t a0 = A[0];
    tst16(a0 + o_y_vel);
    if (f_mi()) {
        call_routine(S2_ObjectMove);
        add_m16(A[0] + o_y_vel, 0x18);
        return;
    }
    addi_m8(a0 + o_routine, 2);
    mv16(a0 + o_anim_frame_duration, 0x1D);
    movea_w(1, m68k_rd16(a0 + o_parent));
    A[2] = Monitors_Broken;
    cmpa_w(1, 0xB000);
    if (!f_eq()) A[2] = Monitors_Broken_2P;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_anim));
    add_w(D(0), M68K.d[0]);
    move_w(D(0), m68k_rd16(Obj2E_Types + idx(M68K.d[0])));
    effect((Obj2E_Types + idx(M68K.d[0])) & 0xFFFFFFu);
}

static void rising(void)
{
    raise();
    jump_routine(S2_DisplaySprite);
}

static void init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv16(a0 + o_art_tile, 0x8680);
    call_routine(Adjust2PArtPointer);
    a0 = A[0];
    mv8(a0 + o_render_flags, 0x24);
    mv8(a0 + o_priority, 3);
    mv8(a0 + o_width_pixels, 8);
    mv16(a0 + o_y_vel, 0xFD00);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_anim));
    if (tst16(Two_player_mode) != 0) {
        move_w(D(0), m68k_rd16(Level_frame_counter));
        and_w(D(0), 7);
        add_w(D(0), 1);
        if (tst16(Two_player_items) != 0) moveq(D(0), 8);
        cmp_w(M68K.d[0], 8);
        if (f_eq()) {                               /* no teleporter with only one still playing */
            move_b(D(1), m68k_rd8(Timer_minute_word_1));
            add_b(D(1), m68k_rd8(Update_HUD_timer_2P));
            cmp_b(M68K.d[1], 2);
            if (!f_eq()) moveq(D(0), 7);
        }
        mv8(a0 + o_anim, lo_b(M68K.d[0]));
    }
    addi_b(D(0), 1);                                /* loc_128C6 */
    mv8(a0 + o_mapping_frame, lo_b(M68K.d[0]));
    A[1] = Obj2E_MapUnc;
    add_b(D(0), M68K.d[0]);
    A[1] += sext_w(m68k_rd16(A[1] + idx(M68K.d[0])));
    A[1] += 2;
    mv32(a0 + o_mappings, A[1]);
    rising();
}

void abi_Obj2E(void)
{
    uint32_t t = indexed(Obj2E_Index, A[0] + o_routine);
    switch (t) {
    case 0x012868: init(); break;
    case 0x0128DE: rising(); break;
    case 0x012CC2:
        sub_m16(A[0] + o_anim_frame_duration, 1);
        jump_routine(f_mi() ? S2_DeleteObject : S2_DisplaySprite);
        break;
    default: jump_routine(t); break;
    }
}
