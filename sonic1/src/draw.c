/*
 * draw.c - drawing level blocks into the planes as the camera moves (s1disasm: _inc/Level
 * Drawing (REV01).asm): LoadTilesAsYouMove (levels' VBlank) and LoadTilesAsYouMove_BGOnly
 * (title screen) with every strip writer they use, the MZ and SBZ background rows included.
 * The registers are the original's (d0-d7, a0-a6) throughout; the original's movem saves
 * to the stack are C locals (stack accesses are outside the comparison). Bus accesses as
 * the original, one for one; flags as it leaves them at RTS. Level start:
 * LoadTilesFromStart (whole planes, the REV01 GHZ / MZ / SBZ 1 background rows) and
 * DrawChunks (also the title screen and the ending).
 */
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A(n) (M68K.a[n])

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static void move_l(uint32_t *d, uint32_t v) { *d = v; ccr_logic(v, 32); }
static void wr32_flags(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static void eori_l(uint32_t *d, uint32_t m) { move_l(d, *d ^ m); }
static void or_w(uint32_t *d, uint32_t s) { move_w(d, lo_w(*d) | lo_w(s)); }
static bool dbf(int n)
{
    uint16_t c = (uint16_t)(M68K.d[n] - 1);
    M68K.d[n] = set_w(M68K.d[n], c);
    return c != 0xFFFF;
}
static bool bclr_a2(unsigned bit) { return bclr_m8(A(2), bit); }   /* true: it was set */
static uint8_t tst_a2(void) { uint8_t v = m68k_rd8(A(2)); ccr_logic(v, 8); return v; }
static void saved_d4d5(void (*fn)(void))   /* movem.l d4-d5,-(sp); fn; movem.l (sp)+,d4-d5 */
{
    uint32_t d4 = M68K.d[4], d5 = M68K.d[5];
    fn();
    M68K.d[4] = d4;
    M68K.d[5] = d5;
}
/* The original loads -16 and 0 with moveq, every other position (64, 112, 224, 320) with
 * move.w, which keeps the register's high word. */
static void set_pos(int n, int16_t v)
{
    if (v == -16 || v == 0) moveq(D(n), (int8_t)v);
    else move_w(D(n), (uint16_t)v);
}
static void set_d4d5(int16_t y, int16_t x) { set_pos(4, y); set_pos(5, x); }

/* MOD(widescreen): an X position of a strip, moved out by the wide view's side (left of 0
 * and from 0, right from 320); unchanged with the mod off (s1_wide_side = 0). Not past the
 * layout's X 0 to the left (camera (a3) + x < 0 reads the row before: blocks of the other
 * plane's layout), but never right of the original position. */
static int16_t wide_x(int16_t x)
{
    if (!s1_wide_side) return x;
    if (x >= 320) return (int16_t)(x + s1_wide_side);
    if (x > 0) return x;
    if (s1_wide_fill) return (int16_t)(x - s1_wide_side);   /* past X 0: wide_fill_x reads it */
    int lim = -((int16_t)m68k_rd16(M68K.a[3]) & ~15), w = x - s1_wide_side;
    if (lim > x) lim = x;
    return (int16_t)(w < lim ? lim : w);
}

/* ---- Calc_VRAM_Pos(_2): d0 = VDP command (words swapped) for screen (d5, d4) + (a3) ---- */
static void calc_vram_pos_2(void)
{
    add_w(D(4), m68k_rd16(A(3) + 4));
    and_w(D(4), 0xF0);
    and_w(D(5), 0x1F0);
    lsl_w(D(4), 4);
    lsr_w(D(5), 2);
    add_w(D(4), M68K.d[5]);
    moveq(D(0), 3);
    swap_l(D(0));
    move_w(D(0), M68K.d[4]);
}
static void calc_vram_pos(void)
{
    add_w(D(5), m68k_rd16(A(3)));
    calc_vram_pos_2();
}

/* ---- GetBlockData(_2): a0 = block's entry in its chunk, a1 = the block (16x16 RAM) ---- */
static void get_block_data_2(void)
{
    add_w(D(4), m68k_rd16(A(3) + 4));
    M68K.a[1] = sext_w(S1_v_16x16 & 0xFFFF);
    move_w(D(3), M68K.d[4]);
    lsr_w(D(3), 1);
    and_w(D(3), 0x380);
    lsr_w(D(5), 3);
    move_w(D(0), M68K.d[5]);
    lsr_w(D(0), 5);
    and_w(D(0), 0x7F);
    add_w(D(0), M68K.d[3]);
    moveq(D(3), -1);
    move_b(D(3), m68k_rd8(A(4) + sext_w(lo_w(M68K.d[0]))));
    if (flag(M68K_SR_Z)) return;                        /* chunk 0: nothing (a0 kept) */
    sub_b(D(3), 1);
    and_w(D(3), 0x7F);
    uint16_t v = lo_w(M68K.d[3]);                       /* ror.w #7,d3 */
    v = (uint16_t)((v >> 7) | (v << 9));
    move_w(D(3), v);
    ccr_set(M68K_SR_C, (v & 0x8000) != 0);
    add_w(D(4), M68K.d[4]);
    and_w(D(4), 0x1E0);
    and_w(D(5), 0x1E);
    add_w(D(3), M68K.d[4]);
    add_w(D(3), M68K.d[5]);
    M68K.a[0] = M68K.d[3];
    move_w(D(3), m68k_rd16(A(0)));
    and_w(D(3), 0x3FF);
    lsl_w(D(3), 3);
    M68K.a[1] += sext_w(lo_w(M68K.d[3]));
}
/*
 * MOD(widescreen), ends filled: a layout X past the level's ends (left of 0; right of the
 * widest right limit's view, for plane A) read 256 pixels (a chunk) at a time back inside:
 * the sides show the level's first / last chunk again instead of black. A background that
 * repeats every 512 pixels (Labyrinth, Star Light, Spring Yard) goes on so to the left too:
 * its lines scroll apart from the camera of its strips, so what is drawn left of 0 is also
 * the plane's columns up to 511, which other lines show.
 */
/*
 * MOD(widescreen): posts for the two springs set on a level's left boundary (objpos: SYZ 2
 * and SLZ 2, a sideways spring at X 8). The original's screen edge was their wall; with the
 * wide sides they would float, so the 16-pixel column left of the level shows a post there,
 * from a block above the spring down to the floor, made of the level's own ground (the
 * block under the surface at X 16-31). Drawing only: nothing is solid there (Sonic's left
 * bound keeps him right of the level's start).
 */
static const struct { uint16_t zone_act; int16_t top, floor, src_y; } spring_posts[] = {
    { 0x0401, 0x1A0, 0x1D0, 0x1D0 },                    /* SYZ 2: spring at (8, 1C2); its ground's band */
    { 0x0301, 0x130, 0x160, 0x170 },                    /* SLZ 2: spring at (8, 150) */
};

static bool spring_post(int x)
{
    if (x < -16 || x >= 0) return false;
    int y = (int16_t)(lo_w(M68K.d[4]) + m68k_rd16(A(3) + 4));
    uint16_t za = m68k_rd16(S1_v_zone);
    for (unsigned i = 0; i < sizeof spring_posts / sizeof *spring_posts; i++) {
        if (spring_posts[i].zone_act != za || y < spring_posts[i].top || y >= spring_posts[i].floor) continue;
        M68K.d[5] = set_w(M68K.d[5], (uint16_t)(16 + (x & 15)));
        M68K.d[4] = set_w(M68K.d[4], (uint16_t)(spring_posts[i].src_y + (y & 15) - (int16_t)m68k_rd16(A(3) + 4)));
        return true;
    }
    return false;
}

static void wide_fill_x(void)
{
    int x = (int16_t)lo_w(M68K.d[5]);
    if (M68K.a[3] == sext_w(S1_v_screenposx & 0xFFFF) && spring_post(x)) return;
    if (x < 0) {
        uint8_t zone = m68k_rd8(S1_v_zone);
        bool loops = M68K.a[3] != sext_w(S1_v_screenposx & 0xFFFF) && (zone == 1 || zone == 3 || zone == 4);
        int period = loops ? 512 : 256;
        x = ((x % period) + period) % period;
    } else if (M68K.a[3] == sext_w(S1_v_screenposx & 0xFFFF)) {
        int r1 = (int16_t)m68k_rd16(S1_v_limitright1), r2 = (int16_t)m68k_rd16(S1_v_limitright2);
        int end = (r1 > r2 ? r1 : r2) + 320;
        if (x >= end) x = end - 256 + (x - end) % 256;
        else return;
    } else return;
    M68K.d[5] = set_w(M68K.d[5], (uint16_t)x);
}

static void get_block_data(void)
{
    add_w(D(5), m68k_rd16(A(3)));
    if (s1_wide_side && s1_wide_fill) wide_fill_x();    /* MOD(widescreen) */
    get_block_data_2();
}

/* ---- DrawBlock: the block at a1 (flags at a0) to the plane at d0 | d2 ---------------- */
static void draw_block(void)
{
    or_w(D(0), M68K.d[2]);
    swap_l(D(0));
    bool flip_y = btst(m68k_rd8(A(0)), 4);
    bool flip_x = btst(m68k_rd8(A(0)), 3);
    wr32_flags(A(5), M68K.d[0]);
    if (!flip_y && !flip_x) {
        wr32_flags(A(6), m68k_rd32(A(1))); M68K.a[1] += 4;
        add_l(D(0), M68K.d[7]);
        wr32_flags(A(5), M68K.d[0]);
        wr32_flags(A(6), m68k_rd32(A(1))); M68K.a[1] += 4;
    } else if (!flip_y) {                               /* mirrored */
        move_l(D(4), m68k_rd32(A(1))); M68K.a[1] += 4;
        eori_l(D(4), 0x08000800u);
        swap_l(D(4));
        wr32_flags(A(6), M68K.d[4]);
        add_l(D(0), M68K.d[7]);
        wr32_flags(A(5), M68K.d[0]);
        move_l(D(4), m68k_rd32(A(1))); M68K.a[1] += 4;
        eori_l(D(4), 0x08000800u);
        swap_l(D(4));
        wr32_flags(A(6), M68K.d[4]);
    } else {                                            /* flipped (and mirrored) */
        uint32_t m = flip_x ? 0x18001800u : 0x10001000u;
        move_l(D(5), m68k_rd32(A(1))); M68K.a[1] += 4;
        move_l(D(4), m68k_rd32(A(1))); M68K.a[1] += 4;
        eori_l(D(4), m);
        if (flip_x) swap_l(D(4));
        wr32_flags(A(6), M68K.d[4]);
        add_l(D(0), M68K.d[7]);
        wr32_flags(A(5), M68K.d[0]);
        eori_l(D(5), m);
        if (flip_x) swap_l(D(5));
        wr32_flags(A(6), M68K.d[5]);
    }
}

/* ---- Strips: left to right (rows) and top to bottom (columns) ------------------------ */
static void blocks_lr(void (*get)(void))   /* DrawBlocks_LR_2 / _3: d6 + 1 blocks */
{
    move_l(D(7), 0x800000);
    move_l(D(1), M68K.d[0]);
    do {
        uint32_t d4 = M68K.d[4], d5 = M68K.d[5];
        get();
        move_l(D(0), M68K.d[1]);
        draw_block();
        add_b(D(1), 4);
        and_b(D(1), 0x7F);
        M68K.d[4] = d4;
        M68K.d[5] = d5;
        add_w(D(5), 16);
    } while (dbf(6));
}
static void draw_blocks_lr(void)   /* MOD(widescreen): the wide view's blocks too */
{
    moveq(D(6), (int8_t)((320 + 16 + 16 + 2 * s1_wide_side) / 16 - 1));
    blocks_lr(get_block_data);
}
static void draw_blocks_lr_3(void) { blocks_lr(get_block_data_2); }

static void draw_blocks_tb_2(void)
{
    move_l(D(7), 0x800000);
    move_l(D(1), M68K.d[0]);
    do {
        uint32_t d4 = M68K.d[4], d5 = M68K.d[5];
        get_block_data();
        move_l(D(0), M68K.d[1]);
        draw_block();
        add_w(D(1), 0x100);
        and_w(D(1), 0xFFF);
        M68K.d[4] = d4;
        M68K.d[5] = d5;
        add_w(D(4), 16);
    } while (dbf(6));
}
static void draw_blocks_tb(void) { moveq(D(6), (224 + 16 + 16) / 16 - 1); draw_blocks_tb_2(); }

/* Calc_VRAM_Pos at (y, x), then the same (y, x) to the strip writer. */
static void strip(int16_t y, int16_t x, void (*draw)(void))
{
    x = wide_x(x);                                      /* MOD(widescreen) */
    set_d4d5(y, x);
    calc_vram_pos();
    set_d4d5(y, x);
    draw();
}
static void strip_tb3(int16_t y, int16_t x)   /* ...with moveq #3-1,d6 and DrawBlocks_TB_2 */
{
    x = wide_x(x);                                      /* MOD(widescreen) */
    set_d4d5(y, x);
    calc_vram_pos();
    set_d4d5(y, x);
    moveq(D(6), 3 - 1);
    draw_blocks_tb_2();
}
static void strip_all(int16_t y)   /* a whole plane row (Calc_VRAM_Pos_2, DrawBlocks_LR_3) */
{
    set_d4d5(y, 0);                                     /* a whole row covers the plane: no MOD */
    calc_vram_pos_2();
    set_d4d5(y, 0);
    moveq(D(6), 512 / 16 - 1);
    draw_blocks_lr_3();
}

/* ---- Foreground and DrawBG_Top: up, down, left, right (and the BG's whole rows) ------ */
static void draw_four(void)
{
    if (bclr_a2(0)) strip(-16, -16, draw_blocks_lr);
    if (bclr_a2(1)) strip(224, -16, draw_blocks_lr);
    if (bclr_a2(2)) strip(-16, -16, draw_blocks_tb);
    if (bclr_a2(3)) strip(-16, 320, draw_blocks_tb);
}

static void draw_bg_top(void)
{
    if (!tst_a2()) return;
    draw_four();
    if (bclr_a2(4)) strip_all(-16);
    if (bclr_a2(5)) strip_all(224);
}

/* ---- MZ / SBZ: rows of the background by Y band, then the columns per band ----------- */
static void column_for_bg_index(void)
{
    moveq(D(6), (224 + 16 + 16) / 16 - 1);
    move_l(D(7), 0x800000);
    do {
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(A(0)++));
        if (btst(m68k_rd8(A(2)), M68K.d[0] & 7)) {       /* btst d0,(a2) */
            M68K.a[3] = sext_w(m68k_rd16(S1_DrawBG_XPosCopy_Ptrs + sext_w(lo_w(M68K.d[0]))));
            uint32_t d4 = M68K.d[4], d5 = M68K.d[5], a0 = M68K.a[0];
            get_block_data();
            M68K.d[4] = d4;
            M68K.d[5] = d5;
            calc_vram_pos();
            draw_block();
            M68K.d[4] = d4;
            M68K.d[5] = d5;
            M68K.a[0] = a0;
        }
        add_w(D(4), 16);
    } while (dbf(6));
    m68k_clr8(A(2));
    ccr_logic(0, 8);
}

