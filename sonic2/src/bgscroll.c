/*
 * bgscroll.c - the zones' background scrolling (s2disasm: s2.asm SwScrl_*; REV01,
 * fixBugs = 0): the line scroll table (Horiz_Scroll_Buf, E000) and the background's
 * vertical scroll (Vscroll_Factor_BG).
 *
 * The SwScrl_* are registered as routines: DeformBgLayer's jump into SwScrl_Index reaches
 * them. The background layers' redraw flags (SetHoriz/VertiScrollFlagsBG*) are here too. Every address, immediate and table checked
 * against the ROM's bytes (nmd-disasm C51E-C682, C6C4-C82A, D5DE-D6A0, D89A-DA30).
 */
#include "sonic2.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A    M68K.a
#define W(a) (0xFFFF0000u | (a))

#define Horiz_Scroll_Buf           W(0xE000)
#define Camera_X_pos               W(0xEE00)
#define Camera_Y_pos               W(0xEE04)
#define Camera_BG_X_pos            W(0xEE08)
#define Camera_BG_Y_pos            W(0xEE0C)
#define Camera_X_pos_P2            W(0xEE20)
#define Camera_Y_pos_P2            W(0xEE24)
#define Camera_X_pos_diff          W(0xEEB0)
#define Camera_Y_pos_diff          W(0xEEB2)
#define Vscroll_Factor             W(0xF616)
#define Vscroll_Factor_BG          W(0xF618)
#define Vscroll_Factor_P2          W(0xF61E)
#define Vscroll_Factor_P2_BG       W(0xF620)
#define TempArray_LayerDef         W(0xA800)   /* the ripple's index */
#define Vint_runcount_low          W(0xFE0F)
#define Debug_placement_mode       W(0xFE08)
#define Tornado_Velocity_X         W(0xF736)
#define Tornado_Velocity_Y         W(0xF738)
#define SwScrl_RippleData          0x00C682u

/* clr.b (xxx).w: the 68000 reads the byte before it writes 0 */
static void clr_m8(uint32_t a) { (void)m68k_rd8(a); m68k_wr8(a, 0); ccr_logic(0, 8); }
static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static bool dbf(int n)
{
    uint16_t c = (uint16_t)(M68K.d[n] - 1);
    M68K.d[n] = set_w(M68K.d[n], c);
    return c != 0xFFFF;
}
static void wr16_flags(uint32_t a, uint32_t v) { m68k_wr16(a, (uint16_t)v); ccr_logic(v & 0xFFFF, 16); }
static void move_m16(uint32_t dst, uint32_t src) { wr16_flags(dst, m68k_rd16(src)); }
static void put_l(uint32_t v) { m68k_wr32(A[1], v); A[1] += 4; ccr_logic(v, 32); }     /* move.l x,(a1)+ */
static void put_w(uint32_t v) { m68k_wr16(A[1], (uint16_t)v); A[1] += 2; ccr_logic(v & 0xFFFF, 16); }
static void fill_l(uint16_t n) { move_w(D(1), n); do put_l(M68K.d[0]); while (dbf(1)); }
static void andi_l_m(uint32_t a, uint32_t m) { uint32_t v = m68k_rd32(a) & m; m68k_wr32(a, v); ccr_logic(v, 32); }
/* DIVS.W #imm,Dn as Musashi does it: on overflow only V is set, the register kept. */
static void divs_w(uint32_t *d, int16_t s)
{
    int32_t q = (int32_t)*d / s, r = (int32_t)*d % s;
    if (q != (int16_t)q) { ccr_set(M68K_SR_V, true); return; }
    *d = ((uint32_t)(uint16_t)r << 16) | (uint16_t)q;
    ccr_logic((uint16_t)q, 16);
}

/* The background layers' redraw flags: a layer's position (16.16 at pos) moves by delta; when
 * bit 4 of its pixel changes (a 16-pixel block), the layer's flag byte (fb) toggles bit 4 and
 * the redraw byte (rf) gets the bit back (moving up or left) or fwd. back < 0: d6 and d6 + 1
 * (addq.b #1,d6). rold, rfb: the registers that hold the old position and the flag byte. */
static void bg_redraw(uint32_t old, uint32_t fb, uint32_t rf, int rfb, int back, int fwd, bool word)
{
    move_b(D(rfb), m68k_rd8(fb));
    M68K.d[1] = set_b(M68K.d[1], lo_b(M68K.d[1]) ^ lo_b(M68K.d[rfb]));   /* eor.b */
    ccr_logic(lo_b(M68K.d[1]), 8);
    if (!flag(M68K_SR_Z)) return;
    uint8_t v = m68k_rd8(fb) ^ 0x10;                                       /* eori.b #$10 */
    m68k_wr8(fb, v);
    ccr_logic(v, 8);
    if (word) sub_w(D(0), old); else sub_l(D(0), old);
    if (flag(M68K_SR_N)) { bset_m8(rf, back < 0 ? M68K.d[6] & 7 : (unsigned)back); return; }
    if (fwd < 0) { add_b(D(6), 1); fwd = M68K.d[6] & 7; }
    bset_m8(rf, (unsigned)fwd);
}
/* entry2: SetVertiScrollFlagsBG2, which starts at the store (d0: the new position, d3: the old). */
static void bg_layer(uint32_t pos, uint32_t delta, uint32_t fb, uint32_t rf, int rold, int rfb, int back, int fwd,
                     bool entry2)
{
    if (!entry2) {
        M68K.d[rold] = m68k_rd32(pos); ccr_logic(M68K.d[rold], 32);       /* move.l pos,dN */
        M68K.d[0] = M68K.d[rold]; ccr_logic(M68K.d[0], 32);
        add_l(D(0), delta);
    }
    m68k_wr32(pos, M68K.d[0]); ccr_logic(M68K.d[0], 32);
    M68K.d[1] = M68K.d[0]; ccr_logic(M68K.d[1], 32);
    swap_l(D(1));
    and_w(D(1), 0x10);
    bg_redraw(M68K.d[rold], fb, rf, rfb, back, fwd, false);
}
#define Camera_BG2_X_pos  W(0xEE10)
#define Camera_BG3_X_pos  W(0xEE18)
#define Scroll_flags_BG   W(0xEE52)
void abi_SetHorizVertiScrollFlagsBG(void)               /* d4, d5: the BG's x and y deltas (16.16) */
{
    bg_layer(Camera_BG_X_pos, M68K.d[4], W(0xEE42), Scroll_flags_BG, 2, 3, 2, 3, false);
    bg_layer(Camera_BG_Y_pos, M68K.d[5], W(0xEE43), Scroll_flags_BG, 3, 2, 0, 1, false);
}
void abi_SetHorizScrollFlagsBG(void)  { bg_layer(Camera_BG_X_pos, M68K.d[4], W(0xEE42), Scroll_flags_BG, 2, 3, -1, -1, false); }
void abi_SetVertiScrollFlagsBG(void)  { bg_layer(Camera_BG_Y_pos, M68K.d[5], W(0xEE43), Scroll_flags_BG, 3, 2, -1, -1, false); }
void abi_SetVertiScrollFlagsBG2(void) { bg_layer(Camera_BG_Y_pos, M68K.d[5], W(0xEE43), Scroll_flags_BG, 3, 2, -1, -1, true); }
void abi_SetHorizScrollFlagsBG2(void) { bg_layer(Camera_BG2_X_pos, M68K.d[4], W(0xEE44), W(0xEE54), 2, 3, -1, -1, false); }
void abi_SetHorizScrollFlagsBG3(void) { bg_layer(Camera_BG3_X_pos, M68K.d[4], W(0xEE46), W(0xEE56), 2, 3, -1, -1, false); }
/* Aquatic Ruin: the BG follows a target (F672, + d4) at most 16 pixels a frame. */
void abi_SetHorizScrollFlagsBG_ARZ(void)
{
    M68K.d[0] = m68k_rd32(W(0xF672)); ccr_logic(M68K.d[0], 32);
    add_l(D(0), M68K.d[4]);
    m68k_wr32(W(0xF672), M68K.d[0]); ccr_logic(M68K.d[0], 32);
    A[1] = Camera_BG_X_pos;
    move_w(D(2), m68k_rd16(A[1]));
    move_w(D(0), m68k_rd16(W(0xF672)));
    sub_w(D(0), M68K.d[2]);
    if (flag(M68K_SR_C)) {
        ccr_cmp(lo_w(M68K.d[0]), 0xFFF0, 16);
        bool z = flag(M68K_SR_Z), n = flag(M68K_SR_N), vv = flag(M68K_SR_V);
        if (z || n != vv) move_w(D(0), 0xFFF0);                              /* not bgt */
    } else if (!flag(M68K_SR_Z)) {
        ccr_cmp(lo_w(M68K.d[0]), 0x10, 16);
        if (!flag(M68K_SR_C)) move_w(D(0), 0x10);
    } else return;
    add_w(D(0), m68k_rd16(A[1]));
    wr16_flags(A[1], M68K.d[0]);
    move_w(D(1), M68K.d[0]);
    and_w(D(1), 0x10);
    bg_redraw(M68K.d[2], W(0xEE42), Scroll_flags_BG, 3, -1, -1, true);
}

