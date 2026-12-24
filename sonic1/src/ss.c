/*
 * ss.c - the special stage (s1disasm: sonic.asm GM_Special; _inc/Special Stage Background
 * & Palette Cycle.asm; _inc/Special Stage Loading & Drawing.asm).
 * Same register interface and bus accesses as the original, one for one; flags as the
 * original leaves them at RTS.
 */
#include <math.h>
#include <stdlib.h>
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])

#define VDP_DATA 0xC00000u
#define VDP_CTRL 0xC00004u

static bool dbf(int n)
{
    uint16_t c = (uint16_t)(M68K.d[n] - 1);
    M68K.d[n] = set_w(M68K.d[n], c);
    return c != 0xFFFF;
}

/* move.l (a)+,(b)+ / move.w (a)+,(b)+ with a1 / a2. */
static void copy_l_a1a2(void)
{
    uint32_t v = m68k_rd32(M68K.a[1]); M68K.a[1] += 4;
    m68k_wr32(M68K.a[2], v); ccr_logic(v, 32); M68K.a[2] += 4;
}

/* ---- PalCycle_SS: the special stage's palette cycle and background canvas ------------------- */
static void palcycle_ss_2(void)
{
    move_w(D(1), m68k_rd16(S1_v_palss_index));
    cmp_w(M68K.d[0], 0x8A);
    if (!(M68K.sr & M68K_SR_C)) add_w(D(1), 1);         /* offsets $8A and up: the second set */
    M68K.d[1] = (uint32_t)lo_w(M68K.d[1]) * 0x2A;       /* mulu.w #$2A,d1 */
    ccr_logic(M68K.d[1], 32);
    M68K.a[1] = S1_Pal_SSCyc2 + sext_w(M68K.d[1]);
    and_w(D(0), 0x7F);
    bool bit0 = M68K.d[0] & 1;                          /* bclr #0,d0 */
    M68K.d[0] &= ~1u;
    ccr_set(M68K_SR_Z, !bit0);
    if (bit0) {                                         /* extra colours on line 4 */
        M68K.a[2] = 0xFFFFFB6Eu;                        /* v_palette_line_4 + $E */
        for (unsigned k = 0; k < 3; k++) {
            uint32_t v = m68k_rd32(M68K.a[1] + 4 * k);
            m68k_wr32(M68K.a[2], v); ccr_logic(v, 32); M68K.a[2] += 4;
        }
    }
    M68K.a[1] += 0xC;                                   /* .offset_even */
    M68K.a[2] = 0xFFFFFB5Au;                            /* v_palette_line_3 + $1A */
    cmp_w(M68K.d[0], 0xA);
    if (!(M68K.sr & M68K_SR_C)) {
        sub_w(D(0), 0xA);
        M68K.a[2] = 0xFFFFFB7Au;                        /* v_palette_line_4 + $1A */
    }
    move_w(D(1), M68K.d[0]);                            /* .offset_0_8: d0 * 3 */
    add_w(D(0), M68K.d[0]);
    add_w(D(0), M68K.d[1]);
    M68K.a[1] += sext_w(M68K.d[0]);
    copy_l_a1a2();
    uint16_t w = m68k_rd16(M68K.a[1]); M68K.a[1] += 2;
    m68k_wr16(M68K.a[2], w); ccr_logic(w, 16); M68K.a[2] += 2;
}

void abi_PalCycle_SS(void)
{
    tst_w(m68k_rd16(S1_f_pause));
    if (!(M68K.sr & M68K_SR_Z)) return;
    sub_m16(S1_v_palss_time, 1);
    if (!(M68K.sr & M68K_SR_N)) return;
    M68K.a[6] = VDP_CTRL;
    move_w(D(0), m68k_rd16(S1_v_palss_num));
    add_m16(S1_v_palss_num, 1);
    and_w(D(0), 0x1F);
    lsl_w(D(0), 2);
    M68K.a[0] = S1_SS_Timing_Values + sext_w(M68K.d[0]);
    move_b(D(0), m68k_rd8(M68K.a[0])); M68K.a[0] += 1;  /* the time */
    if (M68K.sr & M68K_SR_N) move_w(D(0), 0x1FF);       /* -1: $1FF */
    m68k_wr16(S1_v_palss_time, lo_w(M68K.d[0])); ccr_logic(lo_w(M68K.d[0]), 16);
    moveq(D(0), 0);                                     /* the background mode */
    move_b(D(0), m68k_rd8(M68K.a[0])); M68K.a[0] += 1;
    m68k_wr16(S1_v_ssbganim, lo_w(M68K.d[0])); ccr_logic(lo_w(M68K.d[0]), 16);
    M68K.a[1] = S1_SS_BG_Modes + sext_w(M68K.d[0]);
    move_w(D(0), 0x8200);                               /* vreg_fgvram */
    move_b(D(0), m68k_rd8(M68K.a[1])); M68K.a[1] += 1;
    m68k_wr16(M68K.a[6], lo_w(M68K.d[0])); ccr_logic(lo_w(M68K.d[0]), 16);
    uint8_t y = m68k_rd8(M68K.a[1]);                    /* move.b (a1),(v_scrposy_vdp).w */
    m68k_wr8(S1_v_scrposy_vdp, y); ccr_logic(y, 8);
    move_w(D(0), 0x8400);                               /* vreg_bgvram */
    move_b(D(0), m68k_rd8(M68K.a[0])); M68K.a[0] += 1;
    m68k_wr16(M68K.a[6], lo_w(M68K.d[0])); ccr_logic(lo_w(M68K.d[0]), 16);
    m68k_wr32(VDP_CTRL, 0x40000010u); ccr_logic(0x40000010u, 32);   /* VSRAM write */
    uint32_t v = m68k_rd32(S1_v_scrposy_vdp);
    m68k_wr32(VDP_DATA, v); ccr_logic(v, 32);
    moveq(D(0), 0);                                     /* the palette offset */
    move_b(D(0), m68k_rd8(M68K.a[0])); M68K.a[0] += 1;
    if (M68K.sr & M68K_SR_N) { palcycle_ss_2(); return; }
    M68K.a[1] = S1_Pal_SSCyc1 + sext_w(M68K.d[0]);
    M68K.a[2] = 0xFFFFFB4Eu;                            /* v_palette_line_3 + $E */
    for (unsigned k = 0; k < 3; k++) copy_l_a1a2();
}