/* map: BG_ScrollBlockMap_SBZ / _MZ; mz: subtract $200 and wrap at $7F0 (MZ) or not. */
static void draw_banded(uint32_t map, bool mz)
{
    moveq(D(4), -16);
    bool row = bclr_a2(0);
    if (!row && bclr_a2(1)) { move_w(D(4), 224); row = true; }
    if (row) {
        M68K.a[0] = map + 1;
        move_w(D(0), m68k_rd16(S1_v_bgscreenposy));
        if (mz) sub_w(D(0), 0x200);
        add_w(D(0), M68K.d[4]);
        and_w(D(0), mz ? 0x7F0 : 0x1F0);
        lsr_w(D(0), 4);
        move_b(D(0), m68k_rd8(A(0) + sext_w(lo_w(M68K.d[0]))));
        bool zero = flag(M68K_SR_Z);                    /* movea sets no flags: beq tests this */
        uint16_t p;
        if (mz) {
            p = m68k_rd16(S1_DrawBG_XPosCopy_Ptrs + sext_w(lo_w(M68K.d[0])));
        } else {
            M68K.a[3] = S1_DrawBG_XPosCopy_Ptrs;
            p = m68k_rd16(A(3) + sext_w(lo_w(M68K.d[0])));
        }
        M68K.a[3] = sext_w(p);                          /* movea.w ...,a3 */
        if (!zero) {
            set_pos(5, wide_x(-16));                    /* moveq #-16,d5; MOD(widescreen) */
            saved_d4d5(calc_vram_pos);
            draw_blocks_lr();
        } else {
            moveq(D(5), 0);                             /* a whole row: no MOD */
            saved_d4d5(calc_vram_pos_2);
            moveq(D(6), 512 / 16 - 1);
            draw_blocks_lr_3();
        }
    }
    if (!tst_a2()) return;
    moveq(D(4), -16);
    set_pos(5, wide_x(-16));                            /* moveq #-16,d5; MOD(widescreen) */
    move_b(D(0), m68k_rd8(A(2)));
    and_b(D(0), 0xA8);                                  /* bits 7, 5, 3 */
    if (!flag(M68K_SR_Z)) {
        lsr_b(D(0), 1);
        m68k_wr8(A(2), lo_b(M68K.d[0]));
        ccr_logic(lo_b(M68K.d[0]), 8);
        move_w(D(5), (uint16_t)wide_x(320));            /* MOD(widescreen) */
    }
    M68K.a[0] = map;
    move_w(D(0), m68k_rd16(S1_v_bgscreenposy));
    if (mz) sub_w(D(0), 0x200);
    and_w(D(0), mz ? 0x7F0 : 0x1F0);
    lsr_w(D(0), 4);
    M68K.a[0] += sext_w(lo_w(M68K.d[0]));
    column_for_bg_index();
}