/* The common end: the background's vertical scroll, then every line: -camera x | -BG x. */
static void fill_plain(void)
{
    move_m16(Vscroll_Factor_BG, Camera_BG_Y_pos);
    A[1] = Horiz_Scroll_Buf;
    move_w(D(1), 0xDF);
    move_w(D(0), m68k_rd16(Camera_X_pos));
    neg_w(D(0));
    swap_l(D(0));
    move_w(D(0), m68k_rd16(Camera_BG_X_pos));
    neg_w(D(0));
    do put_l(M68K.d[0]); while (dbf(1));
}

/* SwScrl_Minimal (and SwScrl_WZ, SwScrl_MTZ: the same code): the background at 1/8 and 1/4 */
void abi_SwScrl_Minimal(void)
{
    move_w(D(4), m68k_rd16(Camera_X_pos_diff));
    ext_l(D(4));
    asl_l(D(4), 5);
    move_w(D(5), m68k_rd16(Camera_Y_pos_diff));
    ext_l(D(5));
    asl_l(D(5), 6);
    abi_SetHorizVertiScrollFlagsBG();
    fill_plain();
}

/* Sky Chase: the camera moves by the Tornado's speed (debug mode: the minimal scroll). */
void abi_SwScrl_SCZ(void)
{
    uint16_t dbg = m68k_rd16(Debug_placement_mode);
    ccr_logic(dbg, 16);
    if (dbg) { abi_SwScrl_Minimal(); return; }
    A[1] = Camera_X_pos; A[3] = W(0xEE50); A[4] = Camera_X_pos_diff;
    move_w(D(0), m68k_rd16(Tornado_Velocity_X));
    move_w(D(4), m68k_rd16(A[1]));
    add_w(D(0), m68k_rd16(A[1]));
    move_w(D(1), M68K.d[0]);
    sub_w(D(1), m68k_rd16(A[1]));
    asl_w_reg(D(1), 8);
    wr16_flags(A[1], M68K.d[0]);
    wr16_flags(A[4], M68K.d[1]);
    A[2] = W(0xEE40);
    abi_SetHorizScrollFlags();
    A[1] = Camera_Y_pos; A[4] = Camera_Y_pos_diff;
    move_w(D(0), m68k_rd16(Tornado_Velocity_Y));
    move_w(D(4), m68k_rd16(A[1]));
    add_w(D(0), m68k_rd16(A[1]));
    move_w(D(1), M68K.d[0]);
    sub_w(D(1), m68k_rd16(A[1]));
    asl_w_reg(D(1), 8);
    wr16_flags(A[1], M68K.d[0]);
    wr16_flags(A[4], M68K.d[1]);
    A[2] = W(0xEE41);
    abi_SetVertiScrollFlags();
    move_w(D(4), m68k_rd16(Camera_X_pos_diff));
    if (!flag(M68K_SR_Z)) move_w(D(4), 0x100);
    ext_l(D(4));
    asl_l(D(4), 7);
    moveq(D(5), 0);
    abi_SetHorizVertiScrollFlagsBG();
    fill_plain();
}

/* The ripple: n + 1 lines of d3 plus SwScrl_RippleData's bytes from its index (A800 & $1F). */
static void ripple(uint16_t n)
{
    move_w(D(1), m68k_rd16(TempArray_LayerDef));
    and_w(D(1), 0x1F);
    A[2] = SwScrl_RippleData + sext_w(lo_w(M68K.d[1]));
    move_w(D(1), n);
    do {
        move_b(D(0), m68k_rd8(A[2])); A[2] += 1;
        ext_w(D(0));
        add_w(D(0), M68K.d[3]);
        put_l(M68K.d[0]);
    } while (dbf(1));
}
static void ripple_tick(void)                           /* every 8 frames */
{
    move_b(D(1), m68k_rd8(Vint_runcount_low));
    and_w(D(1), 7);
    if (flag(M68K_SR_Z)) sub_m16(TempArray_LayerDef, 1);
}

/* The title screen: the camera moves right one pixel a frame; clouds and water. */
void abi_SwScrl_Title(void)
{
    move_m16(Vscroll_Factor_BG, Camera_BG_Y_pos);
    add_m16(Camera_X_pos, 1);
    move_w(D(2), m68k_rd16(Camera_X_pos));
    neg_w(D(2));
    asr_w(D(2), 2);
    A[1] = Horiz_Scroll_Buf;
    moveq(D(0), 0);
    fill_l(0x9F);
    move_w(D(0), M68K.d[2]);
    fill_l(0x1F);
    move_w(D(3), M68K.d[0]);
    ripple_tick();
    ripple(0x0F);
}

/* d0 = (d2/2 - d2/8) << 8 / $30 << 8: the ground's per-line step (16.16) */
static void ground_step(void)
{
    move_w(D(0), M68K.d[2]);
    asr_w(D(0), 1);
    move_w(D(1), M68K.d[2]);
    asr_w(D(1), 3);
    sub_w(D(0), M68K.d[1]);
    ext_l(D(0));
    asl_l(D(0), 8);
    divs_w(D(0), 0x30);
    ext_l(D(0));
    asl_l(D(0), 8);
    moveq(D(3), 0);
    move_w(D(3), M68K.d[2]);
    asr_w(D(3), 3);
}
static void step_d3(int times)                          /* swap d3 / add.l d0,d3 (x times) / swap d3 */
{
    swap_l(D(3));
    for (int k = 0; k < times; k++) add_l(D(3), M68K.d[0]);
    swap_l(D(3));
}

