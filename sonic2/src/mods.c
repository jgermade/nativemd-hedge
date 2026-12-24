/*
 * mods.c - the mods' switches (nativemd docs/mods.md). Every one is off by default, and off
 * the game's C is exactly the verified one: each hook (marked MOD(name)) takes the original
 * path when its switch is off.
 *
 * input-early: V-INT's ReadJoypads (vint.c) is made when WaitForVint returns (mainloop.c),
 * the start of the next frame's code: the engine samples the pads between frames, so that
 * read sees pads one frame newer. Moved, not added: the game sees the same reads in the same
 * order with respect to its own writes, so a run with the mod equals one without it whose
 * input comes one frame sooner (scripts/input_early.sh). A read still pending at the next
 * V-INT (no WaitForVint in between) is made there. Off in demos (recorded input). The
 * pending read is not machine state: a state saved with the mod on may lose it.
 *
 * widescreen (--width 336-480, or the menu): the levels with more on each side. The planes'
 * strips (draw.c), the rows of a level's start (levelsetup.c, titlecardart.c), the sprites'
 * and rings' limits (sprites.c, rings.c), the HUD (hud.c) and the players' sides (sonic.c)
 * reach the wide view; the camera, the objects' loading (it reaches further already) and the
 * hardware's state are as they were. The other screens (title, menus, special stage, ending),
 * made for 320, keep their picture between black sides (the title and the logo do reach the sides).
 */
#include <stdlib.h>
#include <string.h>

#include "sonic2.h"

bool s2_input_early;
static bool pads_pending;

void s2_read_joypads(void)
{
    if (s2_input_early && !m68k_rd16(S2_Demo_mode_flag)) {
        if (pads_pending) call_routine(S2_ReadJoypads);
        pads_pending = true;
        return;
    }
    pads_pending = false;                               /* turned off, or a demo began: this read is newer */
    call_routine(S2_ReadJoypads);
}

void s2_read_joypads_pending(void)
{
    if (!pads_pending) return;
    pads_pending = false;
    m68k_regs saved = M68K;                              /* as the interrupt keeps them */
    call_routine(S2_ReadJoypads);
    M68K = saved;
}

/* ---- Widescreen ---------------------------------------------------------------------------- */
#define Level_started_flag 0xFFFFF711u
#define TitleCard          0xFFFFB080u
#define Camera_X_pos_copy  0xFFFFEE60u                  /* the one the last V-INT drew with */
#define Level_Layout       0xFFFF8000u
#define LevelSize          0x00C054u

int s2_wide_px, s2_wide_side;
bool s2_wide_fill = true;
static bool wide_auto, wide_hud_view;
static bool wide_drawn;                                 /* the planes reach the sides (false: draw them again) */
static int wide_want;                                   /* the width asked for (0, 320: off) */

static void wide_sides(int w)
{
    int side = w > 320 ? ((w & ~15) - 320) / 2 : 0;
    s2_wide_px = side;
    s2_wide_side = (side + 15) & ~15;
}

bool s2_wide_level(void)
{
    uint8_t mode = m68k_rd8(S2_Game_Mode) & 0x7F;
    if (mode != 0x0C && mode != 0x08) return false;     /* a level, a demo */
    return m68k_rd8(Level_started_flag) || m68k_rd8(TitleCard) == 0x34;
}

int s2_wide_act_limit(int right)
{
    const uint8_t *e = nmd_rom(NULL) + LevelSize + m68k_rd8(S2_Current_Zone) * 16u
                       + (m68k_rd8(S2_Current_Zone + 1) & 1) * 8u + (right ? 2u : 0u);
    return e[0] << 8 | e[1];
}

bool s2_wide_empty_column(int chunk)
{
    for (unsigned y = 0; y < 16; y++) if (m68k_rd8(Level_Layout + y * 256 + (unsigned)chunk)) return false;
    return true;
}

/* Two players have a camera each: a black end of one would be on the other's view too. */
bool s2_wide_filled(void) { return s2_wide_fill || m68k_rd16(S2_Two_player_mode); }