static void draw_bg_bottom(void)
{
    if (!tst_a2()) return;
    ccr_cmp(m68k_rd8(S1_v_zone), 5, 8);                 /* cmpi.b #id_SBZ,(v_zone).w */
    if (flag(M68K_SR_Z)) { draw_banded(S1_BG_ScrollBlockMap_SBZ, false); return; }
    if (bclr_a2(0)) strip_tb3(224 / 2, -16);
    if (bclr_a2(1)) strip_tb3(224 / 2, 320);
}

static void draw_bg_block3(void)
{
    if (!tst_a2()) return;
    ccr_cmp(m68k_rd8(S1_v_zone), 2, 8);                 /* cmpi.b #id_MZ,(v_zone).w */
    if (flag(M68K_SR_Z)) { draw_banded(S1_BG_ScrollBlockMap_MZ, true); return; }
    if (bclr_a2(0)) strip_tb3(64, -16);
    if (bclr_a2(1)) strip_tb3(64, 320);
}

static void vdp_ports(void);

/* ---- Level start: whole planes (LoadTilesFromStart, DrawChunks, the REV01 BG rows) ------ */
static void save_d4d6(void (*fn)(void))   /* movem.l d4-d6,-(sp); fn; movem.l (sp)+,d4-d6 */
{
    uint32_t d4 = M68K.d[4], d5 = M68K.d[5], d6 = M68K.d[6];
    fn();
    M68K.d[4] = d4;
    M68K.d[5] = d5;
    M68K.d[6] = d6;
}

