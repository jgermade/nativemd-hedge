/*
 * hud.c - Sonic 2's HUD sprites (s2disasm BuildHUD, BuildHUD_P1, BuildHUD_P2 and their digit
 * routines; REV01, fixBugs = 0): one player's SCORE / TIME / RINGS frame (RINGS blinking at
 * no rings, TIME at nine minutes, on bit 3 of the frame counter); each two-player half's
 * frame, its time, rings (no leading zeros) and the loser's countdown, and its icon.
 *
 * Every register and flag as the original leaves them; the mappings and the digit powers are
 * read from the ROM like the original. DrawSprite_Loop is C (sprites.c), reached through its
 * JmpTo like the original, and so is DrawSprite_2P_Loop (sprites2p.c). The bsr's return
 * addresses are not written (the contract leaves the stack range out). Every address and
 * immediate checked against the ROM's bytes (nmd-disasm 40804-40A9A, 41A6C-41A78).
 */
#include "sonic2.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A    M68K.a
#define W(a) (0xFFFF0000u | (a))

#define Ring_count              W(0xFE20)
#define Ring_count_2P           W(0xFED0)
#define Level_frame_counter_lo  W(0xFE05)
#define Timer_minute            W(0xFE23)
#define Timer_second            W(0xFE24)
#define Timer_minute_2P         W(0xFED3)
#define Timer_second_2P         W(0xFED4)
#define Update_HUD_timer        W(0xFE1E)
#define Update_HUD_timer_2P     W(0xFECA)
#define Loser_Time_Left         W(0xFEF8)

#define HUD_MapUnc_40A9A        0x040A9Au
#define HUD_MapUnc_40BEA        0x040BEAu
#define HUD_MapUnc_40C82        0x040C82u
#define Hud_1                   0x041210u
#define Hud_10                  0x04120Cu
#define Hud_100                 0x041208u
#define JmpTo_DrawSprite_2P_Loop 0x041A6Cu
#define JmpTo_DrawSprite_Loop   0x041A72u

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static bool dbf(int n) { uint16_t c = (uint16_t)(lo_w(M68K.d[n]) - 1); M68K.d[n] = set_w(M68K.d[n], c); return c != 0xFFFF; }

/* d1 = the frame: 0 / +1 (RINGS blinks: no rings) / +2 (TIME blinks: nine minutes), on the
 * frames with bit 3 of the frame counter clear. */
static void blink_frame(uint32_t rings, uint32_t minute)
{
    uint16_t n = m68k_rd16(rings);
    ccr_logic(n, 16);
    moveq(D(1), 0);
    if (btst(m68k_rd8(Level_frame_counter_lo), 3)) return;
    if (!n) add_w(D(1), 1);
    cmp_b(m68k_rd8(minute), 9);
    if (flag(M68K_SR_Z)) add_w(D(1), 2);
}

/* add.w d1,d1; adda.w (a1,d1.w),a1; move.w (a1)+,d1; subq.w #1,d1 */
static void frame_pieces(void)
{
    add_w(D(1), M68K.d[1]);
    A[1] += sext_w(m68k_rd16(A[1] + sext_w(lo_w(M68K.d[1]))));
    move_w(D(1), m68k_rd16(A[1]));
    A[1] += 2;
    sub_w(D(1), 1);
}

void abi_BuildHUD(void)
{
    blink_frame(Ring_count, Timer_minute);
    move_w(D(3), (uint16_t)(0x90 - s2_wide_hud_x()));   /* MOD(widescreen) */
    move_w(D(2), 0x108);
    A[1] = HUD_MapUnc_40A9A;
    A[3] = sext_w(0x86CA);
    frame_pieces();
    if (flag(M68K_SR_N)) return;
    call_routine(JmpTo_DrawSprite_Loop);
}

static void draw_digit(void)
{
    A[1] = HUD_MapUnc_40C82;
    frame_pieces();
    call_routine(JmpTo_DrawSprite_2P_Loop);
}

/* loc_40940: d6 + 1 digits of d7 from the power at a4, every one drawn */
static void digits(uint32_t power, int8_t count)
{
    A[4] = power;
    moveq(D(6), count);
    do {
        moveq(D(1), 0);
        M68K.d[4] = m68k_rd32(A[4]);
        ccr_logic(M68K.d[4], 32);
        A[4] += 4;
        for (;;) {
            sub_l(D(7), M68K.d[4]);
            if (flag(M68K_SR_C)) break;
            add_w(D(1), 1);
        }
        add_l(D(7), M68K.d[4]);
        draw_digit();
        add_w(D(3), 8);
    } while (dbf(6));
}

