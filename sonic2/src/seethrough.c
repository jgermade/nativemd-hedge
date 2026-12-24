/*
 * seethrough.c - Sonic 2's see-through effects (nativemd docs/mods.md), off by default: what the
 * console showed by flickering or by 1-pixel stripes, which a CRT and composite video blended.
 * Drawn by the engine's art pack, keyed by tile pattern: VRAM and the palette are untouched, and
 * the replacements are palette indices, so they follow the palette under water (but the bushes').
 *
 * MOD(shield): the shield (Obj38) shows in turns, a frame each, a hollow outer ring (mapping
 * frame 5) and a core of five bands (frames 0-4) whose colours go one band outwards every two
 * frames: a pulse. The two fit together without overlapping. Here both are drawn every frame
 * (s2_shield_sprites, from BuildSprites) at an alpha; "smooth pulse" adds the half steps.
 *
 * MOD(waterfalls): water in every other column, the ones between empty: Emerald Hill's (Obj49,
 * sprites) and Aquatic Ruin's (plane A, animated). "TV" blends the picture across columns there;
 * "filled" fills the empty columns with the water beside them and makes it see-through (where
 * the tile has stones or leaves between instead, they are blended in both).
 *
 * MOD(bushes): Emerald Hill's and Hill Top's round bushes (plane A, in front of the players), a
 * checkerboard of 2 x 2 pixels: drawn instead as a cloud of tufts, see-through, the trunk as it
 * is. In true colour, from the palette's greens as they are.
 *
 * MOD(walls): behind a wall that covers the player but for a few lines, those lines of his shoes and
 * the shield's edge came out on its other side. They stay behind (nmd_set_sprites_behind).
 *
 * MOD(springs): the dithered caps of the springs (Obj41: up, sideways, diagonal) in the shades
 * between, as Sonic 1's mod; the coil as drawn.
 */
#include <math.h>
#include <string.h>

#include "sonic2.h"
#include "../../common/nemesis.h"

#define NEM_SHIELD         0x071D8Eu
#define NEM_WATERFALL      0x0F02D6u                    /* Emerald Hill's */
#define ART_WATERFALL      0x04FCFEu                    /* Aquatic Ruin's: 3 of 2 frames of 4 tiles */
#define ANI_SHIELD         0x01DBD8u                    /* the script: its duration, 10 frames, $FF */
#define MAP_SHIELD         0x01DBE4u
#define Level_started_flag 0xFFFFF711u

int s2_see_shield;                                      /* 0 off, 1 soft, 2 normal, 3 strong, 4 smooth pulse */
int s2_see_waterfalls;                                  /* 0 off, 1 TV, 2 filled */
int s2_see_bushes;                                      /* 0 off, 1 on */
int s2_walls, s2_soft_springs;                   /* 0 off, 1 on */
static int core_frame;                                  /* the core BuildSprites put last */
static bool core_half;                                  /* on its first frame: half a band to go */

static uint16_t rom16(uint32_t a) { const uint8_t *r = nmd_rom(NULL); return (uint16_t)(r[a] << 8 | r[a + 1]); }
static int px(const uint8_t *t, int y, int x) { uint8_t b = t[y * 4 + x / 2]; return x & 1 ? b & 15 : b >> 4; }
static void put_px(uint8_t *t, int y, int x, int v)
{
    uint8_t *b = &t[y * 4 + x / 2];
    *b = (uint8_t)(x & 1 ? (*b & 0xF0) | v : (*b & 0x0F) | v << 4);
}

/* ---- The shield ---------------------------------------------------------------------------- */

static int pieces(uint32_t obj, int frame, uint16_t x, uint16_t y, uint32_t *to, int n)
{
    uint32_t p = MAP_SHIELD + rom16(MAP_SHIELD + (uint32_t)frame * 2);
    unsigned count = rom16(p);
    for (p += 2; count--; p += 8) {                     /* y, size, tile, the two-player one, x */
        if (n >= 0x50) break;
        uint16_t head = rom16(p);
        int far = (int16_t)(x + rom16(p + 6));
        uint16_t px9 = (uint16_t)(s2_wide_far(far) ? far : far & 0x1FF);
        n++;
        m68k_wr16(*to, (uint16_t)(y + (int8_t)(head >> 8)));
        m68k_wr8(*to + 2, (uint8_t)head);
        m68k_wr8(*to + 3, (uint8_t)n);
        m68k_wr16(*to + 4, (uint16_t)(rom16(p + 2) + m68k_rd16(obj + 0x02)));
        m68k_wr16(*to + 6, px9 ? px9 : 1);
        *to += 8;
    }
    return n;
}