/* ---- SS_BGAnimate: the background's bubbles / clouds, line by line -------------------------- */
void abi_SS_BGAnimate(void)
{
    move_w(D(0), m68k_rd16(S1_v_ssbganim));
    if (M68K.sr & M68K_SR_Z) {                          /* the grid: no vertical scroll */
        m68k_wr16(S1_v_bgscreenposy, 0); ccr_logic(0, 16);
        uint16_t w = m68k_rd16(S1_v_bgscreenposy);
        m68k_wr16(S1_v_bgscrposy_vdp, w); ccr_logic(w, 16);
    }
    cmp_w(M68K.d[0], 8);
    if (!(M68K.sr & M68K_SR_C)) {                       /* SS_BGBirdCloud: 8-$C */
        cmp_w(M68K.d[0], 0xC);
        if (M68K.sr & M68K_SR_Z) {
            sub_m16(S1_v_bg3screenposx, 1);
            M68K.a[3] = sext_w(S1_v_ss_scroll_clouds & 0xFFFF);
            M68K.d[2] = 0x18000; ccr_logic(0x18000, 32);
            moveq(D(1), 7 - 1);
            do {
                M68K.d[0] = m68k_rd32(M68K.a[3]); ccr_logic(M68K.d[0], 32);
                sub_l(D(0), M68K.d[2]);
                m68k_wr32(M68K.a[3], M68K.d[0]); ccr_logic(M68K.d[0], 32); M68K.a[3] += 4;
                sub_l(D(2), 0x2000);
            } while (dbf(1));
        }
        M68K.a[3] = sext_w(S1_v_ss_scroll_clouds & 0xFFFF);              /* .not_C */
        M68K.a[2] = S1_SS_Cloud_ScrollBlocks;
    } else {
        cmp_w(M68K.d[0], 6);
        if (M68K.sr & M68K_SR_Z) {                      /* the fish: the bubbles rise */
            add_m16(S1_v_bg3screenposx, 1);
            add_m16(S1_v_bgscreenposy, 1);
            uint16_t w = m68k_rd16(S1_v_bgscreenposy);
            m68k_wr16(S1_v_bgscrposy_vdp, w); ccr_logic(w, 16);
        }
        moveq(D(0), 0);                                 /* .not_6 */
        move_w(D(0), m68k_rd16(S1_v_bgscreenposx));
        neg_w(D(0));
        swap_l(D(0));
        M68K.a[1] = S1_SS_Bubble_WobbleData;
        M68K.a[3] = sext_w(S1_v_ss_scroll_bubbles & 0xFFFF);
        moveq(D(3), 10 - 1);
        do {                                            /* SS_BGWobbleLoop */
            move_w(D(0), m68k_rd16(M68K.a[3] + 2));
            abi_CalcSine();
            moveq(D(2), 0);
            move_b(D(2), m68k_rd8(M68K.a[1])); M68K.a[1] += 1;
            muls_w(D(0), (int16_t)lo_w(M68K.d[2]));
            asr_l(D(0), 8);
            m68k_wr16(M68K.a[3], lo_w(M68K.d[0])); ccr_logic(lo_w(M68K.d[0]), 16); M68K.a[3] += 2;
            move_b(D(2), m68k_rd8(M68K.a[1])); M68K.a[1] += 1;
            ext_w(D(2));
            add_m16(M68K.a[3], lo_w(M68K.d[2])); M68K.a[3] += 2;
        } while (dbf(3));
        M68K.a[3] = sext_w(S1_v_ss_scroll_bubbles & 0xFFFF);
        M68K.a[2] = S1_SS_Bubble_ScrollBlocks;
    }
    M68K.a[1] = sext_w(S1_v_hscrolltablebuffer & 0xFFFF);                /* SS_Scroll_CloudsBubbles */
    move_w(D(0), m68k_rd16(S1_v_bg3screenposx));
    neg_w(D(0));
    swap_l(D(0));
    moveq(D(3), 0);
    move_b(D(3), m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
    move_w(D(2), m68k_rd16(S1_v_bgscreenposy));
    neg_w(D(2));
    and_w(D(2), 0xFF);
    lsl_w(D(2), 2);
    do {                                                /* .loop_block */
        move_w(D(0), m68k_rd16(M68K.a[3])); M68K.a[3] += 2;
        M68K.a[3] += 2;
        moveq(D(1), 0);
        move_b(D(1), m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
        sub_w(D(1), 1);
        do {                                            /* .loop_line */
            m68k_wr32(M68K.a[1] + sext_w(M68K.d[2]), M68K.d[0]); ccr_logic(M68K.d[0], 32);
            add_w(D(2), 4);
            and_w(D(2), 0x3FC);
        } while (dbf(1));
    } while (dbf(3));
}

/* ---- SS_BGLoad: the background's nametables (the bird / fish canvases, bubbles, clouds) ------ */
static void eni_to_ram(uint32_t eni, uint16_t tile)    /* lea v_ram_start,a1; lea eni,a0; move.w #tile,d0 */
{
    M68K.a[1] = 0x00FF0000u;
    M68K.a[0] = eni;
    move_w(D(0), tile);
    abi_EniDec();
}

static void ram_tilemap(uint32_t cmd, int8_t w, int8_t h)   /* copyTilemap v_ram_start,... */
{
    M68K.a[1] = 0x00FF0000u;
    M68K.d[0] = cmd; ccr_logic(cmd, 32);
    moveq(D(1), (int8_t)(w - 1));
    moveq(D(2), (int8_t)(h - 1));
    abi_TilemapToVRAM();
}

void abi_SS_BGLoad(void)
{
    eni_to_ram(S1_Eni_SSBg1, 0x4051);                   /* ArtTile_SS_Background_Fish | Tile_Pal3 */
    M68K.d[3] = 0x50000001u; ccr_logic(M68K.d[3], 32);  /* locVRAM $5000 */
    M68K.a[2] = 0x00FF0080u;
    moveq(D(7), 7 - 1);
    do {                                                /* .loop_canvas */
        M68K.d[0] = M68K.d[3]; ccr_logic(M68K.d[0], 32);
        moveq(D(6), 4 - 1);
        moveq(D(4), 0);
        cmp_w(M68K.d[7], 4 - 1);
        if (M68K.sr & M68K_SR_C) moveq(D(4), 1);        /* the fish canvases */
        do {                                            /* .loop_rows */
            moveq(D(5), 8 - 1);
            do {                                        /* .loop_birdfish */
                M68K.a[1] = M68K.a[2];
                M68K.d[4] = set_b(M68K.d[4], lo_b(M68K.d[4]) ^ 1); ccr_logic(lo_b(M68K.d[4]), 8);
                bool draw = (M68K.sr & M68K_SR_Z) == 0;
                if (!draw) {
                    cmp_w(M68K.d[7], 7 - 1);
                    if (M68K.sr & M68K_SR_Z) { M68K.a[1] = 0x00FF0000u; draw = true; }   /* the checkerboard */
                }
                if (draw) {
                    uint32_t save[5];                   /* movem.l d0-d4,-(sp) / (sp)+ */
                    for (int k = 0; k < 5; k++) save[k] = M68K.d[k];
                    moveq(D(1), 8 - 1);
                    moveq(D(2), 8 - 1);
                    abi_TilemapToVRAM();
                    for (int k = 0; k < 5; k++) M68K.d[k] = save[k];
                }
                add_l(D(0), 0x10u << 16);               /* .skip_birdfish */
            } while (dbf(5));
            add_l(D(0), 0x380u << 16);
            M68K.d[4] = set_b(M68K.d[4], lo_b(M68K.d[4]) ^ 1); ccr_logic(lo_b(M68K.d[4]), 8);
        } while (dbf(6));
        add_l(D(3), 0x1000u << 16);
        if (M68K.sr & M68K_SR_N) {                      /* past $7FFF: the command's bank bits */
            swap_l(D(3));
            add_l(D(3), 0xC000);
            swap_l(D(3));
        }
        M68K.a[2] += 0x80;                              /* .vdp_ok */
    } while (dbf(7));
    eni_to_ram(S1_Eni_SSBg2, 0x4000);                   /* ArtTile_SS_Background_Clouds | Tile_Pal3 */
    ram_tilemap(0x40000003u, 64, 32);                   /* the bubbles */
    ram_tilemap(0x50000003u, 64, 64);                   /* the clouds */
}

/* ======================================================================================
 * The layout (s1disasm: _inc/Special Stage Loading & Drawing.asm). RAM buffers addressed
 * with `lea (...).l` hold their 24-bit address ($00FFxxxx), those with `.w` the
 * sign-extended one ($FFFFxxxx), as the original's registers.
 * ====================================================================================== */

enum { SS_BLOCK = 0x18, SS_MATRIX = 16, SS_ROW = 0x80, SPRITES_MAX = 80 };
#define SS_LAYOUT_BASE   0x00FF0000u
#define SS_LAYOUT_ACTUAL 0x00FF1020u
#define SS_DECOMPRESS    0x00FF4000u
#define SS_SPRITESET     0x00FF4000u
#define SS_ANIMATIONS    0x00FF4400u
#define SS_ROTMATRIX     0xFFFF8000u
#define V_PLAYER_ROUTINE 0xFFFFD024u

static void wr8_flags(uint32_t a, uint32_t v)  { m68k_wr8(a, (uint8_t)v); ccr_logic(v & 0xFF, 8); }
static void wr16_flags(uint32_t a, uint32_t v) { m68k_wr16(a, (uint16_t)v); ccr_logic(v & 0xFFFF, 16); }
static void wr32_flags(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }

static void divu_small(uint32_t *d, uint16_t s)        /* divu.w #s,d: dividend < $10000, no overflow */
{
    uint32_t n = *d, q = n / s, r = n % s;
    *d = (q & 0xFFFF) | r << 16;
    ccr_logic(q, 16);
}

/* subq.b #1,(a) / move.b #v,(a) / addq.b #1,(a) / andi.b #m,(a): the four counters. */
static bool tick(uint32_t time, uint8_t reset)
{
    subi_m8(time, 1);
    if (!(M68K.sr & M68K_SR_N)) return false;
    wr8_flags(time, reset);
    return true;
}
static void andi_mem8(uint32_t a, uint8_t m)
{
    uint8_t v = (uint8_t)(m68k_rd8(a) & m);
    m68k_wr8(a, v); ccr_logic(v, 8);
}

/* ---- SS_AnimateBlocks: wall rotation and palettes, rings, goal / bumper / emerald, glass ---- */
void abi_SS_AnimateBlocks(void)
{
    M68K.a[1] = SS_SPRITESET + 8 + 5 - 1;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(S1_v_ssangle));
    lsr_b(D(0), 2);
    and_w(D(0), 0xF);
    moveq(D(1), 0x24 - 1);                              /* id_SS_WallGreen_8 - 1 */
    do {
        wr16_flags(M68K.a[1], M68K.d[0]);
        M68K.a[1] += 8;
    } while (dbf(1));

    M68K.a[1] = SS_SPRITESET + 5;                       /* the rings: 4 frames */
    if (tick(S1_v_ani1_time, 8 - 1)) {
        addi_m8(S1_v_ani1_frame, 1);
        andi_mem8(S1_v_ani1_frame, 3);
    }
    wr8_flags(M68K.a[1] + 8 * 0x3A, m68k_rd8(S1_v_ani1_frame));

    if (tick(S1_v_ani2_time, 8 - 1)) {                  /* 2 frames */
        addi_m8(S1_v_ani2_frame, 1);
        andi_mem8(S1_v_ani2_frame, 1);
    }
    move_b(D(0), m68k_rd8(S1_v_ani2_frame));
    static const uint8_t two[] = { 0x27, 0x2C, 0x29, 0x2A, 0x3B, 0x3C, 0x3D, 0x3E, 0x3F, 0x40 };
    for (unsigned k = 0; k < sizeof two; k++) wr8_flags(M68K.a[1] + 8u * two[k], M68K.d[0]);

    if (tick(S1_v_ani3_time, 5 - 1)) {                  /* glass */
        addi_m8(S1_v_ani3_frame, 1);
        andi_mem8(S1_v_ani3_frame, 3);
    }
    move_b(D(0), m68k_rd8(S1_v_ani3_frame));
    for (unsigned id = 0x2D; id <= 0x30; id++) wr8_flags(M68K.a[1] + 8 * id, M68K.d[0]);

    if (tick(S1_v_ani0_time, 8 - 1)) {                  /* the walls' palettes, backwards */
        subi_m8(S1_v_ani0_frame, 1);
        andi_mem8(S1_v_ani0_frame, 7);
    }
    M68K.a[1] = SS_SPRITESET + 8 + 8 + 6;
    M68K.a[0] = S1_SS_Wall_Palettes_VRAM;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(S1_v_ani0_frame));
    add_w(D(0), M68K.d[0]);
    M68K.a[0] += sext_w(M68K.d[0]);
    for (int set = 0; set < 4; set++) {
        for (unsigned k = 0; k < 8; k++) wr16_flags(M68K.a[1] + 8 * k, m68k_rd16(M68K.a[0] + 2 * k));
        M68K.a[0] += 2 * 0x10;
        M68K.a[1] += 8 * 9;
    }
}

