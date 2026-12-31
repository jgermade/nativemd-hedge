/*
 * definitive.c - the Sonic of "Sonic 1 Definitive" from the player's own image (definitive.h).
 *
 * Recognised by its size and by the code of its Sonic_LoadGfx. The data: mappings at $2F9AA (Sonic
 * 1's format: a count byte, 5-byte pieces), DPLCs at $3033C (a count byte, then words: tiles - 1 in
 * the top nibble, the first tile below), art at $40000 (uncompressed).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "definitive.h"

#define DEF_SIZE      1656080u
#define DEF_LOADGFX   0x01D3E4u
#define DEF_MAPS      0x02F9AAu
#define DEF_DPLC      0x03033Cu
#define DEF_ART       0x040000u

static unsigned be16(const uint8_t *p) { return (unsigned)p[0] << 8 | p[1]; }

/*
 * The Definitive's eyes (the author): in 35 frames the eye's white goes one row further down
 * than the eye, over the top of the muzzle (white pixels with skin at both ends and skin
 * below; with soft edges a pale line across the muzzle). Those pixels become the muzzle's
 * skin, so the white ends where the eye does. Found on each frame as drawn (its pieces
 * placed and flipped): a row of 2 or more white pixels (colour 6) with the eye's white
 * right above some of them, skin (colour 10) at both ends and below all of them. Applied
 * to this copy of the image once, when it is loaded.
 */
static void eye_fix(const char *who, def_frame *frame)
{
    enum { N = 128, O = 64, WHITE = 6, SKIN = 10, OUTLINE = 11, EAR = 13 };
    static uint8_t v[N][N];
    static uint8_t *at[N][N];                           /* the byte holding the pixel */
    static uint8_t lo[N][N];                            /* its low nibble (odd column) */
    unsigned fixed = 0, frames = 0, strips = 0, glints = 0;
    for (unsigned i = 0; i < DEF_FRAMES; i++) {
        if (!frame[i].ok) continue;
        memset(v, 0, sizeof v);
        for (unsigned k = 0; k < frame[i].pieces; k++) {
            const uint8_t *m = frame[i].map + 5 * k;
            int y0 = (int8_t)m[0], x0 = (int8_t)m[4], w = ((m[1] >> 2) & 3) + 1, h = (m[1] & 3) + 1;
            unsigned tw = be16(m + 2), base = tw & 0x7FF;
            for (int ty = 0; ty < h * 8; ty++)
                for (int tx = 0; tx < w * 8; tx++) {
                    int sx = (tw & 0x800) ? w * 8 - 1 - tx : tx, sy = (tw & 0x1000) ? h * 8 - 1 - ty : ty;
                    unsigned t = base + (unsigned)((sx / 8) * h + sy / 8);
                    int X = x0 + tx + O, Y = y0 + ty + O;
                    if (t >= frame[i].tiles || X < 0 || Y < 0 || X >= N || Y >= N) continue;
                    uint8_t *byte = (uint8_t *)frame[i].art[t] + (sy % 8) * 4 + (sx % 8) / 2;
                    uint8_t px = (sx & 1) ? (*byte & 15) : (*byte >> 4);
                    if (!px) continue;
                    v[Y][X] = px; at[Y][X] = byte; lo[Y][X] = (uint8_t)(sx & 1);
                }
        }
        bool any = false;
        /* The eye rule, then the strip rule, then the eye rule again (a strip turned to skin
         * can be the end the eye's bottom row was waiting for: a tilted head, walking). */
        for (int pass = 0; pass < 2; pass++) {
        for (int y = 1; y + 1 < N; y++)
            for (int x = 1; x + 1 < N;) {
                if (v[y][x] != WHITE) { x++; continue; }
                int xl = x, xr = x;
                while (xr + 1 < N && v[y][xr + 1] == WHITE) xr++;
                x = xr + 1;
#define MUZZLE_END(c) ((c) == SKIN || (c) == OUTLINE)    /* skin, or the muzzle's brown outline */
                if (xr == xl || xl < 1 || xr + 1 >= N || !MUZZLE_END(v[y][xl - 1]) || !MUZZLE_END(v[y][xr + 1])) continue;
#undef MUZZLE_END
                bool below = true, above = false;
                for (int xx = xl; xx <= xr; xx++) {
                    if (!v[y + 1][xx] || v[y + 1][xx] == WHITE) below = false;   /* skin, a glove: not the eye */
                    if (v[y - 1][xx] == WHITE) above = true;
                }
                if (!below || !above) continue;
                for (int xx = xl; xx <= xr; xx++) {
                    uint8_t *byte = at[y][xx];
                    *byte = lo[y][xx] ? (uint8_t)((*byte & 0xF0) | SKIN) : (uint8_t)((*byte & 0x0F) | SKIN << 4);
                    v[y][xx] = SKIN;
                    fixed++;
                }
                any = true;
            }
            if (pass == 0) {
        /* The user's next marks: (1) a short white strip (2-3 pixels) on the muzzle's top
         * row beside the eye's bottom (skin below, no white above, the eye's white within 4
         * pixels in the same row; walking, the tilted eye's corner over the muzzle too, as the
         * user marked) becomes skin; (2) the lone white pixel in the hair (its 4
         * sides hair blues, colours 2-5, or 3 of them and the ear's dark edge, 13: above the
         * eye, standing) takes the hair colour most of its sides have. */
        for (int y = 1; y + 1 < N; y++)
            for (int x = 1; x + 1 < N;) {
                if (v[y][x] != WHITE) { x++; continue; }
                int xl = x, xr = x;
                while (xr + 1 < N && v[y][xr + 1] == WHITE) xr++;
                x = xr + 1;
                if (xr - xl < 1 || xr - xl > 2) continue;
                bool below = true, above = false, eye = false;
                for (int xx = xl; xx <= xr; xx++) if (v[y + 1][xx] != SKIN) below = false;
                for (int xx = xl; xx <= xr; xx++) if (v[y - 1][xx] == WHITE) above = true;
                for (int d = 1; d <= 4; d++) {          /* the eye's white within 4 pixels in the row */
                    int a1 = xl - d, a2 = xr + d;
                    if (a1 >= 0 && v[y][a1] == WHITE && v[y - 1][a1] == WHITE) eye = true;
                    if (a2 < N && v[y][a2] == WHITE && v[y - 1][a2] == WHITE) eye = true;
                }
                if (!below || above || !eye) continue;
                for (int xx = xl; xx <= xr; xx++) {
                    uint8_t *byte = at[y][xx];
                    *byte = lo[y][xx] ? (uint8_t)((*byte & 0xF0) | SKIN) : (uint8_t)((*byte & 0x0F) | SKIN << 4);
                    v[y][xx] = SKIN;
                    strips++;
                }
            }
            }
        }
        for (int y = 1; y + 1 < N; y++)
            for (int x = 1; x + 1 < N; x++) {
                if (v[y][x] != WHITE) continue;
                const uint8_t nb[4] = { v[y - 1][x], v[y + 1][x], v[y][x - 1], v[y][x + 1] };
                unsigned count[16] = { 0 };
                bool hair = true;
                unsigned ear = 0;
                for (int k = 0; k < 4; k++) {
                    if (nb[k] == EAR) { ear++; continue; }
                    if (nb[k] < 2 || nb[k] > 5) hair = false;
                    count[nb[k] & 15]++;
                }
                if (!hair || ear > 1) continue;
                uint8_t best = nb[2] != EAR ? nb[2] : nb[3];   /* ties: the left side's */
                for (int k = 0; k < 4; k++) if (count[nb[k]] > count[best]) best = nb[k];
                uint8_t *byte = at[y][x];
                *byte = lo[y][x] ? (uint8_t)((*byte & 0xF0) | best) : (uint8_t)((*byte & 0x0F) | best << 4);
                v[y][x] = best;
                glints++;
            }
        frames += any;
    }
    fprintf(stderr, "%s: Definitive's face: %u pixels in %u frames end at the eye, %u strip pixels, %u hair glints\n",
            who, fixed, frames, strips, glints);
}

