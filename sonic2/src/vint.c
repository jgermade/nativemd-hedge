/*
 * vint.c - the interrupt handlers (s2disasm: s2.asm V_Int, its Vint_* routines, Do_Updates,
 * Do_ControllerPal, SSSet_VScroll, SSRun_Animation_Timers, H_Int, PalToCRAM, sndDriverInput;
 * REV01, fixBugs = 0).
 *
 * Bus accesses as the original, one for one and in order (the hybrid runs compare traces):
 * every DMA's register writes and the DMA_data_thunk round trip, the VDP status reads whose
 * value is discarded, CLR's read before its write. The subroutines still in 68000 code
 * (ReadJoypads, ProcessDMAQueue, ProcessDPLC / 2, LoadTilesAsYouMove, HudUpdate,
 * DrawLevelTitleCard, SegaScr_VInt, PlaneMapToVRAM_H40) are called with the registers the
 * original passes them (ReadJoypads through mods.c: MOD(input-early)). movem's saves to the stack are C locals; the engine saves and
 * restores M68K around a handler (and SR, as RTE does), so the flags inside need not be
 * kept. The PAL delay loops (dbf over $700) are time only: d0 is left as they leave it.
 * All addresses and immediates checked against the ROM (the listing shows two bytes of
 * sndDriverInput's _move lines wrong: Music0 is at offset 0).
 */
#include "sonic2.h"
#include "ccr.h"

#define VDP_DATA   0xC00000u
#define VDP_CTRL   0xC00004u
#define Z80_BUSREQ 0xA11100u
#define Z80_VARS   0xA01B80u                            /* Z80_RAM + zAbsVar */

#define D(n) M68K.d[n]

static void stop_z80(void)
{
    m68k_wr16(Z80_BUSREQ, 0x100);                       /* stopZ80 */
    while (m68k_rd8(Z80_BUSREQ) & 1) {}                 /* btst #0 / bne: the engine grants at once */
}
static void start_z80(void) { m68k_wr16(Z80_BUSREQ, 0); }

static void pal_wait(void)                              /* btst #6,(Graphics_Flags).w; PAL: dbf over $700 */
{
    if (m68k_rd8(S2_Graphics_Flags) & 0x40) D(0) = (D(0) & 0xFFFF0000u) | 0xFFFF;
}

/* dma68kToVDP: a5 = the control port, the length, source and destination registers, the
 * command's second word through DMA_data_thunk. */
typedef struct { uint32_t len, src; uint16_t hi, cmd, cmd2; } dma_t;
static const dma_t DMA_PAL      = { 0x94009340u, 0x96FD9580u, 0x977F, 0xC000, 0x0080 };   /* Normal_palette -> CRAM */
static const dma_t DMA_PAL_WATER= { 0x94009340u, 0x96F89540u, 0x977F, 0xC000, 0x0080 };   /* Underwater_palette */
static const dma_t DMA_SPRITES  = { 0x94019340u, 0x96FC9500u, 0x977F, 0x7800, 0x0083 };   /* Sprite_Table -> $F800 */
static const dma_t DMA_SPRITES2 = { 0x94019340u, 0x96EE9580u, 0x977F, 0x7800, 0x0083 };   /* Sprite_Table_P2 */
static const dma_t DMA_HSCROLL  = { 0x940193C0u, 0x96F09500u, 0x977F, 0x7C00, 0x0083 };   /* Horiz_Scroll_Buf -> $FC00 */
static const dma_t DMA_SS_HS1   = { 0x940193C0u, 0x96F09500u, 0x977F, 0x7C00, 0x0083 };   /* SS_Horiz_Scroll_Buf_1 */
static const dma_t DMA_SS_HS2   = { 0x940193C0u, 0x96EB9580u, 0x977F, 0x7C00, 0x0083 };   /* SS_Horiz_Scroll_Buf_2 */

