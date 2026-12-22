/*
 * levelload.c - loading a level (s1disasm: _inc/LevelSizeLoad & BgScrollSpeed.asm,
 * _inc/LevelLayoutLoad.asm, sonic.asm ColIndexLoad): the level's boundaries, Sonic's start
 * position and the first camera position, the backgrounds' start positions, the block,
 * chunk and layout data, the collision index.
 * The registers are the original's; LevelDataLoad's saved header pointer (move.l a2,-(sp))
 * is a C local.
 * Bus accesses as the original, one for one; flags as it leaves them at RTS.
 */
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A(n) (M68K.a[n])

enum { obX = 8, obY = 0xC, layout_row = 0x80 };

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
static void clr32(uint32_t a) { m68k_clr32(a); ccr_logic(0, 32); }
static uint32_t w(uint32_t addr) { return sext_w(addr & 0xFFFF); }   /* lea (xxx).w */

/* move.w (v_zone_act).w,d0; lsl.b #6,d0; lsr.w #n,d0: zone * (64 >> n)... */
static void zone_act_index(unsigned n)
{
    move_w(D(0), m68k_rd16(S1_v_zone));
    lsl_b(D(0), 6);
    lsr_w(D(0), n);
}

/* ---- BgScrollSpeed: d0 / d1 = the camera's start Y / X ------------------------------- */
static void clear_bgscroll_buffer(void)
{
    A(2) = w(S1_v_bgscroll_buffer);
    for (int i = 0; i < 3; i++) { clr32(A(2)); A(2) += 4; }
}

void abi_BgScrollSpeed(void)
{
    uint8_t lamp = m68k_rd8(S1_v_lastlamp);
    ccr_logic(lamp, 8);
    if (!lamp) {
        wr16_flags(S1_v_bgscreenposy, M68K.d[0]);
        wr16_flags(S1_v_bg2screenposy, M68K.d[0]);
        if (s1_fixbugs) wr16_flags(0xFFF71Cu, M68K.d[0]);   /* MOD(fixbugs): v_bg3screenposy */
        wr16_flags(S1_v_bgscreenposx, M68K.d[1]);
        wr16_flags(S1_v_bg2screenposx, M68K.d[1]);
        wr16_flags(S1_v_bg3screenposx, M68K.d[1]);
    }
    moveq(D(2), 0);                                     /* .setupZone */
    move_b(D(2), m68k_rd8(S1_v_zone));
    add_w(D(2), M68K.d[2]);
    move_w(D(2), m68k_rd16(S1_BgScroll_Index + sext_w(M68K.d[2])));
    uint32_t to = S1_BgScroll_Index + sext_w(M68K.d[2]);   /* jmp BgScroll_Index(pc,d2.w) */
    switch (to) {
    case S1_BgScroll_GHZ:
        clr32(S1_v_bgscreenposx);
        clr32(S1_v_bgscreenposy);
        clr32(S1_v_bg2screenposy);
        clr32(S1_v_bg3screenposy);
        clear_bgscroll_buffer();
        break;
    case S1_BgScroll_LZ:
        asr_l(D(0), 1);
        wr16_flags(S1_v_bgscreenposy, M68K.d[0]);
        break;
    case S1_BgScroll_MZ:
        break;
    case S1_BgScroll_SLZ:
        asr_l(D(0), 1);
        add_w(D(0), 0xC0);
        wr16_flags(S1_v_bgscreenposy, M68K.d[0]);
        clr32(S1_v_bgscreenposx);
        break;
    case S1_BgScroll_SYZ:
        asl_l(D(0), 4);
        move_l(D(2), M68K.d[0]);
        asl_l(D(0), 1);
        add_l(D(0), M68K.d[2]);
        asr_l(D(0), 8);                                 /* Y * $30 / $100 */
        add_w(D(0), 1);
        wr16_flags(S1_v_bgscreenposy, M68K.d[0]);
        clr32(S1_v_bgscreenposx);
        break;
    case S1_BgScroll_SBZ:
        and_w(D(0), 0x7F8);
        asr_w(D(0), 3);
        add_w(D(0), 1);
        wr16_flags(S1_v_bgscreenposy, M68K.d[0]);
        break;
    case S1_BgScroll_End:
        move_w(D(0), m68k_rd16(S1_v_screenposx));
        asr_w(D(0), 1);
        wr16_flags(S1_v_bgscreenposx, M68K.d[0]);
        wr16_flags(S1_v_bg2screenposx, M68K.d[0]);
        asr_w(D(0), 2);
        move_w(D(1), M68K.d[0]);
        add_w(D(0), M68K.d[0]);
        add_w(D(0), M68K.d[1]);                         /* 3 * X / 8 */
        wr16_flags(S1_v_bg3screenposx, M68K.d[0]);
        clr32(S1_v_bgscreenposy);
        clr32(S1_v_bg2screenposy);
        clr32(S1_v_bg3screenposy);
        clear_bgscroll_buffer();
        break;
    default:
        nmd_fatal("BgScrollSpeed: no background setup at $%06X", to);
    }
}

