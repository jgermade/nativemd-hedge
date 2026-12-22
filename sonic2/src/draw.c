/*
 * draw.c - Sonic 2's level drawing as the camera moves (s2disasm LoadTilesAsYouMove and what
 * it calls; REV01, fixBugs = 0): the foreground (one or two players), the backgrounds (BG1's
 * whole rows, BG2 / BG3's three-block columns, CPZ's background by camera sections), the
 * block strips (DrawBlockRow, DrawBlockColumn, DrawBlockColumn_Advanced) in normal and
 * double resolution (two players), and the block writers (ProcessAndWriteBlock_*, GetBlock,
 * GetAddressOfBlockInChunk, CalculateVRAMAddressOfBlockForPlayer1 / 2).
 *
 * The registers are the original's throughout; the movem saves and the pushes of a2, d6 and
 * the row's VDP command are C locals (the stack is outside the comparison). Bus accesses as
 * the original, one for one: a long to a VDP port is one access, like the oracle's. Every
 * address and immediate checked against the ROM's bytes (nmd-disasm DA5C-E300). The dead
 * code (Sonic 1's SBZ background after SBZ_CameraSections) is left out.
 */
#include "sonic2.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A    M68K.a
#define W(a) (0xFFFF0000u | (a))

#define VDP_data_port           0xC00000u
#define VDP_control_port        0xC00004u
#define Block_Table             W(0x9000)
#define Level_Layout            W(0x8000)
#define Row_buffer              W(0xEF00)   /* the row's second tile line, written after the first */
#define Camera_RAM_copy         W(0xEE60)
#define Camera_BG_copy          W(0xEE68)
#define Camera_BG2_copy         W(0xEE70)
#define Camera_BG3_copy         W(0xEE78)
#define Camera_P2_copy          W(0xEE80)
#define Camera_BG_Y_pos         W(0xEE0C)
#define Scroll_flags_copy       W(0xEEA0)
#define Scroll_flags_BG_copy    W(0xEEA2)
#define Scroll_flags_BG2_copy   W(0xEEA4)
#define Scroll_flags_BG3_copy   W(0xEEA6)
#define Scroll_flags_copy_P2    W(0xEEA8)
#define Screen_redraw_flag      W(0xF72C)
#define Two_player_mode         W(0xFFD8)
#define Current_Zone            W(0xFE10)
#define CPZ_CameraSections      0x00DDD0u
#define BGCameraLookup          0x00DE7Eu

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static void move_l(uint32_t *d, uint32_t v) { *d = v; ccr_logic(v, 32); }
static void wr32_flags(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static void eori_l(uint32_t *d, uint32_t m) { move_l(d, *d ^ m); }
static void or_w(uint32_t *d, uint32_t s) { move_w(d, lo_w(*d) | lo_w(s)); }
static void ori_b(uint32_t *d, uint8_t m) { move_b(d, lo_b(*d) | m); }
static bool dbf(int n)
{
    uint16_t c = (uint16_t)(M68K.d[n] - 1);
    M68K.d[n] = set_w(M68K.d[n], c);
    return c != 0xFFFF;
}
static bool two_players(void) { uint16_t v = m68k_rd16(Two_player_mode); ccr_logic(v, 16); return v != 0; }
static uint8_t tst_a2(void) { uint8_t v = m68k_rd8(A[2]); ccr_logic(v, 8); return v; }
/* move.l (aN)+,dst: a long read */
static uint32_t pop_l(int n) { uint32_t v = m68k_rd32(A[n]); A[n] += 4; return v; }
/* moveq for -16 and 0, move.w for the rest ($40, $70, $E0, $140: the high word kept) */
static void set_pos(int n, int16_t v)
{
    if (v == -16 || v == 0) moveq(D(n), (int8_t)v);
    else move_w(D(n), (uint16_t)v);
}

/*
 * MOD(widescreen). A strip's X moved out by the wide view's side (left of 0, right from 320);
 * the same with the mod off.
 */
static int16_t wide_x(int16_t x)
{
    if (!s2_wide_side) return x;
    return (int16_t)(x >= 320 ? x + s2_wide_side : x < 0 ? x - s2_wide_side : x);
}

/*
 * MOD(widescreen). d5, a block's X in the layout, brought back into it when it is past its ends:
 * - the background left of 0: its row's period on (4 chunks, the plane's width, or the 5 to 16
 *   the row repeats at), so it joins what follows; Oil Ocean's is never drawn by columns: the
 *   plane keeps its first 512 pixels;
 * - the foreground left of 0: the first chunk again; right of the act's last chunk, when the
 *   layout has nothing there: the last one again.
 * By whole chunks: a row's walk along a chunk goes on as it was.
 */
static void wide_layout_x(void)
{
    int x = (int16_t)lo_w(M68K.d[5]);
    if (M68K.a[4] != Level_Layout) {
        if (m68k_rd8(Current_Zone) == 0x0A) { M68K.d[5] = set_w(M68K.d[5], (uint16_t)(x & 511)); return; }
        if (x >= 0) return;
        uint32_t row = M68K.a[4] + ((uint32_t)(lo_w(M68K.d[4]) * 2) & 0xF00);
        int p = 4;
        for (int n = 4; n <= 16; n++) {
            int c = 0;
            while (c < n && m68k_rd8(row + (unsigned)c) == m68k_rd8(row + (unsigned)(c + n))) c++;
            if (c == n) { p = n; break; }
        }
        x += p * 128;
    } else if (x < 0) {
        if (s2_wide_filled()) x &= 127;
    } else {
        int end = (s2_wide_act_limit(1) + 320 + 127) / 128;
        if (!s2_wide_filled() || x < end * 128 || end > 127 || !s2_wide_empty_column(x / 128)) return;
        x = (end - 1) * 128 + (x & 127);
    }
    M68K.d[5] = set_w(M68K.d[5], (uint16_t)x);
}

/* ---- The VDP address of a block: d0 = (command high word in d0's high word, address) ------- */

static void vram_abs_xy(void)                                  /* .AbsoluteXAbsoluteY */
{
    and_w(D(4), 0xF0);
    and_w(D(5), 0x1F0);
    lsl_w(D(4), 4);
    lsr_w(D(5), 2);
    add_w(D(4), M68K.d[5]);
    moveq(D(0), 3);
    swap_l(D(0));
    move_w(D(0), lo_w(M68K.d[4]));
}

static void vram_abs_xy_double(void)                           /* .AbsoluteXAbsoluteY_DoubleResolution */
{
    and_w(D(4), 0x1F0);
    and_w(D(5), 0x1F0);
    lsl_w(D(4), 3);
    lsr_w(D(5), 2);
    add_w(D(4), M68K.d[5]);
    moveq(D(0), 3);
    swap_l(D(0));
    move_w(D(0), lo_w(M68K.d[4]));
}

static void vram_p1_abs_x(void)                                /* .AbsoluteX */
{
    if (two_players()) {
        add_w(D(4), m68k_rd16(A[3] + 4));
        vram_abs_xy_double();
        return;
    }
    add_w(D(4), m68k_rd16(A[3] + 4));
    vram_abs_xy();
}

static void vram_p1(void)                                      /* CalculateVRAMAddressOfBlockForPlayer1 */
{
    add_w(D(5), m68k_rd16(A[3]));
    vram_p1_abs_x();
}

static void vram_p2(void)                                      /* CalculateVRAMAddressOfBlockForPlayer2 */
{
    bool two = two_players();
    add_w(D(4), m68k_rd16(A[3] + 4));
    add_w(D(5), m68k_rd16(A[3]));
    if (!two) {
        and_w(D(4), 0xF0);
        and_w(D(5), 0x1F0);
        lsl_w(D(4), 4);
    } else {
        and_w(D(4), 0x1F0);
        and_w(D(5), 0x1F0);
        lsl_w(D(4), 3);
    }
    lsr_w(D(5), 2);
    add_w(D(4), M68K.d[5]);
    moveq(D(0), 2);
    swap_l(D(0));
    move_w(D(0), lo_w(M68K.d[4]));
}

/* ---- The block under (d5, d4) of the layout at a4 -------------------------------------------- */

/* a0 = the block's word in its 128x128 chunk; d0, d3 left as the original's */
static void block_in_chunk(void)
{
    if (s2_wide_side) wide_layout_x();                         /* MOD(widescreen) */
    move_w(D(3), lo_w(M68K.d[4]));
    add_w(D(3), M68K.d[3]);
    and_w(D(3), 0xF00);
    lsr_w(D(5), 3);
    move_w(D(0), lo_w(M68K.d[5]));
    lsr_w(D(0), 4);
    and_w(D(0), 0x7F);
    add_w(D(0), M68K.d[3]);
    moveq(D(3), -1);
    M68K.d[3] &= 0xFFFF0000u; ccr_logic(0, 16);                /* clr.w d3 */
    move_b(D(3), m68k_rd8(A[4] + sext_w(lo_w(M68K.d[0]))));
    lsl_w(D(3), 7);
    and_w(D(4), 0x70);
    and_w(D(5), 0x0E);
    add_w(D(3), M68K.d[4]);
    add_w(D(3), M68K.d[5]);
    A[0] = M68K.d[3];
}

static void chunk_block(void)                                  /* GetAddressOfBlockInChunk */
{
    uint32_t d4 = M68K.d[4], d5 = M68K.d[5];
    block_in_chunk();
    M68K.d[4] = d4; M68K.d[5] = d5;
}

/* a1 = the block's tiles in Block_Table (the index in the word at a0) */
static void block_tiles(void)
{
    move_w(D(3), m68k_rd16(A[0]));
    and_w(D(3), 0x3FF);
    lsl_w(D(3), 3);
    A[1] = Block_Table + sext_w(lo_w(M68K.d[3]));
}

static void get_block(void)                                    /* GetBlock */
{
    add_w(D(5), m68k_rd16(A[3]));
    add_w(D(4), m68k_rd16(A[3] + 4));
    A[1] = Block_Table;
    block_in_chunk();
    move_w(D(3), m68k_rd16(A[0]));
    and_w(D(3), 0x3FF);
    lsl_w(D(3), 3);
    A[1] += sext_w(lo_w(M68K.d[3]));
}

/* ---- Writing a block: its tiles at a1, its flips in the word at a0 ---------------------------- */

static bool flip_y(void) { return btst(m68k_rd8(A[0]), 3); }
static bool flip_x(void) { return btst(m68k_rd8(A[0]), 2); }

/* a tile pair (a long), flipped by m (and swapped for an x flip) */
static void flipped(int d, uint32_t m, bool swap)
{
    move_l(D(d), pop_l(1));
    eori_l(D(d), m);
    if (swap) swap_l(D(d));
}

/* the top tile pair to the VDP, the bottom one to the row buffer (a2) */
static void write_h(void)                                      /* ProcessAndWriteBlock_Horizontal */
{
    if (!flip_y()) {
        if (!flip_x()) {
            wr32_flags(A[6], pop_l(1));
            wr32_flags(A[2], pop_l(1)); A[2] += 4;
            return;
        }
        flipped(3, 0x08000800u, true);
        wr32_flags(A[6], M68K.d[3]);
        flipped(3, 0x08000800u, true);
        wr32_flags(A[2], M68K.d[3]); A[2] += 4;
        return;
    }
    bool x = flip_x();
    uint32_t m = x ? 0x18001800u : 0x10001000u;
    move_l(D(0), pop_l(1));
    move_l(D(3), pop_l(1));
    eori_l(D(3), m);
    if (x) swap_l(D(3));
    wr32_flags(A[6], M68K.d[3]);
    eori_l(D(0), m);
    if (x) swap_l(D(0));
    wr32_flags(A[2], M68K.d[0]); A[2] += 4;
}

static void write_h_double(void)                               /* ProcessAndWriteBlock_DoubleResolution_Horizontal */
{
    bool y = flip_y();
    bool x = flip_x();
    if (!y && !x) { wr32_flags(A[6], pop_l(1)); return; }
    flipped(3, y ? (x ? 0x18001800u : 0x10001000u) : 0x08000800u, x);
    wr32_flags(A[6], M68K.d[3]);
}

static void write_v(void)                                      /* ProcessAndWriteBlock_Vertical */
{
    or_w(D(0), M68K.d[2]);
    swap_l(D(0));
    if (!flip_y()) {
        if (!flip_x()) {
            wr32_flags(A[5], M68K.d[0]);
            wr32_flags(A[6], pop_l(1));
            add_l(D(0), M68K.d[7]);
            wr32_flags(A[5], M68K.d[0]);
            wr32_flags(A[6], pop_l(1));
            return;
        }
        wr32_flags(A[5], M68K.d[0]);
        flipped(3, 0x08000800u, true);
        wr32_flags(A[6], M68K.d[3]);
        add_l(D(0), M68K.d[7]);
        wr32_flags(A[5], M68K.d[0]);
        flipped(3, 0x08000800u, true);
        wr32_flags(A[6], M68K.d[3]);
        return;
    }
    bool x = flip_x();
    uint32_t m = x ? 0x18001800u : 0x10001000u;
    uint32_t d5 = M68K.d[5];
    wr32_flags(A[5], M68K.d[0]);
    move_l(D(5), pop_l(1));
    move_l(D(3), pop_l(1));
    eori_l(D(3), m);
    if (x) swap_l(D(3));
    wr32_flags(A[6], M68K.d[3]);
    add_l(D(0), M68K.d[7]);
    wr32_flags(A[5], M68K.d[0]);
    eori_l(D(5), m);
    if (x) swap_l(D(5));
    wr32_flags(A[6], M68K.d[5]);
    move_l(D(5), d5);                                          /* move.l (sp)+,d5 */
}

static void write_v_double(void)                               /* ProcessAndWriteBlock_DoubleResolution_Vertical */
{
    or_w(D(0), M68K.d[2]);
    swap_l(D(0));
    bool y = flip_y();
    bool x = flip_x();
    wr32_flags(A[5], M68K.d[0]);
    if (!y && !x) { wr32_flags(A[6], pop_l(1)); return; }
    flipped(3, y ? (x ? 0x18001800u : 0x10001000u) : 0x08000800u, x);
    wr32_flags(A[6], M68K.d[3]);
}

/* ---- Strips --------------------------------------------------------------------------------- */

/* DrawBlockColumn(.CustomHeight): d6 + 1 blocks down from (d5, d4) relative to the camera */
static void column_custom(void)
{
    add_w(D(5), m68k_rd16(A[3]));
    add_w(D(4), m68k_rd16(A[3] + 4));
    move_l(D(7), 0x800000);
    move_l(D(1), M68K.d[0]);
    chunk_block();
    bool two = two_players();
    do {
        block_tiles();
        move_l(D(0), M68K.d[1]);
        if (!two) write_v(); else write_v_double();
        A[0] += 0x10;
        add_w(D(1), two ? 0x80 : 0x100);
        and_w(D(1), 0xFFF);
        add_w(D(4), 0x10);
        move_w(D(0), lo_w(M68K.d[4]));
        and_w(D(0), 0x70);
        if (flag(M68K_SR_Z)) chunk_block();
    } while (dbf(6));
}

static void column(void) { moveq(D(6), 0x0F); column_custom(); }   /* DrawBlockColumn */

/* the next block of a row: a0 along the chunk, a new chunk every 128 px */
static void row_next(void)
{
    add_w(D(5), 0x10);
    move_w(D(0), lo_w(M68K.d[5]));
    and_w(D(0), 0x70);
    if (flag(M68K_SR_Z)) chunk_block();
}

/* VDP command low byte past the plane's row end: wrap (andi.b #$7F) and set it again */
static void row_wrap(void)
{
    and_b(D(1), 0x7F);
    swap_l(D(1));
    wr32_flags(A[5], M68K.d[1]);
    swap_l(D(1));
}

static void row_double(void)                                   /* DrawBlockRow.doubleResolution */
{
    move_l(D(1), M68K.d[0]);
    or_w(D(1), M68K.d[2]);
    swap_l(D(1));
    wr32_flags(A[5], M68K.d[1]);
    swap_l(D(1));
    ccr_logic(lo_b(M68K.d[1]), 8);                             /* tst.b d1 */
    if (!flag(M68K_SR_N)) {
        chunk_block();
        do {
            block_tiles();
            write_h_double();
            A[0] += 2;
            add_b(D(1), 4);
            if (flag(M68K_SR_N)) row_wrap();
            row_next();
        } while (dbf(6));
        return;
    }
    chunk_block();
    do {
        block_tiles();
        write_h_double();
        A[0] += 2;
        add_b(D(1), 4);
        if (!flag(M68K_SR_N)) {
            ori_b(D(1), 0x80);
            swap_l(D(1));
            wr32_flags(A[5], M68K.d[1]);
            swap_l(D(1));
        }
        row_next();
    } while (dbf(6));
}

/* DrawBlockRow.AbsoluteXAbsoluteYCustomWidth: d6 + 1 blocks right from (d5, d4); the top tile
 * line straight to the VDP, the bottom one buffered and written after */
static void row_abs(void)
{
    if (two_players()) { row_double(); return; }
    uint32_t a2 = A[2];
    uint16_t d6 = lo_w(M68K.d[6]);
    A[2] = Row_buffer;
    move_l(D(1), M68K.d[0]);
    or_w(D(1), M68K.d[2]);
    swap_l(D(1));
    uint32_t cmd = M68K.d[1];
    wr32_flags(A[5], M68K.d[1]);
    swap_l(D(1));
    chunk_block();
    do {
        block_tiles();
        write_h();
        A[0] += 2;
        add_b(D(1), 4);
        if (flag(M68K_SR_N)) row_wrap();
        row_next();
    } while (dbf(6));
    M68K.d[1] = cmd;
    add_l(D(1), 0x800000);
    A[2] = Row_buffer;
    wr32_flags(A[5], M68K.d[1]);
    swap_l(D(1));
    M68K.d[6] = set_w(M68K.d[6], d6);
    do {
        wr32_flags(A[6], pop_l(2));
        add_b(D(1), 4);
        if (!flag(M68K_SR_N)) {
            ori_b(D(1), 0x80);
            swap_l(D(1));
            wr32_flags(A[5], M68K.d[1]);
            swap_l(D(1));
        }
    } while (dbf(6));
    A[2] = a2;
}

static void row_abs_x(void) { add_w(D(4), m68k_rd16(A[3] + 4)); row_abs(); }   /* .AbsoluteXCustomWidth */

static void row(void)                                          /* DrawBlockRow */
{
    moveq(D(6), (int8_t)(0x15 + 2 * s2_wide_side / 16));       /* MOD(widescreen): the wide view's */
    add_w(D(5), m68k_rd16(A[3]));
    row_abs_x();
}

static void row_custom(void)                                   /* DrawBlockRow_CustomWidth */
{
    add_w(D(5), m68k_rd16(A[3]));
    add_w(D(4), m68k_rd16(A[3] + 4));
    row_abs();
}

/* DrawBlockColumn_Advanced: a column whose blocks each come from the camera of their section
 * (a0: the sections' bytes), only where that section's flag in (a2) is set */
static void column_advanced(void)
{
    bool two = two_players();
    moveq(D(6), 0x0F);
    move_l(D(7), 0x800000);
    do {
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(A[0])); A[0] += 1;
        if (btst(m68k_rd8(A[2]), M68K.d[0] & 7)) {
            A[3] = sext_w(m68k_rd16(BGCameraLookup + sext_w(lo_w(M68K.d[0]))));
            uint32_t d4 = M68K.d[4], d5 = M68K.d[5], a0 = A[0];
            get_block();
            M68K.d[4] = d4; M68K.d[5] = d5;
            vram_p1();
            if (!two) write_v(); else write_v_double();
            M68K.d[4] = d4; M68K.d[5] = d5; A[0] = a0;
        }
        add_w(D(4), 0x10);
    } while (dbf(6));
    (void)m68k_rd8(A[2]); m68k_wr8(A[2], 0); ccr_logic(0, 8);   /* clr.b (a2) */
}

