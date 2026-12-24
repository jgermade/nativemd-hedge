/*
 * sonic_sprites.c - MOD(sonic-sprites): Sonic drawn with the sprites of another game, read
 * at run time from the player's own copy of it (never shipped, like the ROM itself).
 *
 * Supported: "Sonic 1 Definitive" by Inferno (common/definitive.c reads it). Its
 * Sonic has 132 frames in another order (more frames for some poses, a third speed's run);
 * Sonic 1's game logic is kept as it is: its animations pick Sonic 1's 88 frames (obFrame),
 * and each is drawn as the Definitive frame of the same pose (TABLE below, built from the
 * two games' animation scripts, which keep the animation ids: walk and run sets +1, roll
 * +$11, ...). Where a Definitive frame needs more than the 23 tiles of Sonic 1's buffer
 * (v_sgfx_buffer: only its warp's flash, $67 / $68), Sonic 1's own frame is kept.
 *
 * Its palette ($27E0) has Sonic 1's layout; the blues and the greys are a little different.
 *
 * Hooks: Sonic_LoadGfx (the tiles copied into v_sgfx_buffer from the Definitive's art),
 * BuildSprites (Sonic's pieces from the Definitive's mappings when an object's mappings are
 * Map_Sonic: the level's Sonic, the special stage's, the continue screen's), PalLoad (with
 * "its colours": Pal_Sonic's 16 colours from the Definitive). Off, nothing is read.
 */
#include <string.h>

#include "sonic1.h"
#include "definitive.h"

#define S1_FRAMES     88
#define BUFFER_TILES  23                                /* v_sgfx_buffer: tile_size * 23 */
#define S1_v_sonframenum 0xFFF766u
#define S1_v_sgfx_buffer 0xFFC800u
#define S1_Pal_Sonic     0x002380u
#define S1_SonicDynPLC   0x022310u
#define S1_Art_Sonic     0x022610u

/* Sonic 1 frame -> the Definitive's frame of the same pose. */
static const uint8_t TABLE[S1_FRAMES] = {
    0x00, 0x01, 0x02, 0x03, 0x04, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x10,
    0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x1F, 0x20,
    0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28, 0x29, 0x2A, 0x2B, 0x2C, 0x2D, 0x2E, 0x3F, 0x40,
    0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4D, 0x4E, 0x4F, 0x52, 0x53, 0x54, 0x55,
    0x56, 0x59, 0x5A, 0x5B, 0x5C, 0x5D, 0x5E, 0x5F, 0x60, 0x61, 0x62, 0x63, 0x64, 0x65, 0x66, 0x67,
    0x68, 0x69, 0x6A, 0x6C, 0x6D, 0x6E, 0x6F, 0x70,
};

int s1_sonic_sprites;                                   /* 0 off, 1 the sprites, 2 and the colours */
static uint8_t *def;                                    /* the Definitive's image, once loaded */
static def_frame frame[DEF_FRAMES];                      /* its frames, by its number */

/* The image the sprites draw from is loaded. */
static bool source_ok(void) { return def != NULL; }

static unsigned be16(const uint8_t *p) { return (unsigned)p[0] << 8 | p[1]; }

bool s1_sonic_sprites_loaded(void) { return def != NULL; }

bool s1_sonic_sprites_load(const char *path)
{
    static def_frame read[DEF_FRAMES];
    uint8_t *b = definitive_load(path, "sonic1", BUFFER_TILES, read);
    if (!b) return false;
    memcpy(frame, read, sizeof frame);
    def = b;
    return true;
}

