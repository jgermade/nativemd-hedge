/*
 * hudart.c - the HUD's numbers, drawn in VBlank: score, rings, time, lives, the end of act's
 * bonuses, the debug mode's positions; the clock itself and the time over (s2disasm: s2.asm
 * HudUpdate, Hud_Base, ContScrCounter and what they call; REV01, fixBugs = 0).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 40D8A-4134C).
 */
#include "objops.h"

#define Camera_X_pos            W(0xEE00)
#define Camera_Y_pos            W(0xEE04)
#define Sprite_count            W(0xF62C)
#define Game_paused             W(0xF63A)
#define Bonus_Countdown_1       W(0xF7D2)
#define Bonus_Countdown_2       W(0xF7D4)
#define Update_Bonus_score      W(0xF7D6)
#define Life_count              W(0xFE12)
#define Time_Over_flag          W(0xFE1A)
#define Update_HUD_lives        W(0xFE1C)
#define Update_HUD_rings        W(0xFE1D)
#define Update_HUD_timer        W(0xFE1E)
#define Update_HUD_score        W(0xFE1F)
#define Ring_count              W(0xFE20)
#define Timer                   W(0xFE22)               /* 0, minute, second, frame */
#define Timer_minute            W(0xFE23)
#define Timer_second            W(0xFE24)
#define Score                   W(0xFE26)
#define Life_count_2P           W(0xFEC6)
#define Update_HUD_lives_2P     W(0xFEC8)
#define Update_HUD_timer_2P     W(0xFECA)
#define Time_Over_flag_2P       W(0xFECC)
#define Timer_2P                W(0xFED2)
#define Loser_Time_Left         W(0xFEF8)
#define Total_Bonus_Countdown   W(0xFF8E)
#define Bonus_Countdown_3       W(0xFF92)
#define Debug_mode_flag         W(0xFFFA)

#define VDP_DATA 0xC00000u
#define VDP_CTRL 0xC00004u

/* ROM: the powers of ten (100000 to 1), the digits' tiles */
#define Hud_100000              0x0411FCu
#define Hud_1000                0x041204u
#define Hud_100                 0x041208u
#define Hud_10                  0x04120Cu
#define Hud_1                   0x041210u
#define Hud_TilesBase           0x0410D4u
#define Hud_TilesRings          0x0410E0u
#define Art_Hud                 0x04134Cu
#define Art_LivesNums           0x04164Cu
#define Art_Text                0x04178Cu

enum { TIME_MAX = 0x93B3B, MusID_Countdown = 0x9F };

/* ---- numbers ------------------------------------------------------------------------------ */

static void digit(void)                                 /* d2 = d1 / (the next power), d1 the rest */
{
    moveq(D(2), 0);
    M68K.d[3] = m68k_rd32(A[2]);
    A[2] += 4;
    for (;;) {
        sub_l(D(1), M68K.d[3]);
        if (f_cs()) break;
        add_w(D(2), 1);
    }
    add_l(D(1), M68K.d[3]);
}
static void seen(void)                                  /* d4: from the first digit but 0 on */
{
    tst_w(M68K.d[2]);
    if (!f_eq()) move_w(D(4), 1);
}
static void copy_from_a3(int longs)
{
    while (longs--) {
        uint32_t v = m68k_rd32(A[3]);
        A[3] += 4;
        mv32(A[6], v);
    }
}
static void draw_digit(void) { A[3] = A[1] + idx(M68K.d[2]); copy_from_a3(16); }

/* d6 + 1 digits of d1 at the VDP command d0, blank until the first but 0 (what is there stays) */
static void number(uint32_t powers, int8_t last)
{
    A[2] = powers;
    moveq(D(6), last);
    moveq(D(4), 0);
    A[1] = Art_Hud;
    do {
        digit();
        seen();
        tst_w(M68K.d[4]);
        if (!f_eq()) {
            lsl_w(D(2), 6);
            mv32(A[6] + 4, M68K.d[0]);
            draw_digit();
        }
        add_l(D(0), 0x400000);
    } while (dbra(D(6)));
}
static void rings_number(void) { number(Hud_100, 2); }
static void score_number(void) { number(Hud_100000, 5); }

static void time_number(uint32_t powers, int8_t last)   /* every digit */
{
    A[2] = powers;
    moveq(D(6), last);
    moveq(D(4), 0);
    A[1] = Art_Hud;
    do {
        digit();
        seen();
        lsl_w(D(2), 6);
        mv32(A[6] + 4, M68K.d[0]);
        draw_digit();
        add_l(D(0), 0x400000);
    } while (dbra(D(6)));
}