/* ---- SS_FindFreeAnimationSlot: a2 = a free slot of the animation queue (or past its end) ---- */
void abi_SS_FindFreeAnimationSlot(void)
{
    M68K.a[2] = SS_ANIMATIONS;
    move_w(D(0), 0x20 - 1);
    do {
        ccr_logic(m68k_rd8(M68K.a[2]), 8);
        if (M68K.sr & M68K_SR_Z) return;
        M68K.a[2] += 8;
    } while (dbf(0));
}

/* ---- SS_ExecuteAnimationQueue and its six animations (a0 = the slot) ------------------------ */
enum { ss_ani_id = 0, ss_ani_delay = 2, ss_ani_frame = 3, ss_ani_block = 4 };

/* The common start: the delay, then the next block ID from DATA in d0, a1 = the block. False:
 * the delay has not run out. */
static bool ani_step(uint8_t delay, uint32_t data)
{
    subi_m8(M68K.a[0] + ss_ani_delay, 1);
    if (!(M68K.sr & M68K_SR_N)) return false;
    wr8_flags(M68K.a[0] + ss_ani_delay, delay);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(M68K.a[0] + ss_ani_frame));
    addi_m8(M68K.a[0] + ss_ani_frame, 1);
    M68K.a[1] = m68k_rd32(M68K.a[0] + ss_ani_block);
    move_b(D(0), m68k_rd8(data + sext_w(M68K.d[0])));
    return true;
}
static void ani_clear(void)
{
    m68k_clr32(M68K.a[0]); ccr_logic(0, 32);
    m68k_clr32(M68K.a[0] + ss_ani_block); ccr_logic(0, 32);
}
/* Ring sparks, 1-up, emerald sparks, glass: the block takes each ID; 0 ends. */
static bool ani_write_step(uint8_t delay, uint32_t data)
{
    if (!ani_step(delay, data)) return false;
    wr8_flags(M68K.a[1], M68K.d[0]);
    return (M68K.sr & M68K_SR_Z) != 0;
}
/* Bumper, R: the block takes each ID; at the end, IDLE. */
static void ani_reset_step(uint8_t delay, uint32_t data, uint8_t idle)
{
    if (!ani_step(delay, data)) return;
    if (M68K.sr & M68K_SR_Z) {
        ani_clear();
        wr8_flags(M68K.a[1], idle);
        return;
    }
    wr8_flags(M68K.a[1], M68K.d[0]);
}