/* ---- The planes' strips by the scroll flags at a2 -------------------------------------------- */

typedef void (*step)(void);

/* bclr #bit,(a2); when it was set: the VDP address, then the strip, from (x, y) */
static void strip(unsigned bit, int16_t y, int16_t x, step vram, step draw, int d6)
{
    if (!bclr_m8(A[2], bit)) return;
    x = wide_x(x);                                             /* MOD(widescreen) */
    set_pos(4, y); set_pos(5, x);
    vram();
    set_pos(4, y); set_pos(5, x);
    if (d6 >= 0) moveq(D(6), (int8_t)d6);
    draw();
}

static void draw_fg(step vram)                                 /* Draw_FG, Draw_FG_P2 */
{
    if (!tst_a2()) return;
    strip(0, -16, -16, vram, row, -1);
    strip(1, 0xE0, -16, vram, row, -1);
    strip(2, -16, -16, vram, column, -1);
    strip(3, -16, 0x140, vram, column, -1);
}

static void draw_bg1(void)                                     /* Draw_BG1 */
{
    if (!tst_a2()) return;
    strip(0, -16, -16, vram_p1, row, -1);
    strip(1, 0xE0, -16, vram_p1, row, -1);
    strip(2, -16, -16, vram_p1, column, -1);
    strip(3, -16, 0x140, vram_p1, column, -1);
    strip(4, -16, 0, vram_p1_abs_x, row_abs_x, 0x1F);
    strip(5, 0xE0, 0, vram_p1_abs_x, row_abs_x, 0x1F);
    strip(6, -16, -16, vram_p1, row_custom, 0x1F);
    strip(7, 0xE0, -16, vram_p1, row_custom, 0x1F);
}