static void bonus_number(uint32_t value)                /* four, where the last one ended */
{
    moveq(D(1), 0);
    move_w(D(1), m68k_rd16(value));
    A[2] = Hud_1000;
    moveq(D(6), 3);
    moveq(D(4), 0);
    A[1] = Art_Hud;
    do {
        digit();
        seen();
        tst_w(M68K.d[4]);
        if (!f_eq()) {
            lsl_w(D(2), 6);
            draw_digit();
        } else {
            moveq(D(5), 0x0F);
            do mv32(A[6], 0); while (dbra(D(5)));
        }
    } while (dbra(D(6)));
}
static void bonuses(void)
{
    if (!tst8(Update_Bonus_score)) return;
    clr8(Update_Bonus_score);
    mv32(VDP_CTRL, 0x64000002u);
    bonus_number(Total_Bonus_Countdown);
    bonus_number(Bonus_Countdown_1);
    bonus_number(Bonus_Countdown_2);
    bonus_number(Bonus_Countdown_3);
}

static void lives_number(uint32_t command, uint32_t count)  /* two small digits */
{
    M68K.d[0] = command;
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(count));
    A[2] = Hud_10;
    moveq(D(6), 1);
    moveq(D(4), 0);
    A[1] = Art_LivesNums;
    do {
        mv32(A[6] + 4, M68K.d[0]);
        digit();
        seen();
        if (lo_w(M68K.d[4]) || !lo_w(M68K.d[6])) {      /* (a 0 on the left: blank) */
            lsl_w(D(2), 5);
            A[3] = A[1] + idx(M68K.d[2]);
            copy_from_a3(8);
        } else {
            moveq(D(5), 7);
            do mv32(A[6], 0); while (dbra(D(5)));
        }
        add_l(D(0), 0x400000);
    } while (dbra(D(6)));
}
static void lives(void)    { lives_number(0x7BA00003u, Life_count); }
static void lives_2p(void) { lives_number(0x5FA00003u, Life_count_2P); }

void abi_ContScrCounter(void)                           /* the continue screen's seconds, d1 */
{
    mv32(VDP_CTRL, 0x5F800003u);
    A[6] = VDP_DATA;
    A[2] = Hud_10;
    moveq(D(6), 1);
    moveq(D(4), 0);
    A[1] = Art_Hud;
    do {
        digit();
        lsl_w(D(2), 6);
        draw_digit();
    } while (dbra(D(6)));
}

/* ---- the HUD's fixed tiles ---------------------------------------------------------------- */

/* d2 + 1 double tiles from the list a2 (negative: blank) */
static void tiles(void)
{
    A[1] = Art_Hud;
    do {
        move_w(D(1), 0x0F);
        move_b(D(0), m68k_rd8(A[2]));
        A[2] += 1;
        if (f_mi()) {
            do mv32(A[6], 0); while (dbra(D(1)));
        } else {
            ext_w(D(0));
            lsl_w(D(0), 5);
            A[3] = A[1] + idx(M68K.d[0]);
            do copy_from_a3(1); while (dbra(D(1)));
        }
    } while (dbra(D(2)));
}
static void init_rings(void)                            /* no rings: two blanks and a 0 */
{
    mv32(VDP_CTRL, 0x5F400003u);
    A[2] = Hud_TilesRings;
    move_w(D(2), 2);
    tiles();
}

void abi_Hud_Base(void)
{
    A[6] = VDP_DATA;
    lives();
    if (tst16(Two_player_mode)) {                       /* sprites from the digits' art */
        lives_2p();
        M68K.d[1] = Art_Hud;
        move_w(D(2), 0xDC40);
        move_w(D(3), 0x160);
        jump_routine(S2_QueueDMATransfer);
        return;
    }
    mv32(VDP_CTRL, 0x5C400003u);
    A[2] = Hud_TilesBase;
    move_w(D(2), 0x0E);
    tiles();
}

/* ---- the debug mode's: the camera's and the leader's x, their y ---------------------------- */

static void debug_number(void)                          /* d1: the high and low words' digits in turn */
{
    moveq(D(6), 7);
    A[1] = Art_Text;
    do {
        rol_w(D(1), 4);
        move_w(D(2), M68K.d[1]);
        and_w(D(2), 0x0F);
        cmp_w(M68K.d[2], 0x0A);
        if (!f_cs()) add_w(D(2), 7);
        lsl_w(D(2), 5);
        A[3] = A[1] + idx(M68K.d[2]);
        copy_from_a3(8);
        swap_l(D(1));
    } while (dbra(D(6)));
}
static void debug_positions(void)
{
    mv32(VDP_CTRL, 0x5C400003u);
    move_w(D(1), m68k_rd16(Camera_X_pos));
    swap_l(D(1));
    move_w(D(1), m68k_rd16(MainCharacter + o_x_pos));
    debug_number();
    move_w(D(1), m68k_rd16(Camera_Y_pos));
    swap_l(D(1));
    move_w(D(1), m68k_rd16(MainCharacter + o_y_pos));
    debug_number();
}

/* ---- the clock ---------------------------------------------------------------------------- */