/*
 * The frame shown for Sonic 1's frame f of object a0. Sonic 1's frames map to the same
 * poses (TABLE); besides, the Definitive's own animations where its logic differs from
 * Sonic 1's in a way the player sees:
 * - Falling without a jump (a collapsing floor, off a ledge: 8 frames in the air going down,
 *   still on the walk animation): the same fall ($58).
 * - After a spring: Sonic 1's spring animation ends going to the walk (FD 00), so Sonic
 *   "walks" in the air while he falls; the Definitive's goes to its animation $22 (05 57 58
 *   FE 01): frame $57 for 6 frames, then $58 held. Shown while the player object (a0 =
 *   v_player), back on the walk animation after the spring's, is in the air; until he lands
 *   or another animation starts (a jump, a roll, a hurt).
 * - The spin dash (the spindash mod): its animation $1F while charging (00 71 72 71 73 71 74
 *   71 75 71 76: a frame each, the dust behind him).
 * Updated once a frame (Sonic_LoadGfx, from Sonic's object); the game's state is untouched
 * (obAnim and obFrame are Sonic 1's).
 */
static bool spring_fall;
static unsigned fall_ticks;
static int player_shown = -1;                            /* the player's frame now (Definitive) */
static int loaded = -1;                                  /* the frame whose tiles are in the buffer */
static uint8_t last_f = 0xFF;                            /* v_sonframenum as this code left it */

static int shown(uint32_t a0, unsigned f, bool update)
{
    if (f >= S1_FRAMES) return -1;
    int hf = TABLE[f];
    if ((a0 & 0xFFFF) != (S1_v_player & 0xFFFF)) return frame[hf].ok ? hf : -1;
    if (update) {
        uint8_t anim = m68k_rd8(a0 + 0x1C), air = m68k_rd8(a0 + 0x22) & 2;   /* obAnim, obStatus in air */
        if (anim == 0x10) { spring_fall = true; fall_ticks = 0; }
        else if (anim != 0 || !air) spring_fall = false;
        /* Falling with no jump (the floor gave way, off a ledge): the same fall once he has
         * been in the air, going down, for 8 frames (not on a bump). */
        static unsigned air_ticks;
        int16_t vy = (int16_t)m68k_rd16(a0 + 0x12);    /* obVelY */
        air_ticks = anim == 0 && air ? air_ticks + 1 : 0;
        if (!spring_fall && anim == 0 && air && vy > 0 && air_ticks >= 8) { spring_fall = true; fall_ticks = 6; }
        if (spring_fall && anim == 0) { hf = fall_ticks < 6 ? 0x57 : 0x58; fall_ticks++; }
        static unsigned dash_ticks;                     /* MOD(spindash): its animation $1F */
        static const uint8_t dash[10] = { 0x71, 0x72, 0x71, 0x73, 0x71, 0x74, 0x71, 0x75, 0x71, 0x76 };
        if (s1_spindash_charging()) hf = dash[dash_ticks++ % 10];
        else dash_ticks = 0;
        player_shown = frame[hf].ok ? hf : -1;
    }
    return player_shown;
}

/*
 * Sonic_LoadGfx for object a0 (from its start, the mod on): true if done here (the
 * Definitive's tiles put in v_sgfx_buffer when the frame shown changed, f_sonframechg set,
 * v_sonframenum kept as the game's), false to let Sonic 1's own code run.
 */
bool s1_sonic_sprites_loadgfx(uint32_t a0)
{
    if (!source_ok()) return false;
    unsigned f = m68k_rd8(a0 + 0x1A);                    /* obFrame */
    int hf = shown(a0, f, true);
    if (hf < 0) { loaded = -1; return false; }
    /* Reloaded when the frame shown changed, or when the game reset v_sonframenum itself
     * (a level's start, a restart: its buffer may have been cleared since). */
    bool reset = m68k_rd8(S1_v_sonframenum) != last_f;
    m68k_wr8(S1_v_sonframenum, (uint8_t)f);
    if (hf == loaded && !reset) { last_f = (uint8_t)f; return true; }
    last_f = (uint8_t)f;
    loaded = hf;
    if (!frame[hf].tiles) return true;                   /* no entries: nothing loaded */
    m68k_wr8(S1_f_sonframechg, 1);
    for (unsigned t = 0; t < frame[hf].tiles; t++)
        for (unsigned i = 0; i < 32; i += 4) {
            const uint8_t *p = frame[hf].art[t] + i;
            m68k_wr32(S1_v_sgfx_buffer + t * 32 + i,
                      (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]);
        }
    return true;
}