static void draw_bg2(void)                                     /* Draw_BG2 */
{
    if (!tst_a2()) return;
    strip(0, 0x70, -16, vram_p1, column_custom, 2);
    strip(1, 0x70, 0x140, vram_p1, column_custom, 2);
}

static void draw_bg3_cpz(void)                                 /* Draw_BG3_CPZ */
{
    moveq(D(4), -16);
    bool row_flag = bclr_m8(A[2], 0);
    if (!row_flag && bclr_m8(A[2], 1)) { move_w(D(4), 0xE0); row_flag = true; }
    if (row_flag) {
        A[0] = CPZ_CameraSections + 1;
        move_w(D(0), m68k_rd16(Camera_BG_Y_pos));
        add_w(D(0), M68K.d[4]);
        and_w(D(0), 0x3F0);
        lsr_w(D(0), 4);
        move_b(D(0), m68k_rd8(A[0] + sext_w(lo_w(M68K.d[0]))));
        A[3] = sext_w(m68k_rd16(BGCameraLookup + sext_w(lo_w(M68K.d[0]))));
        set_pos(5, wide_x(-16));
        uint32_t d4 = M68K.d[4], d5 = M68K.d[5];
        vram_p1();
        M68K.d[4] = d4; M68K.d[5] = d5;
        row();
    }
    if (!tst_a2()) return;
    moveq(D(4), -16);
    set_pos(5, wide_x(-16));
    move_b(D(0), m68k_rd8(A[2]));
    and_b(D(0), 0xA8);
    if (!flag(M68K_SR_Z)) {
        lsr_b(D(0), 1);
        m68k_wr8(A[2], lo_b(M68K.d[0])); ccr_logic(lo_b(M68K.d[0]), 8);
        move_w(D(5), (uint16_t)wide_x(0x140));
    }
    A[0] = CPZ_CameraSections;
    move_w(D(0), m68k_rd16(Camera_BG_Y_pos));
    and_w(D(0), 0x7F0);
    lsr_w(D(0), 4);
    A[0] += sext_w(lo_w(M68K.d[0]));
    column_advanced();
}