/* The object's sprites at x, y (the table's): both parts. n: the sprites so far; the new count. */
int s2_shield_sprites(uint32_t obj, uint16_t x, uint16_t y, uint32_t *to, int n)
{
    int frame = m68k_rd8(obj + 0x1A);
    core_half = frame == 5;
    if (core_half) {                                    /* the ring's turn: the core that comes next */
        unsigned at = m68k_rd8(obj + 0x1B);
        frame = at < 10 ? nmd_rom(NULL)[ANI_SHIELD + 1 + at] : 0;
    }
    if (frame > 4) frame = 0;
    core_frame = frame;
    return pieces(obj, 5, x, y, to, pieces(obj, frame, x, y, to, n));
}

/*
 * The core's quarter (2 x 2 tiles by columns, its centre at the bottom right) in `frame`, half a
 * step back: each band's outer half still has the colour before. A band's number, from the
 * outside, is its colour's distance to the edge's (2 + frame), colours 2-6 in a ring.
 */
static void core_half_step(const uint8_t *art, int frame, uint8_t out[4][32])
{
    int band[17][17];
    memcpy(out, art, 4 * 32);
    for (int y = 0; y < 17; y++)
        for (int x = 0; x < 17; x++) {
            int v = x < 16 && y < 16 ? px(art + (x / 8 * 2 + y / 8) * 32, y % 8, x % 8) : 0;
            band[y][x] = v ? (v - 2 - frame + 5) % 5 : -1;
        }
    band[16][16] = 5;                                   /* past the last band: the centre */
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++) {
            int b = band[y][x], in = 9999, outer = 9999;
            if (b < 0) continue;
            for (int v = 0; v < 17; v++)
                for (int u = 0; u < 17; u++) {
                    if ((u == 16 || v == 16) && u != v) continue;       /* only the centre there */
                    int d = (u - x) * (u - x) + (v - y) * (v - y);
                    if (band[v][u] > b && d < in) in = d;
                    if (band[v][u] < b && d < outer) outer = d;
                }
            if (outer <= in) {
                int c = px(out[x / 8 * 2 + y / 8], y % 8, x % 8);
                put_px(out[x / 8 * 2 + y / 8], y % 8, x % 8, c == 2 ? 6 : c - 1);
            }
        }
}

static void shield(int level)
{
    static const uint8_t strength[] = { 255, 75, 120, 175, 120 };
    static uint8_t art[32 * 32], half[5][4][32];
    static int n = -1, applied, shown = -1;
    if (n < 0) {
        n = nemesis_tiles(NEM_SHIELD, art, 32);
        for (int f = 0; f < 5 && n == 32; f++) core_half_step(art + f * 4 * 32, f, half[f]);
    }
    if (n != 32) return;
    if (level != applied) {
        uint8_t alpha[16];
        memset(alpha, strength[level], sizeof alpha);
        for (int i = 0; i < n; i++) {
            nmd_pack_alphas(art + i * 32, 0, alpha);
            nmd_pack_pattern(art + i * 32, 0, art + i * 32);
        }
        applied = level;
        shown = -1;
    }
    int step = core_frame * 2 + core_half;
    if (level != 4 || step == shown) return;
    for (int i = 0; i < 4; i++) {
        const uint8_t *t = art + (core_frame * 4 + i) * 32;
        nmd_pack_pattern(t, 0, core_half ? half[core_frame][i] : t);
    }
    shown = step;
}

/* The player's sprites and the shield's, where BuildSprites put them for the picture the next V-INT
 * sends, and the player's place in the 320 view (count 0: a new picture) */
static struct { int range[2][2], n, x, y; } drawn;
void s2_player_drawn(int first, int count, uint16_t x, uint16_t y)
{
    if (!count) { drawn.n = 0; return; }
    if (drawn.n == 2) return;
    drawn.range[drawn.n][0] = first; drawn.range[drawn.n++][1] = count;
    drawn.x = (int16_t)x - 128; drawn.y = (int16_t)y - 128;
}
static void walls(bool on)
{
    int radius = (int8_t)nmd_ram()[0xB016] - 6;         /* his y_radius; past the wall by less: behind it */
    nmd_set_sprites_behind(drawn.range, on ? drawn.n : 0, drawn.x, drawn.y, drawn.y - radius, drawn.y + radius);
}

