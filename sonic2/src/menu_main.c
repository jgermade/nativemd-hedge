/*
 * s2-menu ROM STATE.nmds [OUT-PREFIX] - what the host's pause menu gets from Sonic 2 (menu.c)
 * for a saved machine state, without running it: the place, whether the menu may open, the
 * counters and the collision boxes on stdout; with OUT-PREFIX, the pictures as PNG
 * (PREFIX-place.png, -status.png, -counter0.png, -counter1.png; the boxes drawn over
 * nothing in -boxes.png). Development and scripts/check.sh.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "png.h"
#include "sonic2.h"

static uint8_t *read_file(const char *path, size_t *size)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *b = n > 0 ? malloc((size_t)n) : NULL;
    if (b && fread(b, 1, (size_t)n, f) != (size_t)n) { free(b); b = NULL; }
    fclose(f);
    *size = (size_t)n;
    return b;
}

static void png(const char *prefix, const char *name, const uint32_t *argb, int w, int h)
{
    char path[1024];
    snprintf(path, sizeof path, "%s-%s.png", prefix, name);
    if (!nmd_png_write(path, argb, w, h, w)) fprintf(stderr, "s2-menu: cannot write %s\n", path);
}

int main(int argc, char **argv)
{
    if (argc < 3) { fprintf(stderr, "usage: s2-menu ROM STATE.nmds [OUT-PREFIX]\n"); return 2; }
    size_t size;
    uint8_t *rom = read_file(argv[1], &size);
    if (!rom) { fprintf(stderr, "s2-menu: cannot read %s\n", argv[1]); return 1; }
    nmd_config cfg;
    memset(&cfg, 0, sizeof cfg);
    if (!nmd_init(&cfg, &sonic2_game, rom, size)) return 1;
    if (!nmd_state_load(argv[2])) { fprintf(stderr, "s2-menu: cannot load %s\n", argv[2]); return 1; }
    const char *prefix = argc > 3 ? argv[3] : NULL;

    char place[128];
    s2_place(place, sizeof place);
    printf("place: %s\nmenu_allowed: %d\n", place, s2_menu_allowed());
    static uint32_t img[320 * 160];
    int w, h, ty, th;
    if (s2_place_image(img, 320, 160, &w, &h, &ty, &th)) {
        printf("place_image: %dx%d text %d+%d\n", w, h, ty, th);
        if (prefix) png(prefix, "place", img, w, h);
    } else printf("place_image: none\n");
    if (s2_status_image(img, 320, 160, &w, &h)) {
        printf("status_image: %dx%d\n", w, h);
        if (prefix) png(prefix, "status", img, w, h);
    } else printf("status_image: none\n");
    nmd_counter c[2];
    int nc = s2_counters(c, 2);
    for (int i = 0; i < nc; i++) {
        printf("counter %d: %dx%d value %d\n", i, c[i].w, c[i].h, c[i].value);
        char name[16];
        snprintf(name, sizeof name, "counter%d", i);
        if (prefix) png(prefix, name, c[i].icon, c[i].w, c[i].h);
    }
    nmd_box b[256];
    int nb = s2_boxes(b, 256);
    printf("boxes: %d\n", nb);
    for (int i = 0; i < nb; i++) printf("  box %d,%d %dx%d kind %d\n", b[i].x, b[i].y, b[i].w, b[i].h, b[i].kind);
    if (prefix && nb) {                                 /* the boxes' outlines on the 320 x 224 view */
        static uint32_t view[320 * 224];
        static const uint32_t col[5] = { 0xFF00FF00u, 0xFFFF0000u, 0xFF00C0FFu, 0xFFFF8000u, 0xFFFF00FFu };
        for (int i = 0; i < nb; i++)
            for (int y = b[i].y; y < b[i].y + b[i].h; y++)
                for (int x = b[i].x; x < b[i].x + b[i].w; x++) {
                    bool edge = y == b[i].y || y == b[i].y + b[i].h - 1 || x == b[i].x || x == b[i].x + b[i].w - 1;
                    if (edge && x >= 0 && x < 320 && y >= 0 && y < 224) view[y * 320 + x] = col[b[i].kind % 5];
                }
        png(prefix, "boxes", view, 320, 224);
    }
    nmd_shutdown();
    free(rom);
    return 0;
}
