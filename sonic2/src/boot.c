/*
 * boot.c - from the reset vector to the game modes (s2disasm: s2.asm EntryPoint,
 * GameProgram, CheckSumCheck, GameInit, MainGameLoop; JoypadInit, ReadJoypads, VDPSetupGame,
 * ClearScreen; REV01, fixBugs = 0).
 *
 * EntryPoint is Sega's standard hardware set-up ("ICD_BLK4", the same bytes as Sonic 1's:
 * TMSS, VDP registers, the Z80's idle program, RAM / CRAM / VSRAM clears, PSG silence).
 * Then the checksum (REV01 first waits for a DMA to end), the game's RAM and VDP set-up, the
 * sound driver (still 68000 code), the pads, and the game mode loop for ever.
 * ChecksumError is the red screen.
 * Registers, bus accesses and flags as the original. USP is not modelled (`move.l a6,usp`
 * has no bus access and nothing reads it back: the game never leaves supervisor mode);
 * `move.l d1,-(sp)` / `(sp)+` around a DMA fill are a C local (stack accesses are not traced).
 * Every address and immediate checked against the ROM's bytes.
 */
#include "sonic2.h"

#include "ops.h"

#define D(n) (&M68K.d[n])

#define VDP_DATA     0xC00000u
#define VDP_CTRL     0xC00004u
#define Z80_BUSREQ   0xA11100u
#define IO_VERSION   0xA10001u
#define IO_DATA1     0xA10003u
#define IO_CTRL1     0xA10009u
#define IO_CTRL2     0xA1000Bu
#define IO_CTRL3     0xA1000Du
#define INIT_FOURCC  0x696E6974u                        /* 'init' */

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
static uint8_t rd8_a5(void)  { uint8_t v = m68k_rd8(M68K.a[5]); M68K.a[5] += 1; return v; }
static uint32_t rd32_a5(void) { uint32_t v = m68k_rd32(M68K.a[5]); M68K.a[5] += 4; return v; }

static void stop_z80(void)                              /* stopZ80 */
{
    wr16_flags(Z80_BUSREQ, 0x100);
    while (btst(m68k_rd8(Z80_BUSREQ), 0)) {}
}
static void start_z80(void) { wr16_flags(Z80_BUSREQ, 0); }   /* startZ80 */

/* dmaFillVRAM 0,addr,length: a5 = the control port, d1 = the last status read. */
static void dma_fill_vram(uint32_t length_regs, uint32_t cmd)
{
    M68K.a[5] = VDP_CTRL;
    wr16_flags(M68K.a[5], 0x8F01);
    wr32_flags(M68K.a[5], length_regs);
    wr16_flags(M68K.a[5], 0x9780);
    wr32_flags(M68K.a[5], cmd);
    wr16_flags(VDP_DATA, 0);
    do move_w(D(1), m68k_rd16(M68K.a[5]));             /* .loop: the DMA's busy bit */
    while (btst(M68K.d[1], 1));
    wr16_flags(M68K.a[5], 0x8F02);
}

/* moveq #0,d0 / move.w #n-1,d1 / move.l d0,(a1)+ / dbf d1 (clearRAM; a1 set by the caller) */
static void clear_longs_a1(uint16_t count)
{
    moveq(D(0), 0);
    move_w(D(1), count - 1);
    do {
        wr32_flags(M68K.a[1], M68K.d[0]);
        M68K.a[1] += 4;
    } while (dbf(1));
}

/* ---- JoypadInit / ReadJoypads -------------------------------------------------------- */
void abi_JoypadInit(void)
{
    stop_z80();
    moveq(D(0), 0x40);
    wr8_flags(IO_CTRL1, M68K.d[0]);
    wr8_flags(IO_CTRL2, M68K.d[0]);
    wr8_flags(IO_CTRL3, M68K.d[0]);
    start_z80();
}

