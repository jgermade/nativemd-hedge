/*
 * palcycle.c - Sonic 2's palette cycles (s2disasm PalCycle_Load and the zones' PalCycle_*;
 * REV01, fixBugs = 0): Super Sonic's palette (fading in, out and its loop), then the zone's
 * cycle by its offset table (EHZ / ARZ water, the wood conveyors, MTZ's three, HTZ's lava with
 * its delays, HPZ's water above and under, OOZ's oil, MCZ's lanterns (not during the boss),
 * CNZ's lights and its boss', CPZ's / DEZ's three, WFZ / SCZ's fire or belt and two lights).
 *
 * a0, a1 and d0 as the original leaves them; the tables are read from the ROM like the
 * original (one access a word or long). Every address and immediate checked against the ROM's
 * bytes (nmd-disasm 19DC-1E58, 213E-2246; without the symbol file, whose Z80 driver labels
 * overlap this range).
 */
#include "sonic2.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A    M68K.a
#define W(a) (0xFFFF0000u | (a))

#define Current_Zone            W(0xFE10)
#define Current_Boss_ID         W(0xF7AA)
#define WFZ_SCZ_Fire_Toggle     W(0xF72E)
#define PalCycle_Frame          W(0xF632)
#define PalCycle_Timer          W(0xF634)
#define PalCycle_Frame_CNZ      W(0xF650)
#define PalCycle_Frame2         W(0xF652)
#define PalCycle_Frame3         W(0xF654)
#define PalCycle_Frame2_CNZ     W(0xF656)
#define Palette_frame           W(0xF65C)
#define Palette_timer           W(0xF65E)
#define Super_Sonic_palette     W(0xF65F)
#define PalCycle_Timer2         W(0xF666)
#define PalCycle_Timer3         W(0xF668)
#define Normal_palette          W(0xFB00)
#define Underwater_palette      W(0xF080)
#define MainCharacter_obj_control W(0xB02A)

