/*
 * mods.c - the mods' switches (nativemd docs/mods.md). Every one is off by default, and off
 * the game's C is exactly the verified one: each hook (marked MOD(name)) takes the original
 * path when its switch is off.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sonic1.h"
#include "ccr.h"
#include "nemesis.h"

int s1_wide_side, s1_wide_px;
bool s1_wide_fill = true;       /* widescreen: past the level's ends, its first / last chunk again (or black) */
bool s1_fixbugs;                /* --mod fixbugs: the disassembly's FixBugs = 1 */
bool s1_transparency;           /* any of the transparencies below on (the hooks' switch) */
static int tr_shield;            /* 0 off, 1 soft, 2 normal, 3 strong, 4-7 (the options below) */
static bool tr_shield_light;     /* the sweeps (5-7) lighter: the menu's values 8-10 */
/* The sweep's alphas by colour (palette line 0: 2 the outer crescents, 3 the middle ones, 5
 * the inner ones, 6 the eye); "lighter" at 3/4 (the author: a bit more see-through). */
static uint8_t sweep_alpha(int c)
{
    unsigned v = c == 2 ? 165 : c == 3 ? 135 : c == 5 ? 120 : c == 6 ? 150 : 255;
    return (uint8_t)(tr_shield_light && v < 255 ? v * 3 / 4 : v);
}
static int tr_waterfalls;        /* 0 off, 1 TV (hblend), 2 filled, see-through, 3 drops, 4 falling drops */
static const uint8_t tr_scale[] = { 0, 80, 128, 192 };   /* the alphas below (normal = as listed) x n / 128 */
static int tr_wings;             /* 0 off, 1 the Buzz Bombers' wings filled and see-through */
static int tr_springs;           /* 0 off, 1 the springs' dithered caps smoothed */
static void tr_update(void) { s1_transparency = tr_shield || tr_waterfalls || tr_wings || tr_springs; }
bool s1_input_early;           /* --mod input-early: the pad read at the frame's start too */
bool s1_wide_hud_view;          /* --mod wide-hud=view: the HUD stays in the 320 view */

static bool wide_redraw;
static bool wide_auto = true;   /* widescreen "auto" (the default): the window's fitting width */
static void apply_width(int w);        /* the width changed while playing: planes drawn again */

static void wide_sides(int w)
{
    int side = w > 320 ? (w - 320) / 2 : 0;
    s1_wide_px = side & ~7;                             /* the engine's: width a multiple of 16 */
    s1_wide_side = (side + 15) & ~15;                   /* the strips are 16-pixel blocks */
}

/*
 * Defaults for playing (s1-play), applied before the command line (the author's choice): the
 * shield see-through with its shine sweeping smoothly, the waterfalls' falling drops, the
 * lower input latency and the bug fixes. Not for the headless tools (check.sh, the
 * comparisons): there every mod is off unless asked for (the shield's mod changes its
 * frame in the game's RAM).
 */
void s1_mods_play_defaults(void)
{
    tr_shield = 7;                                      /* shine sweeping, uneven, lighter */
    tr_shield_light = true;                             /* (the author's choice) */
    tr_waterfalls = 3;                                  /* drops at different speeds (the author's choice) */
    tr_wings = 1;                                       /* the Buzz Bombers' wings see-through */
    tr_springs = 1;                                     /* the springs' caps smoothed */
    s1_input_early = true;
    s1_fixbugs = true;
    s1_spindash = true;                                 /* the author's choice */
    s1_ss_smooth = true;                                /* the special stage turned smoothly */
    tr_update();
}

void s1_mods_from_args(int argc, char **argv)
{
    for (int i = 1; i + 1 < argc; i++)
        if (!strcmp(argv[i], "--width")) {
            wide_sides(atoi(argv[i + 1]));
            wide_auto = false;                          /* a width asked for: not auto */
        } else if (!strcmp(argv[i], "--mod")) {
            if (!strcmp(argv[i + 1], "wide-hud=view")) s1_wide_hud_view = true;   /* or =edge */
            if (!strcmp(argv[i + 1], "wide-ends=black")) s1_wide_fill = false;    /* or =filled */
            if (!strcmp(argv[i + 1], "width=auto")) wide_auto = true;   /* follows the window (the default) */
            if (!strcmp(argv[i + 1], "width=off")) wide_auto = false;   /* 320 */
            if (!strcmp(argv[i + 1], "fixbugs")) s1_fixbugs = true;
            if (!strcmp(argv[i + 1], "input-early")) s1_input_early = true;
            const char *m = argv[i + 1];
            if (!strcmp(m, "transparency")) { tr_shield = 2; tr_waterfalls = 1; }
            if (!strncmp(m, "shield=", 7)) {             /* 0-10 (4: strong, normal shine; 5: the shine sweeping; 6: smooth; 7: uneven; 8-10: 5-7 lighter) */
                int v = atoi(m + 7) % 11;
                tr_shield_light = v >= 8;
                tr_shield = v >= 8 ? v - 3 : v;
            }
            if (!strcmp(m, "waterfalls")) tr_waterfalls = 1;
            if (!strcmp(m, "waterfalls=filled")) tr_waterfalls = 2;
            if (!strcmp(m, "waterfalls=drops")) tr_waterfalls = 3;
            if (!strcmp(m, "waterfalls=rain")) tr_waterfalls = 4;
            if (!strcmp(m, "wings")) tr_wings = 1;
            if (!strcmp(m, "springs")) tr_springs = 1;
            /* MOD(sonic-sprites): Sonic 1 Definitive's image (the player's copy), on */
            if (!strncmp(m, "sonic-sprites=", 14) && s1_sonic_sprites_load(m + 14) && !s1_sonic_sprites)
                s1_sonic_sprites = 1;
            if (!strcmp(m, "sonic-sprites-colours")) s1_sonic_sprites = 2;
            if (!strcmp(m, "spindash")) s1_spindash = true;
            if (!strcmp(m, "ss-smooth")) s1_ss_smooth = true;
            /* The image only (make up): on, but the menu's saved value (play's options file)
             * still applies: this is not the option named on the command line. */
            if (!strncmp(m, "sonic-sprites-file=", 19) && s1_sonic_sprites_load(m + 19) && !s1_sonic_sprites)
                s1_sonic_sprites = 1;
            tr_update();
        }
}

/*
 * MOD(widescreen): the level's ends. The camera stops at the level's limits, so at an end
 * the wide picture's side shows past the level: planes the game never drew there (the
 * background's layout too has nothing left of X 0). That part of the side is black. The
 * ends are the level's widest limits (LevelSizeLoad's, or the level events' when wider): a
 * boss arena that closes the limits still shows its sides. Called at the end of every
 * VBlank but the lag one (its picture: the camera the VBlank sent); outside levels and the
 * ending, nothing is blanked.
 */
/*
 * MOD(fixbugs): the end of an object that displays itself and checks its range: the
 * original displays it, then checks, then maybe deletes it (a deleted object left in the
 * display queue); FixBugs checks, then deletes it or displays it. The check is passed as a
 * function so each runs it at its own place (its bus accesses in the original's order).
 */
void s1_display_chkdel(bool (*out)(uint32_t), uint32_t a0)
{
    if (s1_fixbugs) {
        if (out(a0)) abi_DeleteObject();
        else abi_DisplaySprite();
        return;
    }
    abi_DisplaySprite();
    if (out(a0)) abi_DeleteObject();
}

/* The other check those objects make: tst.b obRender(a0) / bpl (not on screen). */
bool s1_offscreen(uint32_t a0)
{
    uint8_t r = m68k_rd8(a0 + 0x01);                /* obRender */
    ccr_logic(r, 8);
    return !(r & 0x80);
}

/* MOD(fixbugs): a badnik that fell below the level's maximum height is deleted. */
void s1_fix_fell_out(uint32_t a0)
{
    if (s1_fixbugs && m68k_rd16(a0 + 0x0C) > 0x7FF) abi_DeleteObject();
}

void s1_wide_blank(unsigned *l, unsigned *r)
{
    *l = *r = 0;
    if (s1_wide_fill) return;                           /* the ends drawn (draw.c wide_fill_x) */
    uint8_t mode = m68k_rd8(S1_v_gamemode) & 0x7F;
    if (mode != 0x0C && mode != 0x18) return;          /* id_Level, id_Ending */
    int cam = (int16_t)m68k_rd16(S1_v_screenposx);
    int left1 = (int16_t)m68k_rd16(S1_v_limitleft1), left2 = (int16_t)m68k_rd16(S1_v_limitleft2);
    int right1 = (int16_t)m68k_rd16(S1_v_limitright1), right2 = (int16_t)m68k_rd16(S1_v_limitright2);
    int left = left1 < left2 ? left1 : left2, right = right1 > right2 ? right1 : right2;
    int hl = s1_wide_px - (cam - left), hr = cam + s1_wide_px - right;
    *l = hl <= 0 ? 0 : hl > s1_wide_px ? (unsigned)s1_wide_px : (unsigned)hl;
    *r = hr <= 0 ? 0 : hr > s1_wide_px ? (unsigned)s1_wide_px : (unsigned)hr;
}

void s1_wide_ends(void)
{
    unsigned l, r;
    s1_wide_blank(&l, &r);
    nmd_wide_blank(l, r);
}

