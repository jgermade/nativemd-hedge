/*
 * aniart.c - animated level art (s1disasm: _inc/AnimateLevelGfx.asm): AnimateLevelGfx with
 * the giant ring's tile streaming (AniArt_GiantRing), Green Hill's waterfall and flowers
 * and LoadTiles; Marble Zone, Scrap Brain and the ending's flowers. Registers, bus accesses
 * and flags as the original.
 */
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])

#define VDP_DATA 0xC00000u
#define VDP_CTRL 0xC00004u

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static bool dbf(int n)
{
    uint16_t c = (uint16_t)(M68K.d[n] - 1);
    M68K.d[n] = set_w(M68K.d[n], c);
    return c != 0xFFFF;
}
static void wr8_flags(uint32_t a, uint32_t v)  { m68k_wr8(a, (uint8_t)v); ccr_logic(v, 8); }
static void wr32_flags(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }

/* LoadTiles: d1 + 1 tiles from a1 to the VDP data port in a6. */
static void load_tiles(void)
{
    do {
        for (int i = 0; i < 8; i++) {                  /* rept 8: move.l (a1)+,(a6) */
            wr32_flags(M68K.a[6], m68k_rd32(M68K.a[1]));
            M68K.a[1] += 4;
        }
    } while (dbf(1));
}

/* A frame counter (subq.b #1; bpl: not yet). True when it ran out (reloaded with reload). */
static bool timer_out(uint32_t timer, uint8_t reload)
{
    subi_m8(timer, 1);
    if (!flag(M68K_SR_N)) return false;
    wr8_flags(timer, reload);
    return true;
}

/* frame & 1 picks the second set of tiles; the frame counter advances. */
static void two_frames(uint32_t art, uint32_t frame, uint32_t frame_size, uint32_t vdp_cmd,
                       uint16_t tiles)
{
    M68K.a[1] = art;
    move_b(D(0), m68k_rd8(frame));
    addi_m8(frame, 1);
    and_w(D(0), 1);
    if (!flag(M68K_SR_Z)) M68K.a[1] += frame_size;
    wr32_flags(VDP_CTRL, vdp_cmd);
    move_w(D(1), tiles - 1);
    load_tiles();
}

/* ---- The ending: Green Hill's flowers, three of them from the ending's own chunks -------- */
#define V_LANI1_FRAME 0xFFF7B2u
#define V_LANI4_FRAME 0xFFF7B8u
#define V_LANI4_TIME  0xFFF7B9u
#define V_LANI5_FRAME 0xFFF7BAu
#define V_LANI5_TIME  0xFFF7BBu
#define ENDING_FLOWER2_SEQ 0x01CAEAu
#define ENDING_FLOWER3_SEQ 0x01CB2Cu                    /* also Flower4's */

static void ending_flower(uint32_t frame, uint8_t mask, uint32_t seq, uint32_t vdp_cmd, uint32_t base,
                          bool small)
{
    move_b(D(0), m68k_rd8(frame));
    addi_m8(frame, 1);
    and_w(D(0), mask);
    move_b(D(0), m68k_rd8(seq + sext_w(M68K.d[0])));
    if (small) {                                        /* * 12 tiles of 32 bytes */
        lsl_w(D(0), 7);
        move_w(D(1), M68K.d[0]);
        add_w(D(0), M68K.d[0]);
        add_w(D(0), M68K.d[1]);
        wr32_flags(VDP_CTRL, vdp_cmd);
        M68K.a[1] = base;
    } else {                                            /* * 16 tiles */
        lsl_w(D(0), 8);
        add_w(D(0), M68K.d[0]);
        wr32_flags(VDP_CTRL, vdp_cmd);
        M68K.a[1] = base;
    }
    M68K.a[1] += sext_w(M68K.d[0]);
    move_w(D(1), (small ? 12 : 16) - 1);
    load_tiles();
}

