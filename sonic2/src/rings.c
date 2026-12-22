/*
 * rings.c - the rings manager (s2disasm: s2.asm RingsManager, RingsManager_Setup, Touch_Rings;
 * REV01, fixBugs = 0): the level's rings as a table at E800 (6 bytes each: state, x, y; sorted
 * by x), the window of rings on screen for each player (F712-F718), the collected rings'
 * sparkle (the list at EF80) and the players' touch.
 *
 * CollectRing (and its player 2 version) is ring.c's. Every address and immediate
 * checked against the ROM's bytes (nmd-disasm 16F88-17178, 172A4-1736A).
 */
#include "sonic2.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A    M68K.a
#define W(a) (0xFFFF0000u | (a))

#define Rings_manager_routine   W(0xF710)
#define Ring_start_addr         W(0xF712)
#define Ring_end_addr           W(0xF714)
#define Ring_start_addr_P2      W(0xF716)
#define Ring_end_addr_P2        W(0xF718)
#define Ring_Positions          W(0xE800)
#define Ring_consumption_table  W(0xEF80)   /* a count, then the sparkling rings' addresses */
#define Perfect_rings_left      W(0xFF40)
#define Perfect_rings_flag      W(0xFF42)
#define Camera_X_pos            W(0xEE00)
#define Camera_X_pos_P2         W(0xEE20)
#define Current_ZoneAndAct      W(0xFE10)
#define RingsManager_States     0x016F96u
#define Off_Rings               0x0E4300u
#define CollectRing             0x011FC8u
#define CollectRing_Tails       0x01201Eu
#define MainCharacter           W(0xB000)

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static bool dbf(int n)
{
    uint16_t c = (uint16_t)(M68K.d[n] - 1);
    M68K.d[n] = set_w(M68K.d[n], c);
    return c != 0xFFFF;
}
static void wr16_flags(uint32_t a, uint32_t v) { m68k_wr16(a, (uint16_t)v); ccr_logic(v & 0xFFFF, 16); }
static void wr32_flags(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static bool bhi(void) { return !flag(M68K_SR_C) && !flag(M68K_SR_Z); }
static uint32_t rd_aw(uint32_t a) { return sext_w(m68k_rd16(a)); }   /* movea.w (xxx).w,An */
static void cmpa_l(uint32_t src, uint32_t dst) { ccr_cmp(dst, src, 32); }

/* d4 = camera x - 8 (at least 1, as the original: subq.w #8 / bhi / moveq #1) */
static void left_edge(uint32_t cam)
{
    move_w(D(4), m68k_rd16(cam));
    sub_w(D(4), (uint32_t)(8 + s2_wide_side));          /* MOD(widescreen) */
    if (!bhi()) moveq(D(4), 1);
}
/* The window's edge in a register (An): forward past rings left of d4, back to the first. */
static void edge(int an)
{
    for (;;) {
        cmp_w(M68K.d[4], m68k_rd16(A[an] + 2));
        if (!bhi()) break;
        A[an] += 6;
    }
    for (;;) {
        cmp_w(M68K.d[4], m68k_rd16(A[an] - 4));
        if (bhi()) break;
        A[an] -= 6;
    }
}
static void window(uint32_t start, uint32_t end, uint32_t cam)
{
    A[1] = rd_aw(start);
    left_edge(cam);
    edge(1);
    wr16_flags(start, A[1]);
    A[2] = rd_aw(end);
    add_w(D(4), (uint32_t)(0x150 + 2 * s2_wide_side));
    edge(2);
    wr16_flags(end, A[2]);
}

static void ror_b1(uint32_t *d)
{
    uint8_t b = lo_b(*d), r = (uint8_t)((b >> 1) | (b << 7));
    move_b(d, r);
    ccr_set(M68K_SR_C, (b & 1) != 0);
}

/* RingsManager_Setup: the zone's ring layout (rows and columns of up to 8) into the table,
 * the perfect count, then sorted by x. */
void abi_RingsManager_Setup(void)
{
    A[1] = Ring_Positions;
    moveq(D(0), 0);
    move_w(D(1), 0x17F);
    do { wr32_flags(A[1], M68K.d[0]); A[1] += 4; } while (dbf(1));
    A[1] = Ring_consumption_table;
    move_w(D(1), 0x0F);
    do { wr32_flags(A[1], M68K.d[0]); A[1] += 4; } while (dbf(1));
    moveq(D(5), 0);
    moveq(D(0), 0);
    move_w(D(0), m68k_rd16(Current_ZoneAndAct));
    ror_b1(D(0));
    lsr_w(D(0), 6);
    A[1] = Off_Rings;
    move_w(D(0), m68k_rd16(A[1] + sext_w(lo_w(M68K.d[0]))));
    A[1] += sext_w(lo_w(M68K.d[0]));
    A[2] = W(0xE806);
    for (;;) {
        move_w(D(2), m68k_rd16(A[1])); A[1] += 2;
        if (flag(M68K_SR_N)) break;
        move_w(D(3), m68k_rd16(A[1])); A[1] += 2;
        bool col = flag(M68K_SR_N);
        move_w(D(0), M68K.d[3]);
        rol_w(D(0), 4);
        and_w(D(0), 7);
        and_w(D(3), 0x0FFF);
        do {
            wr16_flags(A[2], 0); A[2] += 2;
            wr16_flags(A[2], M68K.d[2]); A[2] += 2;
            wr16_flags(A[2], M68K.d[3]); A[2] += 2;
            add_w(col ? D(3) : D(2), 0x18);
            add_w(D(5), 1);
        } while (dbf(0));
    }
    wr16_flags(Perfect_rings_left, M68K.d[5]);
    wr16_flags(Perfect_rings_flag, 0);
    moveq(D(0), -1);
    wr32_flags(A[2], M68K.d[0]); A[2] += 4;
    A[1] = W(0xE802);                                   /* sort by x */
    move_w(D(3), 0xFE);
    do {
        move_w(D(4), M68K.d[3]);
        A[2] = A[1] + 6;
        move_w(D(0), m68k_rd16(A[1]));
        do {
            uint16_t x = m68k_rd16(A[2]);
            ccr_logic(x, 16);
            if (x) {
                cmp_w(M68K.d[0], m68k_rd16(A[2]));
                if (bhi()) {
                    M68K.d[1] = m68k_rd32(A[1]); ccr_logic(M68K.d[1], 32);
                    M68K.d[0] = m68k_rd32(A[2]); ccr_logic(M68K.d[0], 32);
                    wr32_flags(A[1], M68K.d[0]);
                    wr32_flags(A[2], M68K.d[1]);
                    swap_l(D(0));
                }
            }
            A[2] += 6;
        } while (dbf(4));
        A[1] += 6;
    } while (dbf(3));
}

static void rings_init(void)
{
    addi_m8(Rings_manager_routine, 2);
    abi_RingsManager_Setup();
    A[1] = Ring_Positions;
    left_edge(Camera_X_pos);
    for (;;) {
        cmp_w(M68K.d[4], m68k_rd16(A[1] + 2));
        if (!bhi()) break;
        A[1] += 6;
    }
    wr16_flags(Ring_start_addr, A[1]);
    wr16_flags(Ring_start_addr_P2, A[1]);
    add_w(D(4), (uint32_t)(0x150 + 2 * s2_wide_side));
    for (;;) {
        cmp_w(M68K.d[4], m68k_rd16(A[1] + 2));
        if (!bhi()) break;
        A[1] += 6;
    }
    wr16_flags(Ring_end_addr, A[1]);
    wr16_flags(Ring_end_addr_P2, A[1]);
}

static void rings_main(void)
{
    A[2] = Ring_consumption_table;                      /* the sparkles: 8 frames of 6 */
    move_w(D(1), m68k_rd16(A[2])); A[2] += 2;
    sub_w(D(1), 1);
    if (!flag(M68K_SR_C)) {
        do {
            do { move_w(D(0), m68k_rd16(A[2])); A[2] += 2; } while (flag(M68K_SR_Z));
            A[1] = sext_w(lo_w(M68K.d[0]));
            subi_m8(A[1], 1);
            if (flag(M68K_SR_Z)) {
                m68k_wr8(A[1], 6); ccr_logic(6, 8);
                addi_m8(A[1] + 1, 1);
                ccr_cmp(m68k_rd8(A[1] + 1), 8, 8);
                if (flag(M68K_SR_Z)) {
                    wr16_flags(A[1], 0xFFFF);
                    wr16_flags(A[2] - 2, 0);
                    sub_m16(Ring_consumption_table, 1);
                }
            }
        } while (dbf(1));
    }
    window(Ring_start_addr, Ring_end_addr, Camera_X_pos);
    uint16_t two = m68k_rd16(S2_Two_player_mode);
    ccr_logic(two, 16);
    if (!two) {
        wr16_flags(Ring_start_addr_P2, A[1]);
        wr16_flags(Ring_end_addr_P2, A[2]);
        return;
    }
    window(Ring_start_addr_P2, Ring_end_addr_P2, Camera_X_pos_P2);
}

void abi_RingsManager(void)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(Rings_manager_routine));
    move_w(D(0), m68k_rd16(RingsManager_States + sext_w(lo_w(M68K.d[0]))));
    uint32_t target = RingsManager_States + sext_w(lo_w(M68K.d[0]));
    if (target == S2_RingsManager_Init) rings_init();
    else if (target == S2_RingsManager_Main) rings_main();
    else jump_routine(target);
}
void abi_RingsManager_Init(void) { rings_init(); }
void abi_RingsManager_Main(void) { rings_main(); }