/*
 * MOD(transparency): what the console showed flickering, and a CRT blended into a
 * see-through look, drawn every frame and blended by the engine's art pack (nmd_pack_alpha,
 * keyed by tile pattern: VRAM and the game untouched).
 * - The shield (Nem_Shield) and the invincibility stars (Nem_Stars): their tiles' patterns,
 *   decoded from the ROM once (s1_nemesis_tiles: no bus access, no machine state), are
 *   registered with an alpha per colour (palette line 0: 2 dark blue, 3 blue, 5 light
 *   blue, 6 white): the highlights (6) stay opaque, the bubble's body is light, so Sonic
 *   shows through it (the art is dithered: half its pixels are already empty). Each has
 *   its switch and strength (soft / normal / strong scale all but the highlights: 80, 128,
 *   192 / 128 of the alphas below). Keyed by pattern,
 *   they match wherever that art is drawn, and nothing else (keying by VRAM location would
 *   catch the title card's tiles, which use that VRAM before the shield's art is loaded).
 * - Their animations alternate a frame with frame 0 (nothing): s1_transparency_frame0
 *   shows the last visible frame instead, so they are drawn every frame.
 * - GHZ's waterfalls: plane A tiles whose water is every other column, the columns between
 *   empty (plane B shows there): dithering a composite signal blurred into see-through
 *   water. Their patterns get the engine's hblend (the picture blended 1-2-1 across
 *   columns where they are): Nem_GHZ_2nd's tiles 123-130, 158-161 and 281-284 (VRAM $1CD
 *   on: the waterfall's body and its feet over grass; every tile of both GHZ archives with
 *   two rows or more dithered by columns) and
 *   the 16 tiles of Art_GhzWater (its animated top), in plane A.
 * (The invincibility stars and GHZ's distant waterfall had their own switches; removed at
 * the author's request.)
 */
#define NEM_GHZ_2ND   0x03E19Cu
#define ART_GHZWATER  0x066A96u                         /* uncompressed: 2 frames of 8 tiles */
#define NEM_SHIELD 0x02C730u
#define NEM_BUZZ   0x03639Eu


/* A Nemesis archive's tiles from the ROM image (common/nemesis.h). */
int s1_nemesis_tiles(uint32_t at, uint8_t *out, int max_tiles) { return nemesis_tiles(at, out, max_tiles); }

/*
 * The shield's art is dithered: each of its 7 segments (6 crescents, the central eye) is a
 * colour every other pixel, a checkerboard (a CRT and the flicker blended it). Its
 * see-through version fills the empty pixels inside a segment with the segment's colour,
 * drawn by the engine instead (nmd_pack_pattern); then each colour (a pair of crescents,
 * the eye) gets its alpha. The fill is made on the shield as drawn (frames 1-3 of
 * Map_Shield: four 3 x 3-tile pieces, mirrored), not tile by tile: a hole at a tile's edge
 * has neighbours in the next tile (filling tile by tile left those empty: dots in a grid).
 * A hole between two pixels of a colour left and right (else above and below) takes it;
 * one between two colours is on a segment's boundary and takes the majority of its eight
 * neighbours, which keeps the boundary an arc (the first rule, above / below first, left
 * one-pixel spikes: 72 in the three frames, now 6). Each tile pixel keeps the first value
 * found (frame 1 shows the tiles unmirrored).
 */
static int tile_px(const uint8_t *t, int r, int c) { uint8_t b = t[r * 4 + c / 2]; return (c & 1) ? b & 15 : b >> 4; }

/*
 * Frame f of Map_Shield as drawn (its pieces, mirrored, the first on top) into img (colour
 * indices, centred at 32, 32), its holes filled (the rules above); src: where each pixel
 * comes from (tile * 64 + row * 8 + column, -1: none), hole[]: which were filled.
 */
static int8_t sh_img[64][64];
static int16_t sh_src[64][64];
static bool sh_hole[64][64];
/* The ellipse fitted to the last frame shield_frame built (centre, radii; rx 0: none). */
static double sh_cx, sh_cy, sh_rx, sh_ry;

static void shield_frame(const uint8_t *art, int ntiles, int f)
{
    memset(sh_img, 0, sizeof sh_img);
    memset(sh_hole, 0, sizeof sh_hole);
    for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) sh_src[y][x] = -1;
    size_t size;
    const uint8_t *rom = nmd_rom(&size);
    const uint32_t m = S1_Map_Shield;
    if (m + 16 > size) return;
    uint32_t a = m + (uint32_t)(rom[m + 2 * f] << 8 | rom[m + 2 * f + 1]);
    if (a + 1 > size) return;
    for (int k = 0; k < rom[a] && a + 6 + 5 * k <= size; k++) {
        const uint8_t *p = rom + a + 1 + 5 * k;
        int y0 = (int8_t)p[0], w = (p[1] >> 2) + 1, h = (p[1] & 3) + 1, x0 = (int8_t)p[4];
        unsigned tw = (unsigned)(p[2] << 8 | p[3]), base = tw & 0x7FF;
        for (int py = 0; py < h * 8; py++)
            for (int px = 0; px < w * 8; px++) {
                int sx = (tw & 0x800) ? w * 8 - 1 - px : px, sy = (tw & 0x1000) ? h * 8 - 1 - py : py;
                int ti = (int)base + (sx / 8) * h + sy / 8, X = x0 + px + 32, Y = y0 + py + 32;
                if (X < 0 || X >= 64 || Y < 0 || Y >= 64 || sh_src[Y][X] >= 0 || ti >= ntiles) continue;
                sh_src[Y][X] = (int16_t)(ti * 64 + (sy % 8) * 8 + sx % 8);
                sh_img[Y][X] = (int8_t)tile_px(art + ti * 32, sy % 8, sx % 8);
            }
    }
    static int8_t fill[64][64];
    memcpy(fill, sh_img, sizeof fill);
    for (int Y = 1; Y < 63; Y++)
        for (int X = 1; X < 63; X++) {
            if (sh_img[Y][X] || sh_src[Y][X] < 0) continue;
            int up = sh_img[Y - 1][X], dn = sh_img[Y + 1][X], lf = sh_img[Y][X - 1], rt = sh_img[Y][X + 1], v = 0;
            if (lf && lf == rt) v = lf;                         /* inside a segment */
            else if (up && up == dn) v = up;
            else if ((lf && rt) || (up && dn)) {                /* on a boundary: the majority */
                int count[16] = { 0 }, best = 0;                /* of the 8 neighbours: the arc */
                for (int dy = -1; dy <= 1; dy++)
                    for (int dx = -1; dx <= 1; dx++)
                        if ((dx || dy) && sh_img[Y + dy][X + dx] > 0) count[sh_img[Y + dy][X + dx] & 15]++;
                for (int c = 1; c < 16; c++) if (count[c] > count[best]) best = c;
                v = best;
            }
            if (v) fill[Y][X] = (int8_t)v;
        }
    /* The contour: the bubble is an ellipse (46 x 42); the outermost row stays dithered with
     * the rules above (a hole there has a neighbour outside), which shows as a contour that
     * changes with the frame and the edge's colour. Inside the ellipse fitted to the frame's
     * pixels every hole takes its neighbours' majority; outside it nothing is drawn. */
    int x0 = 64, x1 = -1, y0 = 64, y1 = -1;
    for (int Y = 0; Y < 64; Y++)
        for (int X = 0; X < 64; X++)
            if (sh_img[Y][X]) { if (X < x0) x0 = X; if (X > x1) x1 = X; if (Y < y0) y0 = Y; if (Y > y1) y1 = Y; }
    if (x1 >= x0) {
        double cx = (x0 + x1) / 2.0, cy = (y0 + y1) / 2.0, rx = (x1 - x0) / 2.0 + 0.5, ry = (y1 - y0) / 2.0 + 0.5;
        sh_cx = cx; sh_cy = cy; sh_rx = rx; sh_ry = ry;
        static bool in[64][64];
        for (int Y = 0; Y < 64; Y++)
            for (int X = 0; X < 64; X++) {
                double dx = (X - cx) / rx, dy = (Y - cy) / ry;
                in[Y][X] = dx * dx + dy * dy <= 1.0 && sh_src[Y][X] >= 0;
                if (!in[Y][X]) fill[Y][X] = 0;
            }
        for (bool changed = true; changed;) {
            changed = false;
            for (int Y = 1; Y < 63; Y++)
                for (int X = 1; X < 63; X++) {
                    if (fill[Y][X] || !in[Y][X]) continue;
                    int count[16] = { 0 }, best = 0;
                    for (int dy = -1; dy <= 1; dy++)
                        for (int dx = -1; dx <= 1; dx++)
                            if ((dx || dy) && fill[Y + dy][X + dx] > 0) count[fill[Y + dy][X + dx] & 15]++;
                    for (int c = 1; c < 16; c++) if (count[c] > count[best]) best = c;
                    if (best) { fill[Y][X] = (int8_t)best; changed = true; }
                }
        }
    }
    for (int Y = 0; Y < 64; Y++)
        for (int X = 0; X < 64; X++) sh_hole[Y][X] = fill[Y][X] != sh_img[Y][X];   /* changed */
    memcpy(sh_img, fill, sizeof sh_img);
}

static void put_px(uint8_t *t, int r, int c, int v)
{
    uint8_t *b = &t[r * 4 + c / 2];
    *b = (uint8_t)((c & 1) ? (*b & 0xF0) | v : (*b & 0x0F) | v << 4);
}

static void shield_filled(const uint8_t *art, int ntiles, uint8_t *out)
{
    memcpy(out, art, (size_t)ntiles * 32);
    static bool done[64 * 64];
    memset(done, 0, sizeof done);
    if (ntiles > 64) return;
    for (int f = 1; f <= 3; f++) {
        shield_frame(art, ntiles, f);
        for (int Y = 0; Y < 64; Y++)
            for (int X = 0; X < 64; X++) {
                int sp = sh_src[Y][X];
                if (!sh_hole[Y][X] || sp < 0 || done[sp]) continue;
                put_px(out + sp / 64 * 32, sp / 8 % 8, sp % 8, sh_img[Y][X]);
                done[sp] = true;
            }
    }
}

