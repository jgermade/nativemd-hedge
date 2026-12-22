/*
 * results.c - Sonic 2's objects 39, 3A and 6F: "GAME OVER" / "TIME OVER", the end of an act's
 * results and the special stage's (s2disasm; REV01): their texts sliding in, the bonuses
 * counted into the score, and what comes next.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 13F74-142F8, 143C0-14752).
 */
#include "objops.h"

#define Obj39_Index             0x013F82u
#define Obj39_MapUnc_14C6C      0x014C6Cu
#define Obj3A_Index             0x014094u
#define Obj3A_SubObjectMetadata 0x014380u
#define Obj3A_MapUnc_14CBC      0x014CBCu
#define LevelOrder              0x0142F8u
#define LevelOrder_2P           0x01433Cu
#define Obj6F_Index             0x0143D0u
#define Obj6F_SubObjectMetaData 0x014752u
#define Obj6F_MapUnc_14ED0      0x014ED0u
#define sub_8476                0x008476u
#define SpecialStageResults     W(0xB800)
#define Game_Mode               W(0xF600)
#define Ctrl_1_Press            W(0xF605)
#define Ctrl_2_Press            W(0xF607)
#define Plc_Buffer              W(0xF680)
#define Bonus_Countdown_1       W(0xF7D2)
#define Bonus_Countdown_2       W(0xF7D4)
#define Update_Bonus_score      W(0xF7D6)
#define Level_Inactive_flag     W(0xFE02)
#define Current_Act             W(0xFE11)
#define Continue_count          W(0xFE18)
#define Time_Over_flag          W(0xFE1A)
#define Last_star_pole_hit      W(0xFE30)
#define Saved_Timer             W(0xFE38)
#define Time_Over_flag_2P       W(0xFECC)
#define Last_star_pole_hit_2P   W(0xFEE0)
#define Results_Screen_2P       W(0xFF10)
#define Perfect_rings_left      W(0xFF40)
#define Perfect_rings_flag      W(0xFF42)
#define Player_mode             W(0xFF70)
#define Total_Bonus_Countdown   W(0xFF8E)
#define Bonus_Countdown_3       W(0xFF92)
#define Current_Zone_2P         W(0xFF88)
#define Current_Act_2P          W(0xFF89)
#define Game_Over_2P            W(0xFF98)
#define Got_Emerald             W(0xFFB0)
#define Emerald_count           W(0xFFB1)
#define Got_Emeralds_array      W(0xFFB2)
#define Graphics_Flags          W(0xFFF8)

enum { o_x_pixel = 8, o_y_pixel = 0x0A, o_time = 0x1E, o_x_target = 0x30, o_x_source = 0x32,
       o_player = 0x3F, next = 0x40 };

static void slide_in(void) { jump_routine(S2_Obj34_MoveTowardsTargetPosition); }

/* Obj39 */

/* sub_8476: a4 = this act's two bytes in the zone's results (Results_Data_2P), cleared */
void abi_sub_8476(void)
{
    A[4] = W(0xFF20);
    move_b(D(0), m68k_rd8(Current_Zone_2P));
    for (int zone = 1; !f_eq(); zone++) {               /* past the third: the fourth */
        A[4] = W(0xFF20 + 6 * zone);
        if (zone == 3) break;
        sub_b(D(0), 1);
    }
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(Current_Act_2P));
    add_w(D(0), M68K.d[0]);
    A[4] += idx(M68K.d[0]);
    clr16(A[4]);
}

static void next_after_over(void)
{
    if (tst8(Time_Over_flag) != 0 || tst8(Time_Over_flag_2P) != 0) {
        clr32(Saved_Timer);
        mv16(Level_Inactive_flag, 1);
    } else {
        mv8(Game_Mode, 0x14);
        if (tst8(Continue_count) == 0) mv8(Game_Mode, 0);
    }
    if (tst16(Two_player_mode) == 0) return;
    mv16(Level_Inactive_flag, 0);
    mv8(Game_Mode, 0x18);
    mv16(Results_Screen_2P, 0);
    if (tst8(Time_Over_flag) != 0) return;
    if (tst8(Time_Over_flag_2P) != 0) return;
    mv16(Game_Over_2P, 1);
    mv16(Results_Screen_2P, 1);
    call_routine(sub_8476);
    mv16(A[4], 0xFFFF);
    if (tst8(A[0] + o_player) != 0) A[4] += 1;
    mv8(A[4], 0xFE);
}

