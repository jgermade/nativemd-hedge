/*
 * screen.c - screen setup shared by the game modes (s1disasm: sonic.asm ClearScreen,
 * PalLoad_Fade, PalLoad, PalLoad_Fade_Water, PalLoad_Water).
 * The registers are the original's; bus accesses as the original, one for one (the DMA
 * fills' busy-bit poll is a real read of the control port: the engine's DMA completes at
 * once, so it reads once); flags as the original leaves them at RTS.
 */
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A(n) (M68K.a[n])

#define VDP_DATA 0xC00000u
#define VDP_CTRL 0xC00004u

static bool dbf(int n)
{
    uint16_t c = (uint16_t)(M68K.d[n] - 1);
    M68K.d[n] = set_w(M68K.d[n], c);
    return c != 0xFFFF;
}
static void wr16_flags(uint32_t a, uint32_t v) { m68k_wr16(a, (uint16_t)v); ccr_logic(v, 16); }
static void wr32_flags(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }

/* fillVRAM 0,start,start+$1000 (a plane of 64x32 cells): a DMA fill with zeros. */
static void fill_vram_plane(uint32_t cmd)
{
    A(5) = VDP_CTRL;
    wr16_flags(A(5), 0x8F01);                           /* auto-increment 1 */
    wr32_flags(A(5), 0x940F93FFu);                      /* DMA length $FFF */
    wr16_flags(A(5), 0x9780);                           /* DMA mode: fill */
    wr32_flags(A(5), cmd);
    wr16_flags(VDP_DATA, 0);                            /* the fill value starts the DMA */
    do {
        move_w(D(1), m68k_rd16(A(5)));                  /* .wait: DMA busy? */
    } while (btst(M68K.d[1], 1));
    wr16_flags(A(5), 0x8F02);                           /* auto-increment 2 */
}

/* clearRAM: longs of zero from a1 (the original's bounds, one long past each buffer:
 * FixBugs = 0). */
static void clear_ram(uint32_t start, uint16_t longs)
{
    A(1) = sext_w(start & 0xFFFF);
    moveq(D(0), 0);
    move_w(D(1), longs - 1u);
    do {
        wr32_flags(A(1), M68K.d[0]);
        A(1) += 4;
    } while (dbf(1));
}

void abi_ClearScreen(void)
{
    fill_vram_plane(0x40000083u);                       /* plane A, $C000 */
    fill_vram_plane(0x60000083u);                       /* plane B, $E000 */
    m68k_clr32(S1_v_scrposy_vdp);
    ccr_logic(0, 32);
    m68k_clr32(S1_v_scrposx_vdp);
    ccr_logic(0, 32);
    clear_ram(S1_v_spritetablebuffer, FIX(0x280, 0x280 + 4) / 4);   /* +4: v_palette_water (MOD(fixbugs)) */
    clear_ram(S1_v_hscrolltablebuffer, FIX(0x400, 0x400 + 4) / 4);  /* +4: v_objspace (MOD(fixbugs)) */
}

/* PalLoad*: d0 = palette id (Pal_Index: data address, RAM address, length in longs - 1);
 * offset moves the RAM address (fade-in buffer, water buffers). */
static void pal_load(int16_t offset)
{
    bool sonic = s1_sonic_sprites && lo_w(M68K.d[0]) == 3;   /* MOD(sonic-sprites): palid_Sonic */
    A(1) = S1_Pal_Index;
    lsl_w(D(0), 3);
    A(1) += sext_w(M68K.d[0]);                          /* adda.w d0,a1 */
    A(2) = m68k_rd32(A(1)); A(1) += 4;                  /* palette data */
    A(3) = sext_w(m68k_rd16(A(1))); A(1) += 2;          /* RAM target */
    A(3) += (uint32_t)(int32_t)offset;                  /* adda.w / suba.w #n,a3 */
    move_w(D(7), m68k_rd16(A(1))); A(1) += 2;
    do {
        wr32_flags(A(3), m68k_rd32(A(2)));
        A(2) += 4;
        A(3) += 4;
    } while (dbf(7));
    if (sonic) s1_sonic_sprites_palette(A(3) - 32);
}