/* Emerald Hill, two players: each half from d0 (camera x), d1 + 1 lines of sky. */
static void ehz_2p_half(void)
{
    neg_w(D(0));
    move_w(D(2), M68K.d[0]);
    swap_l(D(0));
    move_w(D(0), 0);
    do put_l(M68K.d[0]); while (dbf(1));
    move_w(D(0), M68K.d[2]);
    asr_w(D(0), 6);
    fill_l(0x1C);
    move_w(D(3), M68K.d[0]);
    ripple(0x0A);
    move_w(D(0), 0);
    fill_l(4);
    move_w(D(0), M68K.d[2]);
    asr_w(D(0), 4);
    fill_l(7);
    move_w(D(0), M68K.d[2]);
    asr_w(D(0), 4);
    move_w(D(1), M68K.d[0]);
    asr_w(D(1), 1);
    add_w(D(0), M68K.d[1]);
    fill_l(7);
    ground_step();
    move_w(D(1), 0x27);
    do { put_w(M68K.d[2]); put_w(M68K.d[3]); step_d3(1); } while (dbf(1));
}

void abi_SwScrl_EHZ(void)
{
    uint16_t two = m68k_rd16(S2_Two_player_mode);
    ccr_logic(two, 16);
    if (two) {                                          /* SwScrl_EHZ_2P */
        ripple_tick();
        move_m16(Vscroll_Factor_BG, Camera_BG_Y_pos);
        andi_l_m(Vscroll_Factor, 0xFFFEFFFEu);
        A[1] = Horiz_Scroll_Buf;
        move_w(D(0), m68k_rd16(Camera_X_pos));
        move_w(D(1), 0x0A);
        ehz_2p_half();
        moveq(D(0), 0);
        wr16_flags(Vscroll_Factor_P2_BG, M68K.d[0]);
        sub_m16(Vscroll_Factor_P2_BG, 0xE0);
        move_m16(Vscroll_Factor_P2, Camera_Y_pos_P2);
        sub_m16(Vscroll_Factor_P2, 0xE0);
        andi_l_m(Vscroll_Factor_P2, 0xFFFEFFFEu);
        A[1] = W(0xE1B0);
        move_w(D(0), m68k_rd16(Camera_X_pos_P2));
        move_w(D(1), 0x0E);
        ehz_2p_half();
        return;
    }
    move_m16(Vscroll_Factor_BG, Camera_BG_Y_pos);
    A[1] = Horiz_Scroll_Buf;
    move_w(D(0), m68k_rd16(Camera_X_pos));
    neg_w(D(0));
    move_w(D(2), M68K.d[0]);
    swap_l(D(0));
    move_w(D(0), 0);
    fill_l(0x15);                                       /* the sky */
    move_w(D(0), M68K.d[2]);
    asr_w(D(0), 6);
    fill_l(0x39);                                       /* the clouds */
    move_w(D(3), M68K.d[0]);
    ripple_tick();
    ripple(0x14);                                       /* the water's top */
    move_w(D(0), 0);
    fill_l(0x0A);
    move_w(D(0), M68K.d[2]);
    asr_w(D(0), 4);
    fill_l(0x0F);                                       /* the far hills */
    move_w(D(0), M68K.d[2]);
    asr_w(D(0), 4);
    move_w(D(1), M68K.d[0]);
    asr_w(D(1), 1);
    add_w(D(0), M68K.d[1]);
    fill_l(0x0F);
    M68K.d[4] = M68K.d[0]; ccr_logic(M68K.d[4], 32);    /* move.l d0,d4 */
    swap_l(D(4));
    ground_step();
    move_w(D(1), 0x0E);                                 /* the ground: steeper and steeper */
    do { put_w(M68K.d[4]); put_w(M68K.d[3]); step_d3(1); } while (dbf(1));
    move_w(D(1), 8);
    do { put_w(M68K.d[4]); put_w(M68K.d[3]); put_w(M68K.d[4]); put_w(M68K.d[3]); step_d3(2); } while (dbf(1));
    move_w(D(1), 0x0E);
    do {
        for (int k = 0; k < 3; k++) { put_w(M68K.d[4]); put_w(M68K.d[3]); }
        step_d3(3);
    } while (dbf(1));
    if (s2_fix_bugs)                                    /* MOD(fixbugs): 222 lines so far; the last two kept what */
        for (int k = 0; k < 2; k++) { put_w(M68K.d[4]); put_w(M68K.d[3]); }     /* was there (fixed in Knuckles in Sonic 2) */
}

/* addi.l #imm,(a2)+ */
static void addi_l_post(uint32_t imm)
{
    uint32_t v = m68k_rd32(A[2]);
    ccr_add(v, imm, 32);
    m68k_wr32(A[2], v + imm);
    A[2] += 4;
}

/* Wing Fortress: the clouds in bands (two band tables: the ship's approach before x $2700). */
#define SwScrl_WFZ_Transition_Array 0x00C8CAu
#define SwScrl_WFZ_Normal_Array     0x00C916u
#define Camera_BG_X_offset          W(0xEEB4)
#define Camera_BG_Y_offset          W(0xEEB6)
void abi_SwScrl_WFZ(void)
{
    move_w(D(4), m68k_rd16(Camera_BG_X_offset));
    ext_l(D(4));
    asl_l(D(4), 8);
    moveq(D(6), 2);
    abi_SetHorizScrollFlagsBG();
    move_w(D(5), m68k_rd16(Camera_BG_Y_offset));
    ext_l(D(5));
    lsl_l(D(5), 8);
    moveq(D(6), 6);
    abi_SetVertiScrollFlagsBG();
    move_m16(Vscroll_Factor_BG, Camera_BG_Y_pos);
    M68K.d[0] = m68k_rd32(Camera_BG_X_pos); ccr_logic(M68K.d[0], 32);
    M68K.d[1] = M68K.d[0]; ccr_logic(M68K.d[1], 32);
    A[2] = TempArray_LayerDef;
    m68k_wr32(A[2], M68K.d[0]); A[2] += 4; ccr_logic(M68K.d[0], 32);
    m68k_wr32(A[2], M68K.d[1]); A[2] += 4; ccr_logic(M68K.d[1], 32);
    addi_l_post(0x8000);
    addi_l_post(0x4000);
    addi_l_post(0x2000);
    A[3] = SwScrl_WFZ_Transition_Array;
    ccr_cmp(m68k_rd16(Camera_X_pos), 0x2700, 16);
    if (flag(M68K_SR_C)) A[3] = SwScrl_WFZ_Normal_Array;
    A[2] = TempArray_LayerDef;
    A[1] = Horiz_Scroll_Buf;
    move_w(D(1), m68k_rd16(Camera_BG_Y_pos));
    and_w(D(1), 0x7FF);
    moveq(D(0), 0);
    moveq(D(3), 0);
    do {                                                /* the band at the BG's top line */
        move_b(D(0), m68k_rd8(A[3])); A[3] += 2;
        sub_w(D(1), M68K.d[0]);
    } while (!flag(M68K_SR_C));
    neg_w(D(1));
    move_w(D(2), 0xDF);
    move_w(D(0), m68k_rd16(Camera_X_pos));
    neg_w(D(0));
    swap_l(D(0));
    move_b(D(3), m68k_rd8(A[3] - 1));
    move_w(D(0), m68k_rd16(A[2] + sext_w(lo_w(M68K.d[3]))));
    neg_w(D(0));
    do {
        put_l(M68K.d[0]);
        sub_w(D(1), 1);
        if (flag(M68K_SR_Z)) {
            move_b(D(1), m68k_rd8(A[3])); A[3] += 1;
            move_b(D(3), m68k_rd8(A[3])); A[3] += 1;
            move_w(D(0), m68k_rd16(A[2] + sext_w(lo_w(M68K.d[3]))));
            neg_w(D(0));
        }
    } while (dbf(2));
}