/* BuildSprites: the pieces of object a0's frame f as shown (count in *n, 5 bytes each,
 * Sonic 1's format), or NULL (Sonic 1's own). */
const uint8_t *s1_sonic_sprites_map(uint32_t a0, unsigned f, unsigned *n)
{
    if (!s1_sonic_sprites || !source_ok()) return NULL;
    int hf = shown(a0, f, false);
    if (hf < 0) return NULL;
    *n = frame[hf].pieces;
    return frame[hf].map;
}

/* Sonic's palette line as the game loads it (Pal_Sonic, or the Definitive's with "its
 * colours"): 16 big-endian words. */
const uint8_t *s1_sonic_palette(void)
{
    return s1_sonic_sprites == 2 && def ? def + DEF_PAL : nmd_rom(NULL) + S1_Pal_Sonic;
}

/* PalLoad of Pal_Sonic (16 colours at RAM address ram): the Definitive's, with "its colours". */
void s1_sonic_sprites_palette(uint32_t ram)
{
    if (s1_sonic_sprites != 2 || !def) return;
    for (unsigned i = 0; i < 32; i += 2) m68k_wr16(ram + i, (uint16_t)be16(def + DEF_PAL + i));
}

/*
 * The option changed from the menu (the game held): Sonic as the new choice at once, so the
 * menu's redrawn picture (nmd_render_again) shows it. His tiles written to VRAM ($F000) and
 * v_sgfx_buffer for his current frame (the Definitive's or Sonic 1's own DPLC), and the
 * sprite table's entries that use them (tiles $780-$796) rebuilt from the chosen mappings
 * at his place, flips and palette, in the same slots (links kept; spare slots hidden, extra
 * pieces dropped). Not machine timing: the menu's frame only; the next frames are the
 * game's own (v_sonframenum and the cache agree with what is loaded).
 */
static void put_tiles(const uint8_t *src32, unsigned t)
{
    uint8_t *vram = nmd_vram(), *ram = nmd_ram();
    memcpy(vram + 0xF000 + t * 32, src32, 32);
    memcpy(ram + ((S1_v_sgfx_buffer + t * 32) & 0xFFFF), src32, 32);
}