static void ss_ani_ring_sparks(void) { if (ani_write_step(5, S1_SS_AniRingData)) ani_clear(); }
static void ss_ani_bumper(void)      { ani_reset_step(7, S1_SS_AniBumpData, 0x25); }   /* id_SS_Bumper */
static void ss_ani_1up(void)         { if (ani_write_step(5, S1_SS_Ani1UpData)) ani_clear(); }
static void ss_ani_reverse(void)     { ani_reset_step(7, S1_SS_AniRevData, 0x2B); }    /* id_SS_R */
static void ss_ani_emerald_sparks(void)
{
    if (!ani_write_step(5, S1_SS_AniEmerData)) return;
    ani_clear();
    wr8_flags(V_PLAYER_ROUTINE, 4);                     /* SonicSS_ExitStage */
    move_w(D(0), 0xA8);                                 /* sfx_SSGoal */
    abi_QueueSound2();
}
static void ss_ani_glass(void)
{
    if (!ani_write_step(1, S1_SS_AniGlassData)) return;
    wr8_flags(M68K.a[1], m68k_rd8(M68K.a[0] + ss_ani_block));   /* the weaker glass */
    ani_clear();
}

void abi_SS_ExecuteAnimationQueue(void)
{
    M68K.a[0] = SS_ANIMATIONS;
    move_w(D(7), 0x20 - 1);
    do {
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(M68K.a[0] + ss_ani_id));
        if (!(M68K.sr & M68K_SR_Z)) {
            lsl_w(D(0), 2);
            M68K.a[1] = m68k_rd32(S1_SS_AniIndex - 4 + sext_w(M68K.d[0]));
            switch (M68K.a[1] & 0xFFFFFF) {             /* jsr (a1) */
            case S1_SS_AniRingSparks:    ss_ani_ring_sparks(); break;
            case S1_SS_AniBumper:        ss_ani_bumper(); break;
            case S1_SS_Ani1Up:           ss_ani_1up(); break;
            case S1_SS_AniReverse:       ss_ani_reverse(); break;
            case S1_SS_AniEmeraldSparks: ss_ani_emerald_sparks(); break;
            case S1_SS_AniGlassBlock:    ss_ani_glass(); break;
            default:                     call_routine(M68K.a[1]); break;
            }
        }
        M68K.a[0] += 8;
    } while (dbf(7));
}

/* ---- SS_ShowLayout: animate, rotate the 16 x 16 grid around the camera, draw its blocks ----- */
static void movem_w_restore(int n, const uint16_t *w)  /* movem.w (sp)+,d0-dN: sign-extended */
{
    for (int k = 0; k <= n; k++) M68K.d[k] = sext_w(w[k]);
}

/*
 * MOD(widescreen): the stage drawn from a grid of WIDE_GRID x WIDE_GRID blocks instead of
 * 16 x 16 (384 pixels: a wider picture showed its sides empty while the grid was not
 * turned; 24 reach the corners of the widest, 265 pixels from the centre, at any angle). The same centre, the same rotation arithmetic as .rotateRows (sine and cosine
 * x 24, 16 x 16 multiplications, >> 8), the same block drawing; the game's own rotation
 * matrix in RAM (SS_ROTMATRIX) is still computed as the original does (state unchanged).
 * The cells outside the layout's rows are skipped. The console's 80 sprites do not always
 * reach for a picture so wide: the cells furthest to the sides are left out then, instead of
 * the last rows.
 */
enum { WIDE_GRID = 24 };

/*
 * MOD(ss-smooth): the maze turned smoothly. The game draws it at its angle's high byte
 * rounded to 4 (64 positions a turn: a 5.6-degree jump every 16 frames at the usual speed);
 * with the mod the drawing (this grid, also at 320 wide) uses the whole angle word (65536 a
 * turn: v_ssrotate's steps each frame) in floating point. The game's state is unchanged
 * (its rotation matrix in RAM, Sonic's gravity: still the rounded angle); only the picture.
 */
bool s1_ss_smooth;