/* The black part of each side: all of it outside levels (the title and the logo apart, below);
 * with the ends not filled, what is past the act's limits (the camera's own when wider: an act that opens further on). */
static void wide_blank(unsigned *l, unsigned *r)
{
    *l = *r = (unsigned)s2_wide_px;
    if (!s2_wide_level()) return;
    *l = *r = 0;
    if (s2_wide_filled()) return;
    int cam = (int16_t)m68k_rd16(Camera_X_pos_copy), right = s2_wide_act_limit(1);
    if (cam > right) right = cam + s2_wide_px;
    int hl = s2_wide_px - (cam - s2_wide_act_limit(0)), hr = cam + s2_wide_px - right;
    *l = hl <= 0 ? 0 : hl > s2_wide_px ? (unsigned)s2_wide_px : (unsigned)hl;
    *r = hr <= 0 ? 0 : hr > s2_wide_px ? (unsigned)s2_wide_px : (unsigned)hr;
}

int s2_wide_hud_x(void)
{
    if (!s2_wide_px || wide_hud_view) return 0;
    unsigned l, r;
    wide_blank(&l, &r);
    return s2_wide_px - (int)l;
}

/* The screen the sides are made for: 0 any other, 1 the title, 2 the logo; -1 not known, the next */
static int sides_shown = -1;

void s2_mods_resumed(void)                              /* a savestate: maybe made at another width */
{
    wide_drawn = false;
    sides_shown = -1;
    s2_sonic_sprites_resumed();
}

/*
 * MOD(two-player): the two-player game's screens are interlaced, 448 lines the console showed
 * half at a time: both halves at once, or in a level the two players' views side by side, at
 * their own proportions. Only the picture (nmd_set_interlace); off the bus.
 */
int s2_two_picture;                                     /* 0 one field, 1 all lines (s2-play's default), 2 side by side */

static void two_player_vblank(void)
{
    static bool used;
    if (!used && !s2_two_picture) return;
    used = true;
    const uint8_t *ram = nmd_ram();
    bool split = s2_two_picture == 2 && (ram[S2_Game_Mode & 0xFFFF] & 0x7F) == 0x0C &&
                 (ram[S2_Two_player_mode & 0xFFFF] || ram[(S2_Two_player_mode + 1) & 0xFFFF]);
    /* The upper view's last 8 lines are the lower one's sky (the HINT comes at line 108): 216. */
    nmd_set_interlace(!s2_two_picture ? NMD_INTERLACE_FIELD : split ? NMD_INTERLACE_SIDES : NMD_INTERLACE_FULL, 216);
}

void s2_mods_vblank(void)
{
    two_player_vblank();
    int w = wide_auto ? (int)nmd_get_fit_width() : wide_want;
    if (w <= 320 || (m68k_rd16(S2_Two_player_mode) && s2_two_picture == 2)) w = 0;   /* side by side: 320 each */
    if ((unsigned)w != nmd_get_width()) {
        nmd_set_width((unsigned)w);
        wide_sides((int)nmd_get_width());
        wide_drawn = false;
        if (!s2_wide_px) nmd_wide_blank(0, 0);
    }
    if (!s2_wide_px) { sides_shown = -1; return; }
    /* A start in Chemical Plant (a star post): the game draws the whole background by one of its two
     * cameras, wrong blocks in the other's rows, which the wide view shows more of. */
    if (m68k_rd8(S2_Current_Zone) == 0x0D && !m68k_rd8(Level_started_flag)) wide_drawn = false;
    if (!wide_drawn) {                                  /* a level running: its planes, for the new width */
        if (m68k_rd8(Level_started_flag) && s2_wide_level()) s2_wide_redraw();
        wide_drawn = m68k_rd8(Level_started_flag) || m68k_rd8(S2_Current_Zone) != 0x0D;
    }
    /* The title: its picture goes on past the 320 (a black sky, then the sea and the island). The
     * SEGA logo: the streaks go on to the sides (the planes have their ends there). A screen fades
     * out with the next one's mode set: its sides stay until the palette is black. */
    static int waited;
    uint8_t mode = m68k_rd8(S2_Game_Mode) & 0x7F;
    int screen = mode == 0x04 ? 1 : mode == 0x00 ? 2 : 0;
    if (sides_shown >= 0 && screen != sides_shown) {
        bool black = true;
        for (int i = 0; i < 64; i++) if (nmd_cram()[i]) black = false;
        if (!black && ++waited < 60) return;
    }
    sides_shown = screen;
    waited = 0;
    unsigned l = screen == 1 ? 0 : (unsigned)s2_wide_px, r = l;
    if (!screen) wide_blank(&l, &r);
    nmd_wide_blank(l, r);
    nmd_wide_extend(screen == 2);
}