static void joypad_read(void)                           /* Joypad_Read: a0 = Ctrl_n, a1 = the port */
{
    wr8_flags(M68K.a[1], 0x00);                         /* TH low: Start, A */
    move_b(D(0), m68k_rd8(M68K.a[1]));
    lsl_b(D(0), 2);
    and_b(D(0), 0xC0);
    wr8_flags(M68K.a[1], 0x40);                         /* TH high: B, C, the D-pad */
    move_b(D(1), m68k_rd8(M68K.a[1]));
    and_b(D(1), 0x3F);
    move_b(D(0), lo_b(M68K.d[0]) | lo_b(M68K.d[1]));   /* or.b d1,d0 */
    move_b(D(0), (uint8_t)~lo_b(M68K.d[0]));           /* not.b d0 */
    move_b(D(1), m68k_rd8(M68K.a[0]));                  /* the last frame's held buttons */
    move_b(D(1), lo_b(M68K.d[1]) ^ lo_b(M68K.d[0]));   /* eor.b d0,d1 */
    wr8_flags(M68K.a[0], M68K.d[0]);                    /* held */
    M68K.a[0] += 1;
    move_b(D(1), lo_b(M68K.d[1]) & lo_b(M68K.d[0]));   /* and.b d0,d1 */
    wr8_flags(M68K.a[0], M68K.d[1]);                    /* pressed */
    M68K.a[0] += 1;
}

void abi_ReadJoypads(void)
{
    M68K.a[0] = sext_w(S2_Ctrl_1 & 0xFFFF);             /* lea (Ctrl_1).w,a0 */
    M68K.a[1] = IO_DATA1;
    joypad_read();
    M68K.a[1] += 2;                                     /* addq.w #2,a1: the whole register, no flags */
    joypad_read();
}

/* ---- VDPSetupGame / ClearScreen ------------------------------------------------------ */
void abi_VDPSetupGame(void)
{
    M68K.a[0] = VDP_CTRL;
    M68K.a[1] = VDP_DATA;
    M68K.a[2] = S2_VDPSetupArray;
    moveq(D(7), 19 - 1);
    do {                                                /* VDP_Loop */
        wr16_flags(M68K.a[0], m68k_rd16(M68K.a[2]));    /* move.w (a2)+,(a0) */
        M68K.a[2] += 2;
    } while (dbf(7));
    move_w(D(0), m68k_rd16(S2_VDPSetupArray + 2));
    wr16_flags(S2_VDP_Reg1_val, M68K.d[0]);
    wr16_flags(S2_Hint_counter_reserve, 0x8ADF);        /* $8A00+223: H-INT every 224th line */
    moveq(D(0), 0);
    wr32_flags(VDP_CTRL, 0x40000010u);                  /* VSRAM write */
    wr16_flags(M68K.a[1], M68K.d[0]);
    wr16_flags(M68K.a[1], M68K.d[0]);
    wr32_flags(VDP_CTRL, 0xC0000000u);                  /* CRAM write */
    move_w(D(7), 0x40 - 1);
    do wr16_flags(M68K.a[1], M68K.d[0]); while (dbf(7));   /* VDP_ClrCRAM */
    m68k_clr32(S2_Vscroll_Factor);
    ccr_logic(0, 32);
    m68k_clr32(S2_unk_F61A);
    ccr_logic(0, 32);
    uint32_t d1 = M68K.d[1];                            /* move.l d1,-(sp) */
    dma_fill_vram(0x94FF93FFu, 0x40000080u);            /* the whole VRAM */
    move_l(D(1), d1);                                   /* move.l (sp)+,d1 */
}

void abi_ClearScreen(void)
{
    stop_z80();
    dma_fill_vram(0x9400933Fu, 0x40000080u);            /* the first two tiles */
    dma_fill_vram(0x940F93FFu, 0x40000083u);            /* plane A's name table, $C000 */
    dma_fill_vram(0x940F93FFu, 0x60000083u);            /* plane B's, $E000 */
    uint16_t two = m68k_rd16(S2_Two_player_mode);
    tst_w(two);
    if (two) dma_fill_vram(0x940F93FFu, 0x60000082u);   /* two players' plane A, $A000 */
    m68k_clr32(S2_Vscroll_Factor);
    ccr_logic(0, 32);
    m68k_clr32(S2_unk_F61A);
    ccr_logic(0, 32);
    M68K.a[1] = sext_w(S2_Sprite_Table & 0xFFFF);       /* clearRAM Sprite_Table, +4 (fixBugs = 0) */
    clear_longs_a1(0xA1);
    M68K.a[1] = sext_w(S2_Horiz_Scroll_Buf & 0xFFFF);   /* clearRAM Horiz_Scroll_Buf, +4 */
    clear_longs_a1(0x101);
    start_z80();
}