void abi_Obj39(void)
{
    uint32_t t = indexed(Obj39_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x013F88: {
        uint32_t plc = m68k_rd32(Plc_Buffer);
        ccr_logic(plc, 32);
        if (plc != 0) break;
        addi_m8(a0 + o_routine, 2);
        mv16(a0 + o_x_pixel, 0x50);
        if (btst(m68k_rd8(a0 + o_mapping_frame), 0)) mv16(a0 + o_x_pixel, 0x1F0);
        mv16(a0 + o_y_pixel, 0xF0);
        mv32(a0 + o_mappings, Obj39_MapUnc_14C6C);
        mv16(a0 + o_art_tile, 0x84DE);
        call_routine(Adjust2PArtPointer);
        mv8(a0 + o_render_flags, 0);
        mv8(a0 + o_priority, 0);
    }
        /* fall through */
    case 0x013FCC:
        moveq(D(1), 0x10);
        cmp_m16(a0 + o_x_pixel, 0x120);
        if (f_eq()) {
            mv16(a0 + o_time, 0x2D0);
            addi_m8(a0 + o_routine, 2);
            break;
        }
        if (!f_cs()) neg_w(D(1));
        add_m16(a0 + o_x_pixel, lo_w(M68K.d[1]));
        jump_routine(S2_DisplaySprite);
        break;
    case 0x013FEE:
        if (!btst(m68k_rd8(a0 + o_mapping_frame), 0)) {
            move_b(D(0), m68k_rd8(Ctrl_1_Press));
            or_b(D(0), m68k_rd8(Ctrl_2_Press));
            and_b(D(0), 0x70);
            if (f_eq() && tst16(a0 + o_time) != 0) sub_m16(a0 + o_time, 1);
            else next_after_over();
        }
        jump_routine(S2_DisplaySprite);
        break;
    default: jump_routine(t); break;
    }
}

/* Obj3A */

/* The free slot at a1 or after it */
static void free_slot(void)
{
    while (tst8(A[1]) != 0) A[1] += next;
}

/* Sonic's name, Tails', or Miles' */
static void name_by_player(void)
{
    cmp_m16(Player_mode, 2);
    if (!f_eq()) return;
    add_w(D(0), 1);
    if (btst(m68k_rd8(Graphics_Flags), 7)) add_w(D(0), 1);
}

static void act_name(void)
{
    moveq(D(0), 0);
    name_by_player();
    uint32_t a0 = A[0];
    mv8(a0 + o_mapping_frame, lo_b(M68K.d[0]));
    call_routine(S2_Obj34_MoveTowardsTargetPosition);
    move_w(D(0), m68k_rd16(a0 + o_x_pixel));
    cmp_w(M68K.d[0], m68k_rd16(a0 + o_x_target));
    if (!f_eq()) return;
    mv8(a0 + o_routine, 0x0A);
    mv16(a0 + o_time, 0xB4);
}

static void act_init(void)
{
    uint32_t plc = m68k_rd32(Plc_Buffer);
    ccr_logic(plc, 32);
    if (plc != 0) return;
    A[1] = A[0];
    A[2] = Obj3A_SubObjectMetadata;
    moveq(D(1), 7);
    do {
        for (;;) {
            move_b(D(0), m68k_rd8(A[1]));
            if (f_eq()) break;
            cmp_b(M68K.d[0], 0x3A);
            if (f_eq()) break;
            A[1] += next;
        }
        uint32_t a1 = A[1];
        mv8(a1 + o_id, 0x3A);
        mv16(a1 + o_x_pixel, next_word());
        mv16(a1 + o_x_target, next_word());
        mv16(a1 + o_y_pixel, next_word());
        mv8(a1 + o_routine, m68k_rd8(A[2]));
        mv8(a1 + o_mapping_frame, m68k_rd8(A[2] + 1));
        A[2] += 2;
        mv32(a1 + o_mappings, Obj3A_MapUnc_14CBC);
        call_routine(Adjust2PArtPointer2);
        mv8(A[1] + o_render_flags, 0);
        A[1] += next;
    } while (dbra(D(1)));
    act_name();
}