static void dma(const dma_t *t)
{
    M68K.a[5] = VDP_CTRL;                               /* lea (VDP_control_port).l,a5 */
    m68k_wr32(VDP_CTRL, t->len);
    m68k_wr32(VDP_CTRL, t->src);
    m68k_wr16(VDP_CTRL, t->hi);
    m68k_wr16(VDP_CTRL, t->cmd);
    m68k_wr16(S2_DMA_data_thunk, t->cmd2);
    m68k_wr16(VDP_CTRL, m68k_rd16(S2_DMA_data_thunk));
}
/* PNT_Buffer ($700 bytes) to a quarter of the special stage's plane A (SS_PNTA_Transfer_Table:
 * 0-3 into the name table at $8000, 4-7 into the one at $C000). */
static void dma_pnt(unsigned i)
{
    dma_t t = { 0x94039380u, 0x96E89500u, 0x977F, (uint16_t)(0x4000 + 0x700 * (i & 3)), i < 4 ? 0x0082 : 0x0083 };
    dma(&t);
}

static void palette_dma(void)                           /* the underwater palette if the screen is all water */
{
    dma(m68k_rd8(S2_Water_fullscreen_flag) ? &DMA_PAL_WATER : &DMA_PAL);
}

static void demo_time(void)                             /* tst.w (Demo_Time_left).w / subq.w #1 */
{
    if (m68k_rd16(S2_Demo_Time_left)) M68K_RMW16(S2_Demo_Time_left, v - 1);
}

static void hint_counter_to_a5(void)                    /* move.w (Hint_counter_reserve).w,(a5) */
{
    m68k_wr16(M68K.a[5], m68k_rd16(S2_Hint_counter_reserve));
}

static void vscroll_to_vsram(uint32_t factor)           /* VSRAM write: both planes' y */
{
    m68k_wr32(VDP_CTRL, 0x40000010u);
    m68k_wr32(VDP_DATA, m68k_rd32(factor));
}

static void movem_copy(uint32_t src, uint32_t dst, int n)   /* movem.l (src).w,d0-dN / d0-dN,(dst).w */
{
    for (int i = 0; i < n; i++) D(i) = m68k_rd32(src + 4u * (unsigned)i);
    for (int i = 0; i < n; i++) m68k_wr32(dst + 4u * (unsigned)i, D(i));
}

static void vscroll_p2_copy(void)                       /* move.l (Vscroll_Factor_P2).w,(Vscroll_Factor_P2_HInt).w */
{
    m68k_wr32(S2_Vscroll_Factor_P2_HInt, m68k_rd32(S2_Vscroll_Factor_P2));
}

/* ---- sndDriverInput: the music and sound queues to the Z80 driver ----------------------- */
static void snd_driver_input(void)
{
    M68K.a[0] = S2_Sound_Queue;
    M68K.a[1] = Z80_VARS;
    if (m68k_rd8(Z80_VARS + 8) == 0x80) {               /* zVar.QueueToPlay: the driver is ready */
        uint8_t m = m68k_rd8(S2_Sound_Queue + 0);       /* SoundQueue.Music0 */
        D(0) = (D(0) & ~0xFFu) | m;
        if (m) m68k_clr8(S2_Sound_Queue + 0);
        else {
            m = m68k_rd8(S2_Sound_Queue + 4);           /* SoundQueue.Music1 */
            D(0) = (D(0) & ~0xFFu) | m;
            if (m) m68k_clr8(S2_Sound_Queue + 4);
        }
        if (m) {
            uint8_t d1 = (uint8_t)(m - 0xFE);           /* subi.b #MusID_Pause,d1 */
            if (m < 0xFE) {
                D(1) = (D(1) & ~0xFFu) | d1;
                m68k_wr8(Z80_VARS + 8, m);              /* the music's ID to the driver */
            } else {                                    /* pause / unpause: the driver's flag */
                d1 = (uint8_t)(d1 + 0x7F);
                D(1) = (D(1) & ~0xFFu) | d1;
                m68k_wr8(Z80_VARS + 3, d1);             /* zVar.StopMusic */
            }
        }
    }
    for (int i = 3; i >= 0; i--) {                      /* moveq #4-1,d1 (FixBugs = 0: one too many) */
        D(1) = (D(1) & ~0xFFFFu) | (uint16_t)i;
        uint8_t s = m68k_rd8(S2_Sound_Queue + 1u + (unsigned)i);   /* SoundQueue.SFX0(a0,d1.w) */
        D(0) = (D(0) & ~0xFFu) | s;
        if (!s) continue;
        if (m68k_rd8(Z80_VARS + 9u + (unsigned)i)) continue;      /* zVar.Queue0(a1,d1.w): taken */
        m68k_clr8(S2_Sound_Queue + 1u + (unsigned)i);
        m68k_wr8(Z80_VARS + 9u + (unsigned)i, s);
    }
    D(1) = (D(1) & ~0xFFFFu) | 0xFFFF;                  /* dbf leaves -1 */
}

