/*
 * scroll.c - camera and background scrolling (s1disasm: _inc/DeformLayers (REV01).asm,
 * _inc/ScrollHoriz & ScrollVertical.asm; FixBugs = 0: the original wrap bugs are kept).
 * Same register interface and bus accesses as the original, one for one; flags as it
 * leaves them at RTS. DynamicLevelEvents is in dle.c; the other zones' deformation runs as original
 * code (call_routine / jump_routine) until they have C.
 */
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])

enum { obX = 8, obY = 0xC, obInertia = 0x14, obStatus = 0x22 };

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static bool lt(void) { return flag(M68K_SR_N) != flag(M68K_SR_V); }
static bool gt(void) { return !flag(M68K_SR_Z) && !lt(); }
static bool dbf(int n)
{
    uint16_t c = (uint16_t)(M68K.d[n] - 1);
    M68K.d[n] = set_w(M68K.d[n], c);
    return c != 0xFFFF;
}

/* ASL.W #n (1..8): V = the sign bit changed at any step; X = C = last bit out. */
static void asl_w(uint32_t *d, unsigned n)
{
    uint16_t v = lo_w(*d);
    bool c = false, vf = false;
    for (unsigned i = 0; i < n; i++) {
        uint16_t r = (uint16_t)(v << 1);
        c = (v & 0x8000) != 0;
        if ((r ^ v) & 0x8000) vf = true;
        v = r;
    }
    move_w(d, v);
    ccr_set(M68K_SR_V, vf);
    ccr_set(M68K_SR_C, c);
    ccr_set(M68K_SR_X, c);
}
/* ROR.L #8: C = bit 31 of the result, X kept. */
static void ror_l8(uint32_t *d)
{
    *d = (*d >> 8) | (*d << 24);
    ccr_logic(*d, 32);
    ccr_set(M68K_SR_C, (*d & 0x80000000u) != 0);
}
static void eor_b(uint32_t *d, uint32_t s) { move_b(d, lo_b(*d) ^ lo_b(s)); }
static void move_l(uint32_t *d, uint32_t v) { *d = v; ccr_logic(v, 32); }
static void wr16_flags(uint32_t a, uint32_t v) { m68k_wr16(a, (uint16_t)v); ccr_logic(v, 16); }
static void wr32_flags(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static void clr16(uint32_t a)
{
    m68k_clr16(a);
    ccr_logic(0, 16);
}
static void eori_m8(uint32_t a, uint8_t m)
{
    uint8_t v = (uint8_t)(m68k_rd8(a) ^ m);
    ccr_logic(v, 8);
    m68k_wr8(a, v);
}
static void andi_m16(uint32_t a, uint16_t m)
{
    uint16_t v = (uint16_t)(m68k_rd16(a) & m);
    ccr_logic(v, 16);
    m68k_wr16(a, v);
}
static void addi_m32(uint32_t a, uint32_t s)
{
    uint32_t v = m68k_rd32(a);
    ccr_add(v, s, 32);
    m68k_wr32(a, v + s);
}
static bool btst_m8(uint32_t a, unsigned bit) { return btst(m68k_rd8(a), bit); }

/* ---- ScrollHoriz: camera X follows Sonic; column redraw flags ---------------------------- */
static void sh_set_screen(void)
{
    move_w(D(1), M68K.d[0]);
    sub_w(D(1), m68k_rd16(S1_v_screenposx));
    asl_w(D(1), 8);
    wr16_flags(S1_v_screenposx, M68K.d[0]);
    wr16_flags(S1_v_scrshiftx, M68K.d[1]);
}

static void move_screen_horiz(void)
{
    move_w(D(0), m68k_rd16(S1_v_player + obX));
    sub_w(D(0), m68k_rd16(S1_v_screenposx));
    sub_w(D(0), 320 / 2 - 16);
    if (s1_fixbugs ? lt() : flag(M68K_SR_C)) {          /* bcs.s SH_MoveCameraLeft (unsigned; MOD(fixbugs): blt) */
        if (s1_fixbugs) {                               /* MOD(fixbugs): at most 16 px a frame */
            cmp_w(M68K.d[0], 0xFFF0);
            if (!gt()) move_w(D(0), 0xFFF0);
        }
        add_w(D(0), m68k_rd16(S1_v_screenposx));
        cmp_w(M68K.d[0], m68k_rd16(S1_v_limitleft2));
        if (!gt()) move_w(D(0), m68k_rd16(S1_v_limitleft2));
        sh_set_screen();
        return;
    }
    sub_w(D(0), 16);
    if (s1_fixbugs ? !lt() : !flag(M68K_SR_C)) {        /* bcc.s SH_MoveCameraRight (MOD(fixbugs): bge) */
        cmp_w(M68K.d[0], 16);
        if (!flag(M68K_SR_C)) move_w(D(0), 16);
        add_w(D(0), m68k_rd16(S1_v_screenposx));
        cmp_w(M68K.d[0], m68k_rd16(S1_v_limitright2));
        if (!lt()) move_w(D(0), m68k_rd16(S1_v_limitright2));
        sh_set_screen();
        return;
    }
    clr16(S1_v_scrshiftx);                              /* in the sweet spot */
}

void abi_ScrollHoriz(void)
{
    move_w(D(4), m68k_rd16(S1_v_screenposx));
    move_screen_horiz();
    move_w(D(0), m68k_rd16(S1_v_screenposx));
    and_w(D(0), 0x10);
    move_b(D(1), m68k_rd8(S1_v_fg_xblock));
    eor_b(D(0), M68K.d[1]);
    if (!flag(M68K_SR_Z)) return;                       /* no block boundary crossed */
    eori_m8(S1_v_fg_xblock, 0x10);
    move_w(D(0), m68k_rd16(S1_v_screenposx));
    sub_w(D(0), M68K.d[4]);
    bset_m8(S1_v_fg_scroll_flags, flag(M68K_SR_N) ? 2 : 3);   /* left / right column */
}

/* ---- ScrollVertical: camera Y follows Sonic; row redraw flags ---------------------------- */
static void sv_set_screen(void)
{
    move_w(D(4), m68k_rd16(S1_v_screenposy));
    swap_l(D(1));
    move_l(D(3), M68K.d[1]);
    sub_l(D(3), m68k_rd32(S1_v_screenposy));
    ror_l8(D(3));
    wr16_flags(S1_v_scrshifty, M68K.d[3]);
    wr32_flags(S1_v_screenposy, M68K.d[1]);
    move_w(D(0), m68k_rd16(S1_v_screenposy));
    and_w(D(0), 0x10);
    move_b(D(1), m68k_rd8(S1_v_fg_yblock));
    eor_b(D(0), M68K.d[1]);
    if (!flag(M68K_SR_Z)) return;
    eori_m8(S1_v_fg_yblock, 0x10);
    move_w(D(0), m68k_rd16(S1_v_screenposy));
    sub_w(D(0), M68K.d[4]);
    bset_m8(S1_v_fg_scroll_flags, flag(M68K_SR_N) ? 0 : 1);   /* top / bottom row */
}

static void sv_top_boundary(void)
{
    cmp_w(M68K.d[1], m68k_rd16(S1_v_limittop2));
    if (!gt()) {
        cmp_w(M68K.d[1], 0xFF00);                       /* cmpi.w #-$100,d1 */
        if (gt()) {
            move_w(D(1), m68k_rd16(S1_v_limittop2));
        } else {                                        /* the level wraps vertically */
            and_w(D(1), 0x7FF);
            andi_m16(S1_v_player + obY, 0x7FF);
            andi_m16(S1_v_screenposy, 0x7FF);
            andi_m16(S1_v_bgscreenposy, 0x3FF);
        }
    }
    sv_set_screen();
}

static void sv_bottom_boundary(void)
{
    cmp_w(M68K.d[1], m68k_rd16(S1_v_limitbtm2));
    if (!lt()) {
        sub_w(D(1), 0x800);
        if (flag(M68K_SR_C)) {
            move_w(D(1), m68k_rd16(S1_v_limitbtm2));
        } else {
            andi_m16(S1_v_player + obY, 0x7FF);
            sub_m16(S1_v_screenposy, 0x800);
            andi_m16(S1_v_bgscreenposy, 0x3FF);
        }
    }
    sv_set_screen();
}

static void sv_sweet_spot(void)
{
    moveq(D(1), 0);
    move_w(D(1), M68K.d[0]);
    add_w(D(1), m68k_rd16(S1_v_screenposy));
    tst_w(M68K.d[0]);
    if (flag(M68K_SR_N)) sv_top_boundary();
    else sv_bottom_boundary();
}

static void sv_move(int16_t limit)
{
    cmp_w(M68K.d[0], (uint16_t)limit);
    if (gt()) {                                         /* SV_MoveCameraDown */
        ext_l(D(1));
        asl_l(D(1), 8);
        add_l(D(1), m68k_rd32(S1_v_screenposy));
        swap_l(D(1));
        sv_bottom_boundary();
        return;
    }
    cmp_w(M68K.d[0], (uint16_t)-limit);
    if (lt()) {                                         /* SV_MoveCameraUp */
        neg_w(D(1));
        ext_l(D(1));
        asl_l(D(1), 8);
        add_l(D(1), m68k_rd32(S1_v_screenposy));
        swap_l(D(1));
        sv_top_boundary();
        return;
    }
    sv_sweet_spot();
}

static void sv_fast(void)   { move_w(D(1), 16 << 8); sv_move(16); }
static void sv_slow(void)   { move_w(D(1), 2 << 8);  sv_move(2); }
static void sv_medium(void) { move_w(D(1), 6 << 8);  sv_move(6); }

static void sv_bottom_moving(void)
{
    moveq(D(0), 0);
    m68k_wr8(S1_f_bgscrollvert, 0);                     /* move.b d0,(f_bgscrollvert).w */
    ccr_logic(0, 8);
    sv_sweet_spot();
}

void abi_ScrollVertical(void)
{
    moveq(D(1), 0);
    move_w(D(0), m68k_rd16(S1_v_player + obY));
    sub_w(D(0), m68k_rd16(S1_v_screenposy));
    if (btst_m8(S1_v_player + obStatus, 2)) sub_w(D(0), 19 - 14);   /* rolling */
    if (btst_m8(S1_v_player + obStatus, 1)) {           /* in the air */
        add_w(D(0), 32);
        sub_w(D(0), m68k_rd16(S1_v_lookshift));
        if (flag(M68K_SR_C)) { sv_fast(); return; }
        sub_w(D(0), 32 * 2);
        if (!flag(M68K_SR_C)) { sv_fast(); return; }
        uint8_t f = m68k_rd8(S1_f_bgscrollvert);
        ccr_logic(f, 8);
        if (f) { sv_bottom_moving(); return; }
    } else {
        sub_w(D(0), m68k_rd16(S1_v_lookshift));
        if (!flag(M68K_SR_Z)) {                         /* SV_OutsideMid */
            ccr_cmp(m68k_rd16(S1_v_lookshift), 0x60, 16);
            if (!flag(M68K_SR_Z)) { sv_slow(); return; }
            move_w(D(1), m68k_rd16(S1_v_player + obInertia));
            if (flag(M68K_SR_N)) neg_w(D(1));
            cmp_w(M68K.d[1], 0x800);
            if (!flag(M68K_SR_C)) sv_fast();
            else sv_medium();
            return;
        }
        uint8_t f = m68k_rd8(S1_f_bgscrollvert);
        ccr_logic(f, 8);
        if (f) { sv_bottom_moving(); return; }
    }
    clr16(S1_v_scrshifty);                              /* SV_NoUpdate */
}

/* ---- BGScroll_Block1/2/3: d4 = background X change, d6 = redraw bit (left; +1 right) ---- */
static void bgscroll_block(uint32_t pos, uint32_t xblock, uint32_t flags)
{
    move_l(D(2), m68k_rd32(pos));
    move_l(D(0), M68K.d[2]);
    add_l(D(0), M68K.d[4]);
    wr32_flags(pos, M68K.d[0]);
    move_l(D(1), M68K.d[0]);
    swap_l(D(1));
    and_w(D(1), 0x10);
    move_b(D(3), m68k_rd8(xblock));
    eor_b(D(1), M68K.d[3]);
    if (!flag(M68K_SR_Z)) return;
    eori_m8(xblock, 0x10);
    sub_l(D(0), M68K.d[2]);
    if (!flag(M68K_SR_N)) add_b(D(6), 1);               /* scrolling right */
    bset_m8(flags, M68K.d[6] & 7);                      /* bset d6,(flags).w */
}

void abi_BGScroll_Block1(void) { bgscroll_block(S1_v_bgscreenposx, S1_v_bg1_xblock, S1_v_bg1_scroll_flags); }
void abi_BGScroll_Block2(void) { bgscroll_block(S1_v_bg2screenposx, S1_v_bg2_xblock, S1_v_bg2_scroll_flags); }
void abi_BGScroll_Block3(void) { bgscroll_block(S1_v_bg3screenposx, S1_v_bg3_xblock, S1_v_bg3_scroll_flags); }

/* ---- BGScroll_XY / BGScroll_YRelative: the background by d4 (X) and d5 (Y), 16.16 ---- */
void abi_BGScroll_YRelative(void)
{
    move_l(D(3), m68k_rd32(S1_v_bgscreenposy));
    move_l(D(0), M68K.d[3]);
    add_l(D(0), M68K.d[5]);
    wr32_flags(S1_v_bgscreenposy, M68K.d[0]);
    move_l(D(1), M68K.d[0]);
    swap_l(D(1));
    and_w(D(1), 0x10);
    move_b(D(2), m68k_rd8(S1_v_bg1_xblock + 1));        /* v_bg1_yblock */
    eor_b(D(1), M68K.d[2]);
    if (!flag(M68K_SR_Z)) return;
    eori_m8(S1_v_bg1_xblock + 1, 0x10);
    sub_l(D(0), M68K.d[3]);
    bset_m8(S1_v_bg1_scroll_flags, flag(M68K_SR_N) ? 0 : 1);   /* a row above / below */
}

void abi_BGScroll_XY(void)
{
    move_l(D(2), m68k_rd32(S1_v_bgscreenposx));
    move_l(D(0), M68K.d[2]);
    add_l(D(0), M68K.d[4]);
    wr32_flags(S1_v_bgscreenposx, M68K.d[0]);
    move_l(D(1), M68K.d[0]);
    swap_l(D(1));
    and_w(D(1), 0x10);
    move_b(D(3), m68k_rd8(S1_v_bg1_xblock));
    eor_b(D(1), M68K.d[3]);
    if (flag(M68K_SR_Z)) {
        eori_m8(S1_v_bg1_xblock, 0x10);
        sub_l(D(0), M68K.d[2]);
        bset_m8(S1_v_bg1_scroll_flags, flag(M68K_SR_N) ? 2 : 3);   /* a column left / right */
    }
    abi_BGScroll_YRelative();
}

/* divs.w #s,d: quotient in the low word, remainder in the high word; on overflow (as the
 * oracle, Musashi) only V is set and d is left alone. */
static void divs_w(uint32_t *d, int16_t s)
{
    int32_t n = (int32_t)*d;
    int32_t q = n / s, r = n % s;
    if (q != (int16_t)q) { ccr_set(M68K_SR_V, true); return; }
    *d = (uint32_t)(uint16_t)q | (uint32_t)r << 16;
    ccr_logic((uint32_t)q, 16);
}

void abi_BGScroll_YAbsolute(void)
{
    move_w(D(3), m68k_rd16(S1_v_bgscreenposy));
    wr16_flags(S1_v_bgscreenposy, M68K.d[0]);
    move_w(D(1), M68K.d[0]);
    and_w(D(1), 0x10);
    move_b(D(2), m68k_rd8(S1_v_bg1_xblock + 1));        /* v_bg1_yblock */
    eor_b(D(1), M68K.d[2]);
    if (!flag(M68K_SR_Z)) return;
    eori_m8(S1_v_bg1_xblock + 1, 0x10);
    sub_w(D(0), M68K.d[3]);
    bset_m8(S1_v_bg1_scroll_flags, flag(M68K_SR_N) ? 0 : 1);   /* a row above / below */
}

/* The scroll table from a2's block values, one word per 16 lines, starting d2 & $F
 * lines into the first block (jmp .skip_rows(pc,d2.w): 15 blocks, 16 longs each). */
void abi_BGScroll_X(void)
{
    M68K.a[1] = sext_w(S1_v_hscrolltablebuffer & 0xFFFF);
    move_w(D(1), 15 - 1);
    move_w(D(0), m68k_rd16(S1_v_screenposx));
    neg_w(D(0));
    swap_l(D(0));
    and_w(D(2), 0x0F);
    add_w(D(2), M68K.d[2]);
    move_w(D(0), m68k_rd16(M68K.a[2])); M68K.a[2] += 2;
    unsigned skip = lo_w(M68K.d[2]) / 2;
    do {
        for (unsigned i = skip; i < 16; i++) { m68k_wr32(M68K.a[1], M68K.d[0]); M68K.a[1] += 4; }
        ccr_logic(M68K.d[0], 32);
        skip = 0;
        uint16_t n = (uint16_t)(M68K.d[1] - 1);
        M68K.d[1] = set_w(M68K.d[1], n);
        if (n == 0xFFFF) return;
        move_w(D(0), m68k_rd16(M68K.a[2])); M68K.a[2] += 2;   /* .loop_hscroll */
    } while (true);
}

/* ---- Deform_MZ: clouds (five bands at growing speeds), mountains, bushes, the interior;
 * the background's Y follows the camera below 456; the rows from the block buffer ------ */
void abi_Deform_MZ(void)
{
    move_w(D(4), m68k_rd16(S1_v_scrshiftx));
    ext_l(D(4));
    asl_l(D(4), 6);
    move_l(D(1), M68K.d[4]);
    asl_l(D(4), 1);
    add_l(D(4), M68K.d[1]);
    moveq(D(6), 2);
    abi_BGScroll_Block1();
    move_w(D(4), m68k_rd16(S1_v_scrshiftx));
    ext_l(D(4));
    asl_l(D(4), 6);
    moveq(D(6), 6);
    abi_BGScroll_Block3();
    move_w(D(4), m68k_rd16(S1_v_scrshiftx));
    ext_l(D(4));
    asl_l(D(4), 7);
    moveq(D(6), 4);
    abi_BGScroll_Block2();
    move_w(D(0), 512);
    move_w(D(1), m68k_rd16(S1_v_screenposy));
    sub_w(D(1), 456);
    if (!flag(M68K_SR_C)) {
        move_w(D(2), M68K.d[1]);
        add_w(D(1), M68K.d[1]);
        add_w(D(1), M68K.d[2]);
        asr_w(D(1), 2);
        add_w(D(0), M68K.d[1]);
    }
    wr16_flags(S1_v_bg2screenposy, M68K.d[0]);          /* .noYscroll */
    wr16_flags(S1_v_bg3screenposy, M68K.d[0]);
    abi_BGScroll_YAbsolute();
    wr16_flags(S1_v_bgscrposy_vdp, m68k_rd16(S1_v_bgscreenposy));
    move_b(D(0), m68k_rd8(S1_v_bg1_scroll_flags));
    move_b(D(0), lo_b(M68K.d[0]) | m68k_rd8(S1_v_bg2_scroll_flags)); ccr_logic(lo_b(M68K.d[0]), 8);
    uint8_t f3 = (uint8_t)(m68k_rd8(S1_v_bg3_scroll_flags) | lo_b(M68K.d[0]));
    m68k_wr8(S1_v_bg3_scroll_flags, f3); ccr_logic(f3, 8);
    m68k_clr8(S1_v_bg1_scroll_flags); ccr_logic(0, 8);
    m68k_clr8(S1_v_bg2_scroll_flags); ccr_logic(0, 8);
    M68K.a[1] = sext_w(S1_v_bgscroll_buffer & 0xFFFF);
    move_w(D(2), m68k_rd16(S1_v_screenposx));
    neg_w(D(2));
    move_w(D(0), M68K.d[2]);
    asr_w(D(0), 2);
    sub_w(D(0), M68K.d[2]);
    ext_l(D(0));
    asl_l(D(0), 3);
    divs_w(D(0), 5);
    ext_l(D(0));
    asl_l(D(0), 4);
    asl_l(D(0), 8);
    moveq(D(3), 0);
    move_w(D(3), M68K.d[2]);
    asr_w(D(3), 1);
    move_w(D(1), 5 - 1);
    do {                                                /* .cloudLoop */
        wr16_flags(M68K.a[1], M68K.d[3]); M68K.a[1] += 2;
        swap_l(D(3));
        add_l(D(3), M68K.d[0]);
        swap_l(D(3));
    } while (dbf(1));
    static const struct { uint32_t pos; uint16_t n; } bands[] = {
        { S1_v_bg3screenposx, 2 }, { S1_v_bg2screenposx, 9 }, { S1_v_bgscreenposx, 16 } };
    for (unsigned b = 0; b < 3; b++) {                  /* mountains, bushes, interior */
        move_w(D(0), m68k_rd16(bands[b].pos));
        neg_w(D(0));
        move_w(D(1), bands[b].n - 1);
        do { wr16_flags(M68K.a[1], M68K.d[0]); M68K.a[1] += 2; } while (dbf(1));
    }
    M68K.a[2] = sext_w(S1_v_bgscroll_buffer & 0xFFFF);
    move_w(D(0), m68k_rd16(S1_v_bgscreenposy));
    sub_w(D(0), 512);
    move_w(D(2), M68K.d[0]);
    cmp_w(M68K.d[0], 0x100);
    if (!flag(M68K_SR_C)) move_w(D(0), 0x100);
    and_w(D(0), 0x1F0);                                 /* .limitY */
    lsr_w(D(0), 3);
    M68K.a[2] += sext_w(M68K.d[0]);
    abi_BGScroll_X();                                   /* bra.w */
}

/* ---- Deform_LZ: the background follows at 1/2, and below the water line every row
 * wobbles (Lz_Scroll_Data for the foreground, Drown_WobbleData for the background) --- */
void abi_Deform_LZ(void)
{
    move_w(D(4), m68k_rd16(S1_v_scrshiftx));
    ext_l(D(4));
    asl_l(D(4), 7);
    move_w(D(5), m68k_rd16(S1_v_scrshifty));
    ext_l(D(5));
    asl_l(D(5), 7);
    abi_BGScroll_XY();
    wr16_flags(S1_v_bgscrposy_vdp, m68k_rd16(S1_v_bgscreenposy));
    M68K.a[3] = S1_Lz_Scroll_Data;
    M68K.a[2] = S1_Drown_WobbleData;
    move_b(D(2), m68k_rd8(S1_v_lz_deform));
    move_b(D(3), M68K.d[2]);
    add_m16(S1_v_lz_deform, 0x80);
    add_w(D(2), m68k_rd16(S1_v_bgscreenposy));
    and_w(D(2), 0xFF);
    add_w(D(3), m68k_rd16(S1_v_screenposy));
    and_w(D(3), 0xFF);
    M68K.a[1] = sext_w(S1_v_hscrolltablebuffer & 0xFFFF);
    move_w(D(1), 224 - 1);
    move_w(D(0), m68k_rd16(S1_v_screenposx));
    neg_w(D(0));
    move_w(D(6), M68K.d[0]);
    swap_l(D(0));
    move_w(D(0), m68k_rd16(S1_v_bgscreenposx));
    neg_w(D(0));
    move_w(D(4), m68k_rd16(0xFFF646u));                 /* v_waterpos1 */
    move_w(D(5), m68k_rd16(S1_v_screenposy));
    bool under = false;
    do {
        if (!under) {                                   /* .normalLoop */
            cmp_w(M68K.d[5], M68K.d[4]);
            if (!lt()) under = true;                    /* bge: the water line */
        }
        if (!under) {
            wr32_flags(M68K.a[1], M68K.d[0]); M68K.a[1] += 4;
            add_w(D(5), 1);
            addi_b(D(2), 1);
            addi_b(D(3), 1);
            continue;
        }
        move_b(D(4), m68k_rd8(M68K.a[3] + sext_w(M68K.d[3])));   /* .underwaterLoop */
        ext_w(D(4));
        add_w(D(4), M68K.d[6]);
        wr16_flags(M68K.a[1], M68K.d[4]); M68K.a[1] += 2;
        move_b(D(4), m68k_rd8(M68K.a[2] + sext_w(M68K.d[2])));
        ext_w(D(4));
        add_w(D(4), M68K.d[0]);
        wr16_flags(M68K.a[1], M68K.d[4]); M68K.a[1] += 2;
        addi_b(D(2), 1);
        addi_b(D(3), 1);
    } while (dbf(1));
}

/* ---- Deform_GHZ: clouds, mountains, hills, water lines of the scroll table -------------- */
static void fill(unsigned lines)   /* move.l d0,(a1)+ / dbf d1 (d1 = lines - 1) */
{
    M68K.d[1] = set_w(M68K.d[1], lines - 1);
    for (;;) {
        wr32_flags(M68K.a[1], M68K.d[0]);
        M68K.a[1] += 4;
        uint16_t n = (uint16_t)(M68K.d[1] - 1);
        M68K.d[1] = set_w(M68K.d[1], n);
        if (n == 0xFFFF) return;
    }
}

static void bg_line(uint32_t autoscroll)   /* d0.w = -(autoscroll + bg3 X) */
{
    move_w(D(0), m68k_rd16(autoscroll));
    add_w(D(0), m68k_rd16(S1_v_bg3screenposx));
    neg_w(D(0));
}

void abi_Deform_GHZ(void)
{
    move_w(D(4), m68k_rd16(S1_v_scrshiftx));           /* distant mountains: x $60 */
    ext_l(D(4));
    asl_l(D(4), 5);
    move_l(D(1), M68K.d[4]);
    asl_l(D(4), 1);
    add_l(D(4), M68K.d[1]);
    moveq(D(6), 0);
    abi_BGScroll_Block3();
    move_w(D(4), m68k_rd16(S1_v_scrshiftx));           /* hills and waterfalls: x $80 */
    ext_l(D(4));
    asl_l(D(4), 7);
    moveq(D(6), 0);
    abi_BGScroll_Block2();

    M68K.a[1] = sext_w(S1_v_hscrolltablebuffer & 0xFFFF);
    move_w(D(0), m68k_rd16(S1_v_screenposy));
    and_w(D(0), 0x7FF);
    lsr_w(D(0), 5);
    neg_w(D(0));
    add_w(D(0), 0x20);
    if (flag(M68K_SR_N)) moveq(D(0), 0);
    move_w(D(4), M68K.d[0]);
    wr16_flags(S1_v_bgscrposy_vdp, M68K.d[0]);

    move_w(D(0), m68k_rd16(S1_v_screenposx));
    ccr_cmp(m68k_rd8(S1_v_gamemode), 4, 8);            /* cmpi.b #id_Title,(v_gamemode).w */
    if (flag(M68K_SR_Z)) moveq(D(0), 0);
    neg_w(D(0));
    swap_l(D(0));

    M68K.a[2] = sext_w(S1_v_bgscroll_buffer & 0xFFFF);
    addi_m32(M68K.a[2], 0x10000); M68K.a[2] += 4;      /* cloud autoscroll */
    addi_m32(M68K.a[2], 0xC000);  M68K.a[2] += 4;
    addi_m32(M68K.a[2], 0x8000);  M68K.a[2] += 4;

    bg_line(S1_v_bgscroll_buffer);                      /* upper cloud: 32 - bg Y lines */
    move_w(D(1), 32 - 1);
    sub_w(D(1), M68K.d[4]);
    if (!flag(M68K_SR_C)) fill(lo_w(M68K.d[1]) + 1u);
    bg_line(S1_v_bgscroll_buffer + 4);                  /* middle cloud */
    fill(16);
    bg_line(S1_v_bgscroll_buffer + 8);                  /* lower cloud */
    fill(16);
    move_w(D(1), 48 - 1);                               /* mountains */
    move_w(D(0), m68k_rd16(S1_v_bg3screenposx));
    neg_w(D(0));
    fill(48);
    move_w(D(1), 40 - 1);                               /* hills and waterfalls */
    move_w(D(0), m68k_rd16(S1_v_bg2screenposx));
    neg_w(D(0));
    fill(40);

    move_w(D(0), m68k_rd16(S1_v_bg2screenposx));        /* water: interpolated per line */
    move_w(D(2), m68k_rd16(S1_v_screenposx));
    sub_w(D(2), M68K.d[0]);
    ext_l(D(2));
    asl_l(D(2), 8);
    int32_t q = (int32_t)M68K.d[2] / 0x68, r = (int32_t)M68K.d[2] % 0x68;   /* divs.w #$68,d2 */
    if (q == (int16_t)q) M68K.d[2] = ((uint32_t)r << 16) | (uint16_t)q;     /* else V, d2 kept */
    ext_l(D(2));
    asl_l(D(2), 8);
    moveq(D(3), 0);
    move_w(D(3), M68K.d[0]);
    move_w(D(1), 72 - 1);
    add_w(D(1), M68K.d[4]);
    for (;;) {
        move_w(D(0), M68K.d[3]);
        neg_w(D(0));
        wr32_flags(M68K.a[1], M68K.d[0]);
        M68K.a[1] += 4;
        swap_l(D(3));
        add_l(D(3), M68K.d[2]);
        swap_l(D(3));
        uint16_t n = (uint16_t)(M68K.d[1] - 1);
        M68K.d[1] = set_w(M68K.d[1], n);
        if (n == 0xFFFF) return;
    }
}

/* ---- BGScroll_Y: the background's Y by d5 (16.16); redraw bits 4 / 5 ------------------- */
void abi_BGScroll_Y(void)
{
    move_l(D(3), m68k_rd32(S1_v_bgscreenposy));
    move_l(D(0), M68K.d[3]);
    add_l(D(0), M68K.d[5]);
    wr32_flags(S1_v_bgscreenposy, M68K.d[0]);
    move_l(D(1), M68K.d[0]);
    swap_l(D(1));
    and_w(D(1), 0x10);
    move_b(D(2), m68k_rd8(S1_v_bg1_xblock + 1));        /* v_bg1_yblock */
    eor_b(D(1), M68K.d[2]);
    if (!flag(M68K_SR_Z)) return;
    eori_m8(S1_v_bg1_xblock + 1, 0x10);
    sub_l(D(0), M68K.d[3]);
    bset_m8(S1_v_bg1_scroll_flags, flag(M68K_SR_N) ? 4 : 5);
}

/* ---- Deform_SYZ: the background's Y at $30/$100 of the camera's; clouds (8 bands at
 * growing speeds), mountains, buildings, bushes (14 bands); the rows from the buffer ---- */
static void syz_bands_from(unsigned n)  /* d3's start already set */
{
    move_w(D(1), n - 1);
    do {
        wr16_flags(M68K.a[1], M68K.d[3]); M68K.a[1] += 2;
        swap_l(D(3));
        add_l(D(3), M68K.d[0]);
        swap_l(D(3));
    } while (dbf(1));
}

static void syz_bands(unsigned n)       /* move.w d3,(a1)+; swap; add.l d0,d3; swap; dbf */
{
    moveq(D(3), 0);
    move_w(D(3), M68K.d[2]);
    asr_w(D(3), 1);
    syz_bands_from(n);
}

static void syz_fill(unsigned shift, unsigned n)   /* d2 >> shift, n words */
{
    move_w(D(0), M68K.d[2]);
    asr_w(D(0), shift);
    move_w(D(1), n - 1);
    do { wr16_flags(M68K.a[1], M68K.d[0]); M68K.a[1] += 2; } while (dbf(1));
}

void abi_Deform_SYZ(void)
{
    move_w(D(5), m68k_rd16(S1_v_scrshifty));
    ext_l(D(5));
    asl_l(D(5), 4);
    move_l(D(1), M68K.d[5]);
    asl_l(D(5), 1);
    add_l(D(5), M68K.d[1]);
    abi_BGScroll_Y();
    wr16_flags(S1_v_bgscrposy_vdp, m68k_rd16(S1_v_bgscreenposy));
    M68K.a[1] = sext_w(S1_v_bgscroll_buffer & 0xFFFF);
    move_w(D(2), m68k_rd16(S1_v_screenposx));
    neg_w(D(2));
    move_w(D(0), M68K.d[2]);
    asr_w(D(0), 3);
    sub_w(D(0), M68K.d[2]);
    ext_l(D(0));
    asl_l(D(0), 3);
    divs_w(D(0), 8);
    ext_l(D(0));
    asl_l(D(0), 4);
    asl_l(D(0), 8);
    syz_bands(8);                                       /* .cloudLoop */
    syz_fill(3, 5);                                     /* .mountainLoop */
    syz_fill(2, 6);                                     /* .buildingLoop */
    move_w(D(0), M68K.d[2]);
    move_w(D(1), M68K.d[2]);
    asr_w(D(1), 1);
    sub_w(D(0), M68K.d[1]);
    ext_l(D(0));
    asl_l(D(0), 4);
    divs_w(D(0), 0xE);
    ext_l(D(0));
    asl_l(D(0), 4);
    asl_l(D(0), 8);
    syz_bands(14);                                      /* .bushLoop */
    M68K.a[2] = sext_w(S1_v_bgscroll_buffer & 0xFFFF);
    move_w(D(0), m68k_rd16(S1_v_bgscreenposy));
    move_w(D(2), M68K.d[0]);
    and_w(D(0), 0x1F0);
    lsr_w(D(0), 3);
    M68K.a[2] += sext_w(M68K.d[0]);
    abi_BGScroll_X();                                   /* bra.w */
}

/* ---- Deform_SLZ: the background's Y at 1/2 of the camera's; stars (28 bands at growing
 * speeds), two rows of buildings, the bottom; the rows from the buffer ($C0 lower) ----- */
void abi_Deform_SLZ(void)
{
    move_w(D(5), m68k_rd16(S1_v_scrshifty));
    ext_l(D(5));
    asl_l(D(5), 7);
    abi_BGScroll_Y();
    wr16_flags(S1_v_bgscrposy_vdp, m68k_rd16(S1_v_bgscreenposy));
    M68K.a[1] = sext_w(S1_v_bgscroll_buffer & 0xFFFF);
    move_w(D(2), m68k_rd16(S1_v_screenposx));
    neg_w(D(2));
    move_w(D(0), M68K.d[2]);
    asr_w(D(0), 3);
    sub_w(D(0), M68K.d[2]);
    ext_l(D(0));
    asl_l(D(0), 4);
    divs_w(D(0), 0x1C);
    ext_l(D(0));
    asl_l(D(0), 4);
    asl_l(D(0), 8);
    moveq(D(3), 0);
    move_w(D(3), M68K.d[2]);
    syz_bands_from(28);                                 /* .starLoop */
    move_w(D(0), M68K.d[2]);
    asr_w(D(0), 3);
    move_w(D(1), M68K.d[0]);
    asr_w(D(1), 1);
    add_w(D(0), M68K.d[1]);
    move_w(D(1), 5 - 1);
    do { wr16_flags(M68K.a[1], M68K.d[0]); M68K.a[1] += 2; } while (dbf(1));   /* .buildingLoop1 */
    syz_fill(2, 5);                                     /* .buildingLoop2 */
    syz_fill(1, 30);                                    /* .bottomLoop */
    M68K.a[2] = sext_w(S1_v_bgscroll_buffer & 0xFFFF);
    move_w(D(0), m68k_rd16(S1_v_bgscreenposy));
    move_w(D(2), M68K.d[0]);
    sub_w(D(0), 0xC0);
    and_w(D(0), 0x3F0);
    lsr_w(D(0), 3);
    M68K.a[2] += sext_w(M68K.d[0]);
    abi_BGScroll_X();                                   /* falls through */
}

/* ---- Deform_SBZ: act 1's three building layers at $80 / $60 / $40 of the camera, the
 * clouds (4 bands); act 2 and FZ (Deform_SBZ2): one plane at 1/4, the scroll table plain - */
static void neg_fill(uint32_t pos, unsigned n)          /* d0 = -(pos), n words */
{
    move_w(D(0), m68k_rd16(pos));
    neg_w(D(0));
    move_w(D(1), n - 1);
    do { wr16_flags(M68K.a[1], M68K.d[0]); M68K.a[1] += 2; } while (dbf(1));
}

static void deform_sbz2(void)
{
    move_w(D(4), m68k_rd16(S1_v_scrshiftx));
    ext_l(D(4));
    asl_l(D(4), 6);
    move_w(D(5), m68k_rd16(S1_v_scrshifty));
    ext_l(D(5));
    asl_l(D(5), 5);
    abi_BGScroll_XY();
    wr16_flags(S1_v_bgscrposy_vdp, m68k_rd16(S1_v_bgscreenposy));
    M68K.a[1] = sext_w(S1_v_hscrolltablebuffer & 0xFFFF);
    move_w(D(1), 224 - 1);
    move_w(D(0), m68k_rd16(S1_v_screenposx));
    neg_w(D(0));
    swap_l(D(0));
    move_w(D(0), m68k_rd16(S1_v_bgscreenposx));
    neg_w(D(0));
    do { wr32_flags(M68K.a[1], M68K.d[0]); M68K.a[1] += 4; } while (dbf(1));   /* .loop_hscroll */
}

void abi_Deform_SBZ(void)
{
    uint8_t act = m68k_rd8(S1_v_act);
    ccr_logic(act, 8);
    if (act) { deform_sbz2(); return; }
    move_w(D(4), m68k_rd16(S1_v_scrshiftx));            /* lower black buildings */
    ext_l(D(4));
    asl_l(D(4), 7);
    moveq(D(6), 2);
    abi_BGScroll_Block1();
    move_w(D(4), m68k_rd16(S1_v_scrshiftx));            /* distant brown buildings */
    ext_l(D(4));
    asl_l(D(4), 6);
    moveq(D(6), 6);
    abi_BGScroll_Block3();
    move_w(D(4), m68k_rd16(S1_v_scrshiftx));            /* upper black buildings */
    ext_l(D(4));
    asl_l(D(4), 5);
    move_l(D(1), M68K.d[4]);
    asl_l(D(4), 1);
    add_l(D(4), M68K.d[1]);
    moveq(D(6), 4);
    abi_BGScroll_Block2();
    moveq(D(4), 0);                                     /* vertical */
    move_w(D(5), m68k_rd16(S1_v_scrshifty));
    ext_l(D(5));
    asl_l(D(5), 5);
    abi_BGScroll_YRelative();
    move_w(D(0), m68k_rd16(S1_v_bgscreenposy));
    wr16_flags(S1_v_bg2screenposy, M68K.d[0]);
    wr16_flags(S1_v_bg3screenposy, M68K.d[0]);
    wr16_flags(S1_v_bgscrposy_vdp, M68K.d[0]);
    move_b(D(0), m68k_rd8(S1_v_bg1_scroll_flags));
    move_b(D(0), lo_b(M68K.d[0]) | m68k_rd8(S1_v_bg3_scroll_flags));
    uint8_t f2 = (uint8_t)(m68k_rd8(S1_v_bg2_scroll_flags) | lo_b(M68K.d[0]));
    m68k_wr8(S1_v_bg2_scroll_flags, f2); ccr_logic(f2, 8);
    m68k_clr8(S1_v_bg1_scroll_flags); ccr_logic(0, 8);
    m68k_clr8(S1_v_bg3_scroll_flags); ccr_logic(0, 8);
    M68K.a[1] = sext_w(S1_v_bgscroll_buffer & 0xFFFF);
    move_w(D(2), m68k_rd16(S1_v_screenposx));
    neg_w(D(2));
    asr_w(D(2), 2);
    move_w(D(0), M68K.d[2]);
    asr_w(D(0), 1);
    sub_w(D(0), M68K.d[2]);
    ext_l(D(0));
    asl_l(D(0), 3);
    divs_w(D(0), 4);
    ext_l(D(0));
    asl_l(D(0), 4);
    asl_l(D(0), 8);
    moveq(D(3), 0);
    move_w(D(3), M68K.d[2]);
    syz_bands_from(4);                                  /* .cloudLoop */
    neg_fill(S1_v_bg3screenposx, 10);                   /* distant brown buildings */
    neg_fill(S1_v_bg2screenposx, 7);                    /* upper black buildings */
    neg_fill(S1_v_bgscreenposx, 11);                    /* lower black buildings */
    M68K.a[2] = sext_w(S1_v_bgscroll_buffer & 0xFFFF);
    move_w(D(0), m68k_rd16(S1_v_bgscreenposy));
    move_w(D(2), M68K.d[0]);
    and_w(D(0), 0x1F0);
    lsr_w(D(0), 3);
    M68K.a[2] += sext_w(M68K.d[0]);
    abi_BGScroll_X();                                   /* bra.w */
}

/* ---- DeformLayers: camera, level events, then the zone's background deformation -------- */
void abi_DeformLayers(void)
{
    uint8_t off = m68k_rd8(S1_f_nobgscroll);
    ccr_logic(off, 8);
    if (off) return;
    clr16(S1_v_fg_scroll_flags);
    clr16(S1_v_bg1_scroll_flags);
    clr16(S1_v_bg2_scroll_flags);
    clr16(S1_v_bg3_scroll_flags);
    abi_ScrollHoriz();
    abi_ScrollVertical();
    abi_DynamicLevelEvents();
    wr16_flags(S1_v_scrposy_vdp, m68k_rd16(S1_v_screenposy));
    wr16_flags(S1_v_bgscrposy_vdp, m68k_rd16(S1_v_bgscreenposy));
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(S1_v_zone));
    add_w(D(0), M68K.d[0]);
    uint16_t o = m68k_rd16(S1_Deform_Index + sext_w(M68K.d[0] & 0xFFFF));
    move_w(D(0), o);
    uint32_t t = (S1_Deform_Index + sext_w(o)) & 0xFFFFFF;
    if (t == S1_Deform_GHZ) abi_Deform_GHZ();           /* jmp Deform_Index(pc,d0.w) */
    else if (t == S1_Deform_LZ) abi_Deform_LZ();
    else if (t == S1_Deform_MZ) abi_Deform_MZ();
    else if (t == S1_Deform_SYZ) abi_Deform_SYZ();
    else if (t == S1_Deform_SLZ) abi_Deform_SLZ();
    else if (t == S1_Deform_SBZ) abi_Deform_SBZ();
    else jump_routine(t);
}
