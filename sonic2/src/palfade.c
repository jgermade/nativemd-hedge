/*
 * palfade.c - the palettes: the fades from and to black and white, and the loading of one of
 * the palettes of PalPointers (s2disasm: s2.asm Pal_FadeFromBlack, Pal_FadeToBlack,
 * Pal_FadeFromWhite, Pal_FadeToWhite, PalLoad_ForFade, PalLoad_Now, PalLoad_Water_Now,
 * PalLoad_Water_ForFade; REV01, fixBugs = 0).
 *
 * A fade is 22 frames, each one step on every color of the range (the four .UpdateAllColours).
 * The fades wait for VBlank, a hybrid-run check; the steps and the loads have suites. Every
 * register and flag as the original leaves them. Every address and immediate checked against
 * the ROM's bytes (nmd-disasm 23C6-2782).
 */
#include "objops.h"

#define Palette_fade_range     W(0xF626)
#define Palette_fade_start     W(0xF626)
#define Palette_fade_length    W(0xF627)
#define Water_flag             W(0xF730)
#define Normal_palette         W(0xFB00)
#define Target_palette         W(0xFB80)
#define Underwater_target_palette W(0xF000)
#define Underwater_palette     W(0xF080)

#define PalPointers            0x002782u

enum { VintID_Fade = 0x12, white = 0xEEE };

/* a0 (a1) = the active (target) palette from the range's start on; d0 = its colors - 1 */
static void fade_range(uint32_t palette, uint32_t target)
{
    moveq(D(0), 0);
    A[0] = palette;
    if (target) A[1] = target;
    move_b(D(0), m68k_rd8(Palette_fade_start));
    A[0] += idx(M68K.d[0]);
    if (target) A[1] += idx(M68K.d[0]);
    move_b(D(0), m68k_rd8(Palette_fade_length));
}
static void store_color(void) { mv16(A[0], lo_w(M68K.d[1])); A[0] += 2; }       /* move.w d1,(a0)+ */
static uint16_t next_target(void) { uint16_t v = m68k_rd16(A[1]); A[1] += 2; return v; }

/* ---- .UpdateColour of each fade: one step of the color at a0 ----------------------------- */

void abi_Pal_FadeFromBlack_UpdateColour(void)           /* blue up, then green, then red; called by ObjC9 too */
{
    move_w(D(2), next_target());
    move_w(D(3), m68k_rd16(A[0]));
    cmp_w(M68K.d[3], M68K.d[2]);
    if (f_eq()) { A[0] += 2; return; }
    move_w(D(1), M68K.d[3]);
    add_w(D(1), 0x200);
    cmp_w(M68K.d[1], M68K.d[2]);
    if (!f_hi()) { store_color(); return; }
    move_w(D(1), M68K.d[3]);
    add_w(D(1), 0x20);
    cmp_w(M68K.d[1], M68K.d[2]);
    if (!f_hi()) { store_color(); return; }
    add_m16(A[0], 2);
    A[0] += 2;
}

static void to_black_step(void)                         /* red down, then green, then blue */
{
    static const uint16_t part[3] = { 0x00E, 0x0E0, 0xE00 }, step[3] = { 0x002, 0x020, 0x200 };
    move_w(D(2), m68k_rd16(A[0]));
    if (!f_eq()) {
        for (int i = 0; i < 3; i++) {
            move_w(D(1), M68K.d[2]);
            and_w(D(1), part[i]);
            if (!f_eq()) { sub_m16(A[0], step[i]); break; }
        }
    }
    A[0] += 2;
}

static void from_white_step(void)                       /* blue down, then green, then red */
{
    static const uint16_t step[2] = { 0x200, 0x020 };
    move_w(D(2), next_target());
    move_w(D(3), m68k_rd16(A[0]));
    cmp_w(M68K.d[3], M68K.d[2]);
    if (f_eq()) { A[0] += 2; return; }
    for (int i = 0; i < 2; i++) {
        move_w(D(1), M68K.d[3]);
        sub_w(D(1), step[i]);
        if (f_cs()) continue;
        cmp_w(M68K.d[1], M68K.d[2]);
        if (f_cs()) continue;
        store_color();
        return;
    }
    sub_m16(A[0], 2);
    A[0] += 2;
}