static void wide_grid(uint16_t d5_saved)
{
    (void)d5_saved;
    M68K.d[0] = set_w(M68K.d[0], m68k_rd8(S1_v_ssangle) & 0xFC);
    abi_CalcSine();
    int32_t sn = (int16_t)lo_w(M68K.d[0]), cs = (int16_t)lo_w(M68K.d[1]);
    int32_t s24 = (int16_t)(sn * SS_BLOCK), c24 = (int16_t)(cs * SS_BLOCK);   /* muls.w #$18 */
    unsigned camx = m68k_rd16(S1_v_screenposx), camy = m68k_rd16(S1_v_screenposy);
    int k = (WIDE_GRID - SS_MATRIX) / 2;
    int16_t x0 = (int16_t)(-(int)(camx % SS_BLOCK) - (WIDE_GRID - 1) * SS_BLOCK / 2);
    int16_t y = (int16_t)(-(int)(camy % SS_BLOCK) - (WIDE_GRID - 1) * SS_BLOCK / 2);
    int row0 = (int)(camy / SS_BLOCK) - k, col0 = (int)(camx / SS_BLOCK) - k;
    double fs = 0, fc = 0;                              /* ss-smooth: the exact angle, x 256 */
    if (s1_ss_smooth) {
        double a = (double)m68k_rd16(S1_v_ssangle) * (6.283185307179586 / 65536.0);
        fs = sin(a) * 256.0;
        fc = cos(a) * 256.0;
    }
    struct { int16_t x, y; uint16_t gfx; uint8_t pieces; uint32_t map; } cell[WIDE_GRID * WIDE_GRID];
    int cells = 0, pieces = 0, room = 80 - (int)(M68K.d[5] & 0xFF);
    for (int r = 0; r < WIDE_GRID; r++, y = (int16_t)(y + SS_BLOCK)) {
        int32_t px = x0 * cs - y * sn, py = x0 * sn + y * cs;
        for (int c = 0; c < WIDE_GRID; c++, px += c24, py += s24) {
            if (s1_ss_smooth) {                         /* this cell's place at the exact angle */
                double cx = (double)(x0 + c * SS_BLOCK), cy = (double)y;
                px = (int32_t)lround(cx * fc - cy * fs);
                py = (int32_t)lround(cx * fs + cy * fc);
            }
            int row = row0 + r, col = col0 + c;
            if (row < 0 || col < 0 || col >= SS_ROW ||
                row >= (int)((SS_DECOMPRESS - SS_LAYOUT_BASE) / SS_ROW)) continue;   /* the layout's RAM */
            uint8_t id = m68k_rd8(SS_LAYOUT_BASE + (uint32_t)(row * SS_ROW + col));
            if (!id || id > 0x4E) continue;             /* blank, past id_SS_Glass_Ani4 */
            int x = (int16_t)(px >> 8) + 128 + 320 / 2, yy = (int16_t)(py >> 8) + 128 + 224 / 2;
            if (x < 128 - 16 - s1_wide_px || x >= 128 + 320 + 16 + s1_wide_px) continue;
            if (yy < 128 - 16 || yy >= 128 + 224 + 16) continue;
            uint32_t a5 = SS_SPRITESET + (uint32_t)id * 8;
            uint32_t map = m68k_rd32(a5);
            uint16_t frame = m68k_rd16(a5 + 4);
            map += (uint32_t)(int16_t)m68k_rd16(map + (uint32_t)(frame * 2));
            unsigned n = m68k_rd8(map);
            if (!n) continue;                           /* a blank frame */
            cell[cells].x = (int16_t)x;
            cell[cells].y = (int16_t)yy;
            cell[cells].gfx = m68k_rd16(a5 + 6);
            cell[cells].pieces = (uint8_t)n;
            cell[cells++].map = map + 1;
            pieces += (int)n;
        }
    }
    while (pieces > room && s1_wide_px) {
        int out = -1, far = 160 - SS_BLOCK / 2;         /* never one well inside the 320 view */
        for (int i = 0; i < cells; i++) {
            int d = abs(cell[i].x - (128 + 160));
            if (cell[i].pieces && d > far) { far = d; out = i; }
        }
        if (out < 0) break;
        pieces -= cell[out].pieces;
        cell[out].pieces = 0;
    }
    for (int i = 0; i < cells; i++) {
        if (!cell[i].pieces) continue;
        M68K.a[1] = cell[i].map;
        M68K.a[3] = sext_w(cell[i].gfx);
        M68K.d[1] = set_w(M68K.d[1], (uint16_t)(cell[i].pieces - 1));
        M68K.d[2] = set_w(M68K.d[2], (uint16_t)cell[i].y);
        M68K.d[3] = set_w(M68K.d[3], (uint16_t)cell[i].x);
        abi_BuildSpr_Normal();
    }
}

