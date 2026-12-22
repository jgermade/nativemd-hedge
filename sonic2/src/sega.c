/*
 * sega.c - the SEGA screen (s2disasm: s2.asm SegaScreen, PlaneMapToVRAM_H80_Sega) and the
 * other plane-map copies (PlaneMapToVRAM_H40, PlaneMapToVRAM_H80_SpecialStage); REV01,
 * fixBugs = 0.
 *
 * SegaScreen waits for frames (WaitForVint): a hybrid-run check only, as Sonic 1's GM_Sega.
 * Its callees get the registers the original gives them. FixBugs = 0: the "SEGA" sound is queued a second time after the
 * logo (Sonic 1's leftover; the queue's one slot per frame drops it).
 * Every address and immediate checked against the ROM's bytes.
 */
#include "sonic2.h"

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
static void wr8_flags(uint32_t a, uint32_t v)  { m68k_wr8(a, (uint8_t)v); ccr_logic(v, 8); }
static void wr16_flags(uint32_t a, uint32_t v) { m68k_wr16(a, (uint16_t)v); ccr_logic(v, 16); }
static void wr32_flags(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }

/* ---- PlaneMapToVRAM: d0 = the VDP command of the first line, d1 / d2 = cells - 1 / lines - 1,
 * a1 = the map; each line d4 further on (the plane's width in the command's address bits). */
static void plane_map(uint32_t delta)
{
    M68K.a[6] = VDP_DATA;
    M68K.d[4] = delta;                                  /* move.l #delta,d4 */
    ccr_logic(delta, 32);
    do {
        wr32_flags(M68K.a[6] + 4, M68K.d[0]);           /* move.l d0,4(a6) */
        move_w(D(3), M68K.d[1]);
        do {
            wr16_flags(M68K.a[6], m68k_rd16(M68K.a[1]));   /* move.w (a1)+,(a6) */
            M68K.a[1] += 2;
        } while (dbf(3));
        add_l(D(0), M68K.d[4]);
    } while (dbf(2));
}

void abi_PlaneMapToVRAM_H40(void)              { plane_map(0x00800000u); }   /* 64-cell planes */
void abi_PlaneMapToVRAM_H80_SpecialStage(void) { plane_map(0x01000000u); }   /* 128-cell planes */
void abi_PlaneMapToVRAM_H80_Sega(void)         { plane_map(0x01000000u); }

/* ---- SegaScreen ------------------------------------------------------------------------ */
static void clear_ram(uint32_t start, uint16_t longs)  /* clearRAM: a1, d0 = 0, d1 = count - 1 */
{
    M68K.a[1] = sext_w(start & 0xFFFF);
    moveq(D(0), 0);
    move_w(D(1), longs - 1);
    do {
        wr32_flags(M68K.a[1], M68K.d[0]);
        M68K.a[1] += 4;
    } while (dbf(1));
}

static void vdp_reg1_display(bool on)                   /* VDP_Reg1_val, display bit, to the VDP */
{
    move_w(D(0), m68k_rd16(S2_VDP_Reg1_val));
    if (on) move_b(D(0), lo_b(M68K.d[0]) | 0x40);       /* ori.b #$40,d0 */
    else    and_b(D(0), 0xBF);                          /* andi.b #$BF,d0 */
    wr16_flags(VDP_CTRL, M68K.d[0]);
}

static void nem_dec(uint32_t vdp_cmd, uint32_t art)    /* the VRAM write address, then NemDec */
{
    wr32_flags(VDP_CTRL, vdp_cmd);
    M68K.a[0] = art;
    call_routine(S2_NemDec);
}

static void wait_vint(uint8_t routine)
{
    wr8_flags(S2_Vint_routine, routine);
    call_routine(S2_WaitForVint);
}