/* ---- Do_ControllerPal, Do_Updates ------------------------------------------------------- */
static void do_controller_pal(void)
{
    stop_z80();
    s2_read_joypads();
    palette_dma();
    dma(&DMA_SPRITES);
    dma(&DMA_HSCROLL);
    snd_driver_input();
    start_z80();
}

static void do_updates(void)
{
    call_routine(S2_JmpTo_LoadTilesAsYouMove);
    call_routine(S2_HudUpdate);
    call_routine(S2_ProcessDPLC2);
    demo_time();
}

/* ---- The lag frame (Vint_routine 0) ------------------------------------------------------- */
static void vint_lag(void)
{
    uint8_t mode = 0;
    bool level = false;
    static const uint8_t modes[4] = { 0x88, 0x8C, 0x08, 0x0C };   /* pre-level demo / zone, demo, zone */
    for (int i = 0; i < 4 && !level; i++) { mode = m68k_rd8(S2_Game_Mode); level = mode == modes[i]; }
    if (!level) {
        stop_z80();
        snd_driver_input();
        start_z80();
        return;
    }
    if (m68k_rd8(S2_Water_flag)) {
        D(0) = (D(0) & ~0xFFFFu) | m68k_rd16(VDP_CTRL);
        pal_wait();
        m68k_wr16(S2_Hint_flag, 1);
        stop_z80();
        palette_dma();
        hint_counter_to_a5();
        m68k_wr16(VDP_CTRL, 0x8230);                    /* plane A at $C000 */
        snd_driver_input();
        start_z80();
        return;
    }
    D(0) = (D(0) & ~0xFFFFu) | m68k_rd16(VDP_CTRL);     /* Vint0_noWater */
    vscroll_to_vsram(S2_Vscroll_Factor);                /* FixBugs = 0: on every lag frame */
    pal_wait();
    m68k_wr16(S2_Hint_flag, 1);
    m68k_wr16(VDP_CTRL, m68k_rd16(S2_Hint_counter_reserve));
    m68k_wr16(VDP_CTRL, 0x8230);
    vscroll_p2_copy();
    stop_z80();
    dma(&DMA_SPRITES);                                  /* FixBugs = 0: the sprites on lag frames too */
    snd_driver_input();
    start_z80();
}