/* ---- The springs ---------------------------------------------------------------------------- */

static void springs(int mode)
{
    static const uint32_t at[3] = { 0x078E84, 0x078FA0, 0x07906A };     /* ArtNem_VrtclSprng, HrzntlSprng, DignlSprng */
    static uint8_t art[3][32 * 32];
    static int n[3], applied;
    static uint16_t colours[32];
    if (!mode && !applied) return;
    if (mode == applied && !memcmp(colours, nmd_cram(), sizeof colours)) return;    /* the fades: again */
    memcpy(colours, nmd_cram(), sizeof colours);
    applied = mode;
    for (int a = 0; a < 3; a++) {
        if (!n[a]) n[a] = nemesis_tiles(at[a], art[a], 32);
        for (int i = 0; i < n[a]; i++) {
            const uint8_t *t = art[a] + i * 32;
            /* the cap: its shades, and the black between them (not the outline: few shades around) */
            bool cap[8][8];
            int caps = 0;
            for (int y = 0; y < 8; y++)
                for (int x = 0; x < 8; x++) {
                    int v = px(t, y, x), near = 0, of = 0;
                    for (int d = 0; d < 4; d++) {
                        int yy = y + (d == 0) - (d == 1), xx = x + (d == 2) - (d == 3);
                        if (yy < 0 || yy > 7 || xx < 0 || xx > 7) continue;
                        int u = px(t, yy, xx);
                        of++;
                        near += u == 12 || u == 13;
                    }
                    cap[y][x] = v == 12 || v == 13 || (v == 1 && near >= 2 && near >= of - 1);
                    caps += cap[y][x];
                }
            if (!caps) continue;
            for (int line = 0; line < 2; line++) {      /* red, yellow */
                uint32_t image[64];
                for (int p = 0; p < 64 && mode; p++) {
                    int y = p / 8, x = p % 8, v = px(t, y, x), sum[3] = { 0, 0, 0 }, all = 0;
                    for (int yy = y - 1; yy <= y + 1; yy++)
                        for (int xx = x - 1; xx <= x + 1; xx++) {
                            bool self = yy == y && xx == x;
                            if (!self && (!cap[y][x] || yy < 0 || yy > 7 || xx < 0 || xx > 7 || !cap[yy][xx])) continue;
                            int w = (yy == y ? 2 : 1) * (xx == x ? 2 : 1);
                            uint16_t c = colours[line * 16 + px(t, yy, xx)];
                            for (int k = 0; k < 3; k++) sum[k] += w * (c >> (1 + 4 * k) & 7);
                            all += w;
                        }
                    image[p] = v ? 0xFF : 0;
                    for (int k = 0; k < 3; k++) image[p] = image[p] << 8 | (uint32_t)((sum[k] * 510 / 7 + all) / (2 * all));
                }
                nmd_pack_image(t, line, mode ? image : NULL);
            }
        }
    }
}

/* ---- The waterfalls ------------------------------------------------------------------------ */

/* Rows of the tile with water (colours in the mask) in every other column; *mixed: how many of
 * them have something else between (Aquatic Ruin's stones), not only gaps. */
static int striped_rows(const uint8_t *t, unsigned water, int *mixed)
{
    int rows = 0;
    *mixed = 0;
    for (int y = 0; y < 8; y++) {
        int wet[2] = { 0, 0 }, gaps[2] = { 0, 0 };
        for (int x = 0; x < 8; x++) {
            int v = px(t, y, x);
            wet[x & 1] += v && (water >> v & 1);
            gaps[x & 1] += !v;
        }
        int in = wet[0] == 4 && !wet[1] ? 0 : wet[1] == 4 && !wet[0] ? 1 : -1;
        if (in < 0) continue;
        rows++;
        *mixed += gaps[!in] < 4;
    }
    return rows;
}