/* ---- The game ------------------------------------------------------------------------ */
static const uint32_t game_modes[11] = {                /* GameModesArray (bra.w targets) */
    S2_SegaScreen, S2_TitleScreen, S2_Level, S2_Level, S2_SpecialStage, S2_ContinueScreen,
    S2_TwoPlayerResults, S2_LevelSelectMenu2P, S2_JmpTo_EndingSequence, S2_OptionsMenu,
    S2_LevelSelectMenu,
};

static void __attribute__((noreturn)) main_game_loop(void)
{
    for (;;) {
        move_b(D(0), m68k_rd8(S2_Game_Mode));
        and_w(D(0), 0x3C);
        unsigned i = (M68K.d[0] & 0x3C) >> 2;           /* jsr GameModesArray(pc,d0.w) */
        call_routine(i < 11 ? game_modes[i] : S2_GameModesArray + 4 * i);
    }
}

/* MainGameLoop as an entry of its own: where a run resumed from a saved state starts
 * (nmd-hybrid --state S --pc MainGameLoop, A7 at the initial SSP). Never returns. */
void abi_MainGameLoop(void) { main_game_loop(); }

static void clear_longs_a6(uint32_t start, uint16_t count)  /* moveq #0,d7; move.l d7,(a6)+; dbf d6 */
{
    M68K.a[6] = start;
    moveq(D(7), 0);
    move_w(D(6), count - 1);
    do {
        wr32_flags(M68K.a[6], M68K.d[7]);
        M68K.a[6] += 4;
    } while (dbf(6));
}

static void __attribute__((noreturn)) game_init(void)
{
    clear_longs_a6(0x00FF0000u, 0xFE00 / 4);           /* RAM_Start to CrossResetRAM */
    abi_VDPSetupGame();
    call_routine(S2_SoundDriverLoad);
    abi_JoypadInit();
    wr8_flags(S2_Game_Mode, 0x00);                      /* GameModeID_SegaScreen */
    main_game_loop();
}

/* The red screen, for ever: the header's checksum is wrong. */
void abi_ChecksumError(void)
{
    uint32_t d1 = M68K.d[1];                            /* move.l d1,-(sp) */
    abi_VDPSetupGame();
    M68K.d[1] = d1;
    wr32_flags(VDP_CTRL, 0xC0000000u);                  /* CRAM */
    moveq(D(7), 0x40 - 1);
    do wr16_flags(VDP_DATA, 0x000E); while (dbf(7));
    for (;;) wait_vblank();                             /* bra.s * (interrupts masked) */
}

static void __attribute__((noreturn)) game_program(void)
{
    tst_w(m68k_rd16(VDP_CTRL));
    do move_w(D(1), m68k_rd16(VDP_CTRL));              /* CheckSumCheck: wait for a DMA (REV01) */
    while (btst(M68K.d[1], 1));
    if (btst(m68k_rd8(IO_CTRL3), 6)) {
        ccr_cmp(m68k_rd32(S2_Checksum_fourcc), INIT_FOURCC, 32);   /* a soft reset */
        if (flag(M68K_SR_Z)) game_init();
    }
    M68K.a[0] = 0x200;                                  /* ChecksumTest: EndOfHeader */
    M68K.a[1] = 0x1A4;                                  /* ROMEndLoc */
    move_l(D(0), m68k_rd32(M68K.a[1]));
    moveq(D(1), 0);
    do {
        add_w(D(1), m68k_rd16(M68K.a[0]));
        M68K.a[0] += 2;
        ccr_cmp(M68K.d[0], M68K.a[0], 32);              /* cmp.l a0,d0; bhs */
    } while (!flag(M68K_SR_C));
    M68K.a[1] = 0x18E;                                  /* Checksum */
    cmp_w(M68K.d[1], m68k_rd16(M68K.a[1]));
    if (!flag(M68K_SR_Z)) { jump_routine(S2_ChecksumError); for (;;) {} }
    clear_longs_a6(sext_w(S2_CrossResetRAM & 0xFFFF), 0x200 / 4);   /* lea (CrossResetRAM).w,a6 */
    move_b(D(0), m68k_rd8(IO_VERSION));
    and_b(D(0), 0xC0);
    wr8_flags(S2_Graphics_Flags, M68K.d[0]);
    wr32_flags(S2_Checksum_fourcc, INIT_FOURCC);
    game_init();
}