/*
 * The shine sweeping (the shield's value "shine sweeping"): the game's 3 frames put the
 * white (the shine) in only 3 of the 7 bands. This draws frame 2 (symmetric: the bands,
 * left to right, 2 3 5 6 5 3 2) always (s1_transparency_frame0) and recolours its bands
 * each step: the shine on band k, the others by their distance d from it as the game's
 * frames have them (d 0..6: 6 5 3 2 3 5 6; frame 1 is the shine on band 5, frame 2 on 3), k
 * moving right to left a band every 2 frames: a turn in 12, as the original's. Frame 2's left half is its
 * pieces H-flipped, its bottom V-flipped: the same tiles, so each of the 4 is its own entry
 * (nmd_pack_select_flip) with the recoloured pattern.
 */
static int sweep_step = -1;                             /* the shine's position registered (k2), -1: none */
/*
 * k2: the shine's position in half bands (0-12). The bands of frame 2 are found per row
 * (where each of the 7 starts and ends), each pixel gets a continuous position L (its
 * band plus how far into it), and the colour is by_distance[|floor(L - k2 / 2)|]: at whole
 * bands (k2 even) exactly the game's bands; at half bands (the smooth sweep) boundaries in
 * the middle of them, along the same arcs: twice the segments.
 */
/*
 * "shine sweeping, uneven" (pattern >= 0): the boundaries between the 7 bands moved by up to
 * 0.3 of a band, differently on the left and the right (the segments no longer symmetric),
 * and another of 4 sets of moves at each turn of the shine (12 VBlanks), so the edges are
 * not in the same places from one sweep to the next: the steps blur. pattern < 0: the
 * game's bands (the other values).
 */
static const float uneven[4][6] = {
    {  0.30f, -0.20f,  0.15f, -0.25f,  0.20f, -0.10f },
    { -0.25f,  0.20f, -0.30f,  0.10f, -0.15f,  0.30f },
    {  0.10f,  0.30f, -0.20f,  0.25f, -0.30f,  0.15f },
    { -0.15f, -0.30f,  0.25f, -0.10f,  0.30f, -0.25f },
};

/* L (0-7, the bands' continuous position) with band i's boundaries at i + its offset. */
static float uneven_pos(float L, int pattern)
{
    if (pattern < 0) return L;
    float b[8];
    b[0] = 0; b[7] = 7;
    for (int i = 1; i < 7; i++) b[i] = (float)i + uneven[pattern & 3][i - 1];
    for (int i = 0; i < 7; i++)
        if (L < b[i + 1] || i == 6) return (float)i + (L - b[i]) / (b[i + 1] - b[i]);
    return L;
}

/* Palette line 0's colour i as the renderer shows it (0xAARRGGBB with alpha a). */
static uint32_t line0_argb(unsigned i, unsigned a)
{
    static const uint8_t level[8] = { 0, 36, 73, 109, 146, 182, 219, 255 };
    uint16_t c = nmd_cram()[i & 15];
    return (uint32_t)a << 24 | (uint32_t)level[(c >> 1) & 7] << 16 | (uint32_t)level[(c >> 5) & 7] << 8 |
           level[(c >> 9) & 7];
}

/* a and b mixed, m of b (0-1), alpha included. */
static uint32_t mix_argb(uint32_t a, uint32_t b, float m)
{
    uint32_t r = 0;
    for (int sh = 0; sh < 32; sh += 8) {
        float v = (float)((a >> sh) & 0xFF) * (1 - m) + (float)((b >> sh) & 0xFF) * m;
        r |= (uint32_t)(v + 0.5f) << sh;
    }
    return r;
}

/*
 * soft (the smooth values): instead of each band's colour index, a true-colour image per
 * tile (nmd_pack_image) with the colour and alpha blended across each boundary between two
 * bands (within 0.35 of a band on either side; the middle of a band keeps its colour), so
 * no hard edge is left (the author: the vertical lines in the middle of the character).
 * Colours from CRAM line 0 as it is when registered (every step), alphas from alpha[].
 */
/*
 * Prerendered: each step's entries (13 positions x 5 patterns x soft or not) are made once
 * and kept; later turns only register them again (the pack's entries change in place: no
 * lookup is redone). Made again when the colours (CRAM line 0) or the alphas change.
 */
#define SWEEP_MAX 36                                    /* 4 pieces of up to 9 tiles */
typedef struct {
    bool     ready;
    uint32_t stamp;                                     /* line 0's colours and the alphas */
    int      n;
    uint8_t  flip[SWEEP_MAX];
    uint16_t tile[SWEEP_MAX];
    uint8_t  repl[SWEEP_MAX][32];
    uint32_t img[SWEEP_MAX][64];
} sweep_step_t;
static sweep_step_t *sweep_cache;                       /* [13][5][2] */
static sweep_step_t *sweep_rec;                         /* being made: shield_sweep_make records here */

static uint32_t sweep_stamp(const uint8_t alpha[16])
{
    uint32_t h = 2166136261u;
    const uint16_t *cram = nmd_cram();
    for (int i = 0; i < 16; i++) { h = (h ^ cram[i]) * 16777619u; h = (h ^ alpha[i]) * 16777619u; }
    return h;
}

static void shield_sweep_make(const uint8_t *art, int ntiles, const uint8_t alpha[16], int k2, int pattern, bool soft);

static void shield_sweep(const uint8_t *art, int ntiles, const uint8_t alpha[16], int k2, int pattern, bool soft)
{
    if (!sweep_cache) sweep_cache = calloc(13 * 5 * 2, sizeof *sweep_cache);
    sweep_step_t *c = sweep_cache ? &sweep_cache[((k2 < 0 ? 0 : k2 > 12 ? 12 : k2) * 5 + pattern + 1) * 2 + soft] : NULL;
    uint32_t stamp = sweep_stamp(alpha);
    if (c && !(c->ready && c->stamp == stamp)) {
        c->n = 0;
        sweep_rec = c;
        shield_sweep_make(art, ntiles, alpha, k2, pattern, soft);
        sweep_rec = NULL;
        c->ready = true;
        c->stamp = stamp;
    } else if (!c) { shield_sweep_make(art, ntiles, alpha, k2, pattern, soft); return; }
    for (int i = 0; i < c->n; i++) {
        const uint8_t *key = art + c->tile[i] * 32;
        nmd_pack_select_flip(c->flip[i]);
        nmd_pack_alphas(key, 0, alpha);
        nmd_pack_pattern(key, 0, c->repl[i]);
        nmd_pack_image(key, 0, soft ? c->img[i] : NULL);
    }
    nmd_pack_select_flip(-1);
}