/* MOD(widescreen): the level-start rows begin the wide view's side to the left (not past
 * the level's X 0): the plane's 512 pixels then cover the wide view from the start. */
static int16_t chunks_x0(void)
{
    if (!s1_wide_side) return 0;
    if (s1_wide_fill) return (int16_t)-s1_wide_side;    /* past X 0 too: filled */
    int16_t cam = (int16_t)(m68k_rd16(M68K.a[3]) & ~15);
    return (int16_t)-(cam < s1_wide_side ? cam : s1_wide_side);
}

static void chunks_row(void)
{
    set_pos(5, chunks_x0());                            /* moveq #0,d5; MOD(widescreen) */
    move_w(D(1), M68K.d[4]);
    calc_vram_pos();
    move_w(D(4), M68K.d[1]);
    set_pos(5, chunks_x0());                            /* MOD(widescreen) */
    moveq(D(6), 512 / 16 - 1);
    blocks_lr(get_block_data);                          /* DrawBlocks_LR_2 */
}

static void draw_chunks(void)
{
    moveq(D(4), -16);
    moveq(D(6), (224 + 16 + 16) / 16 - 1);
    do {
        save_d4d6(chunks_row);
        add_w(D(4), 16);
    } while (dbf(6));
}

/* DrawBG_RowForBGIndex: d0 = BG Y (rounded), a0 = the zone's BG_ScrollBlockMap. */
static void row_for_bg_index(void)
{
    lsr_w(D(0), 4);
    move_b(D(0), m68k_rd8(A(0) + sext_w(M68K.d[0])));
    bool zero = flag(M68K_SR_Z);
    M68K.a[3] = sext_w(m68k_rd16(S1_DrawBG_XPos_Ptrs + sext_w(M68K.d[0])));   /* movea: no flags */
    if (!zero) {
        set_pos(5, wide_x(-16));                        /* moveq #-16,d5; MOD(widescreen) */
        saved_d4d5(calc_vram_pos);
        draw_blocks_lr();
    } else {
        moveq(D(5), 0);                                 /* a whole row: no MOD */
        saved_d4d5(calc_vram_pos_2);
        moveq(D(6), 512 / 16 - 1);
        draw_blocks_lr_3();
    }
}