void abi_SS_ShowLayout(void)
{
    abi_SS_AnimateBlocks();
    abi_SS_ExecuteAnimationQueue();
    uint16_t d5_saved = lo_w(M68K.d[5]);                /* move.w d5,-(sp) */
    M68K.a[1] = SS_ROTMATRIX;
    move_b(D(0), m68k_rd8(S1_v_ssangle));
    and_b(D(0), 0xFC);
    abi_CalcSine();
    move_w(D(4), M68K.d[0]);
    move_w(D(5), M68K.d[1]);
    muls_w(D(4), SS_BLOCK);
    muls_w(D(5), SS_BLOCK);
    moveq(D(2), 0);
    move_w(D(2), m68k_rd16(S1_v_screenposx));
    divu_small(D(2), SS_BLOCK);
    swap_l(D(2));
    neg_w(D(2));
    add_w(D(2), (uint16_t)-(SS_MATRIX - 1) * SS_BLOCK / 2);
    moveq(D(3), 0);
    move_w(D(3), m68k_rd16(S1_v_screenposy));
    divu_small(D(3), SS_BLOCK);
    swap_l(D(3));
    neg_w(D(3));
    add_w(D(3), (uint16_t)-(SS_MATRIX - 1) * SS_BLOCK / 2);
    move_w(D(7), SS_MATRIX - 1);
    do {                                                /* .rotateRows */
        uint16_t row[3] = { lo_w(M68K.d[0]), lo_w(M68K.d[1]), lo_w(M68K.d[2]) };
        neg_w(D(0));
        muls_w(D(1), (int16_t)lo_w(M68K.d[2]));         /* X * cos */
        muls_w(D(0), (int16_t)lo_w(M68K.d[3]));         /* Y * -sin */
        M68K.d[6] = M68K.d[0]; ccr_logic(M68K.d[6], 32);
        add_l(D(6), M68K.d[1]);
        movem_w_restore(1, row);
        muls_w(D(0), (int16_t)lo_w(M68K.d[2]));         /* X * sin */
        muls_w(D(1), (int16_t)lo_w(M68K.d[3]));         /* Y * cos */
        add_l(D(1), M68K.d[0]);
        M68K.d[2] = M68K.d[6]; ccr_logic(M68K.d[2], 32);
        move_w(D(6), SS_MATRIX - 1);
        do {                                            /* .rotateCellsInRow */
            M68K.d[0] = M68K.d[2]; ccr_logic(M68K.d[0], 32);
            asr_l(D(0), 8);
            wr16_flags(M68K.a[1], M68K.d[0]); M68K.a[1] += 2;
            M68K.d[0] = M68K.d[1]; ccr_logic(M68K.d[0], 32);
            asr_l(D(0), 8);
            wr16_flags(M68K.a[1], M68K.d[0]); M68K.a[1] += 2;
            add_l(D(2), M68K.d[5]);
            add_l(D(1), M68K.d[4]);
        } while (dbf(6));
        movem_w_restore(2, row);
        add_w(D(3), SS_BLOCK);
    } while (dbf(7));
    M68K.d[5] = set_w(M68K.d[5], d5_saved);             /* move.w (sp)+,d5: no flags */

    M68K.a[0] = SS_LAYOUT_BASE;
    moveq(D(0), 0);
    move_w(D(0), m68k_rd16(S1_v_screenposy));
    divu_small(D(0), SS_BLOCK);
    M68K.d[0] = (uint32_t)lo_w(M68K.d[0]) * SS_ROW;    /* mulu.w #$80,d0 */
    ccr_logic(M68K.d[0], 32);
    M68K.a[0] += M68K.d[0];
    moveq(D(0), 0);
    move_w(D(0), m68k_rd16(S1_v_screenposx));
    divu_small(D(0), SS_BLOCK);
    M68K.a[0] += sext_w(M68K.d[0]);
    if (s1_wide_px || s1_ss_smooth) {                   /* MOD(widescreen, ss-smooth): the mod's grid */
        wide_grid(d5_saved);
        goto unlink;
    }
    M68K.a[4] = SS_ROTMATRIX;
    move_w(D(7), SS_MATRIX - 1);
    do {                                                /* .loopAllRows */
        move_w(D(6), SS_MATRIX - 1);
        do {                                            /* .loopRow */
            moveq(D(0), 0);
            move_b(D(0), m68k_rd8(M68K.a[0])); M68K.a[0] += 1;
            if (M68K.sr & M68K_SR_Z) goto next;         /* blank */
            cmp_b(M68K.d[0], 0x4E);                     /* past id_SS_Glass_Ani4 */
            if (!(M68K.sr & (M68K_SR_C | M68K_SR_Z))) goto next;
            move_w(D(3), m68k_rd16(M68K.a[4]));
            add_w(D(3), 128 + 320 / 2);
            cmp_w(M68K.d[3], (uint32_t)(128 - 16 - s1_wide_px));   /* MOD(widescreen): the */
            if (M68K.sr & M68K_SR_C) goto next;                     /* wide picture's sides */
            cmp_w(M68K.d[3], (uint32_t)(128 + 320 + 16 + s1_wide_px));
            if (!(M68K.sr & M68K_SR_C)) goto next;
            move_w(D(2), m68k_rd16(M68K.a[4] + 2));
            add_w(D(2), 128 + 224 / 2);
            cmp_w(M68K.d[2], 128 - 16);
            if (M68K.sr & M68K_SR_C) goto next;
            cmp_w(M68K.d[2], 128 + 224 + 16);
            if (!(M68K.sr & M68K_SR_C)) goto next;
            M68K.a[5] = SS_SPRITESET;
            lsl_w(D(0), 3);
            M68K.a[5] += sext_w(M68K.d[0]);
            M68K.a[1] = m68k_rd32(M68K.a[5]); M68K.a[5] += 4;
            move_w(D(1), m68k_rd16(M68K.a[5])); M68K.a[5] += 2;
            add_w(D(1), M68K.d[1]);
            M68K.a[1] += sext_w(m68k_rd16(M68K.a[1] + sext_w(M68K.d[1])));
            M68K.a[3] = sext_w(m68k_rd16(M68K.a[5])); M68K.a[5] += 2;
            moveq(D(1), 0);
            move_b(D(1), m68k_rd8(M68K.a[1])); M68K.a[1] += 1;
            sub_b(D(1), 1);
            if (M68K.sr & M68K_SR_N) goto next;         /* a blank frame */
            abi_BuildSpr_Normal();
        next:
            M68K.a[4] += 4;
        } while (dbf(6));
        M68K.a[0] += SS_ROW - SS_MATRIX;
    } while (dbf(7));
unlink:
    wr8_flags(S1_v_spritecount, M68K.d[5]);
    cmp_b(M68K.d[5], SPRITES_MAX);
    if (M68K.sr & M68K_SR_Z) { wr8_flags(M68K.a[2] - 5, 0); return; }   /* unlink the one before */
    m68k_wr32(M68K.a[2], 0); ccr_logic(0, 32);         /* unlink the last sprite */
}

