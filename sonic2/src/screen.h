/*
 * screen.h - what the game modes start with (s2disasm's macros clearRAM, stopZ80, startZ80 and
 * dmaFillVRAM, and the usual steps around the frame's wait).
 */
#ifndef S2_SCREEN_H
#define S2_SCREEN_H

#include "objops.h"

#define VDP_DATA    0xC00000u
#define VDP_CTRL    0xC00004u
#define Z80_BUSREQ  0xA11100u

static inline uint32_t tst32(uint32_t a) { uint32_t v = m68k_rd32(a); ccr_logic(v, 32); return v; }

/* clearRAM: a1 past it, d0 = 0, d1 = FFFF */
static inline void clear_ram(uint32_t start, uint16_t longs)
{
    A[1] = start;
    moveq(D(0), 0);
    move_w(D(1), longs - 1u);
    do { mv32(A[1], M68K.d[0]); A[1] += 4; } while (dbra(D(1)));
}

static inline void stop_z80(void)
{
    mv16(Z80_BUSREQ, 0x100);
    while (btst(m68k_rd8(Z80_BUSREQ), 0)) {}
}
static inline void start_z80(void) { mv16(Z80_BUSREQ, 0); }

/* dmaFillVRAM 0: a5 = the control port, d1 = its last status; the length as its registers */
static inline void dma_fill_vram(uint32_t length_regs, uint32_t cmd)
{
    A[5] = VDP_CTRL;
    mv16(A[5], 0x8F01);
    mv32(A[5], length_regs);
    mv16(A[5], 0x9780);
    mv32(A[5], cmd);
    mv16(VDP_DATA, 0);
    do move_w(D(1), m68k_rd16(A[5])); while (btst(M68K.d[1], 1));
    mv16(A[5], 0x8F02);
}

static inline void wait_vint(uint8_t routine)
{
    mv8(S2_Vint_routine, routine);
    call_routine(S2_WaitForVint);
}

static inline void display_off(void)                    /* VDP register 1 */
{
    move_w(D(0), m68k_rd16(S2_VDP_Reg1_val));
    and_b(D(0), 0xBF);
    mv16(VDP_CTRL, lo_w(M68K.d[0]));
}
static inline void display_on(void)
{
    move_w(D(0), m68k_rd16(S2_VDP_Reg1_val));
    or_b(D(0), 0x40);
    mv16(VDP_CTRL, lo_w(M68K.d[0]));
}

static inline void nem_dec(uint32_t vdp_cmd, uint32_t art)
{
    mv32(VDP_CTRL, vdp_cmd);
    A[0] = art;
    call_routine(S2_NemDec);
}

static inline void eni_dec(uint32_t to, uint32_t map, uint16_t tile)
{
    A[1] = to;
    A[0] = map;
    move_w(D(0), tile);
    call_routine(S2_EniDec);
}

/* PlaneMapToVRAM_H40: a map of w + 1 by h + 1 tiles */
static inline void plane_map(uint32_t from, uint32_t vdp_cmd, uint8_t w, uint8_t h)
{
    A[1] = from;
    M68K.d[0] = vdp_cmd;
    ccr_logic(vdp_cmd, 32);
    moveq(D(1), (int8_t)w);
    moveq(D(2), (int8_t)h);
    call_routine(S2_PlaneMapToVRAM_H40);
}

/* What the menus and the two players' results have in common: the display off, the planes at
 * C000 and E000, nothing in the object RAM (menus.c) */
void menu_start(void);
void menu_background(void);                             /* its words, all over the lower plane */
void menu_animate(void);                                /* the background's tiles */

#endif
