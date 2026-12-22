/*
 * z80bench.c - a game's Z80 driver alone, played from a script (z80bench.h).
 *
 *   PROGRAM ROM --frames N [--script FILE] [--z80-original] [--pal] [--trace FILE]
 *           [--coverage FILE] [--wav FILE]
 *
 * Script: "FRAME ADDRESS VALUE" (hexadecimal but the frame) - a byte the 68000 writes into
 * the Z80's RAM in that frame. The trace: the Z80's accesses to the chips with their times,
 * and a checksum of the driver's RAM as each frame starts. Coverage: the addresses of the
 * original's instructions executed.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "nativemd/nativemd.h"
#include "z80bench.h"
#include "z80interp.h"

static const z80_bench *bench;

struct entry { unsigned frame; uint16_t at; uint8_t value; };

static struct entry *script;
static size_t entries;

static void ram_checksum(void)
{
    const uint8_t *ram = nmd_z80_ram();
    uint32_t h = 2166136261u;
    for (const uint16_t (*p)[2] = bench->ram; (*p)[1]; p++)
        for (unsigned a = (*p)[0]; a < (*p)[1]; a++) h = (h ^ ram[a]) * 16777619u;
    nmd_trace_comment("ram %08X", h);
}

static void player(void)
{
    bench->load();
    size_t next = 0;
    for (unsigned frame = 0;; frame++) {
        ram_checksum();
        for (; next < entries && script[next].frame <= frame; next++) nmd_z80_ram()[script[next].at & 0x1FFF] = script[next].value;
        wait_vblank();
    }
}

static bool load_script(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) return false;
    size_t cap = 0;
    unsigned frame, at, value;
    while (fscanf(f, "%u %x %x", &frame, &at, &value) == 3) {
        if (entries == cap) {
            cap = cap ? cap * 2 : 64;
            script = realloc(script, cap * sizeof *script);
            if (!script) exit(2);
        }
        script[entries++] = (struct entry){ frame, (uint16_t)at, (uint8_t)value };
    }
    fclose(f);
    return true;
}

int z80_bench_main(int argc, char **argv, const z80_bench *b)
{
    bench = b;
    const char *rom_path = NULL, *trace = NULL, *coverage = NULL, *wav = NULL;
    uint64_t frames = 0;
    bool original = false, pal = false;
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i], *v = i + 1 < argc ? argv[i + 1] : NULL;
        if (!strcmp(a, "--z80-original"))     original = true;
        else if (!strcmp(a, "--pal"))         pal = true;
        else if (!strcmp(a, "--frames") && v)   { frames = strtoull(v, NULL, 10); i++; }
        else if (!strcmp(a, "--trace") && v)    { trace = v; i++; }
        else if (!strcmp(a, "--coverage") && v) { coverage = v; i++; }
        else if (!strcmp(a, "--wav") && v)      { wav = v; i++; }
        else if (!strcmp(a, "--script") && v)   { if (!load_script(v)) { perror(v); return 2; } i++; }
        else if (a[0] != '-' && !rom_path)    rom_path = a;
        else { fprintf(stderr, "%s: bad argument '%s' (see z80bench.c)\n", b->name, a); return 2; }
    }
    static uint8_t rom[0x400000];
    FILE *f = rom_path ? fopen(rom_path, "rb") : NULL;
    size_t size = f ? fread(rom, 1, sizeof rom, f) : 0;
    if (!size || !frames) { fprintf(stderr, "usage: %s ROM --frames N [options] (see z80bench.c)\n", b->name); return 2; }
    fclose(f);

    uint32_t reset = (uint32_t)rom[5] << 16 | (uint32_t)rom[6] << 8 | rom[7];
    const nmd_routine routine = { reset, player, "player" };
    nmd_game game = { .name = b->name, .routines = &routine, .routine_count = 1,
                      .z80_routines = original ? nmd_z80_original : b->z80,
                      .z80_routine_count = original ? 1 : b->z80_count };
    nmd_null_host host = { 0 };
    nmd_config cfg = { .video = pal ? NMD_VIDEO_PAL : NMD_VIDEO_NTSC, .overseas = pal, .no_render = true,
                       .host = nmd_null_host_make(&host) };
    if (wav && !nmd_null_host_wav_open(&host, &cfg.host, wav)) { perror(wav); return 2; }
    if (!nmd_init(&cfg, &game, rom, size)) return 2;
    FILE *t = trace ? fopen(trace, "w") : NULL;
    if (trace && !t) { perror(trace); return 2; }
    nmd_trace_z80_chips(true);
    nmd_trace_open(t);
    nmd_run_frames(frames);
    nmd_trace_open(NULL);
    if (t) fclose(t);
    if (coverage) {
        if (!(f = fopen(coverage, "w"))) { perror(coverage); return 2; }
        for (unsigned a = 0; a < 0x2000; a++) if (nmd_z80_original_coverage()[a]) fprintf(f, "%04X\n", a);
        fclose(f);
    }
    if (wav) nmd_null_host_wav_close(&host);
    nmd_shutdown();
    return 0;
}
