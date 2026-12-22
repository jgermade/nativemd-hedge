/*
 * screens.c - the screens before the levels (s1disasm: sonic.asm GM_Sega, PalCycle_Sega,
 * TilemapToVRAM, DACDriverLoad; REV01, FixBugs = 0).
 * GM_Sega waits for VBlank (the light scan, the "SEGA" chant, the post-chant timer): it is
 * checked by the hybrid runs only, like the level's frame loop. The routines it calls that
 * return have suites. The registers are the original's; bus accesses one for one; flags as
 * the original leaves them at RTS.
 */
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A(n) (M68K.a[n])

#define VDP_DATA   0xC00000u
#define VDP_CTRL   0xC00004u
#define Z80_BUSREQ 0xA11100u
#define Z80_RESET  0xA11200u
#define Z80_RAM    0xA00000u
#define V_RAM_START 0x00FF0000u                         /* lea (v_ram_start).l */
#define V_PALETTE_LINE_1 0xFFFB00u
#define V_PALETTE_LINE_2 0xFFFB20u

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static bool dbf(int n)
{
    uint16_t c = (uint16_t)(M68K.d[n] - 1);
    M68K.d[n] = set_w(M68K.d[n], c);
    return c != 0xFFFF;
}
static void move_l(uint32_t *d, uint32_t v) { *d = v; ccr_logic(v, 32); }
static void wr8_flags(uint32_t a, uint32_t v)  { m68k_wr8(a, (uint8_t)v); ccr_logic(v, 8); }
static void wr16_flags(uint32_t a, uint32_t v) { m68k_wr16(a, (uint16_t)v); ccr_logic(v, 16); }
static void wr32_flags(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }

/* ---- TilemapToVRAM: d1 + 1 cells by d2 + 1 rows from a1 to the plane at command d0 ------ */
void abi_TilemapToVRAM(void)
{
    A(6) = VDP_DATA;
    move_l(D(4), 0x800000);                             /* one plane row */
    do {
        wr32_flags(A(6) + 4, M68K.d[0]);                /* Tilemap_Line */
        move_w(D(3), M68K.d[1]);
        do {
            uint16_t w = m68k_rd16(A(1));               /* move.w (a1)+,(a6) */
            A(1) += 2;
            wr16_flags(A(6), w);
        } while (dbf(3));
        add_l(D(0), M68K.d[4]);
    } while (dbf(2));
}

/* copyTilemap source,destination,width,height */
static void copy_tilemap(uint32_t src, uint32_t cmd, int8_t w, int8_t h)
{
    A(1) = src;
    move_l(D(0), cmd);
    moveq(D(1), (int8_t)(w - 1));
    moveq(D(2), (int8_t)(h - 1));
    abi_TilemapToVRAM();
}

/* ---- DACDriverLoad: the Z80's sound driver (Kosinski) into Z80 RAM -------------------- */
void abi_DACDriverLoad(void)
{
    wr16_flags(Z80_BUSREQ, 0x100);                      /* stopZ80 */
    wr16_flags(Z80_RESET, 0x100);                       /* deassertZ80Reset */
    A(0) = S1_DACDriver;
    A(1) = Z80_RAM;
    abi_KosDec();
    wr16_flags(Z80_RESET, 0);                           /* assertZ80Reset; four nops */
    wr16_flags(Z80_RESET, 0x100);
    wr16_flags(Z80_BUSREQ, 0);                          /* startZ80 */
}

/* ---- PalCycle_Sega: the light scan over the logo, then its fade-in. Z set: done. ------- */
static void skip_transparent(void)                     /* colour 0 of a line is skipped */
{
    move_w(D(2), M68K.d[0]);
    and_w(D(2), 0x1E);
    if (flag(M68K_SR_Z)) add_w(D(0), 2);
}

static void pcyc_sega_fade_in(void)
{
    subi_m8(S1_v_pcyc_time, 1);
    if (!flag(M68K_SR_N)) { moveq(D(0), 1); return; }  /* .delayFadeIn */
    wr8_flags(S1_v_pcyc_time, 4);
    move_w(D(0), m68k_rd16(S1_v_pcyc_num));
    add_w(D(0), 6 * 2);
    cmp_w(M68K.d[0], 6 * 2 * 4);
    if (!flag(M68K_SR_C)) { moveq(D(0), 0); return; }   /* four colour sets done */
    wr16_flags(S1_v_pcyc_num, M68K.d[0]);               /* .doFadeIn */
    A(0) = S1_Pal_Sega2 + sext_w(M68K.d[0]);
    A(1) = sext_w((V_PALETTE_LINE_1 + 4) & 0xFFFF);
    for (int i = 0; i < 2; i++) {                       /* colours 1-4 */
        wr32_flags(A(1), m68k_rd32(A(0)));
        A(0) += 4;
        A(1) += 4;
    }
    wr16_flags(A(1), m68k_rd16(A(0)));                  /* colour 5 */
    A(0) += 2;
    A(1) = sext_w(V_PALETTE_LINE_2 & 0xFFFF);           /* the rest: the 6th colour */
    moveq(D(0), 0);
    moveq(D(1), (0x60 / 2) - 3 - 1);
    do {
        skip_transparent();
        wr16_flags(A(1) + sext_w(M68K.d[0]), m68k_rd16(A(0)));
        add_w(D(0), 2);
    } while (dbf(1));
    moveq(D(0), 1);
}

