/*
 * menu.c - what Sonic 2 tells the host's pause menu (nmd_game: place, place_image, counters,
 * status_image, menu_allowed, boxes). Everything here only reads: RAM, VRAM and CRAM off the
 * bus (nmd_ram, nmd_vram, nmd_cram) and the ROM image (nmd_rom), never through the traced
 * bus, so a run with the menu's hooks makes the same accesses as one without.
 */
#include <stdio.h>
#include <string.h>

#include "sonic2.h"
#include "nemesis.h"

#define RAM8(a)  (nmd_ram()[(a) & 0xFFFF])
#define RAM32(a) ((uint32_t)RAM8(a) << 24 | (uint32_t)RAM8((a) + 1) << 16 | (uint32_t)RAM8((a) + 2) << 8 | RAM8((a) + 3))
#define RAM16(a) ((int)(int16_t)(nmd_ram()[(a) & 0xFFFF] << 8 | nmd_ram()[((a) + 1) & 0xFFFF]))
#define ROM16(rom, a) ((unsigned)(rom)[(a)] << 8 | (rom)[(a) + 1])

static unsigned game_mode(void) { return RAM8(S2_Game_Mode) & 0x7F; }   /* $80: loading (the title card flag) */
static bool in_level(void) { unsigned m = game_mode(); return m == 0x0C || m == 0x08; }

static uint32_t cram_argb(unsigned line, unsigned i)
{
    static const uint8_t level[8] = { 0, 36, 73, 109, 146, 182, 219, 255 };
    uint16_t c = nmd_cram()[(line * 16 + i) & 63];
    return 0xFF000000u | (uint32_t)level[(c >> 1) & 7] << 16 | (uint32_t)level[(c >> 5) & 7] << 8 | level[(c >> 9) & 7];
}

/* Where the game is (nmd_game.place): the zone and act in a level (and a demo), else the
 * screen. Metropolis' third act is a zone of its own (5); Sky Chase, Wing Fortress and the
 * Death Egg have one act (no number, as their title cards). */
void s2_place(char *out, size_t size)
{
    static const char *const zone[0x11] = {
        "Emerald Hill Zone", NULL, NULL, NULL, "Metropolis Zone", "Metropolis Zone",
        "Wing Fortress Zone", "Hill Top Zone", "Hidden Palace Zone", NULL, "Oil Ocean Zone",
        "Mystic Cave Zone", "Casino Night Zone", "Chemical Plant Zone", "Death Egg Zone",
        "Aquatic Ruin Zone", "Sky Chase Zone",
    };
    unsigned mode = game_mode(), z = RAM8(S2_Current_Zone), act = RAM8(S2_Current_Act);
    out[0] = 0;
    switch (mode) {
    case 0x08: case 0x0C:
        if (z > 0x10 || !zone[z]) snprintf(out, size, "Zone %02X, act %u", z, act + 1);
        else if (z == 0x06 || z == 0x0E || z == 0x10) snprintf(out, size, "%s", zone[z]);
        else snprintf(out, size, "%s, act %u", zone[z], z == 0x05 ? 3 : act + 1);
        break;
    case 0x10: snprintf(out, size, "Special Stage"); break;
    case 0x14: snprintf(out, size, "Continue"); break;
    case 0x18: snprintf(out, size, "Results"); break;
    case 0x20: snprintf(out, size, "Ending"); break;
    case 0x04: snprintf(out, size, "Title"); break;
    default: break;
    }
}

/* Whether the host's menu may open (nmd_game.menu_allowed): not on the screens that wait for
 * START or are menus (the SEGA logo $00, the title $04, Continue $14, the two players'
 * results $18 and level select $1C, options $24, the level select $28), nor in a demo ($08:
 * START leaves it for the title). */
bool s2_menu_allowed(void)
{
    switch (game_mode()) {
    case 0x00: case 0x04: case 0x08: case 0x14: case 0x18: case 0x1C: case 0x24: case 0x28: return false;
    default: return true;
    }
}

/* Whether two play (nmd_game.two_players): the two-player game, its menus and results too (they
 * take either pad), not the title, where it is chosen, nor the logo, a demo or the options. */