static void shield_sweep_make(const uint8_t *art, int ntiles, const uint8_t alpha[16], int k2, int pattern, bool soft)
{
    static const uint8_t by_distance[6] = { 6, 5, 3, 2, 3, 5 };   /* period 6 (d = 6: white) */
    shield_frame(art, ntiles, 2);
    static int8_t band[64][64];
    static float pos[64][64];
    for (int Y = 0; Y < 64; Y++) {
        int start[7], end[7];
        for (int b = 0; b < 7; b++) { start[b] = 64; end[b] = -1; }
        for (int X = 0; X < 64; X++) {
            int v = sh_img[Y][X], b = -1;
            if (v == 6) b = 3;
            else if (v == 2 || v == 3 || v == 5) {
                int i = v == 2 ? 0 : v == 3 ? 1 : 2;            /* 2 3 5 from the edge inwards */
                b = X < 32 ? i : 6 - i;
            }
            band[Y][X] = (int8_t)b;
            if (b >= 0) { if (X < start[b]) start[b] = X; if (X > end[b]) end[b] = X; }
        }
        for (int X = 0; X < 64; X++) {
            int b = band[Y][X];
            pos[Y][X] = b < 0 ? 0 : uneven_pos((float)b + ((float)(X - start[b]) + 0.5f) / (float)(end[b] - start[b] + 1), pattern);
        }
    }
    /* soft: every pixel's colour on the 64 x 64 frame, then the contour antialiased: alpha
     * falling to nothing across the fitted ellipse's last 1.5 pixels (a feathered rim), the
     * pixels just outside it drawn with their inside neighbour's colour (the author: the edge looked
     * pixelated next to the blended bands). */
    static uint32_t full[64][64];
    static float cover[64][64];
    if (soft) {
        for (int Y = 0; Y < 64; Y++)
            for (int X = 0; X < 64; X++) {
                full[Y][X] = 0;
                int v = sh_img[Y][X];
                if (!v) continue;
                if (band[Y][X] < 0) { full[Y][X] = line0_argb((unsigned)v, alpha[v]); continue; }
                float u = pos[Y][X] - (float)k2 / 2.0f, fl = floorf(u);
                int d = (int)fl, c = by_distance[(d < 0 ? -d : d) % 6];
                uint32_t argb = line0_argb((unsigned)c, alpha[c]);
                float tt = u - fl - 0.5f, e = 0.5f - fabsf(tt);   /* e: to the nearest boundary */
                const float W = 0.35f;
                if (e < W) {
                    int dn = tt < 0 ? d - 1 : d + 1, cn = by_distance[(dn < 0 ? -dn : dn) % 6];
                    argb = mix_argb(argb, line0_argb((unsigned)cn, alpha[cn]), 0.5f * (1 - e / W));
                }
                full[Y][X] = argb;
            }
        for (int Y = 0; Y < 64; Y++)
            for (int X = 0; X < 64; X++) {
                /* A feathered rim: alpha falls from the ellipse's edge inwards over FEATHER
                 * pixels (the distance in pixels, approximated by the normalised radius times
                 * the smaller radius), half a pixel outside it to nothing. */
                const double FEATHER = 1.5;
                double f = 0;
                if (sh_rx > 0) {
                    double dx = (X - sh_cx) / sh_rx, dy = (Y - sh_cy) / sh_ry;
                    double inside = (1.0 - sqrt(dx * dx + dy * dy)) * (sh_rx < sh_ry ? sh_rx : sh_ry);
                    f = (inside + 0.5) / FEATHER;
                    f = f < 0 ? 0 : f > 1 ? 1 : f;
                }
                cover[Y][X] = (float)f;
            }
        static uint32_t grown[64][64];
        memcpy(grown, full, sizeof grown);
        for (int Y = 1; Y < 63; Y++)                    /* just outside: the inside neighbour's colour */
            for (int X = 1; X < 63; X++) {
                if (full[Y][X] || cover[Y][X] <= 0) continue;
                for (int k = 0; k < 8 && !grown[Y][X]; k++) {
                    static const int ddx[8] = { -1, 1, 0, 0, -1, 1, -1, 1 }, ddy[8] = { 0, 0, -1, 1, -1, -1, 1, 1 };
                    grown[Y][X] = full[Y + ddy[k]][X + ddx[k]];
                }
            }
        for (int Y = 0; Y < 64; Y++)
            for (int X = 0; X < 64; X++) {
                uint32_t c = grown[Y][X];
                unsigned al = (unsigned)((float)(c >> 24) * cover[Y][X] + 0.5f);
                full[Y][X] = (c & 0xFFFFFFu) | al << 24;
            }
    }
    size_t size;
    const uint8_t *rom = nmd_rom(&size);
    const uint32_t m = S1_Map_Shield;
    uint32_t a = m + (uint32_t)(rom[m + 4] << 8 | rom[m + 5]);
    for (int piece = 0; piece < rom[a] && piece < 4; piece++) {
        const uint8_t *p = rom + a + 1 + 5 * piece;
        int y0 = (int8_t)p[0], w = (p[1] >> 2) + 1, h = (p[1] & 3) + 1, x0 = (int8_t)p[4];
        unsigned tw = (unsigned)(p[2] << 8 | p[3]), base = tw & 0x7FF;
        static uint8_t repl[9][32];
        static uint32_t img[9][64];
        for (int t = 0; t < w * h && t < 9; t++) memcpy(repl[t], art + (base + (unsigned)t) * 32, 32);
        memset(img, 0, sizeof img);
        for (int py = 0; py < h * 8; py++)
            for (int px = 0; px < w * 8; px++) {
                int sx = (tw & 0x800) ? w * 8 - 1 - px : px, sy = (tw & 0x1000) ? h * 8 - 1 - py : py;
                int X = x0 + px + 32, Y = y0 + py + 32, t = (sx / 8) * h + sy / 8;
                if (X < 0 || X >= 64 || Y < 0 || Y >= 64 || t >= 9) continue;
                if (soft) img[t][(sy % 8) * 8 + sx % 8] = full[Y][X];
                if (!sh_img[Y][X]) { put_px(repl[t], sy % 8, sx % 8, 0); continue; }   /* outside the ellipse */
                if (band[Y][X] < 0) continue;
                int d = (int)floorf(pos[Y][X] - (float)k2 / 2.0f);
                put_px(repl[t], sy % 8, sx % 8, by_distance[(d < 0 ? -d : d) % 6]);
            }
        if (sweep_rec) {                                /* prerendering: kept, registered by the caller */
            for (int t = 0; t < w * h && t < 9 && (int)base + t < ntiles && sweep_rec->n < SWEEP_MAX; t++) {
                sweep_step_t *r = sweep_rec;
                r->flip[r->n] = (uint8_t)((tw >> 11) & 3);
                r->tile[r->n] = (uint16_t)(base + (unsigned)t);
                memcpy(r->repl[r->n], repl[t], 32);
                memcpy(r->img[r->n], img[t], sizeof img[t]);
                r->n++;
            }
            continue;
        }
        nmd_pack_select_flip((int)((tw >> 11) & 3));
        for (int t = 0; t < w * h && t < 9 && (int)base + t < ntiles; t++) {
            nmd_pack_alphas(art + (base + (unsigned)t) * 32, 0, alpha);
            nmd_pack_pattern(art + (base + (unsigned)t) * 32, 0, repl[t]);
            nmd_pack_image(art + (base + (unsigned)t) * 32, 0, soft ? img[t] : NULL);
        }
        nmd_pack_select_flip(-1);
    }
}

/* The sweep's entries neutral again (the shield's other values): each flip as any flip. */
static void shield_sweep_off(const uint8_t *art, int ntiles, const uint8_t alpha[16], const uint8_t *drawn)
{
    for (int f = 0; f < 4; f++) {
        nmd_pack_select_flip(f);
        for (int t = 18; t < 27 && t < ntiles; t++) {
            nmd_pack_alphas(art + t * 32, 0, alpha);
            nmd_pack_pattern(art + t * 32, 0, drawn + t * 32);
            nmd_pack_image(art + t * 32, 0, NULL);      /* the smooth sweep's images dropped */
        }
    }
    nmd_pack_select_flip(-1);
}

/*
 * The entries as the switches want them: registered at the first VBlank after one is on
 * (the ROM is loaded by then) and again whenever the menu changes one (off: the same keys
 * neutral, alpha 255 and no hblend). Called at every VBlank; nothing to do while nothing
 * changed (all off: returns at once, no bus access).
 */
/*
 * The waterfalls' "drops" (value 3): the body's tiles drawn from column signals
 * (nmd_pack_column_signal): 8 sequences of 32 rows in the game's order (8 9 A B, cycled by
 * the palette: the flow) with runs of 1-3 rows each, read at the plane's height, so they
 * continue across tiles; each pixel column of plane A moved by its own offset, at its own
 * speed (1/4 to 1 1/2 rows a frame on top of the palette's flow) from its own
 * height (the author: the speeds by column, no visible pattern; see waterfall_drops). The
 * feet too, but only their water and gaps: the grass stays.
 */
#define WF_TILES 16
static uint8_t wf_tile[WF_TILES][32], wf_full[WF_TILES][4][32];
static uint8_t wf_signal[8][32];
static void waterfall_signals(void)
{
    uint32_t h = 0x12345678u;
    for (int c = 0; c < 8; c++) {
        int colour = (int)(c & 3), r = 0;
        while (r < 32) {
            h ^= h << 13; h ^= h >> 17; h ^= h << 5;
            int run = 1 + (int)(h % 3);
            for (int k = 0; k < run && r < 32; k++) wf_signal[c][r++] = (uint8_t)(8 + colour);
            colour = (colour + 1) & 3;
        }
    }
}
static void waterfall_drops(unsigned t)
{
    /* Each pixel column's speed in sixteenths of a row a frame, 4-24 (1/4 to 1 1/2 rows,
     * 21 speeds; 4 speeds let a quarter of the columns move together: bands read as curves,
     * the author), a neighbour at least 4/16 apart; its starting height its own. */
    static uint8_t offs[512], speed[512], base[512];
    static bool ready;
    if (!ready) {
        uint32_t h = 0x2545F491u;
        for (unsigned x = 0; x < 512; x++) {
            int sp;
            do {
                h ^= h << 13; h ^= h >> 17; h ^= h << 5;
                sp = 4 + (int)(h % 21);
            } while (x > 0 && abs(sp - speed[x - 1]) < 4);
            speed[x] = (uint8_t)sp;
            base[x] = (uint8_t)((h >> 8) & 31);
        }
        ready = true;
    }
    for (unsigned x = 0; x < 512; x++)
        offs[x] = (uint8_t)((base[x] - t * speed[x] / 16) & 31);   /* down: read further up */
    nmd_pack_column_offsets(0, offs);
}

/*
 * The waterfalls' "falling drops" (value 4, after the author's reference, a "digital rain"):
 * the body made of drops (nmd_pack_streaks; the author did not want the pattern under them)
 * over a film: the flowing columns of "drops at different speeds" at alpha 130 (the author
 * asked for an animated film behind the drops, then more of it and the drops fainter; at
 * head 0x90 over film 150 they could no longer be seen: head 0xC8 (whiter), tail 0x30;
 * the top and feet: their own water at 130):
 * each
 * pixel column of plane A has 12, each falling at its own speed (2-5 px a frame) with its
 * own length (3-10 px: long, sparse ones looked like candles, the author), a light head and
 * a tail fading to blue; a drop that has fallen past the plane's height starts again at
 * the top with a new speed and length. Every waterfall tile (the animated top and the feet
 * too: drawn as "filled" they showed as squares) hides its water; the grass stays.
 */
#define DROPS 12
static void waterfall_rain(void)
{
    static uint32_t y[512][DROPS], speed[512][DROPS];   /* y in 1/16 px */
    static uint8_t len[512][DROPS];
    static uint16_t head[512 * DROPS];
    static uint8_t length[512 * DROPS];
    static uint32_t rng = 0x6C8E9CF5u;
    static bool ready;
    const uint32_t h16 = 256 * 16;                      /* GHZ's plane A: 256 px high */
#define RND() (rng ^= rng << 13, rng ^= rng >> 17, rng ^= rng << 5, rng)
    for (int x = 0; x < 512; x++)
        for (int k = 0; k < DROPS; k++) {
            if (!ready || y[x][k] >= h16 + (uint32_t)len[x][k] * 16) {
                speed[x][k] = 32 + RND() % 49;          /* 2-5 px a frame */
                len[x][k] = (uint8_t)(3 + RND() % 8);   /* 3-10 px */
                y[x][k] = ready ? 0 : RND() % h16;      /* at first spread over the plane */
            }
            y[x][k] += speed[x][k];
            head[x * DROPS + k] = (uint16_t)((y[x][k] / 16) % 256);
            length[x * DROPS + k] = len[x][k];
        }
#undef RND
    ready = true;
    nmd_pack_streak_state(0, DROPS, head, length);
}

