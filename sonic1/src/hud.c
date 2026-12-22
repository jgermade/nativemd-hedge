/*
 * hud.c - the HUD counters in VRAM (s1disasm: _inc/HUD Update.asm): HUD_Update (called
 * from VBlank with a6 = VDP data port) and Hud_Base (level start). Same registers and bus
 * accesses as the original, one for one (VDP command and data writes included); flags as
 * it leaves them at RTS. ContScrCounter (the continue screen) has no C yet.
 */
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A(n) (&M68K.a[n])

enum {
    VRAM_SCORE = 0x5C800003u, VRAM_SCORE_E = 0x5C400003u, VRAM_RINGS = 0x5F400003u,
    VRAM_MINS = 0x5E400003u, VRAM_SECS = 0x5EC00003u, VRAM_BONUSES = 0x6E000002u,
    VRAM_LIVES = 0x7BA00003u,
};
#define VDP_CTRL 0xC00004u

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static void move_l(uint32_t *d, uint32_t v) { *d = v; ccr_logic(v, 32); }
static void wr32_flags(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static void clr8(uint32_t a) { m68k_clr8(a); ccr_logic(0, 8); }
static uint8_t tst8(uint32_t a) { uint8_t v = m68k_rd8(a); ccr_logic(v, 8); return v; }
static uint16_t tst16(uint32_t a) { uint16_t v = m68k_rd16(a); ccr_logic(v, 16); return v; }
static bool dbf(int n)
{
    uint16_t c = (uint16_t)(M68K.d[n] - 1);
    M68K.d[n] = set_w(M68K.d[n], c);
    return c != 0xFFFF;
}
/* n longs from (a3)+ to the VDP data port (a6). */
static void copy_longs(unsigned n)
{
    while (n--) {
        wr32_flags(M68K.a[6], m68k_rd32(M68K.a[3]));
        M68K.a[3] += 4;
    }
}
static void blank_longs(int counter)   /* move.l #0,(a6) / dbf counter */
{
    do wr32_flags(M68K.a[6], 0); while (dbf(counter));
}
static void cmpi_m8(uint32_t a, uint8_t v) { ccr_cmp(m68k_rd8(a), v, 8); }
static void addq_m8(uint32_t a)
{
    uint8_t v = m68k_rd8(a);
    ccr_add(v, 1, 8);
    m68k_wr8(a, (uint8_t)(v + 1));
}
static void move_m8(uint32_t a, uint8_t v) { m68k_wr8(a, v); ccr_logic(v, 8); }

/* moveq #0,d2; move.l (a2)+,d3; subtract until it borrows; d2 = the decimal digit. */
static void find_digit(void)
{
    moveq(D(2), 0);
    move_l(D(3), m68k_rd32(M68K.a[2]));
    M68K.a[2] += 4;
    for (;;) {
        sub_l(D(1), M68K.d[3]);
        if (flag(M68K_SR_C)) break;
        add_w(D(2), 1);
    }
    add_l(D(1), M68K.d[3]);
}
/* tst.w d2; beq; move.w #1,d4 — then tst.w d4: true when digits are written. */
static bool leading(void)
{
    tst_w(M68K.d[2]);
    if (!flag(M68K_SR_Z)) move_w(D(4), 1);
    tst_w(M68K.d[4]);
    return !flag(M68K_SR_Z);
}
static void next_vram(void) { ccr_add(M68K.d[0], 0x400000, 32); M68K.d[0] += 0x400000; }

/* Hud_Write_8x16Digits_SkipLeading: d1 value, d6 digits - 1, a2 power of ten, d0 VRAM. */
static void write_8x16_skip(void)
{
    moveq(D(4), 0);
    M68K.a[1] = S1_Art_Hud;
    do {
        find_digit();
        if (leading()) {
            lsl_w(D(2), 6);
            wr32_flags(M68K.a[6] + 4, M68K.d[0]);       /* move.l d0,4(a6) */
            M68K.a[3] = M68K.a[1] + sext_w(M68K.d[2] & 0xFFFF);
            copy_longs(16);
        }
        next_vram();
    } while (dbf(6));
}

/* Hud_Write_8x16Digits_WithLeading (the leading-zero test is a leftover: d4 only). */
static void write_8x16_with(void)
{
    moveq(D(4), 0);
    M68K.a[1] = S1_Art_Hud;
    do {
        find_digit();
        tst_w(M68K.d[2]);
        if (!flag(M68K_SR_Z)) move_w(D(4), 1);
        lsl_w(D(2), 6);
        wr32_flags(M68K.a[6] + 4, M68K.d[0]);
        M68K.a[3] = M68K.a[1] + sext_w(M68K.d[2] & 0xFFFF);
        copy_longs(16);
        next_vram();
    } while (dbf(6));
}

/* Hud_TimeRingBonus / Hud_Write_8x16Digits_ClearLeading: leading zeroes as blank tiles. */
static void time_ring_bonus(void)
{
    M68K.a[2] = S1_Hud_1000;
    moveq(D(6), 4 - 1);
    moveq(D(4), 0);
    M68K.a[1] = S1_Art_Hud;
    do {
        find_digit();
        if (leading()) {
            lsl_w(D(2), 6);
            M68K.a[3] = M68K.a[1] + sext_w(M68K.d[2] & 0xFFFF);
            copy_longs(16);
        } else {
            moveq(D(5), 16 - 1);
            blank_longs(5);
        }
    } while (dbf(6));
}

/* Hud_Lives / Hud_Write_8x8Digits_WithLeading: the last digit is written even if 0. */
static void hud_lives(void)
{
    move_l(D(0), VRAM_LIVES);
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(S1_v_lives));
    M68K.a[2] = S1_Hud_10;
    moveq(D(6), 2 - 1);
    moveq(D(4), 0);
    M68K.a[1] = S1_Art_LivesNums;
    do {
        wr32_flags(M68K.a[6] + 4, M68K.d[0]);
        find_digit();
        bool write = leading();
        if (!write) {
            tst_w(M68K.d[6]);                           /* the last digit? */
            write = flag(M68K_SR_Z);
        }
        if (write) {
            lsl_w(D(2), 5);
            M68K.a[3] = M68K.a[1] + sext_w(M68K.d[2] & 0xFFFF);
            copy_longs(8);
        } else {
            moveq(D(5), 8 - 1);
            blank_longs(5);
        }
        next_vram();
    } while (dbf(6));
}