/* DEZ, SCZ and WFZ have no acts; compares only the zone in d0 */
static bool one_act(void)
{
    move_b(D(0), m68k_rd8(Current_Zone));
    cmp_b(M68K.d[0], 0x10);
    if (f_eq()) return true;
    cmp_b(M68K.d[0], 6);
    if (f_eq()) return true;
    cmp_b(M68K.d[0], 0x0E);
    return f_eq();
}

/* n of the count at a, to d0 */
static void count_down(uint32_t a, uint16_t n, uint16_t points)
{
    if (tst16(a) == 0) return;
    add_w(D(0), points);
    sub_m16(a, n);
}

/* The points in d0 scored; a tick every four frames */
static void score(void)
{
    call_routine(S2_AddPoints);
    move_b(D(0), m68k_rd8(Vint_runcount_low));
    and_b(D(0), 3);
    if (!f_eq()) return;
    move_w(D(0), 0xCD);
    jump_routine(S2_PlaySound);
}

static void act_tally(void)
{
    call_routine(S2_DisplaySprite);
    mv8(Update_Bonus_score, 1);
    moveq(D(0), 0);
    count_down(Bonus_Countdown_1, 0x0A, 0x0A);
    count_down(Bonus_Countdown_2, 0x0A, 0x0A);
    count_down(Bonus_Countdown_3, 0x0A, 0x0A);
    add_m16(Total_Bonus_Countdown, lo_w(M68K.d[0]));
    tst_w(M68K.d[0]);
    if (!f_eq()) {
        score();
        return;
    }
    move_w(D(0), 0xC5);
    call_routine(S2_PlaySound);
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv16(a0 + o_time, 0xB4);
    cmp_m16(Total_Bonus_Countdown, 0x3E8);
    if (f_cs()) return;
    mv16(a0 + o_time, 0x12C);                       /* 10000 points: a continue */
    A[1] = a0 + next;
    free_slot();
    uint32_t a1 = A[1];
    mv8(a1 + o_id, 0x3A);
    mv8(a1 + o_routine, 0x12);
    mv16(a1 + o_x_pixel, 0x188);
    mv16(a1 + o_y_pixel, 0x118);
    mv32(a1 + o_mappings, Obj3A_MapUnc_14CBC);
    call_routine(Adjust2PArtPointer2);
    mv8(A[1] + o_render_flags, 0);
    mv16(A[1] + o_time, 0x3C);
    addi_m8(Continue_count, 1);
}

static void next_level(void)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(Current_Zone));
    add_w(D(0), M68K.d[0]);
    add_b(D(0), m68k_rd8(Current_Act));
    add_w(D(0), M68K.d[0]);
    A[1] = LevelOrder;
    if (tst16(Two_player_mode) != 0) A[1] = LevelOrder_2P;
    move_w(D(0), m68k_rd16(A[1] + idx(M68K.d[0])));
    tst_w(M68K.d[0]);
    if (f_mi()) {
        mv8(Game_Mode, 0);
        return;
    }
    mv16(Current_Zone, lo_w(M68K.d[0]));
    clr8(Last_star_pole_hit);
    clr8(Last_star_pole_hit_2P);
    mv16(Level_Inactive_flag, 1);
}

/* A while shown, then on to the next routine */
static void timed_display(void)
{
    sub_m16(A[0] + o_time, 1);
    if (f_eq()) addi_m8(A[0] + o_routine, 2);
    jump_routine(S2_DisplaySprite);
}