/*
 * The Buzz Bombers' wings (the author): dithered, a checkerboard of one colour (palette line
 * 0: 7 with the wings up, Nem_Buzz tiles 26-30; 8 down, tiles 31-35; each frame's wings are
 * two pieces side by side, 3 + 2 tiles, one 40 x 8 strip). With "see-through" the holes
 * between wing pixels (a wing pixel on both sides, across or up and down, in the strip) are
 * filled with the wing's colour and that colour gets an alpha: a translucent wing instead of
 * a checkerboard. Off: the same keys neutral (the tiles as they are, opaque).
 */
static void buzz_wings(bool on)
{
    static uint8_t art[64 * 32];
    static int n = -1;
    if (n < 0) n = s1_nemesis_tiles(NEM_BUZZ, art, 64);
    if (n < 36) return;
    static const int first[2] = { 26, 31 }, colour[2] = { 7, 8 };
    for (int w = 0; w < 2; w++) {
        int strip[8][40];
        for (int y = 0; y < 8; y++)
            for (int x = 0; x < 40; x++) strip[y][x] = tile_px(art + (first[w] + x / 8) * 32, y, x % 8);
        uint8_t out[5][32];
        for (int t = 0; t < 5; t++) memcpy(out[t], art + (first[w] + t) * 32, 32);
        int c = colour[w];
        for (int y = 0; y < 8; y++)
            for (int x = 0; x < 40; x++) {
                if (strip[y][x]) continue;
                bool across = x > 0 && x < 39 && strip[y][x - 1] == c && strip[y][x + 1] == c;
                bool updown = y > 0 && y < 7 && strip[y - 1][x] == c && strip[y + 1][x] == c;
                if (on && (across || updown)) put_px(out[x / 8], y, x % 8, c);
            }
        uint8_t alpha[16];
        for (int k = 0; k < 16; k++) alpha[k] = on && k == c ? 140 : 255;
        for (int t = 0; t < 5; t++) {
            const uint8_t *key = art + (first[w] + t) * 32;
            nmd_pack_alphas(key, -1, alpha);
            nmd_pack_pattern(key, -1, out[t]);
        }
    }
}

/*
 * The springs' caps (the author: their gradient smooth). Nem_HSpring / Nem_VSpring: the cap's
 * shades (colours 6, A, C, D, E) are dithered (checkerboards and alternating rows between
 * two shades). With "smooth" each tile becomes a true-colour image (nmd_pack_image) in which
 * a cap pixel is the weighted 3 x 3 average (1 2 1 / 2 4 2 / 1 2 1) of the cap pixels around
 * it in its tile: the dither turned into the shade between; the coil and everything else as
 * drawn. For the springs' palette lines (0: red, 1: yellow) with their colours in CRAM as
 * they are, made again when those lines change (another zone's palette).
 */
#define NEM_HSPRING 0x03A80Au
#define NEM_VSPRING 0x03A90Cu
static uint32_t springs_stamp;                          /* CRAM lines 0-1 the images were made with */
static uint32_t cram_lines_stamp(void)
{
    uint32_t h = 2166136261u;
    const uint16_t *cram = nmd_cram();
    for (int i = 0; i < 32; i++) h = (h ^ cram[i]) * 16777619u;
    return h;
}
static uint32_t cram_argb(unsigned line, unsigned i)
{
    static const uint8_t level[8] = { 0, 36, 73, 109, 146, 182, 219, 255 };
    uint16_t c = nmd_cram()[(line * 16 + i) & 63];
    return 0xFF000000u | (uint32_t)level[(c >> 1) & 7] << 16 | (uint32_t)level[(c >> 5) & 7] << 8 | level[(c >> 9) & 7];
}
/* Colour i of line 0 as the level shows it at rest: Sonic's palette as the game loads it
 * (s1_sonic_palette), the same in every level. Not CRAM, which during a fade (from black
 * at a new act, to white into a special stage, back from it) holds colours on their way,
 * nor the fade's target, not loaded yet while the title card is up. */
static uint32_t rest_argb(unsigned i)
{
    static const uint8_t level[8] = { 0, 36, 73, 109, 146, 182, 219, 255 };
    const uint8_t *pal = s1_sonic_palette();
    unsigned c = (unsigned)pal[2 * (i & 15)] << 8 | pal[2 * (i & 15) + 1];
    return 0xFF000000u | (uint32_t)level[(c >> 1) & 7] << 16 | (uint32_t)level[(c >> 5) & 7] << 8 | level[(c >> 9) & 7];
}
static void springs_soft(bool on)
{
    static uint8_t art[2][32 * 32];
    static int n[2] = { -1, -1 };
    static const uint32_t at[2] = { NEM_HSPRING, NEM_VSPRING };
    for (int a = 0; a < 2; a++) {
        if (n[a] < 0) n[a] = s1_nemesis_tiles(at[a], art[a], 32);
        for (int t = 0; t < n[a]; t++) {
            const uint8_t *key = art[a] + t * 32;
            static const uint8_t blank[32];
            if (!memcmp(key, blank, 32)) continue;
            for (unsigned line = 0; line < 2; line++) {
                if (!on) { nmd_pack_image(key, (int)line, NULL); continue; }
                uint32_t img[64];
                for (int r = 0; r < 8; r++)
                    for (int c = 0; c < 8; c++) {
                        int v = tile_px(key, r, c);
                        bool cap = v == 6 || v == 10 || v == 12 || v == 13 || v == 14;
                        if (!v) { img[r * 8 + c] = 0; continue; }
                        if (!cap) { img[r * 8 + c] = cram_argb(line, (unsigned)v); continue; }
                        unsigned sum[3] = { 0, 0, 0 }, wsum = 0;
                        for (int dr = -1; dr <= 1; dr++)
                            for (int dc = -1; dc <= 1; dc++) {
                                int rr = r + dr, cc = c + dc;
                                if (rr < 0 || rr > 7 || cc < 0 || cc > 7) continue;
                                int u = tile_px(key, rr, cc);
                                if (!(u == 6 || u == 10 || u == 12 || u == 13 || u == 14)) continue;
                                unsigned wgt = (dr ? 1u : 2u) * (dc ? 1u : 2u);
                                uint32_t col = cram_argb(line, (unsigned)u);
                                sum[0] += (col >> 16 & 0xFF) * wgt; sum[1] += (col >> 8 & 0xFF) * wgt; sum[2] += (col & 0xFF) * wgt;
                                wsum += wgt;
                            }
                        img[r * 8 + c] = 0xFF000000u | (sum[0] / wsum) << 16 | (sum[1] / wsum) << 8 | sum[2] / wsum;
                    }
                nmd_pack_image(key, (int)line, img);
            }
        }
    }
    springs_stamp = cram_lines_stamp();
}

/*
 * The place as Sonic 1 shows it (nmd_game.place_image, for the host's menu): the level's
 * title card at rest, from the ROM: Nem_TitleCard's art, Map_Card's frames (the zone's
 * name, "ZONE" 6, "ACT n" 7-9, the oval $A; Final Zone's name $B, no act) placed where
 * Card_ItemData (y) and Card_ConData (each zone's final x) leave them, in line 0 at rest;
 * cropped to what is drawn. Only in a level (and the demos).
 */