static void fill_d4(uint16_t n) { move_w(D(1), n); do put_l(M68K.d[4]); while (dbf(1)); }
static void band_d4(uint16_t n, int adds)               /* move.w d3,d4; n + 1 lines; d3 steps */
{
    move_w(D(4), M68K.d[3]);
    fill_d4(n);
    step_d3(adds);
}

/* The screen shake's offsets (Hill Top's earthquake, Mystic Cave's): while shaking
 * (Screen_Shaking_Flag), each frame a pair of offsets from SwScrl_RippleData by the frame
 * counter: y added to the scroll factors (and EEF4), x returned in d2 (and added to EEF0). */
#define Screen_Shaking_Flag         W(0xEEBD)
#define Timer_frames                W(0xFE04)
static void shake_offsets_timed(bool timed)             /* timed: Death Egg's (a timer at F660) */
{
    moveq(D(2), 0);
    uint8_t sh = m68k_rd8(Screen_Shaking_Flag);
    ccr_logic(sh, 8);
    if (!sh) return;
    if (timed) {
        sub_m16(W(0xF660), 1);
        if (flag(M68K_SR_N)) clr_m8(Screen_Shaking_Flag);
    }
    move_w(D(0), m68k_rd16(Timer_frames));
    and_w(D(0), 0x3F);
    A[1] = SwScrl_RippleData + sext_w(lo_w(M68K.d[0]));
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[1])); A[1] += 1;
    add_m16(Vscroll_Factor, (uint16_t)M68K.d[0]);
    add_m16(Vscroll_Factor_BG, (uint16_t)M68K.d[0]);
    add_m16(W(0xEEF4), (uint16_t)M68K.d[0]);
    move_b(D(2), m68k_rd8(A[1])); A[1] += 1;
    add_m16(W(0xEEF0), (uint16_t)M68K.d[2]);
}
static void shake_offsets(void) { shake_offsets_timed(false); }

/* Hill Top: the far hills in bands (A800's eight words for the BG's cliffs, by a running
 * counter at A822), the earthquake's own scroll, and two players. */
void abi_SwScrl_HTZ(void)
{
    uint16_t two = m68k_rd16(S2_Two_player_mode);
    ccr_logic(two, 16);
    if (two) {                                          /* SwScrl_HTZ_2P */
        move_w(D(4), m68k_rd16(Camera_X_pos_diff));
        ext_l(D(4));
        asl_l(D(4), 6);
        move_w(D(5), m68k_rd16(Camera_Y_pos_diff));
        ext_l(D(5));
        asl_l(D(5), 2);
        moveq(D(5), 0);
        abi_SetHorizVertiScrollFlagsBG();
        m68k_wr8(Scroll_flags_BG, 0); ccr_logic(0, 8);
        move_m16(Vscroll_Factor_BG, Camera_BG_Y_pos);
        andi_l_m(Vscroll_Factor, 0xFFFEFFFEu);
        A[1] = Horiz_Scroll_Buf;
        move_w(D(1), 0x6F);
        move_w(D(0), m68k_rd16(Camera_X_pos));
        neg_w(D(0));
        swap_l(D(0));
        move_w(D(0), m68k_rd16(Camera_BG_X_pos));
        neg_w(D(0));
        do put_l(M68K.d[0]); while (dbf(1));
        move_w(D(4), m68k_rd16(W(0xEEB8)));             /* Camera_X_pos_diff_P2 */
        ext_l(D(4));
        asl_l(D(4), 6);
        uint32_t v = m68k_rd32(W(0xEE28));              /* add.l d4,Camera_BG_X_pos_P2 */
        ccr_add(v, M68K.d[4], 32);
        m68k_wr32(W(0xEE28), v + M68K.d[4]);
        moveq(D(0), 0);
        wr16_flags(Vscroll_Factor_P2_BG, M68K.d[0]);
        sub_m16(Vscroll_Factor_P2_BG, 0xE0);
        move_m16(Vscroll_Factor_P2, Camera_Y_pos_P2);
        sub_m16(Vscroll_Factor_P2, 0xE0);
        andi_l_m(Vscroll_Factor_P2, 0xFFFEFFFEu);
        A[1] = W(0xE1B0);
        move_w(D(1), 0x73);
        move_w(D(0), m68k_rd16(Camera_X_pos_P2));
        neg_w(D(0));
        swap_l(D(0));
        move_w(D(0), m68k_rd16(W(0xEE28)));
        neg_w(D(0));
        do put_l(M68K.d[0]); while (dbf(1));
        return;
    }
    uint8_t quake = m68k_rd8(W(0xEEBC));                /* Screen_Shaking_Flag_HTZ: the earthquake */
    ccr_logic(quake, 8);
    if (quake) {                                        /* HTZ_Screen_Shake */
        move_w(D(4), m68k_rd16(Camera_BG_X_offset));
        ext_l(D(4));
        lsl_l(D(4), 8);
        moveq(D(6), 2);
        abi_SetHorizScrollFlagsBG();
        move_w(D(5), m68k_rd16(Camera_BG_Y_offset));
        ext_l(D(5));
        lsl_l(D(5), 8);
        moveq(D(6), 0);
        abi_SetVertiScrollFlagsBG();
        move_m16(Vscroll_Factor_BG, Camera_BG_Y_pos);
        move_m16(Vscroll_Factor, Camera_Y_pos);
        move_m16(Vscroll_Factor_BG, Camera_BG_Y_pos);
        shake_offsets();
        A[1] = Horiz_Scroll_Buf;
        move_w(D(1), 0xDF);
        move_w(D(0), m68k_rd16(Camera_X_pos));
        add_w(D(0), M68K.d[2]);
        neg_w(D(0));
        swap_l(D(0));
        move_w(D(0), m68k_rd16(Camera_BG_X_pos));
        add_w(D(0), M68K.d[2]);
        neg_w(D(0));
        do put_l(M68K.d[0]); while (dbf(1));
        return;
    }
    move_m16(Vscroll_Factor_BG, Camera_BG_Y_pos);
    A[1] = Horiz_Scroll_Buf;
    move_w(D(0), m68k_rd16(Camera_X_pos));
    neg_w(D(0));
    move_w(D(2), M68K.d[0]);
    swap_l(D(0));
    move_w(D(0), M68K.d[2]);
    asr_w(D(0), 3);
    fill_l(0x7F);                                       /* the clouds */
    M68K.d[4] = M68K.d[0]; ccr_logic(M68K.d[4], 32);
    move_w(D(0), m68k_rd16(W(0xA822)));
    add_m16(W(0xA822), 4);
    sub_w(D(2), M68K.d[0]);
    move_w(D(0), M68K.d[2]);
    move_w(D(1), M68K.d[0]);
    asr_w(D(0), 1);
    asr_w(D(1), 4);
    sub_w(D(0), M68K.d[1]);
    ext_l(D(0));
    asl_l(D(0), 8);
    divs_w(D(0), 0x70);
    ext_l(D(0));
    asl_l(D(0), 8);
    A[2] = TempArray_LayerDef;                          /* the cliffs' columns: eight words */
    moveq(D(3), 0);
    move_w(D(3), M68K.d[1]);
    swap_l(D(3));
    add_l(D(3), M68K.d[0]);
    swap_l(D(3));
    wr16_flags(A[2], M68K.d[3]); A[2] += 2;
    step_d3(1);
    wr16_flags(A[2], M68K.d[3]); A[2] += 2;
    step_d3(1);
    wr16_flags(A[2], M68K.d[3]); A[2] += 2;
    wr16_flags(A[2], M68K.d[3]); A[2] += 2;
    step_d3(2);
    moveq(D(1), 3);
    do {
        for (int k = 0; k < 3; k++) { wr16_flags(A[2], M68K.d[3]); A[2] += 2; }
        step_d3(3);
    } while (dbf(1));
    add_l(D(0), M68K.d[0]);
    add_l(D(0), M68K.d[0]);
    move_w(D(4), M68K.d[3]);                            /* the hills: wider bands, faster */
    put_l(M68K.d[4]); put_l(M68K.d[4]); put_l(M68K.d[4]);
    step_d3(1);
    move_w(D(4), M68K.d[3]);
    for (int k = 0; k < 5; k++) put_l(M68K.d[4]);
    step_d3(1);
    band_d4(6, 2);
    band_d4(7, 2);
    band_d4(9, 3);
    band_d4(0x0E, 3);
    move_w(D(2), 2);
    do band_d4(0x0F, 4); while (dbf(2));
}