/* sub_4096A: the colon */
static void colon(void)
{
    moveq(D(1), 0x0A);
    draw_digit();
    add_w(D(3), 8);
}

/* sub_40984: three digits of the rings, the leading zeros left out (bit 31 of d6 set at the
 * first digit that is not 0; the last digit always drawn) */
static void ring_digits(void)
{
    A[4] = Hud_100;
    moveq(D(6), 2);
    do {
        moveq(D(1), 0);
        M68K.d[4] = m68k_rd32(A[4]);
        ccr_logic(M68K.d[4], 32);
        A[4] += 4;
        for (;;) {
            sub_l(D(7), M68K.d[4]);
            if (flag(M68K_SR_C)) break;
            add_w(D(1), 1);
        }
        add_l(D(7), M68K.d[4]);
        tst_w(M68K.d[6]);
        bool draw = flag(M68K_SR_Z);
        if (!draw) {
            tst_w(M68K.d[1]);
            if (!flag(M68K_SR_Z)) {
                ccr_set(M68K_SR_Z, !(M68K.d[6] & 0x80000000u));   /* bset #$1F,d6 */
                M68K.d[6] |= 0x80000000u;
            }
            ccr_logic(M68K.d[6], 32);                   /* tst.l d6 */
            draw = flag(M68K_SR_N);
        }
        if (draw) draw_digit();
        add_w(D(3), 8);
    } while (dbf(6));
}

/* One two-player half: y0 = its Y offset (0 or the screen height $E0), the rings, timers and
 * the other half's HUD timer flag; icon_tile = its icon's art tile. */
static void hud_2p(uint32_t rings, uint32_t minute, uint32_t second, uint32_t other_timer,
                   uint32_t own_timer, uint16_t y0, int8_t icon, uint16_t icon_tile)
{
    int left = s2_wide_hud_x();                         /* MOD(widescreen) */
    blink_frame(rings, minute);
    move_w(D(3), (uint16_t)(0x90 - left));
    move_w(D(2), 0x188 + y0);
    A[1] = HUD_MapUnc_40BEA;
    A[3] = sext_w(0x8365);
    frame_pieces();
    call_routine(JmpTo_DrawSprite_2P_Loop);
    move_w(D(3), (uint16_t)(0xB8 - left));
    move_w(D(2), 0x108 + y0);
    A[3] = sext_w(0x8371);
    moveq(D(7), 0);
    move_b(D(7), m68k_rd8(minute));
    digits(Hud_1, 0);
    colon();
    moveq(D(7), 0);
    move_b(D(7), m68k_rd8(second));
    digits(Hud_10, 1);
    move_w(D(3), (uint16_t)(0xC0 - left));
    move_w(D(2), 0x118 + y0);
    A[3] = sext_w(0x8371);
    moveq(D(7), 0);
    move_w(D(7), m68k_rd16(rings));
    ring_digits();
    uint8_t t = m68k_rd8(other_timer);
    ccr_logic(t, 8);
    if (!t) {
        t = m68k_rd8(own_timer);
        ccr_logic(t, 8);
        if (t) {
            move_w(D(3), 0x110);
            move_w(D(2), 0x1B8 + y0);
            A[3] = sext_w(0x8371);
            moveq(D(7), 0);
            move_b(D(7), m68k_rd8(Loser_Time_Left));
            digits(Hud_10, 1);
        }
    }
    moveq(D(1), icon);
    move_w(D(3), (uint16_t)(0x90 - left));
    move_w(D(2), 0x188 + y0);
    A[1] = HUD_MapUnc_40BEA;
    A[3] = sext_w(icon_tile);
    frame_pieces();
    call_routine(JmpTo_DrawSprite_2P_Loop);
    moveq(D(4), 0);
}

void abi_BuildHUD_P1(void)
{
    hud_2p(Ring_count, Timer_minute, Timer_second, Update_HUD_timer_2P, Update_HUD_timer,
           0, 4, 0x8365);
}

void abi_BuildHUD_P2(void)
{
    hud_2p(Ring_count_2P, Timer_minute_2P, Timer_second_2P, Update_HUD_timer, Update_HUD_timer_2P,
           0xE0, 5, 0x8340);
}