#define NEM_TITLECARD 0x039204u
#define MAP_CARD      0x00D074u
#define CARD_ITEMDATA 0x00CAC2u
#define CARD_CONDATA  0x00CAD2u
bool s1_place_image(uint32_t *argb, int max_w, int max_h, int *w, int *h, int *text_y, int *text_h)
{
    const uint8_t *ram = nmd_ram();
    unsigned mode = ram[S1_v_gamemode & 0xFFFF] & 0x7F, z = ram[S1_v_zone & 0xFFFF], act = ram[S1_v_act & 0xFFFF];
    if ((mode != 0x0C && mode != 0x08) || z > 5) return false;
    static uint8_t art[160 * 32];
    static int n = -1;
    if (n < 0) n = s1_nemesis_tiles(NEM_TITLECARD, art, 160);
    if (n <= 0) return false;

    size_t size;
    const uint8_t *rom = nmd_rom(&size);
#define W16(a) ((unsigned)rom[(a)] << 8 | rom[(a) + 1])
    int conf = z, name = (int)z, act_frame = 7 + (int)(act > 2 ? 2 : act);
    if (z == 1 && act == 3) { conf = 5; name = 5; act_frame = 9; }      /* Scrap Brain 3 (in Labyrinth's slot) */
    if (z == 5 && act == 2) { conf = 6; name = 0xB; act_frame = -1; }   /* Final Zone: no act */
    const int frames[4] = { name, 6, act_frame, 0xA };
    enum { CW = 320, CH = 160, OX = 0, OY = 0x80 };     /* sprite space x 0-319, y $80-$11F */
    static uint8_t idx[CH][CW];
    memset(idx, 0, sizeof idx);
    /* the oval first (behind), then the act, "ZONE", the name (drawn over it, as the
     * card's objects' priority leaves them) */
    for (int item = 3; item >= 0; item--) {
        int f = frames[item];
        if (f < 0) continue;
        int y0 = (int)W16(CARD_ITEMDATA + 4 * (unsigned)item), x0 = (int)W16(CARD_CONDATA + 16 * (unsigned)conf + 4 * (unsigned)item + 2);
        unsigned m = MAP_CARD + W16(MAP_CARD + 2 * (unsigned)f);
        unsigned pieces = rom[m];
        for (unsigned k = 0; k < pieces; k++) {
            const uint8_t *p = rom + m + 1 + 5 * k;
            int py = y0 + (int8_t)p[0], px = x0 + (int8_t)p[4], pw = ((p[1] >> 2) & 3) + 1, ph = (p[1] & 3) + 1;
            unsigned tw = (unsigned)(p[2] << 8 | p[3]), base = tw & 0x7FF;
            for (int ty = 0; ty < ph * 8; ty++)
                for (int tx = 0; tx < pw * 8; tx++) {
                    int sx = (tw & 0x800) ? pw * 8 - 1 - tx : tx, sy = (tw & 0x1000) ? ph * 8 - 1 - ty : ty;
                    unsigned t = base + (unsigned)((sx / 8) * ph + sy / 8);
                    if ((int)t >= n) continue;
                    int v = tile_px(art + t * 32, sy % 8, sx % 8);
                    int X = px + tx - 0x80 - OX, Y = py + ty - OY;
                    if (v && X >= 0 && X < CW && Y >= 0 && Y < CH) idx[Y][X] = (uint8_t)v;
                }
        }
    }
#undef W16
#define W16C(a) ((unsigned)rom[(a)] << 8 | rom[(a) + 1])
    int xa = CW, xb = -1, ya = CH, yb = -1;
    for (int y = 0; y < CH; y++)
        for (int x = 0; x < CW; x++)
            if (idx[y][x]) { if (x < xa) xa = x; if (x > xb) xb = x; if (y < ya) ya = y; if (y > yb) yb = y; }
    if (xb < 0 || xb - xa + 1 > max_w || yb - ya + 1 > max_h) return false;
    *w = xb - xa + 1;
    *h = yb - ya + 1;
    /* the main text: the name's and "ZONE"'s rows (16 each, at Card_ItemData's y - 8) */
    *text_y = (int)W16C(CARD_ITEMDATA) - 8 - OY - ya;
    *text_h = (int)W16C(CARD_ITEMDATA + 4) + 8 - ((int)W16C(CARD_ITEMDATA) - 8);   /* the name's top to ZONE's bottom */
    for (int y = 0; y < *h; y++)
        for (int x = 0; x < *w; x++) {
            int v = idx[ya + y][xa + x];
            argb[y * *w + x] = v ? rest_argb((unsigned)v) : 0;
        }
#undef W16C
    return true;
}

/*
 * The counters for a savestate slot (nmd_game.counters): the lives (Nem_Lives' Sonic head,
 * 2 x 2 tiles, as the HUD's) and the continues (Nem_MiniSonic's Sonic from tile $12, as
 * the continue screen's, its top 16 rows: the same size), in line 0 at rest; v_lives,
 * v_continues. Line 0 at rest (rest_argb).
 */
#define NEM_LIVES     0x039908u
#define NEM_MINISONIC 0x03B64Au
static void icon_from(const uint8_t *art, unsigned first, int tw, int th, int rows, nmd_counter *c)
{
    c->w = tw * 8;
    c->h = rows;                                        /* the top rows only */
    for (int y = 0; y < c->h; y++)
        for (int x = 0; x < c->w; x++) {
            int v = tile_px(art + (first + (unsigned)((x / 8) * th + y / 8)) * 32, y % 8, x % 8);
            c->icon[y * c->w + x] = v ? rest_argb((unsigned)v) : 0;
        }
}

/* The lives' head without its box: the white (6) and black (1) reached from the icon's
 * edges become transparent (the eyes' whites, inside, stay). */
static void icon_clear_box(nmd_counter *c, const uint8_t *art, unsigned first, int th)
{
    enum { MW = 16, MH = 24 };
    static uint8_t v[MH][MW], seen[MH][MW];
    int sx[MW * MH], sy[MW * MH], n = 0;
    memset(seen, 0, sizeof seen);
    for (int y = 0; y < c->h; y++)
        for (int x = 0; x < c->w; x++) {
            v[y][x] = (uint8_t)tile_px(art + (first + (unsigned)((x / 8) * th + y / 8)) * 32, y % 8, x % 8);
            if ((x == 0 || y == 0 || x == c->w - 1 || y == c->h - 1) && (v[y][x] == 1 || v[y][x] == 6)) {
                sx[n] = x; sy[n] = y; n++; seen[y][x] = 1;
            }
        }
    while (n > 0) {
        n--;
        int x = sx[n], y = sy[n];
        c->icon[y * c->w + x] = 0;
        static const int dx[4] = { 1, -1, 0, 0 }, dy[4] = { 0, 0, 1, -1 };
        for (int k = 0; k < 4; k++) {
            int X = x + dx[k], Y = y + dy[k];
            if (X < 0 || Y < 0 || X >= c->w || Y >= c->h || seen[Y][X] || (v[Y][X] != 1 && v[Y][X] != 6)) continue;
            seen[Y][X] = 1;
            sx[n] = X; sy[n] = Y; n++;
        }
    }
}
int s1_counters(nmd_counter *out, int max)
{
    static uint8_t lives[16 * 32], mini[40 * 32];
    static int nl = -1, nm = -1;
    if (nl < 0) nl = s1_nemesis_tiles(NEM_LIVES, lives, 16);
    if (nm < 0) nm = s1_nemesis_tiles(NEM_MINISONIC, mini, 40);
    const uint8_t *ram = nmd_ram();
    int n = 0;
    if (n < max && nl >= 4) {
        icon_from(lives, 0, 2, 2, 16, &out[n]);
        icon_clear_box(&out[n], lives, 0, 2);           /* the head alone */
        out[n++].value = ram[S1_v_lives & 0xFFFF];
    }
    /* the continues: the mini Sonic's top 16 rows (head and shoulders), as big as the
     * lives' head */
    if (n < max && nm >= 0x18) { icon_from(mini, 0x12, 2, 3, 16, &out[n]); out[n++].value = ram[S1_v_continues & 0xFFFF]; }
    return n;
}

/*
 * The status for the host's menu (nmd_game.status_image): the lives counter as the HUD
 * draws it, from VRAM as it is (its digits are the game's now): the head, 2 x 2 tiles at
 * $7D4, then "SONIC" and the count, 4 x 2 tiles at $7D8, line 0 at rest (rest_argb). In a level only.
 */
bool s1_status_image(uint32_t *argb, int max_w, int max_h, int *w, int *h)
{
    const uint8_t *ram = nmd_ram();
    unsigned mode = ram[S1_v_gamemode & 0xFFFF] & 0x7F;
    if ((mode != 0x0C && mode != 0x08) || max_w < 48 || max_h < 16) return false;
    const uint8_t *vram = nmd_vram();
    *w = 48;
    *h = 16;
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 48; x++) {
            unsigned tile = x < 16 ? 0x7D4 + (unsigned)((x / 8) * 2 + y / 8) : 0x7D8 + (unsigned)(((x - 16) / 8) * 2 + y / 8);
            int v = tile_px(vram + tile * 32, y % 8, x % 8);
            argb[y * 48 + x] = v ? rest_argb((unsigned)v) : 0;
        }
    return true;
}