static void draw_bg3(void)                                     /* Draw_BG3 */
{
    if (!tst_a2()) return;
    cmp_b(m68k_rd8(Current_Zone), 0x0D);                       /* chemical_plant_zone */
    if (flag(M68K_SR_Z)) { draw_bg3_cpz(); return; }
    strip(0, 0x40, -16, vram_p1, column_custom, 2);
    strip(1, 0x40, 0x140, vram_p1, column_custom, 2);
}

void abi_LoadTilesAsYouMove(void)
{
    A[5] = VDP_control_port;
    A[6] = VDP_data_port;
    A[2] = Scroll_flags_BG_copy;
    A[3] = Camera_BG_copy;
    A[4] = Level_Layout + 0x80;
    move_w(D(2), 0x6000);
    draw_bg1();
    A[2] = Scroll_flags_BG2_copy;
    A[3] = Camera_BG2_copy;
    draw_bg2();
    A[2] = Scroll_flags_BG3_copy;
    A[3] = Camera_BG3_copy;
    draw_bg3();
    if (two_players()) {
        A[2] = Scroll_flags_copy_P2;
        A[3] = Camera_P2_copy;
        A[4] = Level_Layout;
        move_w(D(2), 0x6000);
        draw_fg(vram_p2);
    }
    A[2] = Scroll_flags_copy;
    A[3] = Camera_RAM_copy;
    A[4] = Level_Layout;
    move_w(D(2), 0x4000);
    uint8_t redraw = m68k_rd8(Screen_redraw_flag);
    ccr_logic(redraw, 8);
    if (!redraw) { draw_fg(vram_p1); return; }
    m68k_wr8(Screen_redraw_flag, 0); ccr_logic(0, 8);
    moveq(D(4), -16);
    moveq(D(6), 0x0F);
    do {                                                       /* Draw_All */
        uint32_t d4 = M68K.d[4], d5 = M68K.d[5], d6 = M68K.d[6];
        set_pos(5, wide_x(-16));
        move_w(D(1), lo_w(M68K.d[4]));
        vram_p1();
        move_w(D(4), lo_w(M68K.d[1]));
        set_pos(5, wide_x(-16));
        row();
        M68K.d[4] = d4; M68K.d[5] = d5; M68K.d[6] = d6;
        add_w(D(4), 0x10);
    } while (dbf(6));
    m68k_wr8(Scroll_flags_copy, 0); ccr_logic(0, 8);
}