/* move.w d3,(a1)+ / move.w d3,-(a2) / move.w x,(a2)+ */
static void w_a1(uint32_t v) { wr16_flags(A[1], v); A[1] += 2; }
static void w_a2(uint32_t v) { wr16_flags(A[2], v); A[2] += 2; }
static void w_pre_a2(uint32_t v) { A[2] -= 2; wr16_flags(A[2], v); }

/* SwScrl_HPZ_Continued: every 16 lines of the BG one word of A800 (a2: from the BG's y),
 * the first block cut at the BG's y within its 16 lines (d2). */
static void hpz_continued(void)
{
    A[1] = Horiz_Scroll_Buf;
    move_w(D(1), 0x0E);
    move_w(D(0), m68k_rd16(Camera_X_pos));
    neg_w(D(0));
    swap_l(D(0));
    and_w(D(2), 0x0F);
    add_w(D(2), M68K.d[2]);
    move_w(D(0), m68k_rd16(A[2])); A[2] += 2;
    int n = 16 - (int)(lo_w(M68K.d[2]) >> 1);           /* jmp (4,pc,d2.w): into the 16 move.l */
    do {
        for (int k = 0; k < n; k++) put_l(M68K.d[0]);
        if (!dbf(1)) break;
        move_w(D(0), m68k_rd16(A[2])); A[2] += 2;
        n = 16;
    } while (true);
}

/* Hidden Palace: the BG in columns at A800 (its middle slower, mirrored to A860). */
void abi_SwScrl_HPZ(void)
{
    move_w(D(4), m68k_rd16(Camera_X_pos_diff));
    ext_l(D(4));
    asl_l(D(4), 6);
    moveq(D(6), 2);
    abi_SetHorizScrollFlagsBG();
    move_w(D(5), m68k_rd16(Camera_Y_pos_diff));
    ext_l(D(5));
    asl_l(D(5), 7);
    moveq(D(6), 6);
    abi_SetVertiScrollFlagsBG();
    move_m16(Vscroll_Factor_BG, Camera_BG_Y_pos);
    A[1] = TempArray_LayerDef;
    move_w(D(2), m68k_rd16(Camera_X_pos));
    neg_w(D(2));
    move_w(D(0), M68K.d[2]);
    asr_w(D(0), 1);
    move_w(D(1), 7);
    do w_a1(M68K.d[0]); while (dbf(1));
    move_w(D(0), M68K.d[2]);
    asr_w(D(0), 3);
    sub_w(D(0), M68K.d[2]);
    ext_l(D(0));
    asl_l(D(0), 3);
    divs_w(D(0), 8);
    ext_l(D(0));
    asl_l(D(0), 4);
    asl_l(D(0), 8);
    moveq(D(3), 0);
    move_w(D(3), M68K.d[2]);
    asr_w(D(3), 1);
    A[2] = W(0xA860);
    static const int rep[4] = { 3, 2, 1, 1 };
    for (int j = 0; j < 4; j++) {
        step_d3(1);
        for (int k = 0; k < rep[j]; k++) w_a1(M68K.d[3]);
        for (int k = 0; k < rep[j]; k++) w_pre_a2(M68K.d[3]);
    }
    move_w(D(0), m68k_rd16(Camera_BG_X_pos));
    neg_w(D(0));
    move_w(D(1), 0x19);
    do w_a1(M68K.d[0]); while (dbf(1));
    A[1] += 0x0E;                                       /* adda.w #$E,a1 */
    move_w(D(0), M68K.d[2]);
    asr_w(D(0), 1);
    move_w(D(1), 0x17);
    do w_a1(M68K.d[0]); while (dbf(1));
    A[2] = TempArray_LayerDef;
    move_w(D(0), m68k_rd16(Camera_BG_Y_pos));
    move_w(D(2), M68K.d[0]);
    and_w(D(0), 0x3F0);
    lsr_w(D(0), 3);
    A[2] += sext_w(lo_w(M68K.d[0]));
    hpz_continued();
}

/* Oil Ocean: from the bottom up (a1 from E380): bands of the BG at 1/8, 1/16, 1/4..., the
 * oil's ripple; stops when the 224 lines are written (d6). */
/* move.l x,-(a1): the 68000 writes the low word first */
static void put_pre_l(uint32_t v)
{
    A[1] -= 4;
    m68k_wr16(A[1] + 2, (uint16_t)v);
    m68k_wr16(A[1], (uint16_t)(v >> 16));
    ccr_logic(v, 32);
}
static bool ooz_fill(void)                             /* move.l d0,-(a1) d1 + 1 times; true: done */
{
    do {
        put_pre_l(M68K.d[0]);
        sub_w(D(6), 1);
        if (flag(M68K_SR_N)) return true;
    } while (dbf(1));
    return false;
}
static bool ooz_band(int shift)                         /* d0 = d7 >> shift, 8 lines */
{
    move_w(D(0), M68K.d[7]);
    asr_w(D(0), shift);
    moveq(D(1), 7);
    return ooz_fill();
}
void abi_SwScrl_OOZ(void)
{
    move_w(D(0), m68k_rd16(Camera_X_pos_diff));
    ext_l(D(0));
    asl_l(D(0), 5);
    uint32_t v = m68k_rd32(Camera_BG_X_pos);
    ccr_add(v, M68K.d[0], 32);
    m68k_wr32(Camera_BG_X_pos, v + M68K.d[0]);
    move_w(D(0), m68k_rd16(Camera_Y_pos_diff));
    ext_l(D(0));
    asl_l(D(0), 5);
    M68K.d[3] = m68k_rd32(Camera_BG_Y_pos); ccr_logic(M68K.d[3], 32);
    add_l(D(0), M68K.d[3]);
    moveq(D(6), 4);
    abi_SetVertiScrollFlagsBG2();
    move_m16(Vscroll_Factor_BG, Camera_BG_Y_pos);
    A[1] = W(0xE380);
    move_w(D(0), m68k_rd16(Camera_X_pos));
    neg_w(D(0));
    swap_l(D(0));
    move_w(D(7), m68k_rd16(Camera_BG_X_pos));
    neg_w(D(7));
    move_w(D(1), m68k_rd16(Camera_BG_Y_pos));
    sub_w(D(1), 0x50);
    if (flag(M68K_SR_C)) moveq(D(1), 0);
    sub_w(D(1), 0xB0);
    if (!flag(M68K_SR_C)) moveq(D(1), 0);
    move_w(D(6), 0xDF);
    add_w(D(1), M68K.d[6]);
    move_w(D(0), M68K.d[7]);
    if (ooz_fill()) return;              /* the sea below the oil */
    if (ooz_band(3) || ooz_band(4) || ooz_band(2)) return;
    move_w(D(0), M68K.d[7]);
    asr_w(D(0), 4);
    moveq(D(1), 6);
    if (ooz_fill()) return;
    move_b(D(1), m68k_rd8(Vint_runcount_low));          /* the oil's ripple */
    and_w(D(1), 7);
    if (flag(M68K_SR_Z)) sub_m16(TempArray_LayerDef, 1);
    move_w(D(1), m68k_rd16(TempArray_LayerDef));
    and_w(D(1), 0x1F);
    A[2] = SwScrl_RippleData + sext_w(lo_w(M68K.d[1]));
    moveq(D(1), 0x20);
    do {
        move_b(D(0), m68k_rd8(A[2])); A[2] += 1;
        ext_w(D(0));
        put_pre_l(M68K.d[0]);
        sub_w(D(6), 1);
        if (flag(M68K_SR_N)) return;
    } while (dbf(1));
    if (ooz_band(3) || ooz_band(4) || ooz_band(2) || ooz_band(4) || ooz_band(3)) return;
    move_w(D(0), M68K.d[7]);
    moveq(D(1), 0x47);
    ooz_fill();
}