static uint32_t bg_map;                                 /* the row loop's a0 */
static uint16_t bg_sub, bg_mask;
static void bg_row(void)
{
    M68K.a[0] = bg_map;
    move_w(D(0), m68k_rd16(S1_v_bgscreenposy));
    if (bg_sub) sub_w(D(0), bg_sub);
    add_w(D(0), M68K.d[4]);
    and_w(D(0), bg_mask);
    row_for_bg_index();
}

/* Draw_GHZ_BG / Draw_MZ_BG / Draw_SBZ_act1_BG. */
static void draw_bg_rows(int8_t y0, uint32_t map, uint16_t sub, uint16_t mask)
{
    bg_map = map;
    bg_sub = sub;
    bg_mask = mask;
    moveq(D(4), y0);
    moveq(D(6), (224 + 16 + 16) / 16 - 1);
    do {
        save_d4d6(bg_row);
        add_w(D(4), 16);
    } while (dbf(6));
}

void abi_DrawChunks(void) { draw_chunks(); }

void abi_LoadTilesFromStart(void)
{
    vdp_ports();
    M68K.a[3] = sext_w(S1_v_screenposx & 0xFFFF);
    M68K.a[4] = sext_w(S1_v_lvllayout_fg & 0xFFFF);
    move_w(D(2), 0x4000);
    draw_chunks();
    M68K.a[3] = sext_w(S1_v_bgscreenposx & 0xFFFF);
    M68K.a[4] = sext_w(S1_v_lvllayout_bg & 0xFFFF);
    move_w(D(2), 0x6000);
    uint8_t zone = m68k_rd8(S1_v_zone);
    ccr_logic(zone, 8);                                 /* tst.b (v_zone).w */
    if (zone == 0) { draw_bg_rows(0, S1_BG_ScrollBlockMap_GHZ, 0, 0xF0); return; }
    ccr_cmp(m68k_rd8(S1_v_zone), 2, 8);                 /* id_MZ */
    if (flag(M68K_SR_Z)) { draw_bg_rows(-16, S1_BG_ScrollBlockMap_MZ + 1, 0x200, 0x7F0); return; }
    ccr_cmp(m68k_rd16(S1_v_zone), 0x0500, 16);          /* id_SBZ_act1 */
    if (flag(M68K_SR_Z)) { draw_bg_rows(-16, S1_BG_ScrollBlockMap_SBZ + 1, 0, 0x1F0); return; }
    ccr_cmp(m68k_rd8(S1_v_zone), 6, 8);                 /* id_EndZ */
    if (flag(M68K_SR_Z)) { draw_bg_rows(0, S1_BG_ScrollBlockMap_GHZ, 0, 0xF0); return; }
    draw_chunks();
}

