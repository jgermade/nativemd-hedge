/*
 * sonic_sprites.c - MOD(sonic-sprites): Sonic drawn with the sprites of "Sonic 1 Definitive", by
 * Inferno, read at run time from the player's own copy of the hack (common/definitive.c; never
 * shipped). As in Sonic 1, the game's logic is kept: its animations pick Sonic 2's frames, and each
 * is drawn as the Definitive's frame of the same pose (shown_as, built from both games' animation
 * scripts, which keep most of the animation ids).
 *
 * Kept as Sonic 2 draws them, for want of the pose: lying down (after a long wait), the tumble (a
 * corkscrew, a spring that turns him), hanging by the hands, and all of Super Sonic. The special
 * stage's Sonic, the title's and the lives' are other art, left alone.
 *
 * Only the picture changes: the game loads its own frame's tiles as always (LoadSonicDynPLC); the
 * Definitive's are put over them in VRAM ($F000, 32 tiles, Sonic's own) when that V-INT's queue of
 * DMAs has run, and BuildSprites writes the pieces of the frame shown. RAM is the game's but for
 * the sprite table and its count. Colours: Sonic 2's; the Definitive's 14 and 15 (a dark red, a
 * yellow) are other things in Sonic 2's palette: 13 and 14 here.
 *
 * Two players: the sprites are in cells of 8 x 16, so every piece is an even number of tiles high
 * (a row of empty tiles under the odd ones).
 */
#include <stdlib.h>
#include <string.h>

#include "sonic2.h"
#include "definitive.h"

#define MapUnc_Sonic      0x06FBE0u
#define DPLC_Sonic        0x0714E0u
#define ArtUnc_Sonic      0x050000u
#define VRAM_SONIC        0xF000u
#define TILES             32
#define PLAYER            0xB000u                       /* MainCharacter */
#define LAST_LOADED       0xF766u                       /* Sonic_LastLoadedDPLC */
#define SUPER             0xFE19u                       /* Super_Sonic_flag */
enum { o_mappings = 0x04, o_y_vel = 0x12, o_inertia = 0x14, o_mapping_frame = 0x1A, o_anim = 0x1C,
       o_anim_frame_duration = 0x1E, o_status = 0x22 };
enum { ANI_WALK = 0x00, ANI_SPRING = 0x10 };
enum { MIRROR = 0x100, OWN = -1 };

int s2_sonic_sprites;                                   /* 0 off, 1 the Definitive's */

typedef struct { uint16_t tile; uint8_t size; int8_t y, x; } piece;     /* size: (w - 1) << 2 | h - 1 */
typedef struct { bool ok; uint8_t tiles, pieces; piece piece[16]; uint8_t art[TILES][32]; } sprite;
static sprite *def;                                     /* [DEF_FRAMES], once loaded */

static int  loaded = OWN;                               /* what the pieces are drawn as, and of */
static unsigned loaded_frame;                           /* which frame of Sonic 2's */
static bool pending, resumed;                           /* its tiles go to VRAM at the next V-INT */
static uint8_t pending_mode;

static unsigned be16(const uint8_t *p) { return (unsigned)p[0] << 8 | p[1]; }

bool s2_sonic_sprites_loaded(void) { return def != NULL; }

/* The colours Sonic 2's palette has elsewhere */
static uint8_t colour(uint8_t v) { return v == 14 ? 13 : v == 15 ? 14 : v; }

bool s2_sonic_sprites_load(const char *path)
{
    static def_frame read[DEF_FRAMES];
    uint8_t *image = definitive_load(path, "sonic2", DEF_MAX_TILES, read);
    if (!image) return false;
    sprite *s = calloc(DEF_FRAMES, sizeof *s);
    for (int i = 0; s && i < DEF_FRAMES; i++) {
        s[i].ok = read[i].ok;
        for (unsigned k = 0; k < read[i].pieces && s[i].ok; k++) {
            const uint8_t *m = read[i].map + 5 * k;
            unsigned size = m[1], w = (size >> 2 & 3) + 1, h = (size & 3) + 1, high = (h + 1) & ~1u;
            unsigned word = be16(m + 2), from = word & 0x7FF, to = s[i].tiles;
            if (to + w * high > TILES || word & 0x1000) { s[i].ok = false; break; }   /* none is */
            s[i].piece[k] = (piece){ (uint16_t)((word & 0xF800) | to), (uint8_t)((w - 1) << 2 | (high - 1)),
                                     (int8_t)m[0], (int8_t)m[4] };
            for (unsigned x = 0; x < w; x++)
                for (unsigned y = 0; y < h; y++)
                    for (unsigned b = 0; b < 32; b++) {
                        uint8_t v = read[i].art[from + x * h + y][b];
                        s[i].art[to + x * high + y][b] = (uint8_t)(colour(v >> 4) << 4 | colour(v & 15));
                    }
            s[i].tiles = (uint8_t)(to + w * high);
            s[i].pieces++;
        }
    }
    free(image);
    if (!s) return false;
    free(def);
    def = s;
    return true;
}