#define PalCycle                0x0019F4u
#define LavaDelayData           0x001B40u
#define CyclingPal_EHZ_ARZ_Water 0x001E7Au
#define CyclingPal_Lava         0x001E9Au
#define CyclingPal_WoodConveyor 0x001F1Au
#define CyclingPal_MTZ1         0x001F2Au
#define CyclingPal_MTZ2         0x001F36u
#define CyclingPal_MTZ3         0x001F42u
#define CyclingPal_HPZWater     0x001F56u
#define CyclingPal_HPZUnderwater 0x001F66u
#define CyclingPal_Oil          0x001F76u
#define CyclingPal_Lantern      0x001F86u
#define CyclingPal_CNZ1         0x001F8Eu
#define CyclingPal_CNZ3         0x001FB2u
#define CyclingPal_CNZ4         0x001FC4u
#define CyclingPal_CNZ1_B       0x001FECu
#define CyclingPal_CNZ2_B       0x001FFEu
#define CyclingPal_CNZ3_B       0x002012u
#define CyclingPal_CPZ1         0x002022u
#define CyclingPal_CPZ2         0x002058u
#define CyclingPal_CPZ3         0x002082u
#define CyclingPal_WFZFire      0x0020A2u
#define CyclingPal_WFZBelt      0x0020C2u
#define CyclingPal_WFZ1         0x0020E2u
#define CyclingPal_WFZ2         0x002126u
#define CyclingPal_SSTransformation    0x002246u
#define CyclingPal_CPZUWTransformation 0x0022C6u
#define CyclingPal_ARZUWTransformation 0x002346u

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static void wr16_flags(uint32_t a, uint32_t v) { m68k_wr16(a, (uint16_t)v); ccr_logic(v & 0xFFFF, 16); }
static void wr8_flags(uint32_t a, uint32_t v)  { m68k_wr8(a, (uint8_t)v); ccr_logic(v & 0xFF, 8); }
static void wr32_flags(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static uint32_t at(int d) { return A[0] + sext_w(lo_w(M68K.d[d])); }   /* (a0,dN.w) */

/* subq.w #1,(timer); bpl: true while it runs (not expired) */
static bool tick(uint32_t timer) { sub_m16(timer, 1); return !flag(M68K_SR_N); }
static bool tick_b(uint32_t timer) { subi_m8(timer, 1); return !flag(M68K_SR_N); }
/* andi.w #m,(ea) */
static void andi_m16(uint32_t a, uint16_t m) { uint16_t v = (uint16_t)(m68k_rd16(a) & m); ccr_logic(v, 16); m68k_wr16(a, v); }

/* move.w (frame),d0; addq.w #n,(frame); cmpi.w #limit,(frame); blo +; move.w #0,(frame) */
static void step(uint32_t frame, uint16_t n, uint16_t limit, uint16_t reset)
{
    move_w(D(0), m68k_rd16(frame));
    add_m16(frame, n);
    cmp_w(m68k_rd16(frame), limit);
    if (!flag(M68K_SR_C)) wr16_flags(frame, reset);
}

/* move.w (frame),d0; addq.w #n,(frame); andi.w #m,(frame) */
static void step_and(uint32_t frame, uint16_t n, uint16_t m)
{
    move_w(D(0), m68k_rd16(frame));
    add_m16(frame, n);
    andi_m16(frame, m);
}

/* move.w (frame),d0; subq.w #2,(frame); bcc +; move.w #6,(frame) */
static void step_down(uint32_t frame)
{
    move_w(D(0), m68k_rd16(frame));
    sub_m16(frame, 2);
    if (flag(M68K_SR_C)) wr16_flags(frame, 6);
}

/* lea dst,a1; move.l (a0,d0.w),(a1)+; then the second long or word at 4(a0,d0.w) to (a1) */
static void two_longs(uint32_t dst)
{
    A[1] = dst;
    wr32_flags(A[1], m68k_rd32(at(0))); A[1] += 4;
    wr32_flags(A[1], m68k_rd32(at(0) + 4));
}

static void long_word(uint32_t dst)
{
    A[1] = dst;
    wr32_flags(A[1], m68k_rd32(at(0))); A[1] += 4;
    wr16_flags(A[1], m68k_rd16(at(0) + 4));
}

/* move.w (a0,d0.w),(dst) */
static void word_to(uint32_t dst) { wr16_flags(dst, m68k_rd16(at(0))); }

/* ---- The zones ------------------------------------------------------------------------------ */

/* EHZ / HTZ: the frame (mod 4 or 16) times 8 into line 2's two water / lava colours */
static void ehz_like(uint32_t table, uint16_t timer, uint16_t mask, bool lava)
{
    A[0] = table;
    if (tick(PalCycle_Timer)) return;
    wr16_flags(PalCycle_Timer, timer);
    move_w(D(0), m68k_rd16(PalCycle_Frame));
    add_m16(PalCycle_Frame, 1);
    and_w(D(0), mask);
    if (lava) wr8_flags(PalCycle_Timer + 1, m68k_rd8(LavaDelayData + sext_w(lo_w(M68K.d[0]))));
    lsl_w(D(0), 3);
    wr32_flags(Normal_palette + 0x26, m68k_rd32(at(0)));
    wr32_flags(Normal_palette + 0x3C, m68k_rd32(at(0) + 4));
}

static void pal_ehz(void) { ehz_like(CyclingPal_EHZ_ARZ_Water, 7, 3, false); }
static void pal_htz(void) { ehz_like(CyclingPal_Lava, 0, 0xF, true); }

static void pal_wz(void)
{
    if (tick(PalCycle_Timer)) return;
    wr16_flags(PalCycle_Timer, 2);
    A[0] = CyclingPal_WoodConveyor;
    step_down(PalCycle_Frame);
    two_longs(Normal_palette + 0x66);
}

static void pal_mtz(void)
{
    if (!tick(PalCycle_Timer)) {
        wr16_flags(PalCycle_Timer, 0x11);
        A[0] = CyclingPal_MTZ1;
        step(PalCycle_Frame, 2, 0x0C, 0);
        A[1] = Normal_palette + 0x4A;
        word_to(A[1]);
    }
    if (!tick(PalCycle_Timer2)) {
        wr16_flags(PalCycle_Timer2, 2);
        A[0] = CyclingPal_MTZ2;
        step(PalCycle_Frame2, 2, 0x06, 0);
        long_word(Normal_palette + 0x42);
    }
    if (tick(PalCycle_Timer3)) return;
    wr16_flags(PalCycle_Timer3, 9);
    A[0] = CyclingPal_MTZ3;
    step(PalCycle_Frame3, 2, 0x14, 0);
    A[1] = Normal_palette + 0x5E;
    word_to(A[1]);
}

static void pal_hpz(void)
{
    if (tick(PalCycle_Timer)) return;
    wr16_flags(PalCycle_Timer, 4);
    A[0] = CyclingPal_HPZWater;
    step_down(PalCycle_Frame);
    two_longs(Normal_palette + 0x72);
    A[0] = CyclingPal_HPZUnderwater;
    two_longs(Underwater_palette + 0x72);
}

static void pal_ooz(void)
{
    if (tick(PalCycle_Timer)) return;
    wr16_flags(PalCycle_Timer, 7);
    A[0] = CyclingPal_Oil;
    step_and(PalCycle_Frame, 2, 6);
    two_longs(Normal_palette + 0x54);
}

static void pal_mcz(void)
{
    uint8_t boss = m68k_rd8(Current_Boss_ID);
    ccr_logic(boss, 8);
    if (boss) return;
    if (tick(PalCycle_Timer)) return;
    wr16_flags(PalCycle_Timer, 1);
    A[0] = CyclingPal_Lantern;
    step_and(PalCycle_Frame, 2, 6);
    word_to(Normal_palette + 0x36);
}

/* move.w o(a0),d(a1) for each pair */
static void words(const uint8_t (*p)[2], int n)
{
    for (int i = 0; i < n; i++) wr16_flags(A[1] + p[i][1], m68k_rd16(A[0] + p[i][0]));
}

static void pal_cnz(void)
{
    static const uint8_t cnz1[][2] = { { 0, 0x4A }, { 6, 0x4C }, { 0xC, 0x4E }, { 0x12, 0x56 }, { 0x18, 0x58 }, { 0x1E, 0x5A } };
    static const uint8_t cnz3[][2] = { { 0, 0x64 }, { 6, 0x66 }, { 0xC, 0x68 } };
    static const uint8_t boss1[][2] = { { 0, 0x24 }, { 6, 0x26 }, { 0xC, 0x28 } };
    if (!tick(PalCycle_Timer)) {
        wr16_flags(PalCycle_Timer, 7);
        A[0] = CyclingPal_CNZ1;
        step(PalCycle_Frame, 2, 0x06, 0);
        A[0] = at(0);
        A[1] = Normal_palette;
        words(cnz1, 6);
        A[0] = CyclingPal_CNZ3;
        A[0] = at(0);
        words(cnz3, 3);
        A[0] = CyclingPal_CNZ4;
        step(PalCycle_Frame_CNZ, 2, 0x24, 0);
        A[1] = Normal_palette + 0x72;
        wr16_flags(A[1], m68k_rd16(at(0) + 4)); A[1] += 2;
        wr16_flags(A[1], m68k_rd16(at(0) + 2)); A[1] += 2;
        wr16_flags(A[1], m68k_rd16(at(0)));     A[1] += 2;
    }
    uint8_t boss = m68k_rd8(Current_Boss_ID);                  /* CNZ_SkipToBossPalCycle */
    ccr_logic(boss, 8);
    if (!boss) return;
    if (tick(PalCycle_Timer2)) return;
    wr16_flags(PalCycle_Timer2, 3);
    step(PalCycle_Frame2, 2, 0x06, 0);
    A[0] = CyclingPal_CNZ1_B;
    A[0] = at(0);
    A[1] = Normal_palette;
    words(boss1, 3);
    A[0] = CyclingPal_CNZ2_B;
    step(PalCycle_Frame3, 2, 0x14, 0);
    wr16_flags(A[1] + 0x3C, m68k_rd16(at(0)));
    A[0] = CyclingPal_CNZ3_B;
    step_and(PalCycle_Frame2_CNZ, 2, 0x0E);
    wr16_flags(A[1] + 0x3E, m68k_rd16(at(0)));
}

static void pal_cpz(void)
{
    if (tick(PalCycle_Timer)) return;
    wr16_flags(PalCycle_Timer, 7);
    A[0] = CyclingPal_CPZ1;
    step(PalCycle_Frame, 6, 0x36, 0);
    long_word(Normal_palette + 0x78);
    A[0] = CyclingPal_CPZ2;
    step(PalCycle_Frame2, 2, 0x2A, 0);
    word_to(Normal_palette + 0x7E);
    A[0] = CyclingPal_CPZ3;
    step_and(PalCycle_Frame3, 2, 0x1E);
    word_to(Normal_palette + 0x5E);
}

static void pal_arz(void)
{
    A[0] = CyclingPal_EHZ_ARZ_Water;
    if (tick(PalCycle_Timer)) return;
    wr16_flags(PalCycle_Timer, 5);
    move_w(D(0), m68k_rd16(PalCycle_Frame));
    add_m16(PalCycle_Frame, 1);
    and_w(D(0), 3);
    lsl_w(D(0), 3);
    two_longs(Normal_palette + 0x44);
}

static void pal_wfz(void)
{
    if (!tick(PalCycle_Timer)) {
        wr16_flags(PalCycle_Timer, 1);
        A[0] = CyclingPal_WFZFire;
        uint8_t belt = m68k_rd8(WFZ_SCZ_Fire_Toggle);
        ccr_logic(belt, 8);
        if (belt) {
            wr16_flags(PalCycle_Timer, 5);
            A[0] = CyclingPal_WFZBelt;
        }
        step(PalCycle_Frame, 8, 0x20, 0);
        two_longs(Normal_palette + 0x4E);
    }
    if (!tick(PalCycle_Timer2)) {
        wr16_flags(PalCycle_Timer2, 3);
        A[0] = CyclingPal_WFZ1;
        step(PalCycle_Frame2, 2, 0x44, 0);
        word_to(Normal_palette + 0x5C);
    }
    if (tick(PalCycle_Timer3)) return;
    wr16_flags(PalCycle_Timer3, 5);
    A[0] = CyclingPal_WFZ2;
    step(PalCycle_Frame3, 2, 0x18, 0);
    word_to(Normal_palette + 0x5E);
}

/* ---- Super Sonic ---------------------------------------------------------------------------- */

/* Sonic's four blues; in CPZ and ARZ also the underwater palette's */
static void super_blues(bool underwater)
{
    A[1] = Normal_palette + 4;
    wr32_flags(A[1], m68k_rd32(at(0))); A[1] += 4;
    wr32_flags(A[1], m68k_rd32(at(0) + 4));
    if (!underwater) return;
    A[0] = CyclingPal_CPZUWTransformation;
    cmp_b(m68k_rd8(Current_Zone), 0x0D);
    if (!flag(M68K_SR_Z)) {
        cmp_b(m68k_rd8(Current_Zone), 0x0F);
        if (!flag(M68K_SR_Z)) return;
        A[0] = CyclingPal_ARZUWTransformation;
    }
    A[1] = Underwater_palette + 4;
    wr32_flags(A[1], m68k_rd32(at(0))); A[1] += 4;
    wr32_flags(A[1], m68k_rd32(at(0) + 4));
}

void abi_PalCycle_SuperSonic(void)
{
    move_b(D(0), m68k_rd8(Super_Sonic_palette));
    if (flag(M68K_SR_Z)) return;
    if (flag(M68K_SR_N)) {                                     /* .normal: the loop */
        if (tick_b(Palette_timer)) return;
        wr8_flags(Palette_timer, 7);
        A[0] = CyclingPal_SSTransformation;
        step(Palette_frame, 8, 0x78, 0x30);
        super_blues(true);
        return;
    }
    sub_b(D(0), 1);
    if (!flag(M68K_SR_Z)) {                                    /* .revert */
        if (tick_b(Palette_timer)) return;
        wr8_flags(Palette_timer, 3);
        A[0] = CyclingPal_SSTransformation;
        move_w(D(0), m68k_rd16(Palette_frame));
        sub_m16(Palette_frame, 8);
        if (flag(M68K_SR_C)) {
            wr8_flags(Palette_frame, 0);
            wr8_flags(Super_Sonic_palette, 0);
        }
        super_blues(true);
        return;
    }
    if (tick_b(Palette_timer)) return;                         /* fading in */
    wr8_flags(Palette_timer, 3);
    A[0] = CyclingPal_SSTransformation;
    move_w(D(0), m68k_rd16(Palette_frame));
    add_m16(Palette_frame, 8);
    cmp_w(m68k_rd16(Palette_frame), 0x30);
    if (!flag(M68K_SR_C)) {
        wr8_flags(Super_Sonic_palette, 0xFF);
        wr8_flags(MainCharacter_obj_control, 0);
    }
    super_blues(false);
}

void abi_PalCycle_Load(void)
{
    abi_PalCycle_SuperSonic();
    moveq(D(2), 0);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(Current_Zone));
    add_w(D(0), M68K.d[0]);
    move_w(D(0), m68k_rd16(PalCycle + sext_w(lo_w(M68K.d[0]))));
    switch (PalCycle + sext_w(lo_w(M68K.d[0]))) {
    case 0x001A18: pal_ehz(); break;
    case 0x001A46: pal_wz(); break;
    case 0x001A76: pal_mtz(); break;
    case 0x001B0C: pal_htz(); break;
    case 0x001B50: pal_hpz(); break;
    case 0x001B92: pal_ooz(); break;
    case 0x001BC0: pal_mcz(); break;
    case 0x001BEE: pal_cnz(); break;
    case 0x001D16: pal_cpz(); break;
    case 0x001D88: pal_arz(); break;
    case 0x001DB6: pal_wfz(); break;
    case 0x001A16: break;                                      /* PalCycle_Null */
    default: jump_routine(PalCycle + sext_w(lo_w(M68K.d[0]))); break;
    }
}