static void ending(void)
{
    if (timer_out(S1_v_lani1_time, 8 - 1)) {            /* the big flower: two halves */
        M68K.a[1] = S1_Art_GhzFlower1;
        M68K.a[2] = 0xFFFF9400u;                        /* v_256x256_def + $4A * chunk_size */
        move_b(D(0), m68k_rd8(V_LANI1_FRAME));
        addi_m8(V_LANI1_FRAME, 1);
        and_w(D(0), 1);
        if (!flag(M68K_SR_Z)) { M68K.a[1] += 16 * 32; M68K.a[2] += 16 * 32; }
        wr32_flags(VDP_CTRL, 0x6B800001u);
        move_w(D(1), 16 - 1);
        load_tiles();
        M68K.a[1] = M68K.a[2];
        wr32_flags(VDP_CTRL, 0x72000001u);
        move_w(D(1), 16 - 1);
        load_tiles();
        return;
    }
    if (timer_out(S1_v_lani2_time, 8 - 1)) {            /* the small flower */
        ending_flower(S1_v_lani2_frame, 7, ENDING_FLOWER2_SEQ, 0x6D800001u, S1_Art_GhzFlower2, true);
        return;
    }
    if (timer_out(V_LANI4_TIME, 15 - 1)) {              /* flower 3 */
        ending_flower(V_LANI4_FRAME, 3, ENDING_FLOWER3_SEQ, 0x70000001u, 0xFFFF9800u, false);
        return;
    }
    if (timer_out(V_LANI5_TIME, 12 - 1))                /* flower 4 */
        ending_flower(V_LANI5_FRAME, 3, ENDING_FLOWER3_SEQ, 0x68000001u, 0xFFFF9E00u, false);
}

static void giant_ring(void)
{
    uint16_t v = m68k_rd16(S1_v_gfxbigring);
    tst_w(v);
    if (!v) return;
    sub_m16(S1_v_gfxbigring, 14 * 32);
    M68K.a[1] = S1_Art_BigRing;
    moveq(D(0), 0);
    move_w(D(0), m68k_rd16(S1_v_gfxbigring));
    M68K.a[1] += sext_w(M68K.d[0]);
    add_w(D(0), 0x8000);                                /* ArtTile_Giant_Ring * tile_size */
    lsl_l(D(0), 2);
    lsr_w(D(0), 2);
    move_w(D(0), lo_w(M68K.d[0]) | 0x4000);            /* ori.w: VRAM write */
    swap_l(D(0));
    wr32_flags(M68K.a[6] + 4, M68K.d[0]);
    move_w(D(1), 14 - 1);
    load_tiles();
}

static void ghz(void)
{
    if (timer_out(S1_v_lani0_time, 6 - 1)) {            /* the waterfall */
        two_frames(S1_Art_GhzWater, S1_v_lani0_frame, 8 * 32, 0x6F000001u, 8);
        return;
    }
    if (timer_out(S1_v_lani1_time, 16 - 1)) {           /* the big flower */
        two_frames(S1_Art_GhzFlower1, S1_v_lani1_frame, 16 * 32, 0x6B800001u, 16);
        return;
    }
    if (!timer_out(S1_v_lani2_time, 8 - 1)) return;     /* the small flower */
    move_b(D(0), m68k_rd8(S1_v_lani2_frame));
    addi_m8(S1_v_lani2_frame, 1);
    and_w(D(0), 3);
    move_b(D(0), m68k_rd8(S1_AniArt_FlowerSeq + sext_w(M68K.d[0])));   /* 0, 1, 2, 1 */
    if (!btst(M68K.d[0], 0)) wr8_flags(S1_v_lani2_time, 128 - 1);   /* frames 0, 2 stay longer */
    lsl_w(D(0), 7);                                     /* * 12 tiles of 32 bytes */
    move_w(D(1), M68K.d[0]);
    add_w(D(0), M68K.d[0]);
    add_w(D(0), M68K.d[1]);
    wr32_flags(VDP_CTRL, 0x6D800001u);
    M68K.a[1] = S1_Art_GhzFlower2;
    M68K.a[1] += sext_w(M68K.d[0]);
    move_w(D(1), 12 - 1);
    load_tiles();
}

/* ---- Marble Zone: the lava surface (three frames), the magma (the oscillating offset
 * picks one of 16 byte shifts of each 16-byte row: AniArt_MZMagma), the torches ------- */