static void hud_rings(void) { M68K.a[2] = S1_Hud_100; moveq(D(6), 3 - 1); write_8x16_skip(); }
static void hud_score(void) { M68K.a[2] = S1_Hud_100000; moveq(D(6), 6 - 1); write_8x16_skip(); }
static void hud_mins(void)  { M68K.a[2] = S1_Hud_1; moveq(D(6), 1 - 1); write_8x16_with(); }
static void hud_secs(void)  { M68K.a[2] = S1_Hud_10; moveq(D(6), 2 - 1); write_8x16_with(); }

/* Hud_Init_8x16Digits: a2 = init bytes, d2 = digits - 1; VRAM address already set. */
static void init_8x16(void)
{
    M68K.a[1] = S1_Art_Hud;
    do {
        move_w(D(1), 16 - 1);
        move_b(D(0), m68k_rd8(M68K.a[2]++));
        if (flag(M68K_SR_N)) {
            blank_longs(1);
        } else {
            ext_w(D(0));
            lsl_w(D(0), 5);
            M68K.a[3] = M68K.a[1] + sext_w(M68K.d[0] & 0xFFFF);
            do {
                wr32_flags(M68K.a[6], m68k_rd32(M68K.a[3]));
                M68K.a[3] += 4;
            } while (dbf(1));
        }
    } while (dbf(2));
}

static void reset_rings(void)
{
    wr32_flags(VDP_CTRL, VRAM_RINGS);
    M68K.a[2] = S1_Hud_Base_Rings;
    move_w(D(2), 3 - 1);
    init_8x16();
}

static void rings_counter(void)   /* .chkrings, shared by both HUD modes */
{
    uint8_t f = tst8(S1_f_ringcount);
    if (!f) return;
    if (f & 0x80) reset_rings();                        /* Sonic was hit: __0 */
    clr8(S1_f_ringcount);
    move_l(D(0), VRAM_RINGS);
    moveq(D(1), 0);
    move_w(D(1), m68k_rd16(S1_v_rings));
    hud_rings();
}

static void lives_and_bonus(void)   /* .chklives, .chkbonus */
{
    if (tst8(S1_f_lifecount)) {
        clr8(S1_f_lifecount);
        hud_lives();
    }
    if (!tst8(S1_f_endactbonus)) return;
    clr8(S1_f_endactbonus);
    wr32_flags(VDP_CTRL, VRAM_BONUSES);
    moveq(D(1), 0);
    move_w(D(1), m68k_rd16(S1_v_timebonus));
    time_ring_bonus();
    moveq(D(1), 0);
    move_w(D(1), m68k_rd16(S1_v_ringbonus));
    time_ring_bonus();
}

/* HudDb_XY_Write: eight hex digits of d1 (both words, alternately). */
static void hud_db_write(void)
{
    moveq(D(6), 8 - 1);
    M68K.a[1] = S1_Art_Text;
    do {
        rol_w(D(1), 4);
        move_w(D(2), M68K.d[1]);
        and_w(D(2), 0xF);
        cmp_w(M68K.d[2], 0xA);
        if (!flag(M68K_SR_C)) add_w(D(2), 7);           /* hex letters */
        lsl_w(D(2), 5);
        M68K.a[3] = M68K.a[1] + sext_w(M68K.d[2] & 0xFFFF);
        copy_longs(8);
        swap_l(D(1));
    } while (dbf(6));
}