/* The code of its Sonic_LoadGfx, the tables' addresses in it. */
static const uint8_t LOADGFX[] = {
    0x70, 0x00, 0x10, 0x28, 0x00, 0x1A, 0xB0, 0x38, 0xF7, 0x66, 0x67, 0x4E, 0x11, 0xC0, 0xF7, 0x66,
    0x45, 0xF9, 0x00, 0x03, 0x03, 0x3C, 0xD0, 0x40, 0xD4, 0xF2, 0x00, 0x00,
};

uint8_t *definitive_load(const char *path, const char *who, unsigned max_tiles, def_frame frame[DEF_FRAMES])
{
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); return NULL; }
    uint8_t *b = malloc(DEF_SIZE + 1);
    size_t n = b ? fread(b, 1, DEF_SIZE + 1, f) : 0;
    fclose(f);
    if (n != DEF_SIZE || memcmp(b + DEF_LOADGFX, LOADGFX, sizeof LOADGFX) ||
        be16(b + DEF_DPLC) != DEF_FRAMES * 2) {
        fprintf(stderr, "%s: not Sonic 1 Definitive (SHC 2021, entry 552)\n", path);
        free(b);
        return NULL;
    }
    for (int i = 0; i < DEF_FRAMES; i++) {
        unsigned d = (unsigned)i;
        const uint8_t *p = b + DEF_DPLC + be16(b + DEF_DPLC + 2 * d);
        unsigned entries = *p++, tiles = 0;
        bool ok = true;
        for (unsigned e = 0; e < entries && ok; e++, p += 2) {
            unsigned w = be16(p), k = (w >> 12) + 1, t = w & 0xFFF;
            if (tiles + k > max_tiles || DEF_ART + (t + k) * 32 > DEF_SIZE) ok = false;
            for (unsigned j = 0; ok && j < k; j++) frame[i].art[tiles++] = b + DEF_ART + (t + j) * 32;
        }
        const uint8_t *m = b + DEF_MAPS + be16(b + DEF_MAPS + 2 * d);
        unsigned pieces = *m++;
        if (pieces > 16) ok = false;
        for (unsigned k = 0; ok && k < pieces; k++)            /* pieces within the frame's tiles */
            if ((be16(m + 5 * k + 2) & 0x7FF) + (((m[5 * k + 1] >> 2) & 3) + 1) * ((m[5 * k + 1] & 3) + 1) > tiles)
                ok = false;
        frame[i].ok = ok;
        if (!ok) continue;
        frame[i].tiles = (uint8_t)tiles;
        frame[i].pieces = (uint8_t)pieces;
        memcpy(frame[i].map, m, pieces * 5);
    }
    eye_fix(who, frame);
    fprintf(stderr, "%s: Sonic's sprites from Sonic 1 Definitive (%s)\n", who, path);
    return b;
}