static int tr_applied = -1;                             /* the switches registered (a key) */
void s1_transparency_sync(void)
{
    static unsigned ticks;                              /* VBlanks: the sweep's steps */
    /* The shield copies Sonic's status, so it is drawn mirrored while he faces left: the
     * game's shine always goes from his front to his back. The sweep's entries are fixed
     * to the screen's halves (by flip), so its direction follows his facing. */
    /* Read off the bus (nmd_ram): a mod's look at the game makes no traced access, so
     * with every mod off the run is the verified C's, access for access. */
    const uint8_t *ram = nmd_ram();
    bool facing_left = (ram[(S1_v_player + 0x22) & 0xFFFF] & 1) != 0;   /* obStatus bit 0 */
    bool paused = (ram[S1_f_pause & 0xFFFF] | ram[(S1_f_pause + 1) & 0xFFFF]) != 0;
    /* The shine's position in half bands: "sweeping" 12, 10 .. 2 (a band every 2 VBlanks),
     * "smooth" 12, 11 .. 1 (half a band every VBlank); a turn in 12 VBlanks either way, as
     * the game's. Facing left mirrored (12 - k2): from his front to his back. */
    int k2 = -1;
    if (tr_shield >= 5 && !paused) ticks++;   /* the game's pause holds the shine too */
    if (tr_shield == 5) k2 = 12 - 2 * (int)(ticks / 2 % 6);
    else if (tr_shield >= 6) k2 = 12 - (int)(ticks % 12);
    if (k2 >= 0 && facing_left) k2 = 12 - k2;
    int pattern = tr_shield == 7 ? (int)(ticks / 12 % 4) : -1;   /* uneven: another at each turn */
    int step = k2 < 0 ? -1 : k2 + 16 * (pattern + 1);
    int want = tr_shield | tr_waterfalls << 5 | tr_wings << 8 | tr_shield_light << 9 | tr_springs << 10;
    if (want == tr_applied) {                           /* the animations' next frames only */
        /* Only while a shield is there (v_shield): the sweep's images cost ~2 ms a frame. */
        bool shield_on = ram[S1_v_shield & 0xFFFF] != 0;
        if (step >= 0 && step != sweep_step && shield_on) {
            static uint8_t art[64 * 32];
            static uint8_t alpha[16];
            static int n = -1;
            if (n < 0) n = s1_nemesis_tiles(NEM_SHIELD, art, 64);   /* the ROM's art: decoded once */
            for (int c = 0; c < 16; c++) alpha[c] = sweep_alpha(c);
            shield_sweep(art, n, alpha, k2, pattern, tr_shield >= 6);
            sweep_step = step;
        }
        if (tr_waterfalls == 3 || tr_waterfalls == 4) {   /* the flowing columns (4: the film) */
            static unsigned wf_ticks;
            if (!paused) waterfall_drops(++wf_ticks);
        }
        if (tr_waterfalls == 4 && !paused) waterfall_rain();
        if (tr_springs && cram_lines_stamp() != springs_stamp) springs_soft(true);   /* another palette */
        return;
    }
    if (want == 0 && tr_applied < 0) return;
    tr_applied = want;
    static uint8_t tiles[512 * 32];                   /* Nem_GHZ_1st: 461 tiles */
    static const uint32_t art[] = { NEM_SHIELD };
    /* The segments' alphas, by colour (palette line 0): 2 the outer crescents (dark blue),
     * 3 the middle ones, 5 the inner ones (light blue), 6 the eye (white); the shield's
     * segments filled (see shield_filled). */
    /*                                0  1    2    3  4    5    6 */
    static const uint8_t tone[1][7] = { { 0, 0, 110,  90, 0,  80, 150 } };
    /* The shield's level 4: the bubble as "strong", the shine as "normal". */
    static const uint8_t marked[7] = { 0, 0, 165, 135, 0, 120, 150 };
    const int level[1] = { tr_shield };
    for (unsigned a = 0; a < 1; a++) {
        uint8_t alpha[16];
        for (int c = 0; c < 16; c++) {
            unsigned v = c < 7 ? tone[a][c] : 255;
            if (a == 0 && level[a] >= 4) v = c < 7 ? (level[a] >= 5 ? sweep_alpha(c) : marked[c]) : 255;   /* 5-7: the sweep's */
            else v = v * tr_scale[level[a] & 3] / 128;
            alpha[c] = (uint8_t)(v > 255 || !level[a] ? 255 : v);
        }
        int n = s1_nemesis_tiles(art[a], tiles, 512);
        static uint8_t filled[64 * 32];
        if (a == 0 && n <= 64) shield_filled(tiles, n, filled);
        for (int i = 0; i < n; i++) {
            static const uint8_t blank[32];
            if (!memcmp(tiles + i * 32, blank, 32)) continue;   /* nothing to blend */
            nmd_pack_alphas(tiles + i * 32, 0, alpha);          /* palette line 0, as the objects */
            if (a == 0)                                         /* the shield: segments filled */
                nmd_pack_pattern(tiles + i * 32, 0, level[a] ? filled + i * 32 : tiles + i * 32);
        }
        if (a == 0 && n <= 64) {                                /* the sweep's flipped entries */
            if (level[a] >= 5) { shield_sweep(tiles, n, alpha, 12, -1, level[a] >= 6); sweep_step = 12; }
            else shield_sweep_off(tiles, n, alpha, level[a] ? filled : tiles);
        }
    }
    /*
     * The foreground waterfalls: "TV" blends their columns (hblend); "filled" fills the empty
     * columns and makes the water see-through. Their water is colours 8-B (palette line 2,
     * cycled by the game: the water flows), 2 rows each, a column every other one, each at
     * its own height; the grass at their feet E / F. A hole between two water pixels takes
     * a neighbour column's colours at another height (the same pattern, 2-6 rows away; 1
     * made diagonal pairs with the neighbour), chosen per variant (a cell picks one by its
     * place, so the tiles do not repeat their look across the waterfall), so the filled
     * columns flow too; then 8-B at an alpha, the grass opaque. The animated
     * top (Art_GhzWater) is not dithered: only the alpha.
     */
    buzz_wings(tr_wings != 0);
    springs_soft(tr_springs != 0);
    unsigned fg = tr_waterfalls == 1 ? NMD_PACK_PLANE_A : 0;
    uint8_t wf_alpha[16];
    for (int c = 0; c < 16; c++) wf_alpha[c] = tr_waterfalls >= 2 && c >= 8 && c <= 11 ? 150 : 255;
    int n = s1_nemesis_tiles(NEM_GHZ_2ND, tiles, 512);
    static const int fg_tiles[] = { 123, 124, 125, 126, 127, 128, 129, 130, 158, 159, 160, 161, 281, 282, 283, 284 };
    for (unsigned i = 0; i < sizeof fg_tiles / sizeof *fg_tiles; i++) {
        if (fg_tiles[i] >= n) continue;
        const uint8_t *t = tiles + fg_tiles[i] * 32;
        /* 4 variants (cells pick one by place: nmd_pack_pattern_variants), each hole column
         * taking its left or right neighbour at a pseudo-random height, 2-6 rows away: a
         * fixed shift repeated the tiles' look across the waterfall (the author). */
        uint8_t (*full)[32] = wf_full[i];
        memcpy(wf_tile[i], t, 32);
        bool body = fg_tiles[i] <= 124 || (fg_tiles[i] >= 127 && fg_tiles[i] <= 128) ||
                    (fg_tiles[i] >= 158 && fg_tiles[i] <= 161);   /* water only, no grass */
        for (int v = 0; v < 4; v++) {
            memcpy(full[v], t, 32);
            if (tr_waterfalls < 2) continue;
            uint8_t base[32];                           /* the body's water columns each moved */
            memcpy(base, t, 32);                        /* by its own height (the flow is the */
            if (body)                                   /* palette's: they still flow) */
                for (int c = 0; c < 8; c++) {
                    int rot = (int)(((uint32_t)(fg_tiles[i] * 977 + v * 31 + c * 13) * 2246822519u) >> 29);
                    for (int r = 0; r < 8; r++) put_px(base, r, c, tile_px(t, (r + rot) & 7, c));
                }
            memcpy(full[v], base, 32);
            t = base;
            for (int c = 0; c < 8; c++) {
                uint32_t h = (uint32_t)(fg_tiles[i] * 131 + v * 17 + c * 7) * 2654435761u;
                int shift = 2 + (int)(h >> 16) % 5;             /* 2-6 */
                bool from_right = (h >> 24) & 1;
                for (int r = 0; r < 8; r++) {
                    if (tile_px(t, r, c)) continue;
                    int lf = c > 0 ? tile_px(t, r, c - 1) : -1, rt = c < 7 ? tile_px(t, r, c + 1) : -1;
                    bool water_l = lf >= 8 && lf <= 11, water_r = rt >= 8 && rt <= 11;
                    if (!((water_l || lf < 0) && (water_r || rt < 0)) || (lf < 0 && rt < 0)) continue;
                    bool right = water_r && (from_right || !water_l);
                    int sc = right ? c + 1 : c - 1, sv = tile_px(t, (r + shift) & 7, sc);
                    if (sv >= 8 && sv <= 11) put_px(full[v], r, c, sv);
                }
            }
            t = tiles + fg_tiles[i] * 32;
        }
        nmd_pack_hblend(t, -1, fg);
        bool drops_only = tr_waterfalls == 4;               /* every waterfall tile: no squares */
        static const uint8_t film[16] = { 255, 255, 255, 255, 255, 255, 255, 255, 130, 130, 130, 130, 255, 255, 255, 255 };
        nmd_pack_alphas(t, -1, drops_only ? film : wf_alpha);   /* the drops' film: the water faint */
        nmd_pack_pattern_variants(t, -1, 4, (const uint8_t (*)[32])full);
        bool body_tile = fg_tiles[i] <= 124 || (fg_tiles[i] >= 127 && fg_tiles[i] <= 128) ||
                         (fg_tiles[i] >= 158 && fg_tiles[i] <= 161);
        if (tr_waterfalls == 3 || tr_waterfalls == 4) {   /* the column signals (4: the film) */
            waterfall_signals();
            nmd_pack_column_signal(t, -1, (const uint8_t (*)[32])wf_signal);
            /* the feet: the water and its gaps flow too, the grass (E / F) stays (the author:
             * the animation did not reach the bottom) */
            if (!body_tile) nmd_pack_column_signal_mask(t, -1, (uint16_t)(1u << 0 | 0x0F00u));
        } else nmd_pack_column_signal(t, -1, NULL);
        if (tr_waterfalls == 4) nmd_pack_streaks(t, -1, 0xC8F4FAFFu, 0x306090F0u);   /* the drops (not over the grass) */
        else nmd_pack_streaks(t, -1, 0, 0);
    }
    /* The waterfall's continuations over the ground (Nem_GHZ_2nd 162-177: water columns,
     * colours 8-B, every other column, the ground's grass and checkerboard between, no gaps
     * to fill; the author: the same mod as the waterfall): blended across columns as on a TV
     * in every value (the water over the ground), its water flowing with the drops (3, 4). */
    for (int i = 162; i <= 177 && i < n; i++) {
        const uint8_t *t = tiles + i * 32;
        nmd_pack_hblend(t, -1, tr_waterfalls ? NMD_PACK_PLANE_A | NMD_PACK_PLANE_B : 0);
        if (tr_waterfalls == 3 || tr_waterfalls == 4) {
            nmd_pack_column_signal(t, -1, (const uint8_t (*)[32])wf_signal);
            nmd_pack_column_signal_mask(t, -1, 0x0F00);         /* the water only */
        } else nmd_pack_column_signal(t, -1, NULL);
    }
    size_t size;
    const uint8_t *rom = nmd_rom(&size);
    static const uint8_t water_none[16] = { 255, 255, 255, 255, 255, 255, 255, 255, 130, 130, 130, 130, 255, 255, 255, 255 };
    for (unsigned i = 0; i < 16 && ART_GHZWATER + (i + 1) * 32 <= size; i++) {
        nmd_pack_hblend(rom + ART_GHZWATER + i * 32, -1, fg);
        nmd_pack_alphas(rom + ART_GHZWATER + i * 32, -1, tr_waterfalls == 4 ? water_none : wf_alpha);
        nmd_pack_streaks(rom + ART_GHZWATER + i * 32, -1, tr_waterfalls == 4 ? 0xC8F4FAFFu : 0, tr_waterfalls == 4 ? 0x306090F0u : 0);
    }
}