static void hud_debug(void)
{
    wr32_flags(VDP_CTRL, VRAM_SCORE_E);                 /* HudDb_XY */
    move_w(D(1), m68k_rd16(S1_v_screenposx));
    swap_l(D(1));
    move_w(D(1), m68k_rd16(S1_v_player + 8));
    hud_db_write();
    move_w(D(1), m68k_rd16(S1_v_screenposy));
    swap_l(D(1));
    move_w(D(1), m68k_rd16(S1_v_player + 0xC));
    hud_db_write();
    rings_counter();
    move_l(D(0), VRAM_SECS);                            /* sprite counter over the seconds */
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(S1_v_spritecount));
    hud_secs();
    lives_and_bonus();
}

void abi_HUD_Update(void)
{
    if (tst16(S1_f_debugmode)) { hud_debug(); return; }
    if (tst8(S1_f_scorecount)) {
        clr8(S1_f_scorecount);
        move_l(D(0), VRAM_SCORE);
        move_l(D(1), m68k_rd32(S1_v_score));
        hud_score();
    }
    rings_counter();
    if (tst8(S1_f_timecount) && !tst16(S1_f_pause)) {
        M68K.a[1] = sext_w(S1_v_time & 0xFFFF);
        ccr_cmp(m68k_rd32(M68K.a[1]), 0x00093B3Bu, 32); /* cmpi.l #9:59:59,(a1)+ */
        M68K.a[1] += 4;
        if (flag(M68K_SR_Z)) {                          /* TimeOver */
            clr8(S1_f_timecount);
            M68K.a[0] = sext_w(S1_v_player & 0xFFFF);
            M68K.a[2] = M68K.a[0];
            call_routine(S1_KillSonic);
            move_m8(S1_f_timeover, 1);
            return;
        }
        addq_m8(--M68K.a[1]);                           /* 1/60 s */
        cmpi_m8(M68K.a[1], 60);
        if (flag(M68K_SR_C)) { lives_and_bonus(); return; }
        move_m8(M68K.a[1], 0);
        addq_m8(--M68K.a[1]);                           /* seconds */
        cmpi_m8(M68K.a[1], 60);
        if (!flag(M68K_SR_C)) {
            move_m8(M68K.a[1], 0);
            addq_m8(--M68K.a[1]);                       /* minutes, at most 9 */
            cmpi_m8(M68K.a[1], 9);
            if (!flag(M68K_SR_C)) move_m8(M68K.a[1], 9);
        }
        move_l(D(0), VRAM_MINS);
        moveq(D(1), 0);
        move_b(D(1), m68k_rd8(S1_v_timemin));
        hud_mins();
        move_l(D(0), VRAM_SECS);
        moveq(D(1), 0);
        move_b(D(1), m68k_rd8(S1_v_timesec));
        hud_secs();
    }
    lives_and_bonus();
}

/* Hud_Base: lives, then "E      0", "0:00", "  0" from the score's "E". */
void abi_Hud_Base(void)
{
    M68K.a[6] = 0xC00000u;                              /* lea (vdp_data_port).l,a6 */
    hud_lives();
    wr32_flags(VDP_CTRL, VRAM_SCORE_E);
    M68K.a[2] = S1_Hud_Base_Score;
    move_w(D(2), 8 + 4 + 3 - 1);
    init_8x16();
}

/* ---- AddPoints: d0 (tens) into the score, capped; an extra life every 50 000 (Japan) --- */
void abi_AddPoints(void)
{
    move_m8(S1_f_scorecount, 1);
    M68K.a[3] = sext_w(S1_v_score & 0xFFFF);
    uint32_t s = m68k_rd32(M68K.a[3]);                  /* add.l d0,(a3) */
    ccr_add(s, M68K.d[0], 32);
    m68k_wr32(M68K.a[3], s + M68K.d[0]);
    move_l(&M68K.d[1], 999999);
    ccr_cmp(M68K.d[1], m68k_rd32(M68K.a[3]), 32);       /* cmp.l (a3),d1; bhi .belowmax */
    if (flag(M68K_SR_C) || flag(M68K_SR_Z)) m68k_wr32(M68K.a[3], M68K.d[1]);   /* the cap */
    move_l(&M68K.d[0], m68k_rd32(M68K.a[3]));           /* .belowmax */
    ccr_cmp(M68K.d[0], m68k_rd32(S1_v_scorelife), 32);
    if (flag(M68K_SR_C)) return;
    uint32_t l = m68k_rd32(S1_v_scorelife);             /* addi.l #5000,(v_scorelife).w */
    ccr_add(l, 5000, 32);
    m68k_wr32(S1_v_scorelife, l + 5000);
    if (tst8(S1_v_megadrive) & 0x80) return;            /* overseas: no extra life */
    addq_m8(S1_v_lives);
    addq_m8(S1_f_lifecount);
    M68K.d[0] = set_w(M68K.d[0], 0x88);                 /* bgm_ExtraLife */
    ccr_logic(0x88, 16);
    abi_QueueSound1();
}