/* A step of Sonic 2's walk (8 frames) as one of the Definitive's (6, the same stride): the frame's
 * place in the cycle and how much of its time has gone, so that the 6 last the same. */
static int walk_step(const uint8_t *o, unsigned step)
{
    int speed = (int16_t)be16(o + o_inertia), left = (int8_t)o[o_anim_frame_duration];
    if (speed < 0) speed = -speed;
    int last = speed < 0x800 ? (0x800 - speed) >> 8 : 0;                /* walk_delay's (anim.c) */
    int gone = left >= last || left < 0 ? last : last - 1 - left;       /* set again on its last tick */
    return (int)((step * (unsigned)(last + 1) + (unsigned)gone) * 6 / (8 * (unsigned)(last + 1)));
}

/* The Definitive's frame (and MIRROR) for frame f of the object o, or OWN. */
static int shown_as(const uint8_t *o, unsigned f)
{
    static const uint8_t still[13] = { 0, 1, 2, 3, 4, 5, 3, 0, 0, 0, 2, 6, 6 };       /* 7-9: lying down */
    static const uint8_t from_3d[] = {
        0x3F, 0x40, 0x41, 0x42, 0x43,                   /* 3D roll, the ball */
        0x71, 0x72, 0x73, 0x74, 0x75, 0x76,             /* 42 spin dash */
        0x5D, 0x5E, 0x5F, 0x60,                         /* 48 push */
        0x4C, 0x4D, 0x6E, 0x70, 0x59, 0x5A,             /* 4C duck; 4E hurt, slide; 50 hang */
    };
    static const uint8_t from_54[] = {
        0x52, 0x53, 0x6C, 0x54, 0x6D, 0x55,             /* 54 float */
        0x6F, 0x56, 0x65, 0x64, 0x63,                   /* 5A bubble, spring, death, drowning, burnt */
    };
    static const uint8_t from_c8[] = {
        0x4E, 0x4F, 0x50, 0x51,                         /* C8 balance, further out */
        0x4E, 0x4F, 0x50, 0x4E,                         /* CC balance; CF he turns to the edge */
        0x4F, 0x51,                                     /* D0 balance, his back to the edge: mirrored */
        0x48, 0x49, 0x4A, 0x4B,                         /* D2 skid */
    };
    if (f < 0x0D) return f >= 7 && f <= 9 ? OWN : still[f];
    if (f < 0x2D) return 0x07 + (int)((f - 0x0D) / 8) * 6 + walk_step(o, (f - 0x0D) % 8);
    if (f < 0x3D) return 0x1F + (int)(f - 0x2D);        /* run */
    if (f < 0x52) return from_3d[f - 0x3D];
    if (f >= 0x54 && f < 0x5F) return from_54[f - 0x54];
    if (f >= 0xC8 && f < 0xD6) return from_c8[f - 0xC8] | (f == 0xD0 || f == 0xD1 ? MIRROR : 0);
    return OWN;
}

/*
 * As in Sonic 1's mod, the Definitive's own fall: after a spring, or in the air going down for 8
 * frames on the walk's animation (off a ledge), $57 for 6 frames and $58 until he lands or does
 * something else, where the game's Sonic walks in the air.
 */
static int falling(const uint8_t *o, unsigned f)
{
    static bool falls;
    static unsigned ticks, air;
    bool up = o[o_status] & 2, walks = o[o_anim] == ANI_WALK && f >= 0x0D && f < 0x3D;
    air = up && walks ? air + 1 : 0;
    if (o[o_anim] == ANI_SPRING) { falls = true; ticks = 0; }
    else if (!up || o[o_anim] != ANI_WALK) falls = false;
    else if (!falls && air >= 8 && (int16_t)be16(o + o_y_vel) > 0) { falls = true; ticks = 6; }
    if (!falls || !walks) return OWN;
    return ticks++ < 6 ? 0x57 : 0x58;
}