bool s2_two_players(void)
{
    switch (game_mode()) {
    case 0x00: case 0x04: case 0x08: case 0x24: case 0x28: return false;
    default: return RAM16(S2_Two_player_mode) != 0;
    }
}

/*
 * A frame of a Sonic 2 mapping (MapUnc_*: a word count, then 8-byte pieces: y.b, size.b,
 * tile.w, its two-player tile.w, x.w) drawn into idx (colour indices + 16 * palette line,
 * 0: nothing) at (x0, y0), its tiles read through tile(): the pattern of a VRAM tile, or NULL.
 */
typedef const uint8_t *(*tile_fn)(unsigned tile);
static void draw_frame(uint8_t *idx, int iw, int ih, uint32_t map, unsigned frame, int x0, int y0,
                       unsigned art_tile, tile_fn tile)
{
    size_t size;
    const uint8_t *rom = nmd_rom(&size);
    if (map + 2 * frame + 2 > size) return;
    uint32_t f = map + ROM16(rom, map + 2 * frame);
    if (f + 2 > size) return;
    unsigned pieces = ROM16(rom, f);
    for (unsigned k = 0; k < pieces && f + 2 + 8 * k + 8 <= size; k++) {
        const uint8_t *p = rom + f + 2 + 8 * k;
        int py = y0 + (int8_t)p[0], px = x0 + (int16_t)(p[6] << 8 | p[7]);
        int pw = ((p[1] >> 2) & 3) + 1, ph = (p[1] & 3) + 1;
        unsigned tw = (unsigned)(p[2] << 8 | p[3]) + art_tile, base = tw & 0x7FF, line = (tw >> 13) & 3;
        for (int ty = 0; ty < ph * 8; ty++)
            for (int tx = 0; tx < pw * 8; tx++) {
                int sx = (tw & 0x800) ? pw * 8 - 1 - tx : tx, sy = (tw & 0x1000) ? ph * 8 - 1 - ty : ty;
                const uint8_t *t = tile(base + (unsigned)((sx / 8) * ph + sy / 8));
                if (!t) continue;
                int v = nemesis_px(t, sy % 8, sx % 8), X = px + tx, Y = py + ty;
                if (v && X >= 0 && X < iw && Y >= 0 && Y < ih) idx[Y * iw + X] = (uint8_t)(v | line << 4);
            }
    }
}

/*
 * The title card's art as LoadTitleCard leaves it in VRAM, made from the ROM: ArtNem_TitleCard
 * at ArtTile_ArtNem_TitleCard ($580: "ZONE", the acts' numbers, the letters E N O), then the
 * zone's letters from ArtNem_TitleCard2 (decoded to RAM by the game) at ArtTile_LevelName
 * ($5DE): TitleCardLetters' list for the zone (Off_TitleCardLetters), pairs of a letter's
 * first tile and its tile count, up to a byte with bit 7 set.
 */
#define TC_BASE 0x580u
#define TC_LETTERS 0x5DEu
#define TC_TILES 0xA0u                                  /* $580-$61F */
static uint8_t tc_vram[TC_TILES * 32];
static bool tc_has[TC_TILES];
static const uint8_t *tc_tile(unsigned t) { return t >= TC_BASE && t < TC_BASE + TC_TILES && tc_has[t - TC_BASE] ? tc_vram + (t - TC_BASE) * 32 : NULL; }

static bool tc_load(unsigned zone)
{
    static int loaded = -1;
    static uint8_t font[0x80 * 32];
    static int nfont = -1;
    if (loaded == (int)zone) return true;
    size_t size;
    const uint8_t *rom = nmd_rom(&size);
    memset(tc_has, 0, sizeof tc_has);
    int n = nemesis_tiles(S2_ArtNem_TitleCard, tc_vram, TC_LETTERS - TC_BASE);
    if (n <= 0) return false;
    for (int i = 0; i < n; i++) tc_has[i] = true;
    if (nfont < 0) nfont = nemesis_tiles(S2_ArtNem_TitleCard2, font, 0x80);
    if (nfont <= 0 || S2_Off_TitleCardLetters + zone >= size) return false;
    uint32_t p = S2_TitleCardLetters + rom[S2_Off_TitleCardLetters + zone];
    unsigned dst = TC_LETTERS - TC_BASE;
    while (p + 1 < size && !(rom[p] & 0x80)) {
        unsigned first = rom[p], count = rom[p + 1];
        p += 2;
        for (unsigned i = 0; i < count && dst < TC_TILES; i++, dst++) {
            if ((int)(first + i) >= nfont) continue;
            memcpy(tc_vram + dst * 32, font + (first + i) * 32, 32);
            tc_has[dst] = true;
        }
    }
    loaded = (int)zone;
    return true;
}