/* ---- Entries ---------------------------------------------------------------------------- */
static void vdp_ports(void)
{
    M68K.a[5] = 0xC00004u;
    M68K.a[6] = 0xC00000u;
}

void abi_LoadTilesAsYouMove(void)
{
    vdp_ports();
    M68K.a[2] = sext_w(S1_v_bg1_scroll_flags_dup & 0xFFFF);
    M68K.a[3] = sext_w(S1_v_bgscreenposx_dup & 0xFFFF);
    M68K.a[4] = sext_w(S1_v_lvllayout_bg & 0xFFFF);
    move_w(D(2), 0x6000);
    draw_bg_top();
    M68K.a[2] = sext_w(S1_v_bg2_scroll_flags_dup & 0xFFFF);
    M68K.a[3] = sext_w(S1_v_bg2screenposx_dup & 0xFFFF);
    draw_bg_bottom();
    M68K.a[2] = sext_w(S1_v_bg3_scroll_flags_dup & 0xFFFF);
    M68K.a[3] = sext_w(S1_v_bg3screenposx_dup & 0xFFFF);
    draw_bg_block3();
    M68K.a[2] = sext_w(S1_v_fg_scroll_flags_dup & 0xFFFF);
    M68K.a[3] = sext_w(S1_v_screenposx_dup & 0xFFFF);
    M68K.a[4] = sext_w(S1_v_lvllayout_fg & 0xFFFF);
    move_w(D(2), 0x4000);
    if (!tst_a2()) return;
    draw_four();
}

void abi_LoadTilesAsYouMove_BGOnly(void)
{
    vdp_ports();
    M68K.a[2] = sext_w(S1_v_bg1_scroll_flags & 0xFFFF);
    M68K.a[3] = sext_w(S1_v_bgscreenposx & 0xFFFF);
    M68K.a[4] = sext_w(S1_v_lvllayout_bg & 0xFFFF);
    move_w(D(2), 0x6000);
    draw_bg_top();
    M68K.a[2] = sext_w(S1_v_bg2_scroll_flags & 0xFFFF);
    M68K.a[3] = sext_w(S1_v_bg2screenposx & 0xFFFF);
    draw_bg_bottom();
}
