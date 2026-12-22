/*
 * definitive.h - the Sonic of "Sonic 1 Definitive", by Inferno (RadiantNexus Team; Sonic Hacking
 * Contest 2021, entry 552), read at run time from the player's own copy of the hack (never shipped,
 * like the ROMs). Shared by the two games' sonic-sprites mods.
 */
#ifndef COMMON_DEFINITIVE_H
#define COMMON_DEFINITIVE_H

#include <stdbool.h>
#include <stdint.h>

#define DEF_FRAMES    132
#define DEF_MAX_TILES 25                                /* its largest frames' */
#define DEF_PAL       0x0027E0u                         /* its Pal_Sonic */

typedef struct {
    bool     ok;                                        /* read, and within max_tiles */
    uint8_t  tiles;
    const uint8_t *art[DEF_MAX_TILES];                  /* each tile's 32 bytes, in the image */
    uint8_t  pieces;
    uint8_t  map[16 * 5];                               /* Sonic 1's format: y, size, tile (2), x */
} def_frame;

/* The image at path, its frames of up to max_tiles tiles in frame[] and their faces put right; NULL
 * (said on stderr, as `who`) if it is not that hack. */
uint8_t *definitive_load(const char *path, const char *who, unsigned max_tiles, def_frame frame[DEF_FRAMES]);

#endif