/*
 * MOD(widescreen). Both planes drawn again around the cameras: the width changed in a level (the
 * strips only draw what scrolls in). Chemical Plant's background by its sections' cameras; Casino
 * Night's from its top, as at the level's start: the plane holds all of its height.
 */
static void redraw_row(int y, uint32_t cam, step vram)
{
    A[3] = cam;
    int16_t x = wide_x(-16);
    set_pos(4, (int16_t)y); set_pos(5, x);
    vram();
    set_pos(4, (int16_t)y); set_pos(5, x);
    moveq(D(6), 0x1F);
    row_custom();
}

void s2_wide_redraw(void)
{
    A[5] = VDP_control_port;
    A[6] = VDP_data_port;
    A[4] = Level_Layout + 0x80;
    move_w(D(2), 0x6000);
    bool cpz = m68k_rd8(Current_Zone) == 0x0D;
    int top = m68k_rd8(Current_Zone) == 0x0C ? -(int16_t)(m68k_rd16(Camera_BG_copy + 4) & 0xFFF0) : -16;
    bool two = m68k_rd16(S2_Two_player_mode) != 0;             /* its background is drawn whole */
    for (int y = top; y < top + 0x100 && !two; y += 16) {
        uint32_t cam = Camera_BG_copy;
        if (cpz) {
            unsigned s = (unsigned)((m68k_rd16(Camera_BG_Y_pos) + y) & 0x3F0) >> 4;
            cam = sext_w(m68k_rd16(BGCameraLookup + m68k_rd8(CPZ_CameraSections + 1 + s)));
        }
        redraw_row(y, cam, vram_p1);
    }
    A[4] = Level_Layout;
    move_w(D(2), 0x4000);
    for (int y = -16; y < 0xF0; y += 16) redraw_row(y, Camera_RAM_copy, vram_p1);
    if (!two) return;
    move_w(D(2), 0x6000);
    for (int y = -16; y < 0xF0; y += 16) redraw_row(y, Camera_P2_copy, vram_p2);
}

/* The entries other code calls (the title card's rows, DrawInitialBG). */
void abi_DrawBlockRow_CustomWidth(void)                  { row_custom(); }
void abi_DrawBlockRow_AbsoluteXAbsoluteYCustomWidth(void) { row_abs(); }
void abi_CalculateVRAMAddressOfBlockForPlayer1(void)     { vram_p1(); }
void abi_CalculateVRAMAddressOfBlockForPlayer2(void)     { vram_p2(); }
void abi_CalcVRAM_P1_AbsXAbsY_DoubleResolution(void)               { vram_abs_xy_double(); }
