/*
 * ringsdraw.c - the sprites of the level's rings on screen, for one player or for each of two
 * (s2disasm: s2.asm BuildRings, BuildRings_P1, BuildRings_P2; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 17178-172A4).
 */
#include "objops.h"

#define Ring_start_addr         W(0xF712)
#define Ring_end_addr           W(0xF714)
#define Ring_start_addr_P2      W(0xF716)
#define Ring_end_addr_P2        W(0xF718)
#define Camera_X_pos            W(0xEE00)
#define Camera_X_pos_P2         W(0xEE20)
#define Rings_anim_frame        W(0xFEA3)

#define MapUnc_Rings            0x01736Au
#define SpriteSizes_2P_3        0x017294u

static void put_w(uint32_t v) { mv16(A[2], lo_w(v)); A[2] += 2; }
static uint8_t get_b(void) { uint8_t v = m68k_rd8(A[1]); A[1] += 1; return v; }
static uint16_t get_w(void) { uint16_t v = m68k_rd16(A[1]); A[1] += 2; return v; }

/* The rings from start to end: a0, a4; false if there are none */
static bool window(uint32_t start, uint32_t end)
{
    movea_w(0, m68k_rd16(start));
    movea_w(4, m68k_rd16(end));
    ccr_cmp(A[4], A[0], 32);
    return !f_eq();
}

/* One ring at a0: d2 = its y from above + the screen's top edge, up to below; false if it is
 * out. a1 = its frame's piece (its own while it sparkles). */
static bool ring_on_screen(uint16_t above, uint16_t below)
{
    tst16(A[0]);                                        /* collected */
    if (f_mi()) return false;
    move_w(D(3), m68k_rd16(A[0] + 2));
    sub_w(D(3), m68k_rd16(A[3]));
    add_w(D(3), 0x80);
    move_w(D(2), m68k_rd16(A[0] + 4));
    sub_w(D(2), m68k_rd16(A[3] + 4));
    and_w(D(2), 0x7FF);
    add_w(D(2), above);
    if (f_mi()) return false;
    cmp_w(M68K.d[2], below);
    return f_lt();
}
static void ring_frame(void)
{
    A[1] = MapUnc_Rings;
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(A[0] + 1));
    if (f_eq()) move_b(D(1), m68k_rd8(Rings_anim_frame));
    add_w(D(1), M68K.d[1]);
    A[1] += idx(m68k_rd16(A[1] + idx(M68K.d[1])));
    move_b(D(0), get_b());
    ext_w(D(0));
    add_w(D(0), M68K.d[2]);
    put_w(M68K.d[0]);
}
static void link(void)
{
    addi_b(D(5), 1);
    mv8(A[2], lo_b(M68K.d[5]));
    A[2] += 1;
}
static void last_word(void)
{
    move_w(D(0), get_w());
    add_w(D(0), M68K.d[3]);
    put_w(M68K.d[0]);
}
static bool next_ring(void) { A[0] += 6; ccr_cmp(A[4], A[0], 32); return !f_eq(); }

void abi_BuildRings(void)
{
    if (!window(Ring_start_addr, Ring_end_addr)) return;
    A[3] = Camera_X_pos;
    do {
        if (!ring_on_screen(8, 0xF0)) continue;
        add_w(D(2), 0x78);
        ring_frame();
        uint8_t size = get_b();
        mv8(A[2], size);
        A[2] += 1;
        link();
        move_w(D(0), get_w());
        add_w(D(0), 0x26BC);
        put_w(M68K.d[0]);
        A[1] += 2;                                      /* the two-player tile */
        last_word();
    } while (next_ring());
}

static void build_2p(void)                              /* d6 = the screen's top in the table */
{
    do {
        if (!ring_on_screen(0x88, 0x170)) continue;
        add_w(D(2), M68K.d[6]);
        ring_frame();
        move_b(D(4), get_b());
        uint8_t size = m68k_rd8(SpriteSizes_2P_3 + idx(M68K.d[4]));
        mv8(A[2], size);
        A[2] += 1;
        link();
        A[1] += 2;
        move_w(D(0), get_w());
        add_w(D(0), 0x235E);
        put_w(M68K.d[0]);
        last_word();
    } while (next_ring());
}

void abi_BuildRings_P1(void)
{
    A[3] = Camera_X_pos;
    move_w(D(6), 0x78);
    if (window(Ring_start_addr, Ring_end_addr)) build_2p();
}
void abi_BuildRings_P2(void)
{
    A[3] = Camera_X_pos_P2;
    move_w(D(6), 0x158);
    if (window(Ring_start_addr_P2, Ring_end_addr_P2)) build_2p();
}