static void andi_m8(uint32_t a, uint8_t m) { uint8_t v = (uint8_t)(m68k_rd8(a) & m); m68k_wr8(a, v); ccr_logic(v, 8); }
static void mulu_imm(uint32_t *d, uint16_t s) { *d = (uint32_t)lo_w(*d) * s; ccr_logic(*d, 32); }

/* The AniArt_MZMagma routine n (0-15): d1 + 1 rows of 16 bytes from a1, one long per row
 * starting n bytes in (odd n: the long after it and the byte at n, ror.l #8; the last
 * three wrap around the row). */
static void mz_magma_shift(unsigned n)
{
    do {
        uint32_t a1 = M68K.a[1], v;
        if (n == 0x0D) {                                /* .magma_DEF0 */
            v = m68k_rd32(a1 + 0xC);
            v = v << 8 | v >> 24;
            v = (v & 0xFFFFFF00u) | m68k_rd8(a1);
            M68K.d[0] = v;
            wr32_flags(M68K.a[6], v);
        } else if (n == 0x0E) {                         /* .magma_EF01: two words */
            m68k_wr16(M68K.a[6], m68k_rd16(a1 + 0xE));
            uint16_t w = m68k_rd16(a1);
            m68k_wr16(M68K.a[6], w); ccr_logic(w, 16);
        } else if (n == 0x0F) {                         /* .magma_F012 */
            v = m68k_rd32(a1);
            v = (v & 0xFFFFFF00u) | m68k_rd8(a1 + 0xF);
            v = v >> 8 | v << 24;
            M68K.d[0] = v;
            wr32_flags(M68K.a[6], v);
        } else if (n & 1) {                             /* move.l off+1(a1),d0; move.b off(a1),d0; ror.l #8 */
            v = m68k_rd32(a1 + n + 1);
            v = (v & 0xFFFFFF00u) | m68k_rd8(a1 + n);
            v = v >> 8 | v << 24;
            M68K.d[0] = v;
            wr32_flags(M68K.a[6], v);
        } else                                          /* move.l off(a1),(a6) */
            wr32_flags(M68K.a[6], m68k_rd32(a1 + n));
        M68K.a[1] += 0x10;
    } while (dbf(1));
}

static void mz(void)
{
    if (timer_out(S1_v_lani0_time, 20 - 1)) {           /* the lava surface */
        M68K.a[1] = S1_Art_MzLava1;
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(S1_v_lani0_frame));
        addi_b(D(0), 1);
        cmp_b(M68K.d[0], 3);
        if (flag(M68K_SR_Z)) moveq(D(0), 0);
        wr8_flags(S1_v_lani0_frame, M68K.d[0]);
        mulu_imm(D(0), 8 * 32);
        M68K.a[1] += sext_w(M68K.d[0]);
        wr32_flags(VDP_CTRL, 0x5C400001u);              /* ArtTile_MZ_Animated_Lava */
        move_w(D(1), 8 - 1);
        load_tiles();
    }
    if (timer_out(S1_v_lani1_time, 2 - 1)) {            /* AniArt_MZ_Magma */
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(S1_v_lani0_frame));
        M68K.a[4] = S1_Art_MzLava2;
        ror_w(D(0), 7);
        M68K.a[4] += sext_w(M68K.d[0]);
        wr32_flags(VDP_CTRL, 0x5A400001u);              /* ArtTile_MZ_Animated_Magma */
        moveq(D(3), 0);
        move_b(D(3), m68k_rd8(S1_v_lani1_frame));
        addi_m8(S1_v_lani1_frame, 1);
        move_b(D(3), m68k_rd8(S1_v_oscillate + 0x0A));
        move_w(D(2), 4 - 1);
        do {
            move_w(D(0), M68K.d[3]);
            add_w(D(0), M68K.d[0]);
            and_w(D(0), 0x1E);
            M68K.a[3] = S1_AniArt_MZMagma;
            move_w(D(0), m68k_rd16(M68K.a[3] + sext_w(M68K.d[0])));
            unsigned n = lo_w(M68K.d[3]) & 0x0F;             /* the routine (d3 * 2 & $1E) */
            M68K.a[3] += sext_w(M68K.d[0]);
            M68K.a[1] = M68K.a[4];
            move_w(D(1), 0x20 - 1);
            mz_magma_shift(n);                          /* jsr (a3) */
            add_w(D(3), 4);
        } while (dbf(2));
        return;
    }
    if (!timer_out(S1_v_lani2_time, 8 - 1)) return;     /* AniArt_MZ_Torch */
    M68K.a[1] = S1_Art_MzTorch;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(S1_v_lani3_frame));
    addi_m8(S1_v_lani3_frame, 1);
    andi_m8(S1_v_lani3_frame, 3);
    mulu_imm(D(0), 6 * 32);
    M68K.a[1] += sext_w(M68K.d[0]);
    wr32_flags(VDP_CTRL, 0x5E400001u);                  /* ArtTile_MZ_Torch */
    move_w(D(1), 6 - 1);
    load_tiles();
}