/* ---- Vint_Level (also Vint_Pause outside the special stage) ------------------------------- */
static void vint_level(void)
{
    stop_z80();
    s2_read_joypads();
    bool flash = false, normal = true;
    if (m68k_rd8(S2_Teleport_timer)) {                  /* two-player teleport: the white flash */
        M68K.a[5] = VDP_CTRL;
        normal = false;
        if (!m68k_rd16(S2_Game_paused)) {
            uint8_t t = 0;
            M68K_RMW8(S2_Teleport_timer, (t = (uint8_t)(v - 1)));
            if (!t) m68k_wr8(S2_Teleport_flag, 0);
            if (m68k_rd8(S2_Teleport_timer) < 16) normal = true;
            else flash = true;
        }
    }
    if (flash) {
        M68K.a[6] = VDP_DATA;
        m68k_wr32(VDP_CTRL, 0xC0000000u);               /* CRAM 0 */
        D(0) = (D(0) & ~0xFFFFu) | 0x0EEE;
        for (int i = 0; i < 32; i++) m68k_wr16(VDP_DATA, 0x0EEE);   /* two lines white */
        m68k_wr32(VDP_CTRL, 0xC0420000u);               /* CRAM $42: a colour skipped */
        for (int i = 0; i < 32; i++) m68k_wr16(VDP_DATA, 0x0EEE);   /* FixBugs = 0: one colour too many */
        D(1) = (D(1) & ~0xFFFFu) | 0xFFFF;
    } else if (normal) {
        palette_dma();
    }
    hint_counter_to_a5();                               /* .afterPaletteSetup */
    m68k_wr16(VDP_CTRL, 0x8230);
    dma(&DMA_HSCROLL);
    dma(&DMA_SPRITES);
    call_routine(S2_ProcessDMAQueue);
    snd_driver_input();
    start_z80();
    movem_copy(S2_Camera_RAM, S2_Camera_RAM_copy, 8);
    movem_copy(S2_Camera_X_pos_P2, S2_Camera_P2_copy, 8);
    movem_copy(S2_Scroll_flags, S2_Scroll_flags_copy, 4);
    vscroll_p2_copy();
    if (m68k_rd8(S2_Hint_counter_reserve + 1) >= 0x5C) do_updates();   /* the HINT low enough: now */
    else m68k_wr8(S2_Do_Updates_in_H_int, 1);           /* else after the HINT (PalToCRAM) */
}

/* ---- The special stage ------------------------------------------------------------------- */
static void vint_pause_special_stage(void)
{
    stop_z80();
    s2_read_joypads();
    snd_driver_input();
    dma(m68k_rd8(S2_SS_Last_Alternate_HorizScroll_Buf) ? &DMA_SS_HS2 : &DMA_SS_HS1);
    start_z80();
}

/* SSRun_Animation_Timers: returns d1 (the player's animation length, compared by the caller). */
static uint8_t ss_run_animation_timers(void)
{
    uint16_t cur = m68k_rd16(S2_SS_Cur_Speed_Factor);
    D(0) = (D(0) & ~0xFFFFu) | cur;
    if (cur != m68k_rd16(S2_SS_New_Speed_Factor)) {
        m68k_wr32(S2_SS_Cur_Speed_Factor, m68k_rd32(S2_SS_New_Speed_Factor));
        m68k_wr8(S2_SSTrack_duration_timer, 0);
    }
    bool gt = false;                                    /* subi.b #1 / bgt: v - 1 > 0, signed, as the CCR says */
    M68K_RMW8(S2_SSTrack_duration_timer, (gt = (int8_t)v > 1, v - 1));
    uint8_t d1;
    if (gt) {
        d1 = (uint8_t)(m68k_rd8(S2_SS_player_anim_frame_timer) + 1);
    } else {
        M68K.a[0] = S2_SSAnim_Base_Duration;
        uint16_t f = m68k_rd16(S2_SS_Cur_Speed_Factor);
        D(0) = (D(0) & ~0xFFFFu) | (uint16_t)(f >> 1);
        d1 = m68k_rd8(S2_SSAnim_Base_Duration + (int16_t)(f >> 1));
        m68k_wr8(S2_SS_player_anim_frame_timer, d1);
        m68k_wr8(S2_SSTrack_duration_timer, d1);
        M68K_RMW8(S2_SS_player_anim_frame_timer, v - 1);
    }
    D(1) = (D(1) & ~0xFFu) | d1;
    return d1;
}