/* The tile's entry for `mode`; seed: the same for an animation's frames of one tile. */
static void water_tile(const uint8_t *t, int line, unsigned layer, unsigned water, int seed, int mode)
{
    int mixed;
    striped_rows(t, water, &mixed);
    if (mode == 2 && mixed) mode = 1;                   /* no gaps to fill: blended, as solid as it is */
    uint8_t full[4][32], alpha[16];
    for (int c = 0; c < 16; c++) alpha[c] = mode == 2 && (water >> c & 1) ? 150 : 255;
    for (int v = 0; v < 4; v++) {
        memcpy(full[v], t, 32);
        for (int x = 0; x < 8 && mode == 2; x++) {
            uint32_t h = (uint32_t)(seed * 131 + v * 17 + x * 7) * 2654435761u;
            int shift = 2 + (int)(h >> 16) % 5;         /* the water beside, 2-6 rows away */
            for (int y = 0; y < 8; y++) {
                if (px(t, y, x)) continue;
                int l = x > 0 ? px(t, y, x - 1) : -1, r = x < 7 ? px(t, y, x + 1) : -1;
                bool wl = l > 0 && (water >> l & 1), wr = r > 0 && (water >> r & 1);
                if ((!wl && l >= 0) || (!wr && r >= 0)) continue;
                int from = wr && ((h >> 24 & 1) || !wl) ? x + 1 : x - 1, w = px(t, (y + shift) & 7, from);
                put_px(full[v], y, x, w && (water >> w & 1) ? w : px(t, y, from));
            }
        }
    }
    nmd_pack_hblend(t, line, mode == 1 ? layer : 0);
    nmd_pack_alphas(t, line, alpha);
    nmd_pack_pattern_variants(t, line, 4, (const uint8_t (*)[32])full);
}

#define EHZ_WATER (1u << 3 | 1u << 4 | 1u << 14 | 1u << 15)
#define ARZ_WATER (1u << 2 | 1u << 3 | 1u << 4 | 1u << 5)

static void waterfalls(int mode)
{
    static int applied, level_seen = -1;
    static uint8_t art[64 * 32];
    /* Aquatic Ruin's still tiles (the water over leaves, stones and its foot) are the level's
     * own art: found in VRAM when one of its acts starts. */
    const uint8_t *ram = nmd_ram();
    int level = ram[Level_started_flag & 0xFFFF] ? ram[S2_Current_Zone & 0xFFFF] : -1;
    bool arz = level == 0x0F && (level != level_seen || mode != applied);
    level_seen = level;
    if (mode != applied) {
        int mixed, n = nemesis_tiles(NEM_WATERFALL, art, 64);
        for (int i = 0; i < n; i++)
            if (striped_rows(art + i * 32, EHZ_WATER, &mixed) >= 2)
                water_tile(art + i * 32, 1, NMD_PACK_SPRITES, EHZ_WATER, i, mode);
        const uint8_t *rom = nmd_rom(NULL);
        for (int i = 0; i < 24; i++)
            water_tile(rom + ART_WATERFALL + i * 32, 2, NMD_PACK_PLANE_A, ARZ_WATER, i / 8 * 4 + i % 4, mode);
    }
    if (arz) {
        const uint8_t *vram = nmd_vram();
        int mixed;
        for (int i = 1; i < 0x500; i++)
            if ((i < 0x428 || i > 0x433) &&             /* those: animated, above */
                striped_rows(vram + i * 32, ARZ_WATER, &mixed) >= 2)
                water_tile(vram + i * 32, 2, NMD_PACK_PLANE_A, ARZ_WATER, i, mode);
    }
    applied = mode;
}

/* ---- The bushes ---------------------------------------------------------------------------- */

#define LEAVES (1u << 10 | 1u << 11 | 1u << 12 | 1u << 14 | 1u << 15)

static uint8_t bush_art[12][32];                        /* the left half, 3 x 4 tiles; the right one: its mirror */
static float   bush_shade[32][48];                      /* 0 dark .. 1 light; < 0: nothing there */

/* The bush from VRAM (level art, at the same tiles in both zones); whether it is there. */
static bool read_bush(void)
{
    static const uint16_t tile[12] = {
        0x1A6, 0x1A8, 0x196, 0x1A7, 0x1A9, 0x197, 0x188, 0x18A, 0x182, 0x189, 0x18B, 0x183,
    };
    for (int i = 0; i < 12; i++) memcpy(bush_art[i], nmd_vram() + tile[i] * 32, 32);
    for (int y = 0; y < 16; y++)                        /* is it the bush? its middle tiles: */
        for (int x = 0; x < 8; x++)                     /* squares from the odd columns, every other one a gap */
            if ((px(bush_art[y / 8 * 3 + 2], y % 8, x) != 0) == ((((x + 1) / 2 + y / 2) & 1) != 0)) return false;
    return true;
}

/* The bush's volume: a large tuft and four around it, balls that cut into each other, lit from
 * above and a little from the left. */