/* ---- LevelSizeLoad: boundaries, Sonic's start, camera, backgrounds, loop chunks ------- */
void abi_LevelSizeLoad(void)
{
    moveq(D(0), 0);
    wr8_flags(S1_v_unused7, M68K.d[0]);
    wr8_flags(S1_v_unused8, M68K.d[0]);
    wr8_flags(S1_v_unused9, M68K.d[0]);
    wr8_flags(S1_v_unused10, M68K.d[0]);
    wr8_flags(S1_v_dle_routine, M68K.d[0]);
    if (s1_fixbugs) wr8_flags(S1_f_nobgscroll, M68K.d[0]);   /* MOD(fixbugs): the title scrolls */
    zone_act_index(4);
    move_w(D(1), M68K.d[0]);
    add_w(D(0), M68K.d[0]);
    add_w(D(0), M68K.d[1]);                             /* 12 bytes per act */
    A(0) = S1_LevelSizeArray + sext_w(M68K.d[0]);
    move_w(D(0), m68k_rd16(A(0))); A(0) += 2;
    wr16_flags(S1_v_unused11, M68K.d[0]);
    move_l(D(0), m68k_rd32(A(0))); A(0) += 4;           /* left, right */
    wr32_flags(S1_v_limitleft2, M68K.d[0]);
    wr32_flags(S1_v_limitleft1, M68K.d[0]);
    move_l(D(0), m68k_rd32(A(0))); A(0) += 4;           /* top, bottom */
    wr32_flags(S1_v_limittop2, M68K.d[0]);
    wr32_flags(S1_v_limittop1, M68K.d[0]);
    move_w(D(0), m68k_rd16(S1_v_limitleft2));
    add_w(D(0), 0x240);
    wr16_flags(S1_v_limitleft3, M68K.d[0]);
    wr16_flags(S1_v_fg_xblock, 0x1010);
    move_w(D(0), m68k_rd16(A(0))); A(0) += 2;
    wr16_flags(S1_v_lookshift, M68K.d[0]);

    uint8_t lamp = m68k_rd8(S1_v_lastlamp);             /* LevSz_InitScreenAndPlayerStart */
    ccr_logic(lamp, 8);
    if (lamp) {
        abi_Lamp_LoadInfo();
        move_w(D(1), m68k_rd16(S1_v_player + obX));
        move_w(D(0), m68k_rd16(S1_v_player + obY));
    } else if (s1_fixbugs && m68k_rd8(S1_v_gamemode) == 0x04) {   /* MOD(fixbugs): the title's */
        move_w(D(1), 0x0050);                           /* own start, not GHZ 1's */
        move_w(D(0), 0x03B0);
        wr16_flags(S1_v_player + obX, M68K.d[1]);
        wr16_flags(S1_v_player + obY, M68K.d[0]);
    } else {
        zone_act_index(4);                              /* LevSz_StartLoc */
        A(1) = S1_StartLocArray + sext_w(M68K.d[0]);
        uint16_t demo = m68k_rd16(S1_f_demo);
        ccr_logic(demo, 16);
        if (demo & 0x8000) {                            /* credits demo */
            move_w(D(0), m68k_rd16(S1_v_creditsnum));
            sub_w(D(0), 1);
            lsl_w(D(0), 2);
            A(1) = S1_EndingStLocArray + sext_w(M68K.d[0]);
        }
        moveq(D(1), 0);
        move_w(D(1), m68k_rd16(A(1))); A(1) += 2;
        wr16_flags(S1_v_player + obX, M68K.d[1]);
        moveq(D(0), 0);
        move_w(D(0), m68k_rd16(A(1)));
        wr16_flags(S1_v_player + obY, M68K.d[0]);
    }

    sub_w(D(1), 320 / 2);                               /* LevSz_InitCameraPositions */
    if (flag(M68K_SR_C)) moveq(D(1), 0);
    move_w(D(2), m68k_rd16(S1_v_limitright2));
    cmp_w(M68K.d[1], M68K.d[2]);
    if (!flag(M68K_SR_C)) move_w(D(1), M68K.d[2]);
    wr16_flags(S1_v_screenposx, M68K.d[1]);
    sub_w(D(0), 224 / 2 - 16);
    if (flag(M68K_SR_C)) moveq(D(0), 0);
    cmp_w(M68K.d[0], m68k_rd16(S1_v_limitbtm2));
    if (flag(M68K_SR_N) == flag(M68K_SR_V))             /* blt not taken */
        move_w(D(0), m68k_rd16(S1_v_limitbtm2));
    wr16_flags(S1_v_screenposy, M68K.d[0]);

    abi_BgScrollSpeed();                                /* LevSz_InitBackgroundAndLoops */
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(S1_v_zone));
    lsl_b(D(0), 2);
    wr32_flags(S1_v_256loop1, m68k_rd32(S1_LoopChunkNums + sext_w(M68K.d[0])));
}