/* After AnimateSprite: frame 0 (the blink) replaced by the object's last visible frame. */
void s1_transparency_frame0(uint32_t a0)
{
    static uint8_t last[128];                           /* by object slot ($40 bytes each) */
    unsigned slot = ((a0 - 0xFFD000u) >> 6) & 127;
    if (!tr_shield || m68k_rd8(a0 + 0x1C)) return;     /* obAnim: 0 the shield (not the stars) */
    if (tr_shield >= 5) { m68k_wr8(a0 + 0x1A, 2); return; }   /* the sweep: frame 2 */
    uint8_t f = m68k_rd8(a0 + 0x1A);                    /* obFrame */
    if (f) last[slot] = f;
    else if (last[slot]) m68k_wr8(a0 + 0x1A, last[slot]);
}

/*
 * The options the host's menu lists (nmd_game.options): every mod, changed while playing.
 * - widescreen: the engine's width at once; the level's planes drawn again for it at the
 *   next VBlank (LoadTilesFromStart, in levels: the strips only draw what scrolls in).
 * - fixbugs: at once (a fix in the middle of what it fixes, e.g. a moving object, may
 *   show the original's behaviour one last time).
 * - input-early: at once; turning it off, the read already deferred is still made.
 * - the transparencies (the shield's values, the waterfalls'): entries re-registered.
 */
void s1_mods_vblank(void)
{
    if (wide_auto && nmd_get_fit_width()) apply_width((int)nmd_get_fit_width());   /* the window changed */
    if (wide_redraw) {
        /* Only in a level that is running ($0C; not $8C, the level loading, when the title or
         * the previous screen is still shown: that drew the level's planes over the title as
         * it faded). Anywhere else nothing to do: a level's start draws them at the width. */
        if (m68k_rd8(S1_v_gamemode) == 0x0C) abi_LoadTilesFromStart();   /* registers: the interrupt saved them */
        wide_redraw = false;
    }
}

/* Widescreen: off, auto (the width that fills the window, nmd_get_fit_width, followed as it
 * changes: s1_mods_vblank), or a width. */
static const int widths[] = { 320, 0, 352, 384, 400, 416, 448, 480 };
static const char *const width_names[] = { "off (320)", "auto", "352", "384", "400", "416", "448", "480" };
enum { WIDTHS = sizeof widths / sizeof *widths };
static void apply_width(int w)
{
    if (w <= 320) w = 0;
    if ((unsigned)w == nmd_get_width()) return;
    nmd_set_width((unsigned)w);
    wide_sides(w);
    if (!s1_wide_side) nmd_wide_blank(0, 0);
    wide_redraw = s1_wide_side != 0;
}
static int get_width(void)
{
    if (wide_auto) return 1;
    unsigned w = nmd_get_width();
    for (int i = 2; i < WIDTHS; i++) if ((unsigned)widths[i] == w) return i;
    return 0;
}
static void set_width(int v)
{
    wide_auto = v == 1;
    apply_width(wide_auto ? (int)nmd_get_fit_width() : widths[v]);
}
static const char *const ends_names[] = { "black", "filled" };
static int get_ends(void) { return s1_wide_fill; }
static void set_ends(int v) { s1_wide_fill = v != 0; wide_redraw = s1_wide_side != 0; if (!v) return; nmd_wide_blank(0, 0); }
static const char *const hud_names[] = { "screen edge", "original place" };
static int get_hud(void) { return s1_wide_hud_view; }
static void set_hud(int v) { s1_wide_hud_view = v != 0; }
static int get_fixbugs(void) { return s1_fixbugs; }
static void set_fixbugs(int v) { s1_fixbugs = v != 0; }
static int get_input_early(void) { return s1_input_early; }
static void set_input_early(int v) { s1_input_early = v != 0; }
static const char *const shield_names[] = { "off", "soft", "normal", "strong", "strong, normal shine", "shine sweeping", "shine sweeping, smooth",
                                            "shine sweeping, uneven", "shine sweeping, lighter",
                                            "shine sweeping, smooth, lighter", "shine sweeping, uneven, lighter" };
static int get_shield(void) { return tr_shield_light && tr_shield >= 5 ? tr_shield + 3 : tr_shield; }
static void set_shield(int v)
{
    if (v < 0 || v > 10) v = 0;
    tr_shield_light = v >= 8;
    tr_shield = v >= 8 ? v - 3 : v;
    tr_update();
    s1_transparency_sync();
}
static const char *const waterfall_names[] = { "off", "TV blend", "filled, see-through", "drops at different speeds", "falling drops" };
static int get_waterfalls(void) { return tr_waterfalls; }
static void set_waterfalls(int v) { tr_waterfalls = v < 0 || v > 4 ? 0 : v; tr_update(); s1_transparency_sync(); }

static const char *const wings_names[] = { "off", "see-through" };
static int get_springs(void) { return tr_springs; }
static void set_springs(int v) { tr_springs = v == 1; tr_update(); s1_transparency_sync(); }
static int get_wings(void) { return tr_wings; }
static void set_wings(int v) { tr_wings = v == 1; tr_update(); s1_transparency_sync(); }
static const char *const sonic_names[] = { "original", "Sonic 1 Definitive", "Sonic 1 Definitive, its colours" };
/* The option's note says whether the art is loaded (make up fetches it). */
static char sonic_note[160];
static void sonic_note_update(void)
{
    snprintf(sonic_note, sizeof sonic_note, "%s",
             s1_sonic_sprites_loaded() ? "Definitive: its image (SHC 2021)" :
#ifdef __EMSCRIPTEN__
             "No art loaded: choose the hack's ROM on the page"
#else
             "No art loaded: make up fetches it (needs GitHub access: gh, GITHUB_TOKEN or git's)"
#endif
             );
}
static bool sonic_available(int v) { return v == 0 || ((v == 1 || v == 2) && s1_sonic_sprites_loaded()); }
static int get_sonic(void) { sonic_note_update(); return s1_sonic_sprites; }
static void set_sonic(int v)
{
    /* A value whose art is not loaded is skipped, in the direction asked (the menu steps
     * by one: v one above the current value is a step right, wrapping around). */
    int cur = s1_sonic_sprites, dir = ((v - cur + 3) % 3) == 2 ? -1 : 1;
    v = ((v % 3) + 3) % 3;
    for (int i = 0; i < 3 && !sonic_available(v); i++) v = ((v + dir) % 3 + 3) % 3;
    s1_sonic_sprites = sonic_available(v) ? v : 0;
    s1_sonic_sprites_changed();
    sonic_note_update();
}

static int get_ss_smooth(void) { return s1_ss_smooth; }
static void set_ss_smooth(int v) { s1_ss_smooth = v != 0; }
static int get_spindash(void) { return s1_spindash; }
static void set_spindash(int v) { s1_spindash = v != 0; }

const nmd_option s1_options[] = {
    { "width", "Widescreen", width_names, WIDTHS, get_width, set_width,
      "Wider view of the levels (auto: as wide as the window); menus stay 320 wide in the middle", "Graphics" },
    { "wide-ends", "Level ends", ends_names, 2, get_ends, set_ends,
      "Widescreen past a level's start or end: its first / last part repeated, or black", "Graphics" },
    { "wide-hud", "Widescreen HUD", hud_names, 2, get_hud, set_hud,
      "Where the score, time and rings are shown in widescreen", "Graphics" },
    { "shield", "See-through shield", shield_names, 11, get_shield, set_shield,
      "Drawn every frame, blended, instead of flickering", "Mods" },
    { "waterfalls", "See-through waterfalls", waterfall_names, 5, get_waterfalls, set_waterfalls,
      "Green Hill's dithered waterfalls: blended as on a TV, or their gaps filled and see-through", "Mods" },
    { "wings", "See-through wings", wings_names, 2, get_wings, set_wings,
      "The Buzz Bombers' dithered wings filled and see-through", "Mods" },
    { "springs", "Smooth springs", NULL, 2, get_springs, set_springs,
      "The springs' dithered caps as smooth gradients", "Mods" },
    { "input-early", "Lower input latency", NULL, 2, get_input_early, set_input_early,
      "The pad is read when the frame starts, one frame sooner (not in demos)", "Mods" },
    { "fixbugs", "Fix bugs", NULL, 2, get_fixbugs, set_fixbugs,
      "The disassembly's FixBugs fixes (game, objects, sound driver, music data)", "Mods" },
    { "sonic-sprites", "Sonic's sprites", sonic_names, 3, get_sonic, set_sonic,
      sonic_note, "Mods" },
    { "spindash", "Spin dash", NULL, 2, get_spindash, set_spindash,
      "Sonic 2's: duck, press A / B / C to charge, let go of down to launch", "Mods" },
    { "ss-smooth", "Smooth special stage", NULL, 2, get_ss_smooth, set_ss_smooth,
      "The maze turns smoothly instead of in 64 steps (the picture only)", "Mods" },
};
const size_t s1_option_count = sizeof s1_options / sizeof s1_options[0];
_Static_assert(sizeof s1_options / sizeof s1_options[0] == 12, "routines.c's option_count");