/* ---- AniArt_SBZ: two smoke puffs in the background, 7 frames of 8 each, then a clear sky
 * for 3 s (puff 1) / 2 s (puff 2) -------------------------------------------------------- */
static void sbz_clear_sky(void)                        /* .clearSky: 6 tiles from a1, then 6 */
{
    move_w(D(1), 12 / 2 - 1);
    load_tiles();
    M68K.a[1] = S1_Art_SbzSmoke;
    move_w(D(1), 12 / 2 - 1);
    load_tiles();
}

/* One puff: false when the next steps run (.check_smokePuff2 / .return), true when done. */
static bool sbz_puff(uint32_t time, uint32_t frame, uint32_t vram_cmd, uint32_t wait, uint8_t wait_frames)
{
    subi_m8(time, 1);
    if (!flag(M68K_SR_N)) return false;
    wr8_flags(time, 8 - 1);
    M68K.a[1] = S1_Art_SbzSmoke;
    wr32_flags(VDP_CTRL, vram_cmd);
    move_b(D(0), m68k_rd8(frame));
    addi_m8(frame, 1);
    and_w(D(0), 7);
    if (flag(M68K_SR_Z)) {                              /* .untilNextPuff */
        wr8_flags(wait, wait_frames);
        sbz_clear_sky();
        return true;
    }
    sub_w(D(0), 1);
    mulu_imm(D(0), 12 * 32);
    M68K.a[1] += sext_w(M68K.d[0]);
    move_w(D(1), 12 - 1);
    load_tiles();
    return true;
}

static void sbz(void)
{
    uint8_t w = m68k_rd8(S1_v_lani0_frame + 4);         /* v_lani2_frame: puff 1's wait */
    ccr_logic(w, 8);
    if (!w) { if (sbz_puff(S1_v_lani0_time, S1_v_lani0_frame, 0x49000002u, S1_v_lani0_frame + 4, 3 * 60)) return; }
    else subi_m8(S1_v_lani0_frame + 4, 1);
    w = m68k_rd8(S1_v_lani0_frame + 5);                 /* .check_smokePuff2: v_lani2_time */
    ccr_logic(w, 8);
    if (w) { subi_m8(S1_v_lani0_frame + 5, 1); return; }
    sbz_puff(S1_v_lani1_time, S1_v_lani1_frame, 0x4A800002u, S1_v_lani0_frame + 5, 2 * 60);
}

void abi_AnimateLevelGfx(void)
{
    uint16_t p = m68k_rd16(S1_f_pause);
    tst_w(p);
    if (p) return;
    M68K.a[6] = VDP_DATA;
    giant_ring();
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(S1_v_zone));
    add_w(D(0), M68K.d[0]);
    uint32_t idx = S1_AniArt_Index;
    move_w(D(0), m68k_rd16(idx + sext_w(M68K.d[0])));
    uint32_t t = idx + sext_w(M68K.d[0]);
    if (t == S1_AniArt_GHZ) ghz();
    else if (t == S1_AniArt_MZ) mz();
    else if (t == S1_AniArt_SBZ) sbz();
    else if (t == S1_AniArt_Ending) ending();
    else if (t == S1_AniArt_none) {}
    else jump_routine(t);
}