static void vint_s2ss(void)
{
    stop_z80();
    s2_read_joypads();
    D(0) = (D(0) & ~0xFFFFu) | m68k_rd16(VDP_CTRL);     /* SSSet_VScroll */
    vscroll_to_vsram(S2_Vscroll_Factor);
    dma(&DMA_PAL);
    dma(&DMA_SPRITES);
    dma(m68k_rd8(S2_SS_Alternate_HorizScroll_Buf) ? &DMA_SS_HS2 : &DMA_SS_HS1);
    if (m68k_rd8(S2_SSTrack_Orientation)) {             /* a flipped track frame: a quarter of plane A */
        uint8_t i = m68k_rd8(S2_SSTrack_drawing_index);
        D(0) = i;
        if ((int8_t)i < 4) {
            unsigned k = (unsigned)(uint8_t)(i + i);
            if (m68k_rd8(S2_SS_Alternate_PNT)) k += 8;
            uint16_t off = m68k_rd16(S2_SS_PNTA_Transfer_Table + k);
            D(0) = off;
            dma_pnt(k / 2);
        }
    }
    uint8_t d1 = ss_run_animation_timers();
    uint8_t idx = 0;
    M68K_RMW8(S2_SSTrack_drawing_index, (idx = (uint8_t)(v + 1)));
    idx = m68k_rd8(S2_SSTrack_drawing_index);
    D(0) = (D(0) & ~0xFFu) | idx;
    if (!((int8_t)idx < (int8_t)d1)) {                  /* cmp.b d1,d0 / blt */
        m68k_wr8(S2_SSTrack_drawing_index, 0);          /* a new frame */
        M68K.a[6] = VDP_CTRL;
        m68k_wr16(VDP_CTRL, m68k_rd8(S2_SS_Alternate_PNT) ? 0x8230 : 0x8220);
        M68K_RMW8(S2_SS_Alternate_PNT, v ^ 1);
    }
    call_routine(S2_ProcessDMAQueue);
    snd_driver_input();
    start_z80();
    call_routine(S2_ProcessDPLC2);
    demo_time();
}

/* ---- The other screens -------------------------------------------------------------------- */
static void vint_title_card(void)
{
    stop_z80();
    s2_read_joypads();
    palette_dma();
    hint_counter_to_a5();
    dma(&DMA_HSCROLL);
    dma(&DMA_SPRITES);
    call_routine(S2_ProcessDMAQueue);
    call_routine(S2_DrawLevelTitleCard);
    snd_driver_input();
    start_z80();
    movem_copy(S2_Camera_RAM, S2_Camera_RAM_copy, 8);
    movem_copy(S2_Scroll_flags, S2_Scroll_flags_copy, 2);
    vscroll_p2_copy();
    call_routine(S2_ProcessDPLC);
}

static void dma_fill_vram(uint32_t cmd)                 /* dmaFillVRAM 0,addr,$2000 */
{
    M68K.a[5] = VDP_CTRL;
    m68k_wr16(VDP_CTRL, 0x8F01);
    m68k_wr32(VDP_CTRL, 0x941F93FFu);
    m68k_wr16(VDP_CTRL, 0x9780);
    m68k_wr32(VDP_CTRL, cmd);
    m68k_wr16(VDP_DATA, 0);
    do D(1) = (D(1) & ~0xFFFFu) | m68k_rd16(VDP_CTRL);  /* the DMA's busy bit */
    while (D(1) & 2);
    m68k_wr16(VDP_CTRL, 0x8F02);
}