/*
 * The place as Sonic 2 shows it (nmd_game.place_image): the level's title card at rest, its
 * words as Obj34 leaves them (Obj34_TitleCardData: each item's mapping frame and target
 * position): the zone's name (frame: the zone), "ZONE" ($11) and the act's number ($12 + act;
 * Metropolis 3: $14; none in Sky Chase, Wing Fortress and the Death Egg), in CRAM's line 0;
 * cropped to what is drawn. The blue, yellow and red parts behind them are left out (the
 * menu draws over the game). Only in a level and the demos.
 */
bool s2_place_image(uint32_t *argb, int max_w, int max_h, int *w, int *h, int *text_y, int *text_h)
{
    if (!in_level()) return false;
    unsigned z = RAM8(S2_Current_Zone), act = RAM8(S2_Current_Act);
    if (z > 0x10 || !tc_load(z)) return false;
    size_t size;
    const uint8_t *rom = nmd_rom(&size);
    enum { CW = 512, CH = 256 };                        /* sprite space: x, y $80 on the screen's corner */
    static uint8_t idx[CH * CW];
    memset(idx, 0, sizeof idx);
    int act_frame = z == 0x06 || z == 0x0E || z == 0x10 ? -1 : z == 0x05 ? 0x14 : 0x12 + (int)(act > 2 ? 2 : act);
    const int frames[3] = { (int)z, 0x11, act_frame };  /* Obj34_TitleCardData's first three items */
    int name_y = 0, zone_y = 0;
    for (int item = 2; item >= 0; item--) {
        if (frames[item] < 0) continue;
        uint32_t d = S2_Obj34_TitleCardData + 10u * (unsigned)item;
        int x = (int)ROM16(rom, d + 6), y = (int)ROM16(rom, d + 8);
        if (item == 0) name_y = y;
        if (item == 1) zone_y = y;
        draw_frame(idx, CW, CH, S2_MapUnc_TitleCards, (unsigned)frames[item], x - 0x80, y - 0x80, 0, tc_tile);
    }
    int xa = CW, xb = -1, ya = CH, yb = -1;
    for (int y = 0; y < CH; y++)
        for (int x = 0; x < CW; x++)
            if (idx[y * CW + x]) { if (x < xa) xa = x; if (x > xb) xb = x; if (y < ya) ya = y; if (y > yb) yb = y; }
    if (xb < 0 || xb - xa + 1 > max_w || yb - ya + 1 > max_h) return false;
    *w = xb - xa + 1;
    *h = yb - ya + 1;
    *text_y = name_y - 0x80 - ya;                       /* the name's top to "ZONE"'s bottom (16 rows each) */
    *text_h = zone_y + 16 - name_y;
    for (int y = 0; y < *h; y++)
        for (int x = 0; x < *w; x++) {
            int v = idx[(ya + y) * CW + xa + x];
            argb[y * *w + x] = v ? cram_argb((unsigned)v >> 4, (unsigned)v & 15) : 0;
        }
    return true;
}

/*
 * The counters for a savestate slot (nmd_game.counters): the lives, with the HUD's head
 * (the first 2 x 2 tiles of the archive the level loads for the player: Sonic's; Tails
 * alone: Miles' in Japan, Tails' elsewhere), and the continues, with the continue screen's
 * icon (ArtNem_MiniSonic / MiniTails' 2 x 3 tiles, frame 4 of ObjDA; its top 16 rows: as big
 * as the head); in CRAM's line 0. The head without its box: the outline's colours reached
 * from the icon's edges are left out.
 */