/* The continue's Sonic, tapping his foot */
static void continue_icon(void)
{
    uint32_t a0 = A[0];
    sub_m16(a0 + o_time, 1);
    if (f_mi()) {
        mv16(a0 + o_time, 0x13);
        addi_m8(a0 + o_anim_frame, 1);
        andi_m8(a0 + o_anim_frame, 1);
    }
    moveq(D(0), 0x0C);
    add_b(D(0), m68k_rd8(a0 + o_anim_frame));
    mv8(a0 + o_mapping_frame, lo_b(M68K.d[0]));
    if (btst(m68k_rd8(Level_frame_counter + 1), 4)) jump_routine(S2_DisplaySprite);
}

void abi_Obj3A(void)
{
    uint32_t t = indexed(Obj3A_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x0140AC: act_init(); break;
    case 0x014102: act_name(); break;
    case 0x01413A:                                  /* "perfect", without a ring left */
        if (tst16(Perfect_rings_left) != 0) {
            jump_routine(S2_DeleteObject);
            break;
        }
        /* fall through */
    case 0x014142: slide_in(); break;
    case 0x014146:                                  /* "got through", or just "zone" */
        if (one_act()) mv8(a0 + o_mapping_frame, 5);
        slide_in();
        break;
    case 0x014168:                                  /* the act's number */
        if (one_act()) {
            jump_routine(S2_DeleteObject);
            break;
        }
        cmp_b(M68K.d[0], 5);
        if (f_eq()) {
            moveq(D(0), 8);
        } else {
            move_b(D(0), m68k_rd8(Current_Act));
            add_b(D(0), 6);
        }
        mv8(a0 + o_mapping_frame, lo_b(M68K.d[0]));
        slide_in();
        break;
    case 0x01419C: timed_display(); break;
    case 0x0141AA: act_tally(); break;
    case 0x014270: next_level(); break;
    case 0x0142B0:
        if (tst16(a0 + o_time) != 0) {
            sub_m16(a0 + o_time, 1);
            break;
        }
        addi_m8(a0 + o_routine, 2);
        move_w(D(0), 0xBF);
        call_routine(S2_PlaySound);
        /* fall through */
    case 0x0142CC: continue_icon(); break;
    default: jump_routine(t); break;
    }
}

/* Obj6F */

static void emerald_text(void)
{
    uint32_t a0 = A[0];
    if (tst8(Got_Emerald) != 0) mv8(a0 + o_mapping_frame, 4);
    cmp_m8(Emerald_count, 7);
    if (f_eq()) mv8(a0 + o_mapping_frame, 0x19);
    move_w(D(0), m68k_rd16(a0 + o_x_target));
    cmp_w(M68K.d[0], m68k_rd16(a0 + o_x_pixel));
    if (f_eq()) {
        mv8(a0 + o_routine, 0x1C);
        mv16(a0 + o_time, 0xB4);
    }
    slide_in();
}

static void stage_init(void)
{
    uint32_t plc = m68k_rd32(Plc_Buffer);
    ccr_logic(plc, 32);
    if (plc != 0) return;
    A[1] = A[0];
    A[2] = Obj6F_SubObjectMetaData;
    moveq(D(1), 0x0C);
    do {
        uint32_t a1 = A[1];
        mv8(a1 + o_id, m68k_rd8(A[0]));
        mv16(a1 + o_x_pixel, m68k_rd16(A[2]));
        mv16(a1 + o_x_source, next_word());
        mv16(a1 + o_x_target, next_word());
        mv16(a1 + o_y_pixel, next_word());
        mv8(a1 + o_routine, m68k_rd8(A[2]));
        mv8(a1 + o_mapping_frame, m68k_rd8(A[2] + 1));
        A[2] += 2;
        mv32(a1 + o_mappings, Obj6F_MapUnc_14ED0);
        mv8(a1 + o_width_pixels, 0x78);
        mv8(a1 + o_render_flags, 0);
        A[1] += next;
    } while (dbra(D(1)));
    emerald_text();
}

/* An emerald, every other frame, if got */
static void emerald(unsigned n)
{
    moveq(D(6), 0);
    for (unsigned k = 0; k < n; k++) add_w(D(6), 1);
    A[1] = Got_Emeralds_array;
    if (tst8(A[1] + idx(M68K.d[6])) == 0) {
        jump_routine(S2_DeleteObject);
        return;
    }
    if (btst(m68k_rd8(Vint_runcount_low), 0)) call_routine(S2_DisplaySprite);
}

