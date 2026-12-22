/*
 * dynart.c - Sonic 2's animated level art (s2disasm AniArt_Load and the zones' Dynamic_*;
 * REV01, fixBugs = 0): the zone's procedure and script by PLC_DYNANM, Dynamic_Normal's
 * scripts (one DMA a frame change, global or per-frame durations), Dynamic_HTZ's mountains
 * (six DMAs when the parallax step changes) and clouds (16 strips built in RAM, odd sources
 * copied byte by byte, then one DMA), Dynamic_CNZ / Dynamic_ARZ (not during a boss; CNZ's
 * two-player script) and Dynamic_Null.
 *
 * Every register and flag as the original leaves them; the scripts and the cloud art are
 * read from the ROM like the original (one access a byte, word or long). Every address and immediate checked against the ROM's bytes
 * (nmd-disasm 3FCC4-3FD9C, 3FE5C-3FF94).
 */
#include "sonic2.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A    M68K.a
#define W(a) (0xFFFF0000u | (a))

#define Current_Zone        W(0xFE10)
#define Current_Boss_ID     W(0xF7AA)
#define Two_player_mode     W(0xFFD8)
#define Camera_X_pos        W(0xEE00)
#define Anim_Counters       W(0xF7F0)
#define TempArray_LayerDef  W(0xA800)
#define Chunk_Table_7C00    W(0x7C00)

#define PLC_DYNANM          0x03FCE0u
#define HTZ_offsets         0x03FD9Cu
#define ArtUnc_HTZClouds    0x04A33Eu
#define Animated_CNZ        0x04010Eu
#define Animated_CNZ_2P     0x040160u
#define QueueDMATransfer    0x00144Eu

#define Dynamic_Null        0x03FD24u
#define Dynamic_HTZ         0x03FD26u
#define Dynamic_CNZ         0x03FF08u
#define Dynamic_ARZ         0x03FF24u
#define Dynamic_Normal      0x03FF2Cu

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static void wr8_flags(uint32_t a, uint32_t v) { m68k_wr8(a, (uint8_t)v); ccr_logic(v & 0xFF, 8); }
static void and_l(uint32_t *d, uint32_t m) { *d &= m; ccr_logic(*d, 32); }
/* dbf dN: true while it loops */
static bool dbf(int n) { uint16_t c = (uint16_t)(lo_w(M68K.d[n]) - 1); M68K.d[n] = set_w(M68K.d[n], c); return c != 0xFFFF; }

/* Dynamic_Normal.customCounters: a2 = the script list, a3 = its counters. */
static void scripts(void)
{
    move_w(D(6), m68k_rd16(A[2]));
    A[2] += 2;
    do {
        subi_m8(A[3], 1);
        if (flag(M68K_SR_C)) {                                  /* the frame is over */
            moveq(D(0), 0);
            move_b(D(0), m68k_rd8(A[3] + 1));
            cmp_b(M68K.d[0], m68k_rd8(A[2] + 6));
            if (!flag(M68K_SR_C)) {                             /* past the last frame */
                moveq(D(0), 0);
                wr8_flags(A[3] + 1, M68K.d[0]);
            }
            addi_m8(A[3] + 1, 1);
            wr8_flags(A[3], m68k_rd8(A[2]));
            if (flag(M68K_SR_N)) {                              /* per-frame durations */
                add_w(D(0), M68K.d[0]);
                wr8_flags(A[3], m68k_rd8(A[2] + 9 + sext_w(lo_w(M68K.d[0]))));
            }
            move_b(D(0), m68k_rd8(A[2] + 8 + sext_w(lo_w(M68K.d[0]))));
            lsl_w(D(0), 5);
            move_w(D(2), m68k_rd16(A[2] + 4));
            M68K.d[1] = m68k_rd32(A[2]);
            ccr_logic(M68K.d[1], 32);
            and_l(D(1), 0xFFFFFF);
            add_l(D(1), M68K.d[0]);
            moveq(D(3), 0);
            move_b(D(3), m68k_rd8(A[2] + 7));
            lsl_w(D(3), 4);
            call_routine(QueueDMATransfer);
        }
        move_b(D(0), m68k_rd8(A[2] + 6));
        uint8_t dur = m68k_rd8(A[2]);
        ccr_logic(dur, 8);
        if (dur & 0x80) add_b(D(0), M68K.d[0]);
        add_b(D(0), 1);
        and_w(D(0), 0xFE);
        A[2] += 8 + sext_w(lo_w(M68K.d[0]));
        A[3] += 2;
    } while (dbf(6));
}

static void dyn_normal(void)
{
    A[3] = Anim_Counters;
    scripts();
}