static void refresh_now(void)
{
    const uint8_t *ram = nmd_ram(), *rom = nmd_rom(NULL);
    uint8_t *vram = nmd_vram();
    uint32_t a0 = S1_v_player;
    unsigned p = a0 & 0xFFFF;
    if (!ram[p]) return;                                 /* no Sonic */
    unsigned f = ram[p + 0x1A];
    int hf = s1_sonic_sprites && source_ok() ? shown(a0, f, true) : -1;
    const uint8_t *map;                                  /* count, then 5-byte pieces */
    if (hf >= 0) {
        for (unsigned t = 0; t < frame[hf].tiles; t++) put_tiles(frame[hf].art[t], t);
        static uint8_t m[1 + 16 * 5];
        m[0] = frame[hf].pieces;
        memcpy(m + 1, frame[hf].map, frame[hf].pieces * 5u);
        map = m;
        loaded = hf;
    } else {                                             /* Sonic 1's DPLC and mappings */
        const uint8_t *d = rom + S1_SonicDynPLC + be16(rom + S1_SonicDynPLC + 2 * f);
        unsigned entries = *d++, t = 0;
        for (unsigned e = 0; e < entries; e++, d += 2) {
            unsigned k = (d[0] >> 4) + 1, first = (unsigned)(d[0] & 0xF) << 8 | d[1];
            for (unsigned j = 0; j < k && t < BUFFER_TILES; j++, t++)
                put_tiles(rom + S1_Art_Sonic + (first + j) * 32, t);
        }
        map = rom + S1_Map_Sonic + be16(rom + S1_Map_Sonic + 2 * f);
        loaded = -1;
    }
    m68k_wr8(S1_v_sonframenum, (uint8_t)f);
    last_f = (uint8_t)f;
    /* The sprite table: Sonic's entries (his tiles), in link order. */
    unsigned sat = (nmd_vdp_regs()[5] & 0x7E) << 9, slots[80], n = 0, idx = 0;
    bool used[80] = { false };
    for (unsigned k = 0; k < 80; k++) {
        const uint8_t *e = vram + ((sat + idx * 8) & 0xFFFF);
        used[idx] = true;
        unsigned tile = be16(e + 4) & 0x7FF;
        if (tile >= 0x780 && tile < 0x780 + BUFFER_TILES) slots[n++] = idx;
        idx = e[3] & 0x7F;
        if (!idx || used[idx]) break;
    }
    if (!n) return;
    /* More pieces than Sonic's slots: entries off the chain linked in after his last one. */
    for (unsigned want = map[0], free = 1; n < want && n < 16 && free < 80; free++) {
        if (used[free]) continue;
        uint8_t *last = vram + ((sat + slots[n - 1] * 8) & 0xFFFF), *e = vram + ((sat + free * 8) & 0xFFFF);
        e[3] = last[3];
        last[3] = (uint8_t)free;
        used[free] = true;
        slots[n++] = free;
    }
    uint8_t render = ram[p + 1];
    bool xf = render & 1, yf = render & 2;
    unsigned gfx = be16(ram + p + 2);
    int sx = (int)be16(ram + p + 8) - (int)be16(ram + (S1_v_screenposx & 0xFFFF)) + 128;
    int sy = (int)be16(ram + p + 0xC) - (int)be16(ram + (S1_v_screenposy & 0xFFFF)) + 128;
    unsigned pieces = map[0];
    for (unsigned k = 0; k < n; k++) {
        uint8_t *e = vram + ((sat + slots[k] * 8) & 0xFFFF);
        uint8_t link = e[3];
        if (k >= pieces) { e[0] = 0; e[1] = 0; e[6] = 0; e[7] = 1; continue; }   /* hidden */
        const uint8_t *pc = map + 1 + 5 * k;
        unsigned size = pc[1], w = ((size >> 2) & 3) + 1, h = (size & 3) + 1;
        int y = (int8_t)pc[0], x = (int8_t)pc[4];
        if (yf) y = -y - (int)h * 8;
        if (xf) x = -x - (int)w * 8;
        unsigned tile = (be16(pc + 2) + gfx) ^ (xf ? 0x800u : 0) ^ (yf ? 0x1000u : 0);
        unsigned yy = (unsigned)(sy + y) & 0x3FF, xx = (unsigned)(sx + x) & 0x1FF;
        if (!xx) xx = 1;
        if (sx + x >= 0x200 && sx + x < 128 + 320 + s1_wide_px) xx = (unsigned)(sx + x);   /* MOD(widescreen) */
        e[0] = (uint8_t)(yy >> 8); e[1] = (uint8_t)yy; e[2] = (uint8_t)size; e[3] = link;
        e[4] = (uint8_t)(tile >> 8); e[5] = (uint8_t)tile; e[6] = (uint8_t)(xx >> 8); e[7] = (uint8_t)xx;
    }
}

/* The option changed while playing: Sonic redrawn at once (refresh_now), and his palette
 * line (on screen and the fade's target) set at once, but under water. */
void s1_sonic_sprites_changed(void)
{
    uint8_t *ram = nmd_ram();
    refresh_now();
    uint8_t mode = ram[S1_v_gamemode & 0xFFFF] & 0x7F;
    if (mode != 0x0C && mode != 0x10) return;           /* a level, the special stage */
    const uint8_t *src = s1_sonic_sprites == 2 && def ? def + DEF_PAL : nmd_rom(NULL) + S1_Pal_Sonic;
    for (unsigned base = S1_v_palette & 0xFFFF; ; base = S1_v_palette_fading & 0xFFFF) {
        memcpy(ram + base, src, 32);
        if (base == (S1_v_palette_fading & 0xFFFF)) break;
    }
    uint16_t *cram = nmd_cram();                         /* and on screen now (the menu's redraw) */
    for (unsigned i = 0; i < 16; i++) cram[i] = (uint16_t)be16(src + 2 * i);
}