/* ---- LevelLayoutLoad: the foreground and background layouts --------------------------- */
static void layout_load2(void)                          /* LevelLayoutLoad2: a3, d1 = 0 FG / 2 BG */
{
    zone_act_index(5);
    move_w(D(2), M68K.d[0]);
    add_w(D(0), M68K.d[0]);
    add_w(D(0), M68K.d[2]);
    add_w(D(0), M68K.d[1]);
    A(1) = S1_Level_Index;
    move_w(D(0), m68k_rd16(A(1) + sext_w(M68K.d[0])));
    A(1) += sext_w(M68K.d[0]);
    moveq(D(1), 0);
    move_w(D(2), M68K.d[1]);
    move_b(D(1), m68k_rd8(A(1))); A(1) += 1;            /* width */
    move_b(D(2), m68k_rd8(A(1))); A(1) += 1;            /* height */
    do {
        move_w(D(0), M68K.d[1]);
        A(0) = A(3);
        do {
            wr8_flags(A(0), m68k_rd8(A(1)));
            A(0) += 1;
            A(1) += 1;
        } while (dbf(0));
        A(3) += layout_row;
    } while (dbf(2));
}

void abi_LevelLayoutLoad(void)
{
    A(3) = w(S1_v_lvllayout_fg);                        /* v_lvllayout */
    move_w(D(1), FIX(0x400 / 4 - 1, 0x400 / 2 - 1));   /* FixBugs = 0: $800 bytes, twice the layout (MOD(fixbugs)) */
    moveq(D(0), 0);
    do {
        wr32_flags(A(3), M68K.d[0]);
        A(3) += 4;
    } while (dbf(1));
    A(3) = w(S1_v_lvllayout_fg);
    moveq(D(1), 0);
    layout_load2();
    A(3) = w(S1_v_lvllayout_bg);
    moveq(D(1), 2);
    layout_load2();
}

/* ---- LevelDataLoad: blocks, chunks, layout, palette, the second PLC -------------------- */
void abi_LevelDataLoad(void)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(S1_v_zone));
    lsl_w(D(0), 4);
    A(2) = S1_LevelHeaders + sext_w(M68K.d[0]);
    uint32_t header = A(2);                             /* move.l a2,-(sp) */
    A(2) += 4;
    A(0) = m68k_rd32(A(2)); A(2) += 4;                  /* 16x16 blocks (Enigma) */
    A(1) = w(S1_v_16x16);
    move_w(D(0), 0);                                    /* ArtTile_Level */
    abi_EniDec();
    A(0) = m68k_rd32(A(2)); A(2) += 4;                  /* 256x256 chunks (Kosinski) */
    A(1) = S1_v_256x256;                                /* lea (v_256x256).l,a1 */
    abi_KosDec();
    abi_LevelLayoutLoad();
    move_w(D(0), m68k_rd16(A(2))); A(2) += 2;           /* music (unused) */
    move_w(D(0), m68k_rd16(A(2)));                      /* palette */
    and_w(D(0), 0xFF);
    ccr_cmp(m68k_rd16(S1_v_zone), 0x0103, 16);          /* id_LZ_act4 (SBZ 3) */
    if (flag(M68K_SR_Z)) moveq(D(0), 0x0C);             /* palid_SBZ3 */
    ccr_cmp(m68k_rd16(S1_v_zone), 0x0501, 16);          /* id_SBZ_act2 */
    bool sbz2 = flag(M68K_SR_Z);
    if (!sbz2) {
        ccr_cmp(m68k_rd16(S1_v_zone), 0x0502, 16);      /* id_FZ */
        sbz2 = flag(M68K_SR_Z);
    }
    if (sbz2) moveq(D(0), 0x0E);                        /* palid_SBZ2 */
    abi_PalLoad_Fade();
    A(2) = header;                                      /* movea.l (sp)+,a2 */
    A(2) += 4;                                          /* addq.w #4,a2 */
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A(2)));                       /* second PLC */
    if (flag(M68K_SR_Z)) return;
    abi_AddPLC();
}

/* ---- ColIndexLoad: the zone's collision index ---------------------------------------- */
void abi_ColIndexLoad(void)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(S1_v_zone));
    lsl_w(D(0), 2);
    wr32_flags(S1_v_collindex, m68k_rd32(S1_ColPointers + sext_w(M68K.d[0])));
}

/* ---- ConvertCollisionArray: a disabled development routine (it returns at once) -------- */
void abi_ConvertCollisionArray(void) {}