static void shade_bush(void)
{
    static const struct { float x, y, r, z; } tuft[] = {
        { 24.0f, 14.5f, 13.6f, 4.0f },                  /* the large one, in front; the others around, */
        {  9.5f, 18.5f,  7.4f, 2.0f }, { 38.5f, 17.5f,  9.3f, 1.0f },       /* each its size */
        { 15.5f, 25.0f,  6.9f, 7.0f }, { 34.0f, 25.0f,  5.0f, 5.0f },
    };
    for (int y = 0; y < 32; y++)
        for (int x = 0; x < 48; x++) {
            float top = -1.0f;
            bush_shade[y][x] = -1.0f;
            for (unsigned i = 0; i < sizeof tuft / sizeof *tuft; i++) {
                float dx = (float)x + 0.5f - tuft[i].x, dy = (float)y + 0.5f - tuft[i].y;
                float r = tuft[i].r * (1.0f + 0.03f * sinf(5.0f * atan2f(dy, dx) + (float)i * 1.7f));
                float in = r * r - dx * dx - dy * dy;
                if (in < 0) continue;
                float z = sqrtf(in), light = (-0.30f * dx - 0.72f * dy + 0.62f * z) / r;
                if (tuft[i].z + z <= top) continue;
                top = tuft[i].z + z;
                float v = 0.18f + 0.72f * light + 0.14f * (1.0f - (float)y / 16.0f);
                bush_shade[y][x] = v < 0 ? 0 : v > 1 ? 1 : v;
            }
        }
}

static void bushes(int mode)
{
    static int applied, level_seen = -1;
    static bool have;
    static uint16_t colours[16];
    const uint8_t *ram = nmd_ram();
    int level = ram[Level_started_flag & 0xFFFF] ? ram[S2_Current_Zone & 0xFFFF] : -1;
    if (!have && level != level_seen && (level == 0x00 || level == 0x07) && (have = read_bush())) shade_bush();
    level_seen = level;
    if (!have || (!mode && !applied)) return;
    /* In true colour, there are too few greens for the shades: made again when the palette's
     * line changes (the fades). */
    const uint16_t *line = nmd_cram() + 2 * 16;
    if (mode == applied && !memcmp(colours, line, sizeof colours)) return;
    memcpy(colours, line, sizeof colours);
    applied = mode;
    static const uint8_t leaf[5] = { 10, 11, 12, 14, 15 };      /* from dark to light */
    for (int i = 0; i < 24; i++) {                      /* each half its own: by the tile's flip */
        const uint8_t *t = bush_art[i % 12];
        uint32_t image[64];
        for (int at = 0; at < 64 && mode; at++) {
            int y = i % 12 / 3 * 8 + at / 8, x = i % 3 * 8 + at % 8, c = px(t, at / 8, at % 8);
            float v = bush_shade[y][i < 12 ? x : 47 - x] * 4.0f;
            bool trunk = c && !(LEAVES >> c & 1);
            int from = v >= 4.0f ? 3 : (int)v;
            uint32_t argb = trunk ? 255 : v < 0 ? 0 : 165;
            for (int shift = 1; shift <= 9 && argb; shift += 4) {       /* red, green, blue: 3 bits each */
                float level3 = (float)(line[c] >> shift & 7);
                if (!trunk) {
                    float dark = (float)(line[leaf[from]] >> shift & 7), bright = (float)(line[leaf[from + 1]] >> shift & 7);
                    level3 = dark + (bright - dark) * (v - (float)from);
                }
                argb = argb << 8 | (uint32_t)(level3 * 255.0f / 7.0f + 0.5f);
            }
            image[at] = argb;
        }
        nmd_pack_select_flip(i < 12 ? 0 : 1);
        nmd_pack_image(t, 2, mode ? image : NULL);
    }
    nmd_pack_select_flip(-1);
}

/* At every V-INT, after the game's own transfers; nothing while all are off and were. Off the
 * bus (nmd_ram, nmd_rom): no traced access. Two players: another BuildSprites; the shield's off. */
void s2_see_through_vblank(void)
{
    static bool used;
    if (!used && !s2_see_shield && !s2_see_waterfalls && !s2_see_bushes && !s2_walls && !s2_soft_springs) return;
    used = true;
    const uint8_t *ram = nmd_ram();
    bool two = ram[S2_Two_player_mode & 0xFFFF] || ram[(S2_Two_player_mode + 1) & 0xFFFF];
    shield(two ? 0 : s2_see_shield);
    waterfalls(s2_see_waterfalls);
    bushes(s2_see_bushes);
    walls(s2_walls && !two);
    springs(s2_soft_springs);
}