void abi_Pal_FadeToWhite_UpdateColour(void)             /* red up, then green, then blue */
{
    static const uint16_t part[3] = { 0x00E, 0x0E0, 0xE00 }, step[3] = { 0x002, 0x020, 0x200 };
    move_w(D(2), m68k_rd16(A[0]));
    cmp_w(M68K.d[2], white);
    if (!f_eq()) {
        for (int i = 0; i < 3; i++) {
            move_w(D(1), M68K.d[2]);
            and_w(D(1), part[i]);
            cmp_w(M68K.d[1], part[i]);
            if (!f_eq()) { add_m16(A[0], step[i]); break; }
        }
    }
    A[0] += 2;
}

/* ---- .UpdateAllColours ------------------------------------------------------------------- */

static void each_color(void (*step)(void)) { do step(); while (dbra(D(0))); }

void abi_Pal_FadeFromBlack_UpdateAllColours(void)
{
    fade_range(Normal_palette, Target_palette);
    each_color(abi_Pal_FadeFromBlack_UpdateColour);
    if (!tst8(Water_flag)) return;
    fade_range(Underwater_palette, Underwater_target_palette);
    each_color(abi_Pal_FadeFromBlack_UpdateColour);
}

void abi_Pal_FadeToBlack_UpdateAllColours(void)
{
    fade_range(Normal_palette, 0);
    each_color(to_black_step);
    fade_range(Underwater_palette, 0);                  /* with or without water */
    each_color(to_black_step);
}

void abi_Pal_FadeFromWhite_UpdateAllColours(void)
{
    fade_range(Normal_palette, Target_palette);
    each_color(from_white_step);
    if (!tst8(Water_flag)) return;
    fade_range(Underwater_palette, Underwater_target_palette);
    each_color(from_white_step);
}

void abi_Pal_FadeToWhite_UpdateAllColours(void)
{
    fade_range(Normal_palette, 0);
    each_color(abi_Pal_FadeToWhite_UpdateColour);
    fade_range(Underwater_palette, 0);
    each_color(abi_Pal_FadeToWhite_UpdateColour);
}

/* ---- the fades --------------------------------------------------------------------------- */

static void whole_palette(void) { mv16(Palette_fade_range, 0x3F); }

static void fill_range(void)                            /* the range's colors = d1 */
{
    move_b(D(0), m68k_rd8(Palette_fade_length));
    do store_color(); while (dbra(D(0)));
}

static void fade_frames(void (*step)(void))
{
    move_w(D(4), 0x15);
    do {
        mv8(S2_Vint_routine, VintID_Fade);
        call_routine(S2_WaitForVint);
        step();
        call_routine(S2_RunPLC_RAM);
    } while (dbra(D(4)));
}

void abi_Pal_FadeFromBlack(void)
{
    whole_palette();
    moveq(D(0), 0);
    A[0] = Normal_palette;
    move_b(D(0), m68k_rd8(Palette_fade_start));
    A[0] += idx(M68K.d[0]);
    moveq(D(1), 0);
    fill_range();
    fade_frames(abi_Pal_FadeFromBlack_UpdateAllColours);
}

void abi_Pal_FadeToBlack(void)
{
    whole_palette();
    fade_frames(abi_Pal_FadeToBlack_UpdateAllColours);
}

void abi_Pal_FadeFromWhite(void)
{
    whole_palette();
    moveq(D(0), 0);
    A[0] = Normal_palette;
    move_b(D(0), m68k_rd8(Palette_fade_start));
    A[0] += idx(M68K.d[0]);
    move_w(D(1), white);
    fill_range();
    fade_frames(abi_Pal_FadeFromWhite_UpdateAllColours);
}

void abi_Pal_FadeToWhite(void)
{
    whole_palette();
    fade_frames(abi_Pal_FadeToWhite_UpdateAllColours);
}

/* ---- PalLoad*: d0 = the palette. PalPointers: its address, where it goes, longs - 1 ------ */
static void load_palette(int32_t offset)
{
    A[1] = PalPointers;
    lsl_w(D(0), 3);
    A[1] += idx(M68K.d[0]);
    A[2] = m68k_rd32(A[1]);
    A[1] += 4;
    movea_w(3, m68k_rd16(A[1]));
    A[1] += 2;
    A[3] += (uint32_t)offset;                           /* adda.w / suba.l: no flag */
    move_w(D(7), m68k_rd16(A[1]));
    A[1] += 2;
    do {
        mv32(A[3], m68k_rd32(A[2]));
        A[2] += 4;
        A[3] += 4;
    } while (dbra(D(7)));
}

void abi_PalLoad_ForFade(void)       { load_palette(0x80); }
void abi_PalLoad_Now(void)           { load_palette(0); }
void abi_PalLoad_Water_Now(void)     { load_palette(-0xA80); }
void abi_PalLoad_Water_ForFade(void) { load_palette(-0xB00); }