void abi_PalCycle_Sega(void)
{
    uint8_t done = m68k_rd8(S1_v_pcyc_time + 1);
    ccr_logic(done, 8);
    if (done) { pcyc_sega_fade_in(); return; }
    A(1) = sext_w(V_PALETTE_LINE_2 & 0xFFFF);
    A(0) = S1_Pal_Sega1;
    moveq(D(1), 12 / 2 - 1);                            /* six colours */
    move_w(D(0), m68k_rd16(S1_v_pcyc_num));
    while (flag(M68K_SR_N)) {                           /* .findScanStart */
        A(0) += 2;
        sub_w(D(1), 1);
        add_w(D(0), 2);
    }
    do {                                                /* .doLightScan */
        skip_transparent();
        cmp_w(M68K.d[0], 0x60);
        if (flag(M68K_SR_C)) {
            wr16_flags(A(1) + sext_w(M68K.d[0]), m68k_rd16(A(0)));
            A(0) += 2;
        }
        add_w(D(0), 2);                                 /* .writeNoMore */
    } while (dbf(1));
    move_w(D(0), m68k_rd16(S1_v_pcyc_num));
    add_w(D(0), 2);
    skip_transparent();
    cmp_w(M68K.d[0], 0x60 + 4);
    if (flag(M68K_SR_N) == flag(M68K_SR_V)) {           /* blt not taken: the scan is done */
        wr16_flags(S1_v_pcyc_time, (4 << 8) + 1);
        moveq(D(0), -6 * 2);
    }
    wr16_flags(S1_v_pcyc_num, M68K.d[0]);               /* .scanNotDone */
    moveq(D(0), 1);
}

/* ---- GM_Sega: the Sega screen --------------------------------------------------------- */
static void vdp_mode2(bool on)                         /* disable_display / enable_display */
{
    move_w(D(0), m68k_rd16(S1_v_vdp_buffer1));
    if (on) move_b(D(0), lo_b(M68K.d[0]) | 0x40);
    else and_b(D(0), 0xBF);
    wr16_flags(VDP_CTRL, M68K.d[0]);
}

static void wait_vblank_routine(uint8_t id)
{
    wr8_flags(S1_v_vblank_routine, id);
    abi_WaitForVBlank();
}

void abi_GM_Sega(void)
{
    move_b(D(0), 0xE4);                                 /* bgm_Stop */
    abi_QueueSound2();
    abi_ClearPLC();
    abi_PaletteFadeOut();
    A(6) = VDP_CTRL;
    wr16_flags(A(6), 0x8004);                           /* 8-colour mode */
    wr16_flags(A(6), 0x8230);                           /* plane A at $C000 */
    wr16_flags(A(6), 0x8407);                           /* plane B at $E000 */
    wr16_flags(A(6), 0x8700);                           /* background colour 0 */
    wr16_flags(A(6), 0x8B00);                           /* full-screen scrolling */
    m68k_clr8(S1_f_wtr_state);
    ccr_logic(0, 8);
    M68K.sr = 0x2700;                                   /* disable_ints */
    vdp_mode2(false);
    abi_ClearScreen();
    wr32_flags(VDP_CTRL, 0x40000000u);                  /* locVRAM ArtTile_Sega_Tiles */
    A(0) = S1_Nem_SegaLogo;
    abi_NemDec();
    A(1) = V_RAM_START;
    A(0) = S1_Eni_SegaLogo;
    move_w(D(0), 0);                                    /* ArtTile_Sega_Tiles */
    abi_EniDec();
    copy_tilemap(V_RAM_START, 0x65100003u, 24, 8);      /* plane B: the light scan */
    copy_tilemap(V_RAM_START + 24 * 8 * 2, 0x40000003u, 40, 28);   /* plane A: the logo */
    uint8_t md = m68k_rd8(S1_v_megadrive);
    ccr_logic(md, 8);
    if (!(md & 0x80))                                   /* Japanese console: hide "TM" */
        copy_tilemap(V_RAM_START + 0xA40, 0x453A0003u, 3, 2);
    moveq(D(0), 0);                                     /* palid_SegaBG */
    abi_PalLoad();
    wr16_flags(S1_v_pcyc_num, 0xFFF6);                  /* -$A */
    wr16_flags(S1_v_pcyc_time, 0);
    wr16_flags(S1_v_pal_buffer + 0x12, 0);
    wr16_flags(S1_v_pal_buffer + 0x10, 0);
    vdp_mode2(true);
    do {                                                /* Sega_WaitPal */
        wait_vblank_routine(0x02);                      /* id_VBlank_Sega */
        abi_PalCycle_Sega();
    } while (!flag(M68K_SR_Z));
    move_b(D(0), 0xE1);                                 /* sfx_Sega */
    abi_QueueSound2();
    wait_vblank_routine(0x14);                          /* id_VBlank_SegaPCM: the chant plays */
    wr16_flags(S1_v_generictimer, 30);
    for (;;) {                                          /* Sega_WaitEnd */
        wait_vblank_routine(0x02);
        uint16_t t = m68k_rd16(S1_v_generictimer);
        tst_w(t);
        if (!t) break;
        uint8_t p = (uint8_t)(m68k_rd8(S1_v_jpadpress1) & 0x80);   /* andi.b #btnStart,(...) */
        m68k_wr8(S1_v_jpadpress1, p);
        ccr_logic(p, 8);
        if (p) break;
    }
    wr8_flags(S1_v_gamemode, 0x04);                     /* Sega_GotoTitle: id_Title */
}