static void icon_from(const uint8_t *art, unsigned first, int tw, int th, int rows, nmd_counter *c)
{
    c->w = tw * 8;
    c->h = rows;
    for (int y = 0; y < c->h; y++)
        for (int x = 0; x < c->w; x++) {
            int v = nemesis_px(art + (first + (unsigned)((x / 8) * th + y / 8)) * 32, y % 8, x % 8);
            c->icon[y * c->w + x] = v ? cram_argb(0, (unsigned)v) : 0;
        }
}
static void icon_clear_box(nmd_counter *c, const uint8_t *art, unsigned first, int th)
{
    enum { MW = 16, MH = 24 };
    uint8_t v[MH][MW], seen[MH][MW];
    int sx[MW * MH], sy[MW * MH], n = 0;
    memset(seen, 0, sizeof seen);
    for (int y = 0; y < c->h; y++)
        for (int x = 0; x < c->w; x++) {
            v[y][x] = (uint8_t)nemesis_px(art + (first + (unsigned)((x / 8) * th + y / 8)) * 32, y % 8, x % 8);
            if ((x == 0 || y == 0 || x == c->w - 1 || y == c->h - 1) && (v[y][x] == 1 || v[y][x] == 6)) {
                sx[n] = x; sy[n] = y; n++; seen[y][x] = 1;
            }
        }
    while (n > 0) {                                     /* black (1) and white (6) from the edges */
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
int s2_counters(nmd_counter *out, int max)
{
    static uint8_t lives[3][40 * 32], mini[2][16 * 32];
    static int nl[3] = { -1, -1, -1 }, nm[2] = { -1, -1 };
    static const uint32_t lives_at[3] = { S2_ArtNem_Sonic_life_counter, S2_ArtNem_MilesLife, S2_ArtNem_TailsLife };
    static const uint32_t mini_at[2] = { S2_ArtNem_MiniSonic, S2_ArtNem_MiniTails };
    bool tails = RAM16(S2_Player_mode) == 2;
    int l = !tails ? 0 : (RAM8(S2_Graphics_Flags) & 0x80) ? 2 : 1, m = tails ? 1 : 0;
    if (nl[l] < 0) nl[l] = nemesis_tiles(lives_at[l], lives[l], 40);
    if (nm[m] < 0) nm[m] = nemesis_tiles(mini_at[m], mini[m], 16);
    int n = 0;
    if (n < max && nl[l] >= 4) {
        icon_from(lives[l], 0, 2, 2, 16, &out[n]);
        icon_clear_box(&out[n], lives[l], 0, 2);       /* the head alone */
        out[n++].value = RAM8(S2_Life_count);
    }
    if (n < max && nm[m] >= 6) { icon_from(mini[m], 0, 2, 3, 16, &out[n]); out[n++].value = RAM8(S2_Continue_count); }
    return n;
}

/*
 * The status for the host's menu (nmd_game.status_image): the lives counter as BuildHUD
 * draws it (HUD_MapUnc_40A9A's last two pieces), from VRAM as it is: the head, 2 x 2 tiles at
 * ArtTile_ArtNem_life_counter ($7D4) in line 0, then the name and the count, 4 x 2 tiles at
 * $7D8 in line 1. In a one-player level only (two players: each half has its own).
 */
bool s2_status_image(uint32_t *argb, int max_w, int max_h, int *w, int *h)
{
    if (!in_level() || RAM16(S2_Two_player_mode) || max_w < 48 || max_h < 16) return false;
    const uint8_t *vram = nmd_vram();
    *w = 48;
    *h = 16;
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 48; x++) {
            bool head = x < 16;
            unsigned tile = head ? 0x7D4 + (unsigned)((x / 8) * 2 + y / 8) : 0x7D8 + (unsigned)(((x - 16) / 8) * 2 + y / 8);
            int v = nemesis_px(vram + tile * 32, y % 8, x % 8);
            argb[y * 48 + x] = v ? cram_argb(head ? 0 : 1, (unsigned)v) : 0;
        }
    return true;
}

/*
 * The collision boxes (nmd_game.boxes), as TouchResponse measures them: each player that
 * runs it (Sonic, MainCharacter, and Tails, Sidekick) x - 8 to x + 8, y_radius - 3 above and
 * below y (ducking, mapping frame $4D: from y - 4, 20 tall), then each object of the dynamic
 * object RAM with collision flags: Touch_Sizes[flags & $3F] its half width and height,
 * flags & $C0 what it is ($00 an enemy, $40 an item, $80 it hurts, $C0 special). Sonic 2
 * checks objects whether drawn or not; those off screen are left out here. In the view's
 * pixels (the camera at Camera_X_pos / Camera_Y_pos). In a one-player level only.
 */
int s2_boxes(nmd_box *out, int max)
{
    if (!in_level() || RAM16(S2_Two_player_mode)) return 0;
    size_t rom_size;
    const uint8_t *rom = nmd_rom(&rom_size);
    int cx = RAM16(S2_Camera_X_pos), cy = RAM16(S2_Camera_Y_pos), n = 0;
    static const uint32_t player[2] = { S2_MainCharacter, S2_Sidekick };
    for (int i = 0; i < 2 && n < max; i++) {
        uint32_t a = player[i];
        if (!RAM8(a)) continue;                         /* no object there (Tails alone: no Sidekick) */
        int x = RAM16(a + 0x08) - cx, y = RAM16(a + 0x0C) - cy;
        int hh = (uint8_t)(RAM8(a + 0x16) - 3), top = y - hh;
        if (RAM8(a + 0x1A) == 0x4D) { top += 12; hh = 10; }
        out[n++] = (nmd_box){ x - 8, top, 16, 2 * hh, NMD_BOX_PLAYER };
    }
    for (uint32_t a = S2_Dynamic_Object_RAM; a < S2_Dynamic_Object_RAM_End && n < max; a += 0x40) {
        uint8_t flags = RAM8(a + 0x20);
        if (!flags || !(RAM8(a + 0x01) & 0x80)) continue;   /* no collision; off screen */
        size_t t = S2_Touch_Sizes + (flags & 0x3Fu) * 2;
        if (t + 1 >= rom_size) continue;
        int hw = rom[t], hh = rom[t + 1];
        int x = RAM16(a + 0x08) - cx, y = RAM16(a + 0x0C) - cy;
        static const int kind[4] = { NMD_BOX_ENEMY, NMD_BOX_ITEM, NMD_BOX_HURT, NMD_BOX_SPECIAL };
        out[n++] = (nmd_box){ x - hw, y - hh, 2 * hw, 2 * hh, kind[flags >> 6] };
    }
    return n;
}

/*
 * Savestates (nmd_game.resume): only while a level is played (game mode $0C, no title card,
 * not a demo), the game waiting in Level_MainLoop's WaitForVint (not the game's own pause
 * nor the demo's fade). The entry is Level_MainLoop_AfterWait ($436E, the loop from after
 * that wait), in both kinds of run:
 * - Level in C (level.c says it waits there): the registers as they are; when the level
 *   ends it returns to MainGameLoop (C) with the same A7 (C calls push nothing).
 * - Level as original code (a run without the C): the hybrid runs the original code after
 *   the call to WaitForVint, with A7 as after its rts; when the level ends it returns past
 *   MainGameLoop's call to Level (4 more bytes), where MainGameLoop goes on.
 */
const char *s2_resume(nmd_resume *r)
{
    if ((RAM8(S2_Game_Mode) & 0xFF) != 0x0C) return "only while playing a level";
    if (s2_level_waiting()) {
        r->entry = S2_Level_MainLoop_AfterWait;
        r->then = S2_MainGameLoop;
        r->then_a7 = r->regs.a[7];
        return NULL;
    }
    uint32_t a7 = r->regs.a[7] & 0xFFFFFF;
    if (a7 < 0xFF0000 || a7 > 0xFFFFF8) return "only while playing a level";
    if ((RAM32(a7) & 0xFFFFFF) != S2_Level_MainLoop_AfterWait) return "only while playing a level";
    r->regs.a[7] = a7 + 4;
    r->entry = S2_Level_MainLoop_AfterWait;
    r->then = S2_MainGameLoop;
    r->then_a7 = a7 + 8;
    return NULL;
}