void abi_PalLoad_Fade(void)       { pal_load(S1_v_palette_fading - S1_v_palette); }
void abi_PalLoad(void)            { pal_load(0); }
void abi_PalLoad_Fade_Water(void) { pal_load(-0x80); }   /* v_palette - v_palette_water */
void abi_PalLoad_Water(void)      { pal_load(-0x100); }  /* v_palette - v_palette_water_fading */

/* ======================================================================================
 * Palette fading (s1disasm: _inc/Palette Fading.asm). The 22-frame loops wait for VBlank
 * (WaitForVBlank, a wait point): they are checked by the hybrid runs; the per-frame steps
 * have suites. The fades from and to white (PaletteWhiteIn / PalWhiteIn_Alt /
 * PaletteWhiteOut) are the special stage's. The palette pointers: a0 = active, a1 = target.
 * ====================================================================================== */

#define V_PALETTE_WATER        0xFFFA80u
#define V_PALETTE_WATER_FADING 0xFFFA00u
enum { id_VBlank_PaletteFade = 0x12, cWhite = 0xEEE };

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static void store_d1(void) { wr16_flags(A(0), M68K.d[1]); A(0) += 2; }   /* move.w d1,(a0)+ */

/* a0 (and a1) = buffer + v_pfade_start; d0 = v_pfade_size. */
static void fade_range(uint32_t pal, uint32_t target)
{
    moveq(D(0), 0);
    A(0) = sext_w(pal & 0xFFFF);
    if (target) A(1) = sext_w(target & 0xFFFF);
    move_b(D(0), m68k_rd8(S1_v_pfade_start));
    A(0) += sext_w(M68K.d[0]);
    if (target) A(1) += sext_w(M68K.d[0]);
    move_b(D(0), m68k_rd8(S1_v_pfade_size));
}

static void fadein_add_color(void)                     /* FadeIn_AddColor */
{
    move_w(D(2), m68k_rd16(A(1))); A(1) += 2;
    move_w(D(3), m68k_rd16(A(0)));
    cmp_w(M68K.d[3], M68K.d[2]);
    if (flag(M68K_SR_Z)) { A(0) += 2; return; }
    move_w(D(1), M68K.d[3]);
    add_w(D(1), 0x200);                                 /* blue */
    cmp_w(M68K.d[1], M68K.d[2]);
    if (flag(M68K_SR_C) || flag(M68K_SR_Z)) { store_d1(); return; }
    move_w(D(1), M68K.d[3]);
    add_w(D(1), 0x020);                                 /* green */
    cmp_w(M68K.d[1], M68K.d[2]);
    if (flag(M68K_SR_C) || flag(M68K_SR_Z)) { store_d1(); return; }
    add_m16(A(0), 2);                                   /* red */
    A(0) += 2;
}

static void fadeout_dec_color(void)                    /* FadeOut_DecColor */
{
    move_w(D(2), m68k_rd16(A(0)));
    if (flag(M68K_SR_Z)) { A(0) += 2; return; }
    static const uint16_t chan[3] = { 0x00E, 0x0E0, 0xE00 }, step[3] = { 0x002, 0x020, 0x200 };
    for (int i = 0; i < 3; i++) {
        move_w(D(1), M68K.d[2]);
        and_w(D(1), chan[i]);
        if (!flag(M68K_SR_Z)) { sub_m16(A(0), step[i]); A(0) += 2; return; }
    }
    A(0) += 2;
}

static void whitein_dec_color(void)                    /* WhiteIn_DecColor */
{
    move_w(D(2), m68k_rd16(A(1))); A(1) += 2;
    move_w(D(3), m68k_rd16(A(0)));
    cmp_w(M68K.d[3], M68K.d[2]);
    if (flag(M68K_SR_Z)) { A(0) += 2; return; }
    static const uint16_t step[2] = { 0x200, 0x020 };   /* blue, green */
    for (int i = 0; i < 2; i++) {
        move_w(D(1), M68K.d[3]);
        sub_w(D(1), step[i]);
        if (flag(M68K_SR_C)) continue;                  /* already 0 */
        cmp_w(M68K.d[1], M68K.d[2]);
        if (flag(M68K_SR_C)) continue;                  /* below the target */
        store_d1();
        return;
    }
    sub_m16(A(0), 2);                                   /* red */
    A(0) += 2;
}