/* DIVU.W #imm,Dn as Musashi does it: on overflow only V is set, the register kept. */
static void divu_w(uint32_t *d, uint16_t s)
{
    uint32_t q = *d / s, r = *d % s;
    if (q > 0xFFFF) { ccr_set(M68K_SR_V, true); return; }
    *d = (r << 16) | q;
    ccr_logic(q, 16);
}

/* Mystic Cave: the BG's y from the camera's (1/3, or 1/6 in act 2: Current_Act), the
 * screen shake, then columns of the BG at speeds from the camera x / 10 (A800, A81E), shown
 * in bands from a table of heights. */
#define Current_Act W(0xFE11)
static void mcz_bg_y(uint16_t cam_y, bool d3)          /* d0 = cam_y / 3 - $140 or / 6 - $10 */
{
    move_w(D(0), cam_y);
    if (d3) { M68K.d[3] = m68k_rd32(Camera_BG_Y_pos); ccr_logic(M68K.d[3], 32); }   /* one player */
    uint8_t act = m68k_rd8(Current_Act);
    ccr_logic(act, 8);
    if (!act) { divu_w(D(0), 3); sub_w(D(0), 0x140); }
    else { divu_w(D(0), 6); sub_w(D(0), 0x10); }
}
static void d1_step(void) { swap_l(D(1)); add_l(D(1), M68K.d[0]); swap_l(D(1)); }
static void mcz_columns(uint16_t cam_x)
{
    static const int8_t offs[9][4] = {
        { 0x0E, -1 }, { 0x0C, -1 }, { 0x0A, -1 }, { 0x08, -1 }, { 0x06, 0x10, 0x1C, -1 }, { -1 },
        { 0x04, 0x12, 0x1A, -1 }, { 0x02, 0x14, 0x18, -1 }, { 0x00, 0x16, -1 },
    };
    A[2] = TempArray_LayerDef;
    A[3] = A[2] + 0x1E;
    move_w(D(0), cam_x);
    ext_l(D(0));
    asl_l(D(0), 4);
    divs_w(D(0), 0x0A);
    ext_l(D(0));
    asl_l(D(0), 4);
    asl_l(D(0), 8);
    M68K.d[1] = M68K.d[0]; ccr_logic(M68K.d[1], 32);
    swap_l(D(1));
    for (int j = 0; j < 9; j++) {
        if (j) d1_step();
        wr16_flags(A[3], M68K.d[1]); A[3] += 2;
        for (int k = 0; k < 4 && offs[j][k] >= 0; k++) wr16_flags(A[2] + (uint32_t)offs[j][k], M68K.d[1]);
    }
}
/* The bands: from the table at a3 (first: the first height, or < 0 to read it), d1 the BG's
 * line; lines + 1 lines to buf, the FG at -(cam_x). */
static void mcz_bands(uint32_t table, uint32_t buf, int first, uint16_t lines, uint32_t cam_x)
{
    A[3] = table;
    A[2] = TempArray_LayerDef;
    A[1] = buf;
    if (first < 0) moveq(D(0), 0); else moveq(D(0), (int8_t)first);
    for (bool read = first < 0;; read = true) {
        if (read) { move_b(D(0), m68k_rd8(A[3])); A[3] += 1; }
        A[2] += 2;
        sub_w(D(1), M68K.d[0]);
        if (flag(M68K_SR_C)) break;
    }
    neg_w(D(1));
    A[2] -= 2;
    move_w(D(2), lines);
    move_w(D(0), m68k_rd16(cam_x));
    neg_w(D(0));
    swap_l(D(0));
    move_w(D(0), m68k_rd16(A[2])); A[2] += 2;
    neg_w(D(0));
    do {
        put_l(M68K.d[0]);
        sub_w(D(1), 1);
        if (flag(M68K_SR_Z)) {
            move_b(D(1), m68k_rd8(A[3])); A[3] += 1;
            move_w(D(0), m68k_rd16(A[2])); A[2] += 2;
            neg_w(D(0));
        }
    } while (dbf(2));
}
void abi_SwScrl_MCZ(void)
{
    uint16_t two = m68k_rd16(S2_Two_player_mode);
    ccr_logic(two, 16);
    if (two) {                                          /* SwScrl_MCZ_2P */
        moveq(D(0), 0);
        mcz_bg_y(m68k_rd16(Camera_Y_pos), false);
        wr16_flags(Camera_BG_Y_pos, M68K.d[0]);
        wr16_flags(Vscroll_Factor_BG, M68K.d[0]);
        andi_l_m(Vscroll_Factor, 0xFFFEFFFEu);
        mcz_columns(m68k_rd16(Camera_X_pos));
        move_w(D(1), m68k_rd16(Camera_BG_Y_pos));
        lsr_w(D(1), 1);
        mcz_bands(0x00CF90u, Horiz_Scroll_Buf, -1, 0x6F, Camera_X_pos);
        moveq(D(0), 0);                                 /* player 2 */
        mcz_bg_y(m68k_rd16(Camera_Y_pos_P2), false);
        wr16_flags(W(0xEE2C), M68K.d[0]);
        wr16_flags(Vscroll_Factor_P2_BG, M68K.d[0]);
        sub_m16(Vscroll_Factor_P2_BG, 0xE0);
        move_m16(Vscroll_Factor_P2, Camera_Y_pos_P2);
        sub_m16(Vscroll_Factor_P2, 0xE0);
        andi_l_m(Vscroll_Factor_P2, 0xFFFEFFFEu);
        mcz_columns(m68k_rd16(Camera_X_pos_P2));
        move_w(D(1), m68k_rd16(W(0xEE2C)));
        lsr_w(D(1), 1);
        mcz_bands(0x00CF91u, W(0xE1B0), 0x17, 0x73, Camera_X_pos_P2);
        return;
    }
    mcz_bg_y(m68k_rd16(Camera_Y_pos), true);
    swap_l(D(0));
    moveq(D(6), 6);
    abi_SetVertiScrollFlagsBG2();
    move_m16(Vscroll_Factor_BG, Camera_BG_Y_pos);
    shake_offsets();
    mcz_columns(m68k_rd16(Camera_X_pos));
    move_w(D(1), m68k_rd16(Camera_BG_Y_pos));
    mcz_bands(0x00CE6Cu, Horiz_Scroll_Buf, -1, 0xDF, Camera_X_pos);
}