/* Touch_Rings: the player at a0 against the rings in its window (not while invulnerable
 * after a hit: $5A frames or more); a ring touched starts sparkling and is collected. */
void abi_Touch_Rings(void)
{
    A[1] = rd_aw(Ring_start_addr);
    A[2] = rd_aw(Ring_end_addr);
    cmpa_l(MainCharacter, A[0]);                        /* cmpa.w #$B000,a0 */
    if (!flag(M68K_SR_Z)) {
        A[1] = rd_aw(Ring_start_addr_P2);
        A[2] = rd_aw(Ring_end_addr_P2);
    }
    cmpa_l(A[1], A[2]);
    if (flag(M68K_SR_Z)) return;
    ccr_cmp(m68k_rd16(A[0] + 0x30), 0x5A, 16);
    if (!flag(M68K_SR_C)) return;
    move_w(D(2), m68k_rd16(A[0] + 0x08));
    move_w(D(3), m68k_rd16(A[0] + 0x0C));
    sub_w(D(2), 8);
    moveq(D(5), 0);
    move_b(D(5), m68k_rd8(A[0] + 0x16));
    sub_b(D(5), 3);
    sub_w(D(3), M68K.d[5]);
    ccr_cmp(m68k_rd8(A[0] + 0x1A), 0x4D, 8);            /* ducking */
    if (flag(M68K_SR_Z)) { add_w(D(3), 0x0C); moveq(D(5), 0x0A); }
    move_w(D(1), 6);
    move_w(D(6), 0x0C);
    move_w(D(4), 0x10);
    add_w(D(5), M68K.d[5]);
    do {
        ccr_logic(m68k_rd16(A[1]), 16);
        if (flag(M68K_SR_Z)) {
            bool hit = false;
            move_w(D(0), m68k_rd16(A[1] + 2));
            sub_w(D(0), M68K.d[1]);
            sub_w(D(0), M68K.d[2]);
            if (!flag(M68K_SR_C)) { cmp_w(M68K.d[0], M68K.d[4]); hit = !bhi(); }
            else { add_w(D(0), M68K.d[6]); hit = flag(M68K_SR_C); }
            if (hit) {
                move_w(D(0), m68k_rd16(A[1] + 4));
                sub_w(D(0), M68K.d[1]);
                sub_w(D(0), M68K.d[3]);
                if (!flag(M68K_SR_C)) { cmp_w(M68K.d[0], M68K.d[5]); hit = !bhi(); }
                else { add_w(D(0), M68K.d[6]); hit = flag(M68K_SR_C); }
            }
            if (hit) {
                wr16_flags(A[1], 0x0604);
                sub_m16(Perfect_rings_left, 1);         /* Touch_ConsumeRing */
                cmpa_l(MainCharacter, A[0]);
                call_routine(flag(M68K_SR_Z) ? CollectRing : CollectRing_Tails);
                A[3] = W(0xEF82);
                do { ccr_logic(m68k_rd16(A[3]), 16); A[3] += 2; } while (!flag(M68K_SR_Z));
                A[3] -= 2;
                m68k_wr16(A[3], (uint16_t)A[1]); ccr_logic(A[1] & 0xFFFF, 16);
                add_m16(Ring_consumption_table, 1);
            }
        }
        A[1] += 6;
        cmpa_l(A[1], A[2]);
    } while (!flag(M68K_SR_Z));
}