static void whiteout_add_color(void)                   /* WhiteOut_AddColor */
{
    move_w(D(2), m68k_rd16(A(0)));
    cmp_w(M68K.d[2], cWhite);
    if (flag(M68K_SR_Z)) { A(0) += 2; return; }
    static const uint16_t chan[3] = { 0x00E, 0x0E0, 0xE00 }, step[3] = { 0x002, 0x020, 0x200 };
    for (int i = 0; i < 3; i++) {
        move_w(D(1), M68K.d[2]);
        and_w(D(1), chan[i]);
        cmp_w(M68K.d[1], chan[i]);
        if (!flag(M68K_SR_Z)) { add_m16(A(0), step[i]); A(0) += 2; return; }
    }
    A(0) += 2;
}

static void each_color(void (*fn)(void)) { do fn(); while (dbf(0)); }
static bool in_lz(void) { ccr_cmp(m68k_rd8(S1_v_zone), 1, 8); return flag(M68K_SR_Z); }

void abi_FadeIn_FromBlack(void)
{
    fade_range(S1_v_palette, S1_v_palette_fading);
    each_color(fadein_add_color);
    if (!in_lz()) return;
    fade_range(V_PALETTE_WATER, V_PALETTE_WATER_FADING);
    each_color(fadein_add_color);
}

void abi_FadeOut_ToBlack(void)
{
    fade_range(S1_v_palette, 0);
    each_color(fadeout_dec_color);
    fade_range(V_PALETTE_WATER, 0);                     /* even outside LZ */
    each_color(fadeout_dec_color);
}

void abi_WhiteIn_FromWhite(void)
{
    fade_range(S1_v_palette, S1_v_palette_fading);
    each_color(whitein_dec_color);
    if (!in_lz()) return;
    fade_range(V_PALETTE_WATER, V_PALETTE_WATER_FADING);
    each_color(whitein_dec_color);
}

void abi_WhiteOut_ToWhite(void)
{
    fade_range(S1_v_palette, 0);
    each_color(whiteout_add_color);
    fade_range(V_PALETTE_WATER, 0);
    each_color(whiteout_add_color);
}

/* The 22 frames of a fade: VBlank routine $12, wait, a step, RunPLC (d4 counts). */
static void fade_frames(void (*step)(void))
{
    move_w(D(4), 22 - 1);
    do {
        m68k_wr8(S1_v_vblank_routine, id_VBlank_PaletteFade);
        ccr_logic(id_VBlank_PaletteFade, 8);
        abi_WaitForVBlank();
        step();
        abi_RunPLC();
    } while (dbf(4));
}

static void fill_palette(bool white)                   /* PalFadeIn_Alt (PalWhiteIn_Alt: white) */
{
    moveq(D(0), 0);
    A(0) = sext_w(S1_v_palette & 0xFFFF);
    move_b(D(0), m68k_rd8(S1_v_pfade_start));
    A(0) += sext_w(M68K.d[0]);
    if (white) move_w(D(1), cWhite);                    /* cWhite / cBlack */
    else moveq(D(1), 0);
    move_b(D(0), m68k_rd8(S1_v_pfade_size));
    do store_d1(); while (dbf(0));
}

static void set_whole_palette(void) { wr16_flags(S1_v_pfade_start, 0x003F); }

void abi_PalFadeIn_Alt(void)   { fill_palette(false); fade_frames(abi_FadeIn_FromBlack); }
void abi_PaletteFadeIn(void)   { set_whole_palette(); abi_PalFadeIn_Alt(); }
void abi_PaletteFadeOut(void)  { set_whole_palette(); fade_frames(abi_FadeOut_ToBlack); }
void abi_PalWhiteIn_Alt(void)  { fill_palette(true); fade_frames(abi_WhiteIn_FromWhite); }
void abi_PaletteWhiteIn(void)  { set_whole_palette(); abi_PalWhiteIn_Alt(); }
void abi_PaletteWhiteOut(void) { set_whole_palette(); fade_frames(abi_WhiteOut_ToWhite); }