/* LoadSonicDynPLC, before the game's own: what the object at a0 is drawn as from now. */
void s2_sonic_sprites_loadgfx(uint32_t a0)
{
    if (!s2_sonic_sprites && loaded == OWN && !resumed) return;
    const uint8_t *ram = nmd_ram(), *o = ram + (a0 & 0xFFFF);
    unsigned f = o[o_mapping_frame];
    int as = OWN;
    if (s2_sonic_sprites && def && !ram[SUPER] && (be16(o + o_mappings) << 16 | be16(o + o_mappings + 2)) == MapUnc_Sonic) {
        if ((a0 & 0xFFFF) == PLAYER) as = falling(o, f);
        if (as == OWN) as = shown_as(o, f);
        if (as != OWN && !def[as & 0xFF].ok) as = OWN;
    }
    bool same = as == loaded && f == ram[LAST_LOADED] && !resumed;     /* else the game loads its own */
    if (!same) { pending = as != OWN || loaded != OWN || resumed; pending_mode = ram[S2_Game_Mode & 0xFFFF]; }
    loaded = as;
    loaded_frame = f;
    resumed = false;
}

/* LoadSonicDynPLC_Part2 for something else (the Tornado's pilot): the game's own tiles. */
void s2_sonic_sprites_other(void)
{
    loaded = OWN;
    pending = false;
}

void s2_sonic_sprites_resumed(void) { resumed = true; loaded = OWN; }  /* VRAM as it was saved, with the mod or not */

/* ProcessDMAQueue's end: the tiles over the ones the game has just sent. */
void s2_sonic_sprites_dma(void)
{
    if (!pending) return;
    pending = false;
    const uint8_t *ram = nmd_ram();
    if (pending_mode != ram[S2_Game_Mode & 0xFFFF] || ram[LAST_LOADED] != loaded_frame) return;  /* another screen */
    uint8_t *vram = nmd_vram() + VRAM_SONIC;
    if (loaded != OWN) {
        const sprite *s = &def[loaded & 0xFF];
        memcpy(vram, s->art, s->tiles * 32u);
        return;
    }
    const uint8_t *rom = nmd_rom(NULL), *d = rom + DPLC_Sonic + be16(rom + DPLC_Sonic + 2 * loaded_frame);
    unsigned entries = be16(d), t = 0;
    for (d += 2; entries--; d += 2)
        for (unsigned k = 0, n = (d[0] >> 4) + 1u, first = be16(d) & 0xFFF; k < n && t < TILES; k++, t++)
            memcpy(vram + t * 32, rom + ArtUnc_Sonic + (first + k) * 32, 32);
}

/*
 * BuildSprites: the object at a0 at x, y (the table's) with the render flags, its pieces put at *to
 * and *n (the sprites so far) moved on; false: not this mod's. side: the wide view's (else 0), out:
 * the object is outside of the 320 view (put_x of sprites.c). two: two players' cells.
 */
bool s2_sonic_sprites_draw(uint32_t a0, uint8_t flags, uint16_t x, uint16_t y, uint32_t *to, int *n, int side, bool out, bool two)
{
    if (loaded == OWN || flags & 0x20) return false;
    const uint8_t *o = nmd_ram() + (a0 & 0xFFFF);
    if ((be16(o + o_mappings) << 16 | be16(o + o_mappings + 2)) != MapUnc_Sonic || o[o_mapping_frame] != loaded_frame) return false;
    const sprite *s = &def[loaded & 0xFF];
    bool flip_x = (flags & 1) != (loaded & MIRROR ? 1 : 0), flip_y = flags & 2;
    uint16_t art = m68k_rd16(a0 + 0x02);
    for (unsigned k = 0; k < s->pieces && *n < 0x50; k++) {
        piece p = s->piece[k];
        int w = ((p.size >> 2) + 1) * 8, h = ((p.size & 3) + 1) * 8;
        int px = (int16_t)x + (flip_x ? -p.x - w : p.x), py = (int16_t)y + (flip_y ? -p.y - h : p.y);
        unsigned tile = p.tile, size = p.size;
        if (two) { tile = (tile & 0xF800) | (tile & 0x7FF) >> 1; size = (size & 0x0C) | (size & 3) >> 1; }
        if (side) {
            if (out && (px - 128 + w <= -s2_wide_px || px - 128 >= 320 + s2_wide_px)) py = 0;
            if (px <= 0 || (px > 0x1FF && !s2_wide_far(px))) px = 1;
        }
        if (!side || !s2_wide_far(px)) px &= 0x1FF;
        ++*n;
        m68k_wr16(*to, (uint16_t)py);
        m68k_wr8(*to + 2, (uint8_t)size);
        m68k_wr8(*to + 3, (uint8_t)*n);
        m68k_wr16(*to + 4, (uint16_t)((tile + art) ^ (flip_x ? 0x800u : 0) ^ (flip_y ? 0x1000u : 0)));
        m68k_wr16(*to + 6, (uint16_t)(px ? px : 1));
        *to += 8;
    }
    return true;
}