static void perfect_bonus(void)
{
    moveq(D(0), 0x11);
    if (btst(m68k_rd8(Vint_runcount_low), 3)) moveq(D(0), 0x15);
    mv8(A[0] + o_mapping_frame, lo_b(M68K.d[0]));
    jump_routine(S2_DisplaySprite);
}

/* The rings' line: d0 its name, a1 its count */
static void rings_line(void)
{
    if (tst16(A[1]) == 0) add_w(D(0), 5);
    mv8(A[0] + o_mapping_frame, lo_b(M68K.d[0]));
    slide_in();
}

static void tails_line(void)
{
    moveq(D(0), 0x0E);
    if (btst(m68k_rd8(Graphics_Flags), 7)) add_w(D(0), 1);
    A[1] = Bonus_Countdown_2;
    rings_line();
}

static void first_rings(void)
{
    uint32_t a0 = A[0];
    cmp_m8(SpecialStageResults + o_routine, 0x26);
    if (f_eq()) {
        mv16(Bonus_Countdown_1, 5000);
        mv8(a0 + o_routine, 0x2A);
        mv16(a0 + o_y_pixel, 0x120);
        st8(Update_Bonus_score);
        move_w(D(0), 0xCF);
        call_routine(S2_PlaySound);
        mv16(SpecialStageResults + o_time, 0x5A);
        perfect_bonus();
        return;
    }
    move_w(D(0), m68k_rd16(Player_mode));
    if (!f_eq()) {
        mv16(a0 + o_y_pixel, 0x120);
        sub_w(D(0), 1);
        if (!f_eq()) {
            tails_line();
            return;
        }
    }
    moveq(D(0), 0x0D);
    A[1] = Bonus_Countdown_1;
    rings_line();
}

static void stage_tally(void)
{
    call_routine(S2_DisplaySprite);
    mv8(Update_Bonus_score, 1);
    moveq(D(0), 0);
    count_down(Bonus_Countdown_1, 1, 0x0A);
    count_down(Bonus_Countdown_2, 1, 0x0A);
    count_down(Total_Bonus_Countdown, 0x0A, 0x0A);
    tst_w(M68K.d[0]);
    if (!f_eq()) {
        score();
        return;
    }
    move_w(D(0), 0xC5);
    call_routine(S2_PlaySound);
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv16(a0 + o_time, 0x78);
    if (tst16(Perfect_rings_flag) != 0) {
        mv8(a0 + o_routine, 0x24);
        mv16(a0 + o_time, 0x5A);
        return;
    }
    cmp_m16(Player_mode, 2);
    if (f_eq()) return;
    if (tst8(Got_Emerald) == 0) return;
    cmp_m8(Emerald_count, 7);
    if (f_eq()) mv8(a0 + o_routine, 0x30);
}

static void perfect_tally(void)
{
    call_routine(S2_DisplaySprite);
    mv8(Update_Bonus_score, 1);
    moveq(D(0), 0);
    count_down(Bonus_Countdown_1, 0x14, 0x14);
    tst_w(M68K.d[0]);
    if (!f_eq()) {
        score();
        return;
    }
    move_w(D(0), 0xC5);
    call_routine(S2_PlaySound);
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 4);
    mv16(a0 + o_time, 0x78);
    cmp_m16(Player_mode, 2);
    if (f_eq()) return;
    if (tst8(Got_Emerald) == 0) return;
    cmp_m8(Emerald_count, 7);
    if (f_eq()) mv8(a0 + o_routine, 0x30);
}

/* Out where it came from */
static void slide_out(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0x20);
    move_w(D(1), m68k_rd16(a0 + o_x_pixel));
    cmp_w(M68K.d[1], m68k_rd16(a0 + o_x_source));
    if (!f_eq()) {
        if (!f_hi()) neg_w(D(0));
        sub_m16(a0 + o_x_pixel, lo_w(M68K.d[0]));
        cmp_m16(a0 + o_x_pixel, 0x200);
        if (f_hi()) return;
    }
    jump_routine(S2_DisplaySprite);
}