static void vint_ending(void)
{
    stop_z80();
    s2_read_joypads();
    dma(&DMA_PAL);
    dma(&DMA_SPRITES);
    dma(&DMA_HSCROLL);
    call_routine(S2_ProcessDMAQueue);
    snd_driver_input();
    movem_copy(S2_Camera_RAM, S2_Camera_RAM_copy, 8);
    movem_copy(S2_Scroll_flags, S2_Scroll_flags_copy, 4);
    call_routine(S2_JmpTo_LoadTilesAsYouMove);
    start_z80();
    uint16_t sub = m68k_rd16(S2_Ending_VInt_Subrout);
    D(0) = (D(0) & ~0xFFFFu) | sub;
    if (!sub) return;
    m68k_clr16(S2_Ending_VInt_Subrout);
    uint16_t off = m68k_rd16(S2_Vint_Ending_Table - 2 + sub);   /* move.w off_D3C-2(pc,d0.w),d0 */
    D(0) = (D(0) & ~0xFFFFu) | off;
    uint32_t t = (S2_Vint_Ending_Table + (uint32_t)(int16_t)off) & 0xFFFFFFu;
    if (t == S2_Vint_Ending_Fill2) {                    /* both planes cleared, the end's layout */
        dma_fill_vram(0x40000081u);                     /* plane B at $4000 */
        dma_fill_vram(0x40000083u);                     /* plane A at $C000 */
        M68K.a[6] = VDP_CTRL;
        m68k_wr16(VDP_CTRL, 0x8B00);
        m68k_wr16(VDP_CTRL, 0x8402);
        m68k_wr16(VDP_CTRL, 0x9011);
        M68K.a[1] = 0xFFFF0000u;                        /* lea (Chunk_Table).l,a1 */
        D(0) = 0x50AC0003u;
        D(1) = 22;
        D(2) = 14;
        call_routine(S2_PlaneMapToVRAM_H40);
    } else if (t == S2_Vint_Ending_Fill1) dma_fill_vram(0x40000083u);   /* plane A at $C000 */
    else call_routine(t);                               /* jsr off_D3C(pc,d0.w): never in the game */
}

static void vint_menu(void)
{
    stop_z80();
    s2_read_joypads();
    dma(&DMA_PAL);
    dma(&DMA_SPRITES);
    dma(&DMA_HSCROLL);
    call_routine(S2_ProcessDMAQueue);
    snd_driver_input();
    start_z80();
    call_routine(S2_ProcessDPLC);
    demo_time();
}

/* ---- V_Int ------------------------------------------------------------------------------- */
void abi_V_Int(void)
{
    uint32_t saved[15];                                 /* movem.l d0-a6,-(sp) */
    for (int i = 0; i < 8; i++) saved[i] = M68K.d[i];
    for (int i = 0; i < 7; i++) saved[8 + i] = M68K.a[i];
    if (!m68k_rd8(S2_Vint_routine)) vint_lag();
    else {
        do D(0) = (D(0) & ~0xFFFFu) | m68k_rd16(VDP_CTRL);   /* until the VBlank bit is set */
        while (!(D(0) & 8));
        vscroll_to_vsram(S2_Vscroll_Factor);
        pal_wait();
        uint8_t r = m68k_rd8(S2_Vint_routine);
        m68k_wr8(S2_Vint_routine, 0);                   /* VintID_Lag until set again */
        m68k_wr16(S2_Hint_flag, 1);                     /* the HINT may run */
        uint16_t i = r & 0x3E;
        uint16_t off = m68k_rd16(S2_Vint_SwitchTbl + i);
        D(0) = (D(0) & ~0xFFFFu) | off;
        uint32_t t = (S2_Vint_SwitchTbl + (uint32_t)(int16_t)off) & 0xFFFFFFu;
        switch (t) {
        case S2_Vint_Lag:     vint_lag(); break;
        case S2_Vint_SEGA:
            do_controller_pal();
            dma(&DMA_HSCROLL);
            call_routine(S2_JmpTo_SegaScr_VInt);
            demo_time();
            break;
        case S2_Vint_PCM:                               /* the pads once in 16 frames */
            D(0) = (D(0) & ~0xFFFFu) | (m68k_rd8(S2_Vint_runcount + 3) & 0xF);
            if (!(D(0) & 0xF)) { stop_z80(); s2_read_joypads(); start_z80(); }
            demo_time();
            break;
        case S2_Vint_Title:   do_controller_pal(); call_routine(S2_ProcessDPLC); demo_time(); break;
        case S2_Vint_Unused6: do_controller_pal(); break;
        case S2_Vint_Pause:
            if (m68k_rd8(S2_Game_Mode) == 0x10) vint_pause_special_stage();
            else vint_level();
            break;
        case S2_Vint_Level:   vint_level(); break;
        case S2_Vint_S2SS:    vint_s2ss(); break;
        case S2_Vint_TitleCard: vint_title_card(); break;
        case S2_Vint_UnusedE:
            do_controller_pal();
            M68K_RMW8(S2_VIntSubE_RunCount, v + 1);
            m68k_wr8(S2_Vint_routine, 0x0E);
            break;
        case S2_Vint_Fade:
            do_controller_pal();
            hint_counter_to_a5();
            call_routine(S2_ProcessDPLC);
            break;
        case S2_Vint_Ending:  vint_ending(); break;
        case S2_Vint_Menu:    vint_menu(); break;
        case S2_Vint_CtrlDMA:
            stop_z80();
            call_routine(S2_ProcessDMAQueue);
            start_z80();
            break;
        default: call_routine(t); break;                /* jsr Vint_SwitchTbl(pc,d0.w) */
        }
    }
    s2_mods_vblank();                                   /* the mods' changes from the menu */
    s2_see_through_vblank();                            /* MOD(shield, waterfalls, bushes) */
    M68K_RMW32(S2_Vint_runcount, v + 1);                /* VintRet: addq.l #1 */
    for (int i = 0; i < 8; i++) M68K.d[i] = saved[i];   /* movem.l (sp)+,d0-a6 */
    for (int i = 0; i < 7; i++) M68K.a[i] = saved[8 + i];
}