static bool clock_max(uint32_t timer)                   /* 9:59:59; a1 = the timer's end */
{
    A[1] = timer;
    ccr_cmp(m68k_rd32(A[1]), TIME_MAX, 32);
    A[1] += 4;
    return f_eq();
}
static bool clock_part(uint8_t limit)                   /* the byte before a1, up: true at limit */
{
    A[1] -= 1;
    addi_m8(A[1], 1);
    cmp_m8(A[1], limit);
    return !f_cs();
}
static bool clock_tick(void)                            /* true: another second */
{
    if (!clock_part(60)) return false;
    mv8(A[1], 0);
    if (!clock_part(60)) return true;
    mv8(A[1], 0);
    if (clock_part(9)) mv8(A[1], 9);
    return true;
}

static void time_over(uint32_t player, uint32_t timer_flag, uint32_t over_flag)
{
    clr8(timer_flag);
    A[0] = player;
    A[2] = A[0];
    call_routine(S2_KillCharacter);
    mv8(over_flag, 1);
}
static void time_over_p2(void) { time_over(Sidekick, Update_HUD_timer_2P, Time_Over_flag_2P); }
static void time_over_p1(void)                          /* and player 2, if his clock runs */
{
    time_over(MainCharacter, Update_HUD_timer, Time_Over_flag);
    if (tst8(Update_HUD_timer_2P)) time_over_p2();
}

/* ---- HudUpdate ---------------------------------------------------------------------------- */

static void changed_rings(void)
{
    if (!tst8(Update_HUD_rings)) return;
    if (f_mi()) init_rings();
    clr8(Update_HUD_rings);
    M68K.d[0] = 0x5F400003u;
    moveq(D(1), 0);
    move_w(D(1), m68k_rd16(Ring_count));
    rings_number();
}
static void changed_lives(void)
{
    if (!tst8(Update_HUD_lives)) return;
    clr8(Update_HUD_lives);
    lives();
}
static void seconds(uint32_t value)
{
    M68K.d[0] = 0x5EC00003u;
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(value));
    time_number(Hud_10, 1);
}

static void update_debug(void)                          /* the sprites in place of the seconds */
{
    debug_positions();
    changed_rings();
    seconds(Sprite_count);
    changed_lives();
    bonuses();
    if (tst16(Game_paused)) return;
    clock_max(Timer);                                   /* no time over */
    clock_tick();
}

static void update_2p(void)                             /* the clocks: BuildHUD draws */
{
    if (tst16(Game_paused)) return;
    if (tst8(Update_HUD_timer)) {
        if (clock_max(Timer)) { time_over_p1(); return; }
        clock_tick();
    }
    if (tst8(Update_HUD_timer_2P)) {
        if (clock_max(Timer_2P)) { time_over_p2(); return; }
        clock_tick();
    }
    changed_lives();
    if (tst8(Update_HUD_lives_2P)) {
        clr8(Update_HUD_lives_2P);
        lives_2p();
    }
    move_b(D(0), m68k_rd8(Update_HUD_timer));
    or_b(D(0), m68k_rd8(Update_HUD_timer_2P));
    if (f_eq()) return;
    A[1] = Loser_Time_Left;                             /* one has finished: the other's minute */
    uint16_t left = tst16(A[1]);
    A[1] += 2;
    if (!left) return;
    A[1] -= 1;
    subi_m8(A[1], 1);
    if (f_hi()) return;
    mv8(A[1], 60);
    cmp_m8(A[1] - 1, 12);
    if (f_eq()) {
        move_w(D(0), MusID_Countdown);
        call_routine(S2_PlayMusic);
    }
    A[1] -= 1;
    subi_m8(A[1], 1);
    if (!f_cs()) return;
    mv16(A[1], 0);
    if (tst8(Update_HUD_timer)) time_over_p1();
    else if (tst8(Update_HUD_timer_2P)) time_over_p2();
}

void abi_HudUpdate(void)
{
    A[6] = VDP_DATA;
    if (tst16(Two_player_mode)) { update_2p(); return; }
    if (tst16(Debug_mode_flag)) { update_debug(); return; }
    if (tst8(Update_HUD_score)) {
        clr8(Update_HUD_score);
        M68K.d[0] = 0x5C800003u;
        M68K.d[1] = m68k_rd32(Score);
        score_number();
    }
    changed_rings();
    if (tst8(Update_HUD_timer) && !tst16(Game_paused)) {
        if (clock_max(Timer)) {
            time_over(MainCharacter, Update_HUD_timer, Time_Over_flag);
            return;
        }
        if (clock_tick()) {
            M68K.d[0] = 0x5E400003u;
            moveq(D(1), 0);
            move_b(D(1), m68k_rd8(Timer_minute));
            time_number(Hud_1, 0);
            seconds(Timer_second);
        }
    }
    changed_lives();
    bonuses();
}