/* Casino Night: the BG's y at 1/64 of the camera's; columns at A800 (seven from the camera x
 * stepping by 7/8 x / 8, then x / 8 and x / 16); bands from a table of heights, a 0 height
 * a rippling band (16 lines, 8 with two players). */
static void cnz_columns(void)                           /* d2: the camera x */
{
    A[1] = TempArray_LayerDef;
    move_w(D(0), M68K.d[2]);
    asr_w(D(0), 3);
    sub_w(D(0), M68K.d[2]);
    ext_l(D(0));
    asl_l(D(0), 5);
    asl_l(D(0), 8);
    moveq(D(3), 0);
    move_w(D(3), M68K.d[2]);
    move_w(D(1), 6);
    do { w_a1(M68K.d[3]); step_d3(1); } while (dbf(1));
    move_w(D(0), M68K.d[2]);
    asr_w(D(0), 3);
    wr16_flags(A[1] + 4, M68K.d[0]);
    asr_w(D(0), 1);
    w_a1(M68K.d[0]);
    w_a1(M68K.d[0]);
}
/* From the first line (d0: -camera x << 16 | -column): put lines, a new column every height
 * (a3), a 0 height: ripple_n + 1 rippling lines (d2 lowered by them, unchecked). */
static void cnz_lines(uint16_t ripple_n)
{
    for (;;) {
        put_l(M68K.d[0]);
        sub_w(D(1), 1);
        if (flag(M68K_SR_Z)) {
            for (;;) {
                move_w(D(0), m68k_rd16(A[2])); A[2] += 2;
                neg_w(D(0));
                move_b(D(1), m68k_rd8(A[3])); A[3] += 1;
                if (!flag(M68K_SR_Z)) break;
                move_w(D(1), ripple_n);
                move_w(D(3), M68K.d[0]);
                move_b(D(0), m68k_rd8(Vint_runcount_low));
                lsr_w(D(0), 3);
                neg_w(D(0));
                and_w(D(0), 0x1F);
                A[4] = SwScrl_RippleData + sext_w(lo_w(M68K.d[0]));
                do {
                    move_b(D(0), m68k_rd8(A[4])); A[4] += 1;
                    ext_w(D(0));
                    add_w(D(0), M68K.d[3]);
                    put_l(M68K.d[0]);
                } while (dbf(1));
                sub_w(D(2), (uint16_t)(ripple_n + 1));
            }
        }
        if (!dbf(2)) return;
    }
}
static void cnz_2p_half(uint32_t table)                 /* d0: camera x, d1: BG y, d2: lines */
{
    A[3] = table;
    lsr_w(D(1), 1);
    A[2] = TempArray_LayerDef;
    moveq(D(3), 0);
    do {
        move_b(D(3), m68k_rd8(A[3])); A[3] += 1;
        A[2] += 2;
        sub_w(D(1), M68K.d[3]);
    } while (!flag(M68K_SR_C));
    neg_w(D(1));
    A[2] -= 2;
    neg_w(D(0));
    swap_l(D(0));
    move_w(D(0), m68k_rd16(A[2])); A[2] += 2;
    neg_w(D(0));
    cnz_lines(7);
}
void abi_SwScrl_CNZ(void)
{
    uint16_t two = m68k_rd16(S2_Two_player_mode);
    ccr_logic(two, 16);
    move_w(D(0), m68k_rd16(Camera_Y_pos));
    lsr_w(D(0), 6);
    wr16_flags(Camera_BG_Y_pos, M68K.d[0]);
    move_m16(Vscroll_Factor_BG, Camera_BG_Y_pos);
    if (two) {                                          /* SwScrl_CNZ_2P */
        andi_l_m(Vscroll_Factor, 0xFFFEFFFEu);
        move_w(D(2), m68k_rd16(Camera_X_pos));
        cnz_columns();
        A[1] = Horiz_Scroll_Buf;
        move_w(D(1), m68k_rd16(Camera_BG_Y_pos));
        moveq(D(0), 0);
        move_w(D(0), m68k_rd16(Camera_X_pos));
        move_w(D(2), 0x6F);
        cnz_2p_half(0x00D272u);
        move_w(D(0), m68k_rd16(Camera_Y_pos_P2));
        lsr_w(D(0), 6);
        wr16_flags(W(0xEE2C), M68K.d[0]);
        wr16_flags(Vscroll_Factor_P2_BG, M68K.d[0]);
        sub_m16(Vscroll_Factor_P2_BG, 0xE0);
        move_m16(Vscroll_Factor_P2, Camera_Y_pos_P2);
        sub_m16(Vscroll_Factor_P2, 0xE0);
        andi_l_m(Vscroll_Factor_P2, 0xFFFEFFFEu);
        move_w(D(2), m68k_rd16(Camera_X_pos_P2));
        cnz_columns();
        A[1] = W(0xE1B0);
        move_w(D(1), m68k_rd16(W(0xEE2C)));
        moveq(D(0), 0);
        move_w(D(0), m68k_rd16(Camera_X_pos_P2));
        move_w(D(2), 0x73);
        cnz_2p_half(0x00D271u);
        return;
    }
    move_w(D(2), m68k_rd16(Camera_X_pos));
    cnz_columns();
    A[3] = 0x00D156u;
    A[2] = TempArray_LayerDef;
    A[1] = Horiz_Scroll_Buf;
    move_w(D(1), m68k_rd16(Camera_BG_Y_pos));
    moveq(D(0), 0);
    do {
        move_b(D(0), m68k_rd8(A[3])); A[3] += 1;
        A[2] += 2;
        sub_w(D(1), M68K.d[0]);
    } while (!flag(M68K_SR_C));
    neg_w(D(1));
    A[2] -= 2;
    move_w(D(2), 0xDF);
    move_w(D(0), m68k_rd16(Camera_X_pos));
    neg_w(D(0));
    swap_l(D(0));
    move_w(D(0), m68k_rd16(A[2])); A[2] += 2;
    neg_w(D(0));
    cnz_lines(0x0F);
}

/* Chemical Plant: the BG (two layers, their redraw flags merged into the third's), in rows of
 * 16 lines by the BG's y: row $12 the chemical's ripple, rows below it the far layer (EE10). */