static void htz_mountains(void)
{
    A[3] = Anim_Counters;
    moveq(D(0), 0);
    move_w(D(1), m68k_rd16(Camera_X_pos));
    neg_w(D(1));
    asr_w(D(1), 3);
    move_w(D(0), m68k_rd16(Camera_X_pos));
    lsr_w(D(0), 4);
    add_w(D(0), M68K.d[1]);
    sub_w(D(0), 0x10);
    /* divu.w #$30,d0: the dividend is under $10000, so the quotient fits */
    uint32_t q = M68K.d[0] / 0x30, r = M68K.d[0] % 0x30;
    M68K.d[0] = (r << 16) | q;
    ccr_logic(q, 16);
    swap_l(D(0));
    cmp_b(M68K.d[0], m68k_rd8(A[3] + 1));
    if (flag(M68K_SR_Z)) return;
    wr8_flags(A[3] + 1, M68K.d[0]);
    move_w(D(2), M68K.d[0]);
    and_w(D(0), 7);
    add_w(D(0), M68K.d[0]);
    add_w(D(0), M68K.d[0]);
    add_w(D(0), M68K.d[0]);
    move_w(D(1), M68K.d[0]);
    add_w(D(0), M68K.d[0]);
    add_w(D(0), M68K.d[1]);
    and_w(D(2), 0x38);
    lsr_w(D(2), 2);
    add_w(D(0), M68K.d[2]);
    A[4] = HTZ_offsets + sext_w(lo_w(M68K.d[0]));
    moveq(D(5), 5);
    move_w(D(4), 0xA000);
    do {
        moveq(D(1), -1);
        move_w(D(1), m68k_rd16(A[4]));
        A[4] += 2;
        and_l(D(1), 0xFFFFFF);
        move_w(D(2), M68K.d[4]);
        moveq(D(3), 0x40);
        call_routine(QueueDMATransfer);
        add_w(D(4), 0x80);
    } while (dbf(5));
}

static void htz_clouds(void)
{
    A[1] = TempArray_LayerDef;
    move_w(D(2), m68k_rd16(Camera_X_pos));
    neg_w(D(2));
    asr_w(D(2), 3);
    uint32_t saved_a2 = A[2];                                   /* move.l a2,-(sp) */
    A[0] = ArtUnc_HTZClouds;
    A[2] = Chunk_Table_7C00;
    moveq(D(1), 15);
    do {
        move_w(D(0), m68k_rd16(A[1]));
        A[1] += 2;
        neg_w(D(0));
        add_w(D(0), M68K.d[2]);
        and_w(D(0), 0x1F);
        lsr_w(D(0), 1);
        if (flag(M68K_SR_C)) add_w(D(0), 0x200);
        A[4] = A[0] + sext_w(lo_w(M68K.d[0]));
        lsr_w(D(0), 1);
        bool odd = flag(M68K_SR_C);
        for (int row = 0; row < 4; row++) {
            if (odd) {
                for (int i = 0; i < 4; i++) {
                    uint8_t v = m68k_rd8(A[4]);
                    m68k_wr8(A[2], v);
                    ccr_logic(v, 8);
                    A[4] += 1;
                    A[2] += 1;
                }
            } else {
                uint32_t v = m68k_rd32(A[4]);
                m68k_wr32(A[2], v);
                ccr_logic(v, 32);
                A[4] += 4;
                A[2] += 4;
            }
            if (row < 3) A[2] += 0x3C;
        }
        A[2] -= 0xC0;
        A[0] += 0x20;
    } while (dbf(1));
    M68K.d[1] = 0xFF7C00;
    ccr_logic(M68K.d[1], 32);
    move_w(D(2), 0xA300);
    move_w(D(3), 0x80);
    call_routine(QueueDMATransfer);
    A[2] = saved_a2;                                            /* movea.l (sp)+,a2 */
    A[3] += 2;
    scripts();
}

static void dyn_htz(void)
{
    tst_w(m68k_rd16(Two_player_mode));
    if (!flag(M68K_SR_Z)) { dyn_normal(); return; }
    htz_mountains();
    htz_clouds();
}

static void dyn_cnz(void)
{
    uint8_t boss = m68k_rd8(Current_Boss_ID);
    ccr_logic(boss, 8);
    if (boss) return;
    A[2] = Animated_CNZ;
    tst_w(m68k_rd16(Two_player_mode));
    if (!flag(M68K_SR_Z)) A[2] = Animated_CNZ_2P;
    dyn_normal();
}

static void dyn_arz(void)
{
    uint8_t boss = m68k_rd8(Current_Boss_ID);
    ccr_logic(boss, 8);
    if (boss) return;
    dyn_normal();
}

void abi_AniArt_Load(void)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(Current_Zone));
    add_w(D(0), M68K.d[0]);
    add_w(D(0), M68K.d[0]);
    move_w(D(1), m68k_rd16(PLC_DYNANM + 2 + sext_w(lo_w(M68K.d[0]))));
    A[2] = PLC_DYNANM + sext_w(lo_w(M68K.d[1]));
    move_w(D(0), m68k_rd16(PLC_DYNANM + sext_w(lo_w(M68K.d[0]))));
    uint32_t target = PLC_DYNANM + sext_w(lo_w(M68K.d[0]));
    switch (target) {
    case Dynamic_Null:   break;
    case Dynamic_HTZ:    dyn_htz(); break;
    case Dynamic_CNZ:    dyn_cnz(); break;
    case Dynamic_ARZ:    dyn_arz(); break;
    case Dynamic_Normal: dyn_normal(); break;
    default:             jump_routine(target); break;
    }
}

/* Dynamic_Normal, on the script list at a2: the menus' background */
void abi_Dynamic_Normal(void) { dyn_normal(); }