/* All seven: "now Sonic can" "be" "Super Sonic" in place of the emeralds' text */
static void super_message(void)
{
    uint32_t a0 = A[0];
    mv8(a0 + next + o_routine, 0x32);
    move_w(D(0), m68k_rd16(a0 + o_x_pixel));
    cmp_w(M68K.d[0], m68k_rd16(a0 + o_x_source));
    if (!f_eq()) {
        slide_out();
        return;
    }
    mv8(a0 + next + o_routine, 0x14);
    sub_m16(a0 + next + o_y_pixel, 8);
    mv8(a0 + next + o_mapping_frame, 0x1A);
    mv8(a0 + o_routine, 0x34);
    sub_m16(a0 + o_y_pixel, 8);
    mv8(a0 + o_mapping_frame, 0x1B);
    uint32_t a1 = A[1] = W(0xBB40);
    mv8(a1 + o_id, m68k_rd8(a0 + o_id));
    clr16(a1 + o_x_pixel);
    mv16(a1 + o_x_target, 0x120);
    mv16(a1 + o_y_pixel, 0xB4);
    mv8(a1 + o_routine, 0x14);
    mv8(a1 + o_mapping_frame, 0x1C);
    mv32(a1 + o_mappings, Obj6F_MapUnc_14ED0);
    mv8(a1 + o_width_pixels, 0x78);
    mv8(a1 + o_render_flags, 0);
    jump_routine(S2_DisplaySprite);
}

static void title(void)
{
    cmp_m8(Emerald_count, 7);
    if (f_eq()) {
        moveq(D(0), 0x16);
    } else {
        if (tst8(Got_Emerald) == 0) {
            jump_routine(S2_DeleteObject);
            return;
        }
        moveq(D(0), 1);
    }
    name_by_player();
    mv8(A[0] + o_mapping_frame, lo_b(M68K.d[0]));
    slide_in();
}

void abi_Obj6F(void)
{
    /* the emeralds' routines count them in d6 */
    moveq(D(0), 0);
    moveq(D(6), 0);
    move_b(D(0), m68k_rd8(A[0] + o_routine));
    move_w(D(1), m68k_rd16(Obj6F_Index + idx(M68K.d[0])));
    uint32_t t = (Obj6F_Index + idx(M68K.d[1])) & 0xFFFFFFu;
    uint32_t a0 = A[0];
    switch (t) {
    case 0x014406: stage_init(); break;
    case 0x014450: emerald_text(); break;
    case 0x014484: title(); break;
    case 0x0144C2: case 0x0144C0: case 0x0144BE: case 0x0144BC: case 0x0144BA: case 0x0144B8:
    case 0x0144B6: emerald((0x0144C2 - t) / 2); break;
    case 0x014564: slide_in(); break;
    case 0x014500: first_rings(); break;
    case 0x0144DC:
        if (tst16(Player_mode) == 0) {
            cmp_m8(SpecialStageResults + o_routine, 0x26);
            if (!f_eq()) {
                tails_line();
                break;
            }
        }
        jump_routine(S2_DeleteObject);
        break;
    case 0x014568:
        if (tst8(Got_Emerald) != 0) slide_in();
        else jump_routine(S2_DeleteObject);
        break;
    case 0x014572: timed_display(); break;
    case 0x014580: stage_tally(); break;
    case 0x01461C:
        mv16(Level_Inactive_flag, 1);
        jump_routine(S2_DisplaySprite);
        break;
    case 0x014626: perfect_tally(); break;
    case 0x014692: perfect_bonus(); break;
    case 0x0146A6: super_message(); break;
    case 0x014714: slide_out(); break;
    case 0x014736:
        move_w(D(0), m68k_rd16(a0 + o_x_pixel));
        cmp_w(M68K.d[0], m68k_rd16(a0 + o_x_target));
        if (!f_eq()) {
            slide_in();
            break;
        }
        mv16(a0 + o_time, 0xB4);
        mv8(a0 + o_routine, 0x20);
        jump_routine(S2_DisplaySprite);
        break;
    default: jump_routine(t); break;
    }
}