static const int widths[] = { 0, 0, 352, 384, 400, 416, 448, 480 };
static const char *const width_names[] = { "off (320)", "auto", "352", "384", "400", "416", "448", "480" };
enum { WIDTHS = sizeof widths / sizeof *widths };
static int get_width(void)
{
    if (wide_auto) return 1;
    for (int i = 2; i < WIDTHS; i++) if (widths[i] == wide_want) return i;
    return 0;
}
static void set_width(int v)                            /* applied at the next V-INT */
{
    wide_auto = v == 1;
    wide_want = v >= 0 && v < WIDTHS ? widths[v] : 0;
}
static const char *const ends_names[] = { "black", "filled" };
static int get_ends(void) { return s2_wide_fill; }
static void set_ends(int v) { s2_wide_fill = v != 0; wide_drawn = false; }
static const char *const hud_names[] = { "screen edge", "original place" };
static int get_hud(void) { return wide_hud_view; }
static void set_hud(int v) { wide_hud_view = v != 0; }

/* What s2-play and the app start with (the author's choice); the other tools, nothing */
void s2_mods_play_defaults(void)
{
    s2_two_picture = 1;                                 /* two players: all the lines */
    wide_auto = true;
    s2_see_shield = 4;
    s2_see_waterfalls = 2;
    s2_see_bushes = s2_walls = s2_soft_springs = 1;
    s2_input_early = s2_fix_bugs = true;
}

void s2_mods_from_args(int argc, char **argv)
{
    for (int i = 1; i + 1 < argc; i++)
        if (!strcmp(argv[i], "--width")) {
            wide_want = atoi(argv[i + 1]);
            wide_sides(wide_want);
            wide_auto = false;
        } else if (!strcmp(argv[i], "--mod")) {
            const char *m = argv[i + 1];
            if (!strcmp(m, "input-early")) s2_input_early = true;
            if (!strcmp(m, "shield")) s2_see_shield = 2;
            if (!strncmp(m, "shield=", 7) && m[7] >= '0' && m[7] <= '4' && !m[8]) s2_see_shield = m[7] - '0';
            if (!strcmp(m, "waterfalls")) s2_see_waterfalls = 1;
            if (!strcmp(m, "waterfalls=filled")) s2_see_waterfalls = 2;
            if (!strcmp(m, "two-player")) s2_two_picture = 1;
            if (!strcmp(m, "two-player=sides")) s2_two_picture = 2;
            for (int k = 0; k < S2_OPTION_COUNT; k++) {     /* NAME=off: what play starts with */
                size_t n = strlen(s2_options[k].name);
                if (!strncmp(m, s2_options[k].name, n) && !strcmp(m + n, "=off") && strncmp(m, "wide-", 5)) s2_options[k].set(0);
            }
            /* The Definitive's image (the player's copy), on; -file: the saved option still applies */
            size_t at = !strncmp(m, "sonic-sprites-file=", 19) ? 19 : !strncmp(m, "sonic-sprites=", 14) && strcmp(m + 14, "off") ? 14 : 0;
            if (at && s2_sonic_sprites_load(m + at)) s2_sonic_sprites = 1;
            if (!strcmp(m, "bushes")) s2_see_bushes = 1;
            if (!strcmp(m, "walls")) s2_walls = 1;
            if (!strcmp(m, "springs")) s2_soft_springs = 1;
            if (!strcmp(m, "fixbugs")) s2_fix_bugs = true;
            if (!strcmp(m, "width=auto")) wide_auto = true;
            if (!strcmp(m, "wide-ends=black")) s2_wide_fill = false;
            if (!strcmp(m, "wide-hud=view")) wide_hud_view = true;
        }
}