/* ---- H_Int: two players' lower half, or the water's palette (PalToCRAM) ------------------ */
void abi_H_Int(void)
{
    if (!m68k_rd16(S2_Hint_flag)) return;               /* H_Int_Done */
    if (m68k_rd16(S2_Two_player_mode)) {
        m68k_wr16(S2_Hint_flag, 0);
        uint32_t a5 = M68K.a[5], d0 = M68K.d[0];        /* move.l a5 / d0,-(sp) */
        do D(0) = (D(0) & ~0xFFFFu) | m68k_rd16(VDP_CTRL);   /* until H-blank */
        while (!(D(0) & 4));
        uint16_t r1 = m68k_rd16(S2_VDP_Reg1_val);
        m68k_wr16(VDP_CTRL, r1 & 0xFFBF);               /* display off */
        m68k_wr16(VDP_CTRL, 0x8228);                    /* plane A at $A000 */
        vscroll_to_vsram(S2_Vscroll_Factor_P2_HInt);
        stop_z80();
        dma(&DMA_SPRITES2);
        start_z80();
        do D(0) = (D(0) & ~0xFFFFu) | m68k_rd16(VDP_CTRL);
        while (!(D(0) & 4));
        r1 = m68k_rd16(S2_VDP_Reg1_val);
        m68k_wr16(VDP_CTRL, r1 | 0x40);                 /* display on */
        M68K.d[0] = d0;
        M68K.a[5] = a5;
        return;
    }
    M68K.sr = 0x2700;                                   /* PalToCRAM: move #$2700,sr */
    m68k_wr16(S2_Hint_flag, 0);
    uint32_t a0 = M68K.a[0], a1 = M68K.a[1];            /* movem.l a0-a1,-(sp) */
    m68k_wr32(VDP_CTRL, 0xC0000000u);
    for (int i = 0; i < 32; i++) m68k_wr32(VDP_DATA, m68k_rd32(S2_Underwater_palette + 4u * (unsigned)i));
    m68k_wr16(VDP_CTRL, 0x8ADF);                        /* the next HINT at line 224 */
    M68K.a[0] = a0;
    M68K.a[1] = a1;
    if (!m68k_rd8(S2_Do_Updates_in_H_int)) return;
    m68k_clr8(S2_Do_Updates_in_H_int);
    uint32_t saved[15];                                 /* movem.l d0-a6,-(sp) */
    for (int i = 0; i < 8; i++) saved[i] = M68K.d[i];
    for (int i = 0; i < 7; i++) saved[8 + i] = M68K.a[i];
    do_updates();
    for (int i = 0; i < 8; i++) M68K.d[i] = saved[i];
    for (int i = 0; i < 7; i++) M68K.a[i] = saved[8 + i];
}
