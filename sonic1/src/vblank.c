/*
 * vblank.c - the VBlank interrupt handler and its level routine (s1disasm: sonic.asm
 * VBlank, VBlank_Lag, VBlank_Paused, VBlank_Levels, VBlank_UpdateScreen). VBlank_Levels (and
 * VBlank_Paused, which falls into it) has C only
 * together with VBlank: in LZ, with the water line high on the screen, it drops its
 * return address and continues at VBlank_Exit (`addq.l #4,sp; bra.w VBlank_Exit`),
 * skipping the sound driver; here it returns "deferred" to VBlank instead.
 *
 * Also the Sega, title and palette-fade VBlank routines with VBlank_StandardTransfers and
 * ReadJoypads, VBlank_TitleCards (also the ending's), VBlank_SpecialStage and VBlank_Continue
 * (also the special stage's fade-out); the sound driver is in sound*.c.
 * movem's saves to the stack are C locals; the engine saves and restores M68K around the
 * handler (and SR, as RTE does). Bus accesses as the original, one for one.
 */
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])

#define VDP_DATA  0xC00000u
#define VDP_CTRL  0xC00004u
#define Z80_BUSREQ 0xA11100u

static void wr16_flags(uint32_t a, uint32_t v) { m68k_wr16(a, (uint16_t)v); ccr_logic(v, 16); }
static void wr32_flags(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static void wr8_flags(uint32_t a, uint32_t v)  { m68k_wr8(a, (uint8_t)v); ccr_logic(v, 8); }

static void stop_z80(void)
{
    wr16_flags(Z80_BUSREQ, 0x100);                      /* stopZ80 */
    while (btst(m68k_rd8(Z80_BUSREQ), 0)) {}            /* waitZ80: the engine grants at once */
}
static void start_z80(void) { wr16_flags(Z80_BUSREQ, 0); }

/* writeCRAM / writeVRAM: a DMA from 68000 memory (registers 19-23), then the command. */
static void dma(uint32_t len, uint32_t src, uint16_t mode, uint16_t cmd, uint16_t cmd2)
{
    M68K.a[5] = VDP_CTRL;
    wr32_flags(M68K.a[5], len);
    wr32_flags(M68K.a[5], src);
    wr16_flags(M68K.a[5], mode);
    wr16_flags(M68K.a[5], cmd);
    wr16_flags(S1_v_vdp_buffer2, cmd2);
    wr16_flags(M68K.a[5], m68k_rd16(S1_v_vdp_buffer2));
}
static void write_palette(void)   /* the water palette if the screen is partly underwater */
{
    uint8_t w = m68k_rd8(S1_f_wtr_state);
    ccr_logic(w, 8);
    dma(0x94009340u, w ? 0x96FD9540u : 0x96FD9580u, 0x977F, 0xC000, 0x0080);
    wr16_flags(M68K.a[5], m68k_rd16(S1_v_hblank_hreg)); /* move.w (v_hblank_hreg).w,(a5) */
}
static void wait_pal(void)   /* btst #6,(v_megadrive).w; PAL: dbf over $700 (time only) */
{
    if (!btst(m68k_rd8(S1_v_megadrive), 6)) return;
    M68K.d[0] = set_w(M68K.d[0], 0xFFFF);               /* move.w #$700,d0 / dbf d0 */
}

/* ---- ReadJoypads: both pads' held and newly pressed buttons ----------------------------- */
static void read_pad(void)                              /* .read: a1 = the port's data register */
{
    m68k_wr8(M68K.a[1], 0);                             /* TH low: A and Start */
    ccr_logic(0, 8);
    move_b(D(0), m68k_rd8(M68K.a[1]));
    lsl_b(D(0), 2);
    and_b(D(0), 0xC0);
    m68k_wr8(M68K.a[1], 0x40);                          /* TH high: D-pad, B, C */
    ccr_logic(0x40, 8);
    move_b(D(1), m68k_rd8(M68K.a[1]));
    and_b(D(1), 0x3F);
    move_b(D(0), lo_b(M68K.d[0]) | lo_b(M68K.d[1]));    /* or.b d1,d0 */
    move_b(D(0), (uint8_t)~lo_b(M68K.d[0]));            /* not.b d0: 1 = pressed */
    move_b(D(1), m68k_rd8(M68K.a[0]));                  /* the previous frame's buttons */
    move_b(D(1), lo_b(M68K.d[1]) ^ lo_b(M68K.d[0]));
    wr8_flags(M68K.a[0], M68K.d[0]);                    /* held */
    M68K.a[0] += 1;
    move_b(D(1), lo_b(M68K.d[1]) & lo_b(M68K.d[0]));
    wr8_flags(M68K.a[0], M68K.d[1]);                    /* newly pressed */
    M68K.a[0] += 1;
}
static void read_joypads_now(void)
{
    M68K.a[0] = sext_w(S1_v_jpadhold1 & 0xFFFF);
    M68K.a[1] = 0xA10003u;                              /* port_1_data */
    read_pad();
    M68K.a[1] += 2;                                     /* port_2_data */
    read_pad();
}

/*
 * MOD(input-early): VBlank's read moved to the start of the next frame's code (when
 * WaitForVBlank returns). The engine samples the pad between frames, so that read sees a pad
 * one frame newer. Moved, not added: the game sees the same reads in the same order with
 * respect to its own writes (the level start clears v_jpadhold1, so a button still held
 * reads as newly pressed): the mod's run equals a run without it whose input comes one
 * frame sooner (scripts/input_early.sh). The read keeps the registers (the interrupt
 * saved them; Level_DelayLoop counts in d1). A read still pending at the next VBlank (no
 * WaitForVBlank in between) is made there. Off in demos (recorded input). The pending flag
 * is not machine state (a state saved with the mod on may lose one read).
 */
static bool pads_pending;
static void read_joypads(void)
{
    if (s1_input_early && !m68k_rd16(S1_f_demo)) {
        if (pads_pending) read_joypads_now();
        pads_pending = true;
        return;
    }
    read_joypads_now();
}
void s1_read_joypads_pending(void)
{
    if (!pads_pending) return;
    pads_pending = false;
    uint32_t d0 = M68K.d[0], d1 = M68K.d[1], a0 = M68K.a[0], a1 = M68K.a[1];
    uint16_t sr = M68K.sr;                              /* as the interrupt saved them */
    read_joypads_now();
    M68K.d[0] = d0; M68K.d[1] = d1; M68K.a[0] = a0; M68K.a[1] = a1; M68K.sr = sr;
}

/* ---- VBlank_StandardTransfers, and the VBlank routines of the Sega and title screens ----- */
static void standard_transfers(void)
{
    stop_z80();
    read_joypads();
    uint8_t w = m68k_rd8(S1_f_wtr_state);
    ccr_logic(w, 8);
    dma(0x94009340u, w ? 0x96FD9540u : 0x96FD9580u, 0x977F, 0xC000, 0x0080);   /* palette */
    dma(0x94019340u, 0x96FC9500u, 0x977F, 0x7800, 0x0083);   /* sprite table */
    dma(0x940193C0u, 0x96E69500u, 0x977F, 0x7C00, 0x0083);   /* H-scroll table */
    start_z80();
}
static void generic_timer(void)                         /* tst.w / subq.w (v_generictimer).w */
{
    uint16_t t = m68k_rd16(S1_v_generictimer);
    tst_w(t);
    if (t) sub_m16(S1_v_generictimer, 1);
}
static void vblank_sega(void)    { standard_transfers(); generic_timer(); }   /* falls into SegaPCM */
static void vblank_sega_pcm(void) { generic_timer(); }
static void vblank_title(void)
{
    standard_transfers();
    abi_LoadTilesAsYouMove_BGOnly();
    abi_ProcessPLC_Frame();
    generic_timer();
}
static void vblank_palette_fade(void)
{
    standard_transfers();
    wr16_flags(M68K.a[5], m68k_rd16(S1_v_hblank_hreg));
    abi_ProcessPLC_Frame();                            /* bra.w ProcessPLC_9Tiles */
}

/* ---- VBlank_SpecialStage / VBlank_Continue: pads, palette, sprites, H-scroll; (the
 * special stage's palette cycle); Sonic's art; the generic timer ----------------------- */
static void special_transfers(bool special)
{
    stop_z80();
    read_joypads();
    dma(0x94009340u, 0x96FD9580u, 0x977F, 0xC000, 0x0080);   /* palette */
    dma(0x94019340u, 0x96FC9500u, 0x977F, 0x7800, 0x0083);   /* sprite table */
    dma(0x940193C0u, 0x96E69500u, 0x977F, 0x7C00, 0x0083);   /* H-scroll table */
    start_z80();
    if (special) abi_PalCycle_SS();
    uint8_t chg = m68k_rd8(S1_f_sonframechg);
    ccr_logic(chg, 8);
    if (chg) {
        dma(0x94019370u, 0x96E49500u, 0x977F, 0x7000, 0x0083);   /* Sonic's graphics */
        wr8_flags(S1_f_sonframechg, 0);
    }
    generic_timer();
}

/* ---- HBlank: on the water line, the underwater palette into CRAM; screen updates VBlank
 * left for later (f_doupdatesinhblank). A HINT handler: the engine saves and restores
 * M68K around it, and the original's movem saves are C locals. ---------------------------- */
void abi_HBlank(void)
{
    M68K.sr = 0x2700;                                   /* move.w #$2700,sr */
    uint16_t f = m68k_rd16(S1_f_hblank_pal);
    tst_w(f);
    if (!f) return;                                     /* .nochg: rte */
    wr16_flags(S1_f_hblank_pal, 0);
    uint32_t a0 = M68K.a[0], a1 = M68K.a[1];            /* movem.l a0-a1,-(sp) */
    M68K.a[1] = VDP_DATA;
    M68K.a[0] = 0xFFFFFA80u;                            /* lea (v_palette_water).w,a0 */
    wr32_flags(M68K.a[1] + 4, 0xC0000000u);             /* CRAM write at 0 */
    for (int i = 0; i < 32; i++) {
        wr32_flags(M68K.a[1], m68k_rd32(M68K.a[0]));
        M68K.a[0] += 4;
    }
    wr16_flags(M68K.a[1] + 4, 0x8ADF);                  /* vreg_hintrate | 223: no more this frame */
    M68K.a[0] = a0; M68K.a[1] = a1;                     /* movem.l (sp)+,a0-a1: no flags */
    uint8_t d = m68k_rd8(S1_f_doupdatesinhblank);
    ccr_logic(d, 8);
    if (!d) return;
    m68k_clr8(S1_f_doupdatesinhblank);                  /* .delayed_transfer */
    ccr_logic(0, 8);
    uint32_t saved[15];                                 /* movem.l d0-a6,-(sp) */
    for (int i = 0; i < 8; i++) saved[i] = M68K.d[i];
    for (int i = 0; i < 7; i++) saved[8 + i] = M68K.a[i];
    abi_VBlank_UpdateScreen();
    abi_UpdateMusic();
    for (int i = 0; i < 8; i++) M68K.d[i] = saved[i];
    for (int i = 0; i < 7; i++) M68K.a[i] = saved[8 + i];
}

/* ---- VBlank_UpdateScreen (also called from HBlank when deferred in LZ) ----------------- */
void abi_VBlank_UpdateScreen(void)
{
    abi_LoadTilesAsYouMove();
    abi_AnimateLevelGfx();
    abi_HUD_Update();
    call_routine(S1_ProcessPLC_3Tiles);
    uint16_t t = m68k_rd16(S1_v_generictimer);
    tst_w(t);
    if (t) sub_m16(S1_v_generictimer, 1);
}

/* The transfers VBlank_Levels and VBlank_TitleCards share: pads, palette, H-scroll and
 * sprite tables, Sonic's art, then the camera copies for the screen updates. */
static void level_transfers(void)
{
    stop_z80();
    read_joypads();
    write_palette();
    dma(0x940193C0u, 0x96E69500u, 0x977F, 0x7C00, 0x0083);   /* H-scroll table */
    dma(0x94019340u, 0x96FC9500u, 0x977F, 0x7800, 0x0083);   /* sprite table */
    uint8_t chg = m68k_rd8(S1_f_sonframechg);
    ccr_logic(chg, 8);
    if (chg) {
        dma(0x94019370u, 0x96E49500u, 0x977F, 0x7000, 0x0083);   /* Sonic's graphics */
        wr8_flags(S1_f_sonframechg, 0);
    }
    start_z80();
    for (int i = 0; i < 8; i++) M68K.d[i] = m68k_rd32(S1_v_screenposx + 4u * (unsigned)i);
    for (int i = 0; i < 8; i++) m68k_wr32(S1_v_screenposx_dup + 4u * (unsigned)i, M68K.d[i]);
    for (int i = 0; i < 2; i++) M68K.d[i] = m68k_rd32(S1_v_fg_scroll_flags + 4u * (unsigned)i);
    for (int i = 0; i < 2; i++) m68k_wr32(S1_v_fg_scroll_flags_dup + 4u * (unsigned)i, M68K.d[i]);
}

/* ---- VBlank_Levels: returns true when the screen updates are deferred to HBlank -------- */
static bool vblank_levels(void)
{
    level_transfers();
    ccr_cmp(m68k_rd8(S1_v_hblank_line), 96, 8);        /* cmpi.b #96,(v_hblank_line).w */
    if (!(M68K.sr & M68K_SR_C)) {
        abi_VBlank_UpdateScreen();
        return false;
    }
    wr8_flags(S1_f_doupdatesinhblank, 1);               /* not enough time before HBlank */
    return true;
}

/* ---- VBlank_TitleCards (also VBlank_Ending): the screen updates at once ----------------- */
static void vblank_title_cards(void)
{
    level_transfers();
    abi_LoadTilesAsYouMove();
    abi_AnimateLevelGfx();
    abi_HUD_Update();
    abi_ProcessPLC_Frame();
}

/* ---- VBlank_Lag: a frame the main code did not finish; LZ still needs its palette ------- */
static void vblank_lag(void)
{
    ccr_cmp(m68k_rd8(S1_v_gamemode), 0x80 + 0x0C, 8);   /* pre-level sequence */
    if (!(M68K.sr & M68K_SR_Z)) {
        ccr_cmp(m68k_rd8(S1_v_gamemode), 0x0C, 8);      /* id_Level */
        if (!(M68K.sr & M68K_SR_Z)) return;
    }
    ccr_cmp(m68k_rd8(S1_v_zone), 1, 8);                 /* id_LZ */
    if (!(M68K.sr & M68K_SR_Z)) return;
    move_w(D(0), m68k_rd16(VDP_CTRL));
    wait_pal();
    wr16_flags(S1_f_hblank_pal, 1);
    stop_z80();
    write_palette();
    start_z80();
}

void abi_VBlank(void)
{
    uint32_t saved[15];                                 /* movem.l d0-a6,-(sp) */
    for (int i = 0; i < 8; i++) saved[i] = M68K.d[i];
    for (int i = 0; i < 7; i++) saved[8 + i] = M68K.a[i];
    bool music = true;
    uint8_t r = m68k_rd8(S1_v_vblank_routine);
    ccr_logic(r, 8);
    if (!r) {
        vblank_lag();
    } else {
        move_w(D(0), m68k_rd16(VDP_CTRL));              /* clears the write-pending flag */
        wr32_flags(VDP_CTRL, 0x40000010u);              /* VSRAM write */
        wr32_flags(VDP_DATA, m68k_rd32(S1_v_scrposy_vdp));
        wait_pal();
        move_b(D(0), m68k_rd8(S1_v_vblank_routine));
        wr8_flags(S1_v_vblank_routine, 0);              /* id_VBlank_Lag until set again */
        wr16_flags(S1_f_hblank_pal, 1);
        and_w(D(0), 0x3E);
        uint16_t off = m68k_rd16(S1_VBlank_Index + lo_w(M68K.d[0]));
        move_w(D(0), off);
        uint32_t t = (S1_VBlank_Index + sext_w(off)) & 0xFFFFFF;
        if (t == S1_VBlank_Levels) music = !vblank_levels();
        else if (t == S1_VBlank_Paused) {               /* falls into VBlank_Levels */
            ccr_cmp(m68k_rd8(S1_v_gamemode), 0x10, 8);  /* cmpi.b #id_Special,(v_gamemode).w */
            if (M68K.sr & M68K_SR_Z) special_transfers(true);
            else music = !vblank_levels();
        }
        else if (t == S1_VBlank_Lag) nmd_fatal("VBlank: routine %02X selects VBlank_Lag (never in the game)", r);
        else if (t == S1_VBlank_Sega) vblank_sega();
        else if (t == S1_VBlank_SegaPCM) vblank_sega_pcm();
        else if (t == S1_VBlank_Title) vblank_title();
        else if (t == S1_VBlank_PaletteFade) vblank_palette_fade();
        else if (t == S1_VBlank_TitleCards) vblank_title_cards();
        else if (t == S1_VBlank_SpecialStage) special_transfers(true);
        else if (t == S1_VBlank_Continue) special_transfers(false);
        else call_routine(t);                           /* jsr VBlank_Index(pc,d0.w) */
        if (s1_wide_side) s1_wide_ends();               /* MOD(widescreen) */
        s1_transparency_sync();                         /* MOD(transparency): nothing while off */
        s1_mods_vblank();                               /* mods changed in the menu */
    }
    if (music) abi_UpdateMusic();                      /* VBlank_Music */
    uint32_t n = m68k_rd32(S1_v_vblank_count);          /* VBlank_Exit: addq.l #1 */
    ccr_add(n, 1, 32);
    m68k_wr32(S1_v_vblank_count, n + 1);
    for (int i = 0; i < 8; i++) M68K.d[i] = saved[i];   /* movem.l (sp)+,d0-a6 */
    for (int i = 0; i < 7; i++) M68K.a[i] = saved[8 + i];
}