bool s2_fix_bugs;                                       /* the original's own errors: so far Emerald Hill's last two lines */
static int get_fix_bugs(void) { return s2_fix_bugs; }
static void set_fix_bugs(int v) { s2_fix_bugs = v != 0; }
static int get_input_early(void) { return s2_input_early; }
static void set_input_early(int v) { s2_input_early = v != 0; }

static const char *const shield_names[] = { "off", "soft", "normal", "strong", "smooth pulse" };
static int get_shield(void) { return s2_see_shield; }
static void set_shield(int v) { s2_see_shield = v >= 0 && v < 5 ? v : 0; }
static const char *const waterfall_names[] = { "off", "TV blend", "filled, see-through" };
static int get_waterfalls(void) { return s2_see_waterfalls; }
static void set_waterfalls(int v) { s2_see_waterfalls = v >= 0 && v < 3 ? v : 0; }
static int get_bushes(void) { return s2_see_bushes; }
static void set_bushes(int v) { s2_see_bushes = v != 0; }
static int get_walls(void) { return s2_walls; }
static void set_walls(int v) { s2_walls = v != 0; }
static int get_springs(void) { return s2_soft_springs; }
static void set_springs(int v) { s2_soft_springs = v != 0; }

static const char *const two_names[] = { "original", "all lines", "side by side" };
static int get_two(void) { return s2_two_picture; }
static void set_two(int v) { s2_two_picture = v >= 0 && v < 3 ? v : 0; }

static const char *const sonic_names[] = { "original", "Sonic 1 Definitive" };
static int get_sonic(void) { return s2_sonic_sprites; }
static void set_sonic(int v) { s2_sonic_sprites = v == 1 && s2_sonic_sprites_loaded(); }

const nmd_option s2_options[S2_OPTION_COUNT] = {
    { "width", "Widescreen", width_names, WIDTHS, get_width, set_width,
      "Wider view of the levels (auto: as wide as the window); menus and two players side by side stay at 320", "Graphics" },
    { "wide-ends", "Level ends", ends_names, 2, get_ends, set_ends,
      "Widescreen past a level's start or end: its first / last part repeated, or black", "Graphics" },
    { "wide-hud", "Widescreen HUD", hud_names, 2, get_hud, set_hud,
      "Where the score, time, rings and lives are shown in widescreen", "Graphics" },
    { "two-player", "Two-player picture", two_names, 3, get_two, set_two,
      "All 448 lines instead of half; or the two views side by side, not flattened", "Graphics" },
    { "shield", "See-through shield", shield_names, 5, get_shield, set_shield,
      "The ring and the pulsing core drawn together instead of flickering in turns", "Mods" },
    { "walls", "Stay behind walls", NULL, 2, get_walls, set_walls,
      "Behind a wall, the shield's edge and the shoes no longer come out under it", "Mods" },
    { "waterfalls", "See-through waterfalls", waterfall_names, 3, get_waterfalls, set_waterfalls,
      "Emerald Hill's and Aquatic Ruin's: their stripes blended as on a TV, or filled", "Mods" },
    { "bushes", "See-through bushes", NULL, 2, get_bushes, set_bushes,
      "Emerald Hill's and Hill Top's: a see-through cloud of tufts instead of a checkerboard", "Mods" },
    { "springs", "Smooth springs", NULL, 2, get_springs, set_springs,
      "The springs' caps in smooth shades instead of a checkerboard", "Mods" },
    { "sonic-sprites", "Sonic's sprites", sonic_names, 2, get_sonic, set_sonic,
      "Those of the hack Sonic 1 Definitive, from your own copy of it (else only the original)", "Mods" },
    { "input-early", "Lower input latency", NULL, 2, get_input_early, set_input_early,
      "The pads are read when the frame starts, one frame sooner (not in demos)", "Mods" },
    { "fixbugs", "Fix bugs", NULL, 2, get_fix_bugs, set_fix_bugs,
      "Emerald Hill's last two lines scroll with the rest", "Mods" },
};