/* EntryPoint: the reset vector. Skipped (soft reset) when a port is already set up. */
void abi_EntryPoint(void)
{
    uint32_t v = m68k_rd32(0xA10008u);                  /* tst.l (HW_Port_1_Control-1).l */
    ccr_logic(v, 32);
    if (!v) {
        uint16_t e = m68k_rd16(0xA1000Cu);              /* tst.w (HW_Expansion_Control-1).l */
        ccr_logic(e, 16);
        v = e;
    }
    if (!v) {
        M68K.a[5] = S2_SetupValues;
        for (int n = 5; n <= 7; n++) {                  /* movem.w (a5)+,d5-d7: sign-extended */
            M68K.d[n] = sext_w(m68k_rd16(M68K.a[5]));
            M68K.a[5] += 2;
        }
        for (int n = 0; n <= 4; n++) M68K.a[n] = rd32_a5();   /* movem.l (a5)+,a0-a4 */
        move_b(D(0), m68k_rd8(M68K.a[1] - 0x10FF));     /* the console version */
        and_b(D(0), 0x0F);
        if (!flag(M68K_SR_Z)) wr32_flags(M68K.a[1] + 0x2F00, 0x53454741u);   /* TMSS: 'SEGA' */
        move_w(D(0), m68k_rd16(M68K.a[4]));             /* SkipSecurity: does the VDP work */
        moveq(D(0), 0);
        M68K.a[6] = M68K.d[0];                          /* movea.l d0,a6; move.l a6,usp */
        moveq(D(1), 0x18 - 1);
        do {                                            /* VDPInitLoop */
            move_b(D(5), rd8_a5());
            wr16_flags(M68K.a[4], M68K.d[5]);
            add_w(D(5), M68K.d[7]);
        } while (dbf(1));
        wr32_flags(M68K.a[4], rd32_a5());               /* the VRAM fill's DMA command */
        wr16_flags(M68K.a[3], M68K.d[0]);
        wr16_flags(M68K.a[1], M68K.d[7]);               /* stop the Z80 */
        wr16_flags(M68K.a[2], M68K.d[7]);               /* and reset it */
        while (btst(m68k_rd8(M68K.a[1]), M68K.d[0] & 7)) {}   /* WaitForZ80: btst d0,(a1) */
        moveq(D(2), 0x26 - 1);
        do {                                            /* Z80InitLoop: its idle program */
            wr8_flags(M68K.a[0], rd8_a5());
            M68K.a[0] += 1;
        } while (dbf(2));
        wr16_flags(M68K.a[2], M68K.d[0]);
        wr16_flags(M68K.a[1], M68K.d[0]);               /* start the Z80 */
        wr16_flags(M68K.a[2], M68K.d[7]);
        do {                                            /* ClrRAMLoop: move.l d0,-(a6) */
            M68K.a[6] -= 4;
            m68k_wr32_predec(M68K.a[6], M68K.d[0]);     /* low word first */
            ccr_logic(M68K.d[0], 32);
        } while (dbf(6));
        wr32_flags(M68K.a[4], rd32_a5());               /* display off, autoincrement 2 */
        wr32_flags(M68K.a[4], rd32_a5());               /* CRAM write */
        moveq(D(3), 0x80 / 4 - 1);
        do wr32_flags(M68K.a[3], M68K.d[0]); while (dbf(3));   /* ClrCRAMLoop */
        wr32_flags(M68K.a[4], rd32_a5());               /* VSRAM write */
        moveq(D(4), 0x50 / 4 - 1);
        do wr32_flags(M68K.a[3], M68K.d[0]); while (dbf(4));   /* ClrVSRAMLoop */
        moveq(D(5), 4 - 1);
        do wr8_flags(M68K.a[3] + 0x11, rd8_a5()); while (dbf(5));   /* PSGInitLoop: silence */
        wr16_flags(M68K.a[2], M68K.d[0]);
        uint32_t a6 = M68K.a[6];                        /* movem.l (a6),d0-a6: all cleared */
        for (int n = 0; n < 8; n++) M68K.d[n] = m68k_rd32(a6 + 4 * n);
        for (int n = 0; n < 7; n++) M68K.a[n] = m68k_rd32(a6 + 32 + 4 * n);
        M68K.sr = 0x2700;
    }
    game_program();                                     /* PortC_OK: bra.s GameProgram */
}