void abi_SwScrl_CPZ(void)
{
    move_w(D(4), m68k_rd16(Camera_X_pos_diff));
    ext_l(D(4));
    asl_l(D(4), 5);
    move_w(D(5), m68k_rd16(Camera_Y_pos_diff));
    ext_l(D(5));
    asl_l(D(5), 6);
    abi_SetHorizVertiScrollFlagsBG();
    move_w(D(4), m68k_rd16(Camera_X_pos_diff));
    ext_l(D(4));
    asl_l(D(4), 7);
    moveq(D(6), 4);
    abi_SetHorizScrollFlagsBG2();
    move_w(D(0), m68k_rd16(Camera_BG_Y_pos));
    wr16_flags(W(0xEE14), M68K.d[0]);                   /* Camera_BG2_Y_pos */
    wr16_flags(Vscroll_Factor_BG, M68K.d[0]);
    move_b(D(0), m68k_rd8(Scroll_flags_BG));
    move_b(D(0), lo_b(M68K.d[0]) | m68k_rd8(W(0xEE54)));   /* or.b */
    m68k_wr8(W(0xEE56), lo_b(M68K.d[0])); ccr_logic(lo_b(M68K.d[0]), 8);
    clr_m8(Scroll_flags_BG);
    clr_m8(W(0xEE54));
    move_b(D(1), m68k_rd8(Vint_runcount_low));
    and_w(D(1), 7);
    if (flag(M68K_SR_Z)) sub_m16(TempArray_LayerDef, 1);
    A[0] = 0x00DDD1u;
    move_w(D(0), m68k_rd16(Camera_BG_Y_pos));
    move_w(D(2), M68K.d[0]);
    and_w(D(0), 0x3F0);
    lsr_w(D(0), 4);
    A[0] += sext_w(lo_w(M68K.d[0]));
    move_w(D(4), M68K.d[0]);
    A[1] = Horiz_Scroll_Buf;
    move_w(D(1), 0x0E);
    move_w(D(0), m68k_rd16(Camera_X_pos));
    neg_w(D(0));
    swap_l(D(0));
    and_w(D(2), 0x0F);
    bool first = true;
    for (;;) {
        move_w(D(0), m68k_rd16(Camera_BG_X_pos));
        cmp_b(M68K.d[4], 0x12);
        if (flag(M68K_SR_Z)) {                          /* the ripple's row */
            if (first) { move_w(D(0), 0x0F); sub_w(D(0), M68K.d[2]); move_w(D(2), M68K.d[0]); }
            else move_w(D(2), 0x0F);
            move_w(D(3), m68k_rd16(Camera_BG_X_pos));
            neg_w(D(3));
            move_w(D(0), m68k_rd16(TempArray_LayerDef));
            and_w(D(0), 0x1F);
            A[2] = SwScrl_RippleData + sext_w(lo_w(M68K.d[0]));
            do {
                move_b(D(0), m68k_rd8(A[2])); A[2] += 1;
                ext_w(D(0));
                add_w(D(0), M68K.d[3]);
                put_l(M68K.d[0]);
            } while (dbf(2));
        } else {
            if (!flag(M68K_SR_C)) move_w(D(0), m68k_rd16(W(0xEE10)));   /* below the ripple: BG2 */
            neg_w(D(0));
            int n = 16;
            if (first) { add_w(D(2), M68K.d[2]); n = 16 - (int)(lo_w(M68K.d[2]) >> 1); }
            for (int k = 0; k < n; k++) put_l(M68K.d[0]);
        }
        first = false;
        addi_b(D(4), 1);
        if (!dbf(1)) return;
    }
}

/* Death Egg: the stars at A800 move by fixed steps each frame, layers by the camera x, and the
 * screen shake with its timer. */
void abi_SwScrl_DEZ(void)
{
    static const uint8_t steps[23] = { 3, 2, 4, 1, 2, 4, 3, 4, 2, 6, 3, 4, 1, 2, 4, 3, 2, 3, 4, 1, 3, 4, 2 };
    move_w(D(4), m68k_rd16(Camera_X_pos_diff));
    ext_l(D(4));
    asl_l(D(4), 8);
    move_w(D(5), m68k_rd16(Camera_Y_pos_diff));
    ext_l(D(5));
    asl_l(D(5), 8);
    abi_SetHorizVertiScrollFlagsBG();
    move_m16(Vscroll_Factor_BG, Camera_BG_Y_pos);
    move_w(D(4), m68k_rd16(Camera_X_pos));
    A[2] = TempArray_LayerDef;
    w_a2(M68K.d[4]);
    for (int k = 0; k < 23; k++) { add_m16(A[2], steps[k]); A[2] += 2; }
    add_m16(A[2], 1);
    move_w(D(0), m68k_rd16(A[2])); A[2] += 2;
    moveq(D(1), 0);
    move_w(D(1), M68K.d[0]);
    lsr_w(D(0), 1);
    w_a2(M68K.d[0]);
    add_m16(A[2], 3); A[2] += 2;
    add_m16(A[2], 2); A[2] += 2;
    add_m16(A[2], 4); A[2] += 2;
    swap_l(D(1));
    M68K.d[0] = M68K.d[1]; ccr_logic(M68K.d[0], 32);
    lsr_l(D(1), 3);
    sub_l(D(0), M68K.d[1]);
    swap_l(D(0));
    wr16_flags(A[2] + 4, M68K.d[0]);
    swap_l(D(0));
    sub_l(D(0), M68K.d[1]);
    swap_l(D(0));
    wr16_flags(A[2] + 2, M68K.d[0]);
    swap_l(D(0));
    sub_l(D(0), M68K.d[1]);
    swap_l(D(0));
    w_a2(M68K.d[0]);
    A[2] += 4;
    add_m16(A[2], 1); A[2] += 2;
    w_a2(M68K.d[4]);
    w_a2(M68K.d[4]);
    w_a2(M68K.d[4]);
    move_w(D(1), m68k_rd16(Camera_BG_Y_pos));
    mcz_bands(0x00D48Au, Horiz_Scroll_Buf, -1, 0xDF, Camera_X_pos);
    shake_offsets_timed(true);
}

/* Aquatic Ruin: the BG follows the camera x * $119 / 256 (at most 16 pixels a frame), y at
 * 1/2 (1/4 in act 2); the screen shake; columns from the camera x / 10 doubling at first,
 * the rest at the BG's x; bands from a table of heights. */
void abi_SwScrl_ARZ(void)
{
    move_w(D(4), m68k_rd16(Camera_X_pos_diff));
    ext_l(D(4));
    muls_w(D(4), 0x119);
    moveq(D(6), 2);
    abi_SetHorizScrollFlagsBG_ARZ();
    move_w(D(5), m68k_rd16(Camera_Y_pos_diff));
    ext_l(D(5));
    asl_l(D(5), 7);
    uint8_t act = m68k_rd8(Current_Act);
    ccr_logic(act, 8);
    if (!act) asl_l(D(5), 1);
    moveq(D(6), 6);
    abi_SetVertiScrollFlagsBG();
    move_m16(Vscroll_Factor_BG, Camera_BG_Y_pos);
    shake_offsets();
    A[2] = TempArray_LayerDef;
    A[3] = A[2] + 6;
    move_w(D(0), m68k_rd16(Camera_X_pos));
    ext_l(D(0));
    asl_l(D(0), 4);
    divs_w(D(0), 0x0A);
    ext_l(D(0));
    asl_l(D(0), 4);
    asl_l(D(0), 8);
    M68K.d[1] = M68K.d[0]; ccr_logic(M68K.d[1], 32);
    swap_l(D(1));
    wr16_flags(A[3], M68K.d[1]); A[3] += 2;
    swap_l(D(1));
    add_l(D(1), M68K.d[1]);
    add_l(D(1), M68K.d[0]);
    swap_l(D(1));
    wr16_flags(A[3], M68K.d[1]); A[3] += 2;
    for (int k = 0; k < 6; k++) { d1_step(); wr16_flags(A[3], M68K.d[1]); A[3] += 2; }
    wr16_flags(A[2], M68K.d[1]);
    wr16_flags(A[2] + 4, M68K.d[1]);
    move_w(D(0), m68k_rd16(Camera_BG_X_pos));
    static const uint8_t bg[8] = { 0x02, 0x16, 0x00, 0x04, 0x18, 0x1A, 0x1C, 0x1E };
    for (int k = 0; k < 8; k++) wr16_flags(A[2] + bg[k], M68K.d[0]);
    move_w(D(1), m68k_rd16(Camera_BG_Y_pos));
    mcz_bands(0x00D5CEu, Horiz_Scroll_Buf, -1, 0xDF, Camera_X_pos);
}