/* ---- SS_Load: the next stage without its emerald; Sonic's start, the layout, the sprite set --- */
void abi_SS_Load(void)
{
    for (;;) {
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(S1_v_lastspecial));
        addi_m8(S1_v_lastspecial, 1);
        ccr_cmp(m68k_rd8(S1_v_lastspecial), 6, 8);
        if (!(M68K.sr & M68K_SR_C)) wr8_flags(S1_v_lastspecial, 0);
        ccr_cmp(m68k_rd8(S1_v_emeralds), 6, 8);         /* SS_FindUnbeatenStage */
        if (M68K.sr & M68K_SR_Z) break;                 /* all six: load it anyway */
        moveq(D(1), 0);
        move_b(D(1), m68k_rd8(S1_v_emeralds));
        sub_b(D(1), 1);
        if (M68K.sr & M68K_SR_C) break;                 /* none yet */
        M68K.a[3] = sext_w(S1_v_emldlist & 0xFFFF);
        bool have = false;
        do {
            cmp_b(M68K.d[0], m68k_rd8(M68K.a[3] + sext_w(M68K.d[1])));
            if (M68K.sr & M68K_SR_Z) { have = true; break; }
        } while (dbf(1));
        if (!have) break;                               /* else: the next stage */
    }
    lsl_w(D(0), 2);                                     /* SS_LoadData */
    M68K.a[1] = S1_SS_StartLoc + sext_w(M68K.d[0]);
    wr16_flags(0xFFFFD008u, m68k_rd16(M68K.a[1])); M68K.a[1] += 2;   /* v_player + obX */
    wr16_flags(0xFFFFD00Cu, m68k_rd16(M68K.a[1])); M68K.a[1] += 2;   /* v_player + obY */
    M68K.a[0] = m68k_rd32(S1_SS_LayoutIndex + sext_w(M68K.d[0]));
    M68K.a[1] = SS_DECOMPRESS;
    move_w(D(0), 0);
    abi_EniDec();
    M68K.a[1] = SS_LAYOUT_BASE;
    move_w(D(0), (SS_DECOMPRESS - SS_LAYOUT_BASE) / 4 - 1);
    do { m68k_clr32(M68K.a[1]); ccr_logic(0, 32); M68K.a[1] += 4; } while (dbf(0));
    M68K.a[1] = SS_LAYOUT_ACTUAL;
    M68K.a[0] = SS_DECOMPRESS;
    moveq(D(1), 0x40 - 1);
    do {                                                /* rows of $40 cells, $40 bytes of padding */
        moveq(D(2), SS_ROW / 2 - 1);
        do {
            uint8_t b = m68k_rd8(M68K.a[0]); M68K.a[0] += 1;
            wr8_flags(M68K.a[1], b); M68K.a[1] += 1;
        } while (dbf(2));
        M68K.a[1] += SS_ROW / 2;
    } while (dbf(1));
    M68K.a[1] = SS_SPRITESET + 8;
    M68K.a[0] = S1_SS_MapIndex;
    moveq(D(1), (S1_SS_MapIndex_End - S1_SS_MapIndex) / 6 - 1);
    do {
        uint32_t l = m68k_rd32(M68K.a[0]); M68K.a[0] += 4;
        m68k_wr32(M68K.a[1], l); ccr_logic(l, 32); M68K.a[1] += 4;
        wr16_flags(M68K.a[1], 0); M68K.a[1] += 2;
        wr8_flags(M68K.a[1] - 1, m68k_rd8(M68K.a[0] - 4));   /* the frame ID to the low byte */
        wr16_flags(M68K.a[1], m68k_rd16(M68K.a[0])); M68K.a[0] += 2; M68K.a[1] += 2;
    } while (dbf(1));
    M68K.a[1] = SS_ANIMATIONS;
    move_w(D(1), (0x100) / 4 - 1);
    do { m68k_clr32(M68K.a[1]); ccr_logic(0, 32); M68K.a[1] += 4; } while (dbf(1));
}

/* ======================================================================================
 * GM_Special: the game mode (s1disasm: sonic.asm GM_Special to SS_ToNextScreen; REV01,
 * FixBugs = 0). It waits for VBlank (the fades, the frame loops): hybrid runs only, as
 * GM_Level. The set-up, the stage's frame loop, one second of white fade-out, then the
 * results screen (object $7E) until it sets f_restart.
 * ====================================================================================== */

#define NEM_TITLECARD 0x039204u
#define F_DEBUGCHEAT  0xFFFFE2u
#define V_SSRESCARD   0xFFD5C0u
enum { ID_SEGA = 0x00, ID_LEVEL = 0x0C, ID_SPECIAL = 0x10 };

static void clear_ram(uint32_t start, uint16_t longs)  /* clearRAM */
{
    M68K.a[1] = sext_w(start & 0xFFFF);
    moveq(D(0), 0);
    move_w(D(1), longs - 1u);
    do {
        m68k_wr32(M68K.a[1], M68K.d[0]); ccr_logic(M68K.d[0], 32);
        M68K.a[1] += 4;
    } while (dbf(1));
}

static void display(bool on)                           /* enable_display / disable_display */
{
    move_w(D(0), m68k_rd16(S1_v_vdp_buffer1));
    if (on) move_b(D(0), lo_b(M68K.d[0]) | 0x40);
    else and_b(D(0), 0xBF);
    wr16_flags(VDP_CTRL, M68K.d[0]);
}

static uint16_t tst16(uint32_t a) { uint16_t v = m68k_rd16(a); ccr_logic(v, 16); return v; }

static void ss_frame(uint8_t vblank)                   /* the frame shared by SS_MainLoop and SS_FinLoop */
{
    wr8_flags(S1_v_vblank_routine, vblank);
    abi_WaitForVBlank();
    abi_MoveSonicInDemo();
    wr16_flags(S1_v_jpadhold2, m68k_rd16(S1_v_jpadhold1));
    abi_ExecuteObjects();
    abi_BuildSprites();
    abi_SS_ShowLayout();
    abi_SS_BGAnimate();
}