void abi_SegaScreen(void)
{
    move_b(D(0), 0xFD);                                 /* MusID_Stop */
    call_routine(S2_PlayMusic);
    call_routine(S2_ClearPLC);
    call_routine(S2_Pal_FadeToBlack);
    clear_ram(S2_Misc_Variables, 0x40);
    clear_ram(S2_Object_RAM, 0x800);

    M68K.a[6] = VDP_CTRL;
    static const uint16_t regs[] = { 0x8004, 0x8230, 0x8405, 0x8700, 0x8B03, 0x8C81, 0x9003 };
    for (unsigned i = 0; i < sizeof regs / sizeof regs[0]; i++) wr16_flags(M68K.a[6], regs[i]);
    m68k_clr8(S2_Water_fullscreen_flag);
    ccr_logic(0, 8);
    m68k_clr16(S2_Two_player_mode);
    M68K.sr = 0x2700;                                   /* move #$2700,sr */
    vdp_reg1_display(false);
    call_routine(S2_ClearScreen);

    M68K.a[5] = VDP_CTRL;                               /* dmaFillVRAM 0,$C000,$2000 */
    wr16_flags(M68K.a[5], 0x8F01);
    wr32_flags(M68K.a[5], 0x941F93FFu);
    wr16_flags(M68K.a[5], 0x9780);
    wr32_flags(M68K.a[5], 0x40000083u);
    wr16_flags(VDP_DATA, 0);
    do move_w(D(1), m68k_rd16(M68K.a[5]));
    while (btst(M68K.d[1], 1));
    wr16_flags(M68K.a[5], 0x8F02);

    nem_dec(0x40200000u, S2_ArtNem_SEGA);               /* the logo, tile 1 */
    nem_dec(0x50000000u, S2_ArtNem_IntroTrails);        /* Sonic's trails, tile $80 */
    nem_dec(0x51000000u, S2_ArtNem_SilverSonic);        /* overwritten by the giant Sonic */
    M68K.a[1] = S2_Chunk_Table;
    M68K.a[0] = S2_MapEng_SEGA;
    move_w(D(0), 0);
    call_routine(S2_EniDec);
    M68K.a[1] = S2_Chunk_Table;
    M68K.d[0] = 0x60000002u;                            /* plane B, $A000 */
    ccr_logic(M68K.d[0], 32);
    moveq(D(1), 40 - 1);
    moveq(D(2), 28 - 1);
    call_routine(S2_PlaneMapToVRAM_H80_Sega);

    uint8_t gf = m68k_rd8(S2_Graphics_Flags);
    ccr_logic(gf, 8);
    if (!(gf & 0x80)) {                                 /* a Japanese console: hide the TM */
        M68K.a[1] = sext_w(S2_SegaHideTM & 0xFFFF);
        wr8_flags(M68K.a[1], 0xB1);                     /* ObjID_SegaHideTM */
        wr8_flags(M68K.a[1] + 0x28, 0x4E);              /* subtype */
    }
    moveq(D(0), 0);                                     /* PalID_SEGA */
    call_routine(S2_PalLoad_Now);
    wr16_flags(S2_PalCycle_Frame, 0xFFF6);              /* -$A */
    wr16_flags(S2_PalCycle_Timer, 0);
    wr16_flags(S2_SegaScr_VInt_Subrout, 0);
    wr16_flags(S2_SegaScr_PalDone_Flag, 0);
    M68K.a[1] = sext_w(S2_SegaScreenObject & 0xFFFF);
    wr8_flags(M68K.a[1], 0xB0);                         /* ObjID_SonicOnSegaScr */
    wr8_flags(M68K.a[1] + 0x28, 0x4C);
    wr16_flags(S2_Demo_Time_left, 4 * 60);
    vdp_reg1_display(true);

    for (;;) {                                          /* Sega_WaitPalette */
        wait_vint(0x02);                                /* VintID_SEGA */
        call_routine(S2_JmpTo_RunObjects);
        call_routine(S2_BuildSprites);
        uint8_t done = m68k_rd8(S2_SegaScr_PalDone_Flag);
        ccr_logic(done, 8);
        if (done) break;
    }
    move_b(D(0), 0xFA);                                 /* SndID_SegaSound, again (fixBugs = 0) */
    call_routine(S2_PlaySound);
    wait_vint(0x02);
    wr16_flags(S2_Demo_Time_left, 3 * 60);
    for (;;) {                                          /* Sega_WaitEnd */
        wait_vint(0x14);                                /* VintID_PCM */
        uint16_t t = m68k_rd16(S2_Demo_Time_left);
        ccr_logic(t, 16);
        if (!t) break;
        move_b(D(0), m68k_rd8(S2_Ctrl_1_Press));
        move_b(D(0), lo_b(M68K.d[0]) | m68k_rd8(S2_Ctrl_2_Press));   /* or.b */
        and_b(D(0), 0x80);                              /* button_start_mask */
        if (lo_b(M68K.d[0])) break;
    }
    m68k_clr16(S2_SegaScr_PalDone_Flag);                /* Sega_GotoTitle */
    m68k_clr16(S2_SegaScr_VInt_Subrout);
    ccr_logic(0, 16);
    wr8_flags(S2_Game_Mode, 0x04);                      /* GameModeID_TitleScreen */
}