void abi_GM_Special(void)
{
    move_w(D(0), 0xCA);                                 /* sfx_EnterSS */
    abi_QueueSound2();
    abi_PaletteWhiteOut();
    M68K.sr = 0x2700;                                   /* disable_ints */
    M68K.a[6] = VDP_CTRL;
    wr16_flags(M68K.a[6], 0x8B03);                      /* line scroll */
    wr16_flags(M68K.a[6], 0x8004);                      /* 8-colour mode */
    wr16_flags(S1_v_hblank_hreg, 0x8AAF);               /* vreg_hintrate | 175 */
    wr16_flags(M68K.a[6], 0x9011);                      /* 128-cell planes */
    display(false);
    abi_ClearScreen();
    M68K.sr = 0x2300;                                   /* enable_ints */
    M68K.a[5] = VDP_CTRL;                               /* fillVRAM: the nametables */
    wr16_flags(M68K.a[5], 0x8F01);
    wr32_flags(M68K.a[5], 0x946F93FFu);
    wr16_flags(M68K.a[5], 0x9780);
    wr32_flags(M68K.a[5], 0x50000081u);
    wr16_flags(VDP_DATA, 0);
    do move_w(D(1), m68k_rd16(M68K.a[5])); while (btst(M68K.d[1], 1));
    wr16_flags(M68K.a[5], 0x8F02);
    abi_SS_BGLoad();
    moveq(D(0), 0x14);                                  /* plcid_SpecialStage */
    abi_QuickPLC();
    clear_ram(S1_v_player, 0x2000 / 4);                 /* v_objspace */
    clear_ram(0xFFF700u, 0x100 / 4);                    /* v_levelvariables */
    clear_ram(0xFFFE60u, 0xA0 / 4);                     /* v_timingvariables */
    clear_ram(0xFFAA00u, 0x200 / 4);                    /* v_ngfx_buffer */
    m68k_clr8(S1_f_wtr_state); ccr_logic(0, 8);
    m68k_clr16(S1_f_restart); ccr_logic(0, 16);
    moveq(D(0), 0xA);                                   /* palid_Special */
    abi_PalLoad_Fade();
    abi_SS_Load();
    if (s1_fixbugs) {                                   /* MOD(fixbugs): bounds for debug mode */
        wr16_flags(S1_v_limittop2, 0x2B0);
        wr16_flags(S1_v_limitbtm2, 0x7D0);
        wr16_flags(S1_v_limitleft2, 0x2E0);
        wr16_flags(S1_v_limitright2, 0x7A0);
    }
    wr32_flags(S1_v_screenposx, 0);
    wr32_flags(S1_v_screenposy, 0);
    wr8_flags(S1_v_player, 0x09);                       /* id_SonicSpecial */
    abi_PalCycle_SS();
    m68k_clr16(S1_v_ssangle); ccr_logic(0, 16);
    wr16_flags(0xFFF782u, 0x40);                        /* v_ssrotate = ss_rotatespeed */
    move_w(D(0), 0x89);                                 /* bgm_SS */
    abi_QueueSound1();
    wr16_flags(S1_v_btnpushtime1, 0);
    M68K.a[1] = S1_DemoDataPtr;
    moveq(D(0), 6);                                     /* the special stage demo */
    lsl_w(D(0), 2);
    M68K.a[1] = m68k_rd32(M68K.a[1] + sext_w(M68K.d[0]));
    wr8_flags(S1_v_btnpushtime2, m68k_rd8(M68K.a[1] + 1));
    subi_m8(S1_v_btnpushtime2, 1);
    m68k_clr16(S1_v_rings); ccr_logic(0, 16);
    m68k_clr8(S1_v_lifecount); ccr_logic(0, 8);
    wr16_flags(S1_v_debuguse, 0);
    wr16_flags(S1_v_generictimer, 1800);                /* the demo: 30 seconds */
    ccr_logic(m68k_rd8(F_DEBUGCHEAT), 8);
    if (!(M68K.sr & M68K_SR_Z) && btst(m68k_rd8(S1_v_jpadhold1), 6))   /* A held */
        wr8_flags(S1_f_debugmode, 1);
    display(true);                                      /* SS_NoDebug */
    abi_PaletteWhiteIn();

    for (;;) {                                          /* SS_MainLoop */
        abi_PauseGame();
        ss_frame(0x0A);                                 /* id_VBlank_SpecialStage */
        if (tst16(S1_f_demo) && !tst16(S1_v_generictimer)) {
            wr8_flags(S1_v_gamemode, ID_SEGA);          /* SS_ToSegaScreen */
            return;
        }
        ccr_cmp(m68k_rd8(S1_v_gamemode), ID_SPECIAL, 8);   /* SS_ChkEnd */
        if (!(M68K.sr & M68K_SR_Z)) break;
    }
    if (tst16(S1_f_demo)) {                             /* SS_ToNextScreen (REV01) */
        ccr_cmp(m68k_rd8(S1_v_gamemode), ID_LEVEL, 8);
        if (M68K.sr & M68K_SR_Z) wr8_flags(S1_v_gamemode, ID_SEGA);
        return;
    }
    wr8_flags(S1_v_gamemode, ID_LEVEL);
    ccr_cmp(m68k_rd16(S1_v_zone), 0x0503, 16);          /* past FZ (id_FZ + 1)? */
    if (!(M68K.sr & M68K_SR_C)) { m68k_clr16(S1_v_zone); ccr_logic(0, 16); }
    wr16_flags(S1_v_generictimer, 60);                  /* SS_Finish */
    wr16_flags(S1_v_pfade_start, 0x003F);
    m68k_clr16(S1_v_palchgspeed); ccr_logic(0, 16);
    do {                                                /* SS_FinLoop */
        ss_frame(0x16);                                 /* id_VBlank_Continue */
        sub_m16(S1_v_palchgspeed, 1);
        if (M68K.sr & M68K_SR_N) {
            wr16_flags(S1_v_palchgspeed, 2);
            abi_WhiteOut_ToWhite();
        }
    } while (tst16(S1_v_generictimer));
    M68K.sr = 0x2700;                                   /* the results screen */
    M68K.a[6] = VDP_CTRL;
    wr16_flags(M68K.a[6], 0x8230);                      /* plane A at $C000 */
    wr16_flags(M68K.a[6], 0x8407);                      /* plane B at $E000 */
    wr16_flags(M68K.a[6], 0x9001);                      /* 64x32 planes */
    abi_ClearScreen();
    wr32_flags(VDP_CTRL, 0x70000002u);                  /* locVRAM ArtTile_Title_Card */
    M68K.a[0] = NEM_TITLECARD;
    abi_NemDec();
    abi_Hud_Base();
    M68K.sr = 0x2300;
    moveq(D(0), 0x11);                                  /* palid_SSResult */
    abi_PalLoad();
    moveq(D(0), 0);                                     /* plcid_Main */
    abi_NewPLC();
    moveq(D(0), 0x1B);                                  /* plcid_SSResult */
    abi_AddPLC();
    wr8_flags(S1_f_scorecount, 1);
    wr8_flags(S1_f_endactbonus, 1);
    move_w(D(0), m68k_rd16(S1_v_rings));
    M68K.d[0] = (uint32_t)lo_w(M68K.d[0]) * 10; ccr_logic(M68K.d[0], 32);   /* 100 points a ring */
    wr16_flags(S1_v_ringbonus, M68K.d[0]);
    move_w(D(0), 0x8E);                                 /* bgm_GotThrough */
    abi_QueueSound2();
    clear_ram(S1_v_player, 0x2000 / 4);
    wr8_flags(V_SSRESCARD, 0x7E);                       /* id_SSResult */
    for (;;) {                                          /* SS_NormalExit */
        abi_PauseGame();
        wr8_flags(S1_v_vblank_routine, 0x0C);           /* id_VBlank_TitleCards */
        abi_WaitForVBlank();
        abi_ExecuteObjects();
        abi_BuildSprites();
        abi_RunPLC();
        if (!tst16(S1_f_restart)) continue;
        uint32_t p = m68k_rd32(S1_v_plc_buffer);
        ccr_logic(p, 32);
        if (!p) break;
    }
    move_w(D(0), 0xCA);                                 /* sfx_EnterSS */
    abi_QueueSound2();
    abi_PaletteWhiteOut();
}
