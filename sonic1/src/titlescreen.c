/*
 * titlescreen.c - the title screen (s1disasm: sonic.asm GM_Title to LevSel_ChgLine;
 * _incObj/0E, 0F Title Screen - Sonic, Press Start, TM.asm; 8A Credits and Sonic Team
 * Presents.asm; REV01, FixBugs = 0): "SONIC TEAM PRESENTS", the title with its objects and
 * the cheat codes, the pre-demo delay, the level select, PlayLevel.
 * GM_Title waits for VBlank throughout: hybrid runs only (the original's branches between
 * its loops are gotos here, the same graph). The objects, LevSelControls and
 * LevSelTextLoad return and have suites. Registers, bus accesses and flags as the original.
 */
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A(n) (M68K.a[n])

#define VDP_DATA 0xC00000u
#define VDP_CTRL 0xC00004u
#define V_RAM_START 0x00FF0000u

enum {
    obID = 0x00, obRender = 0x01, obGfx = 0x02, obMap = 0x04, obX = 0x08, obScreenY = 0x0A,
    obPriority = 0x18, obFrame = 0x1A, obDelayAni = 0x1F, obRoutine = 0x24,
};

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
static uint8_t tst8(uint32_t a)   { uint8_t v = m68k_rd8(a); ccr_logic(v, 8); return v; }
static uint16_t tst16(uint32_t a) { uint16_t v = m68k_rd16(a); ccr_logic(v, 16); return v; }
static uint8_t andi_m8_(uint32_t a, uint8_t m)          /* andi.b #m,(a): read-modify-write */
{
    uint8_t v = (uint8_t)(m68k_rd8(a) & m);
    m68k_wr8(a, v);
    ccr_logic(v, 8);
    return v;
}
static void addq_routine(void) { addi_m8(A(0) + obRoutine, 2); }

/* ======================================================================================
 * Objects
 * ====================================================================================== */

/* ---- TitleSonic (object $0E): the big Sonic rising out of the emblem ----------------- */
void obj_TitleSonic(void)
{
    uint32_t a0 = A(0);
    uint32_t t = s1_routine_target(S1_TSon_Index, obRoutine);
    if (t == S1_TSon_Main) {
        addq_routine();
        wr16_flags(a0 + obX, FIX(0x80 + 0x78, 0x80 + 0x70));   /* MOD(fixbugs): +8 px */
        wr16_flags(a0 + obScreenY, 0x80 + 0x5E);
        wr32_flags(a0 + obMap, S1_Map_TSon);
        wr16_flags(a0 + obGfx, 0x2300);                 /* ArtTile_Title_Sonic | Tile_Pal2 */
        wr8_flags(a0 + obPriority, 1);
        wr8_flags(a0 + obDelayAni, 30 - 1);
        A(1) = S1_Ani_TSon;
        abi_AnimateSprite();
        t = S1_TSon_Delay;                              /* falls into TSon_Delay */
    }
    if (t == S1_TSon_Delay) {
        subi_m8(a0 + obDelayAni, 1);
        if (!flag(M68K_SR_N)) return;                   /* .wait */
        addq_routine();
        abi_DisplaySprite();
    } else if (t == S1_TSon_Move) {
        sub_m16(a0 + obScreenY, 8);
        ccr_cmp(m68k_rd16(a0 + obScreenY), 0x80 + 0x16, 16);
        if (flag(M68K_SR_Z)) addq_routine();
        abi_DisplaySprite();
    } else if (t == S1_TSon_Animate) {
        A(1) = S1_Ani_TSon;
        abi_AnimateSprite();
        abi_DisplaySprite();
    } else jump_routine(t);
}

/* ---- PSBTM (object $0F): "PRESS START BUTTON", "TM", the mask over Sonic's torso ----- */
void obj_PSBTM(void)
{
    uint32_t a0 = A(0);
    uint32_t t = s1_routine_target(S1_PSB_Index, obRoutine);   /* jsr PSB_Index(pc,d1.w) */
    if (t == S1_PSB_Main) {
        addq_routine();
        wr16_flags(a0 + obX, FIX(0x80 + 0x58, 0x80 + 0x50));   /* MOD(fixbugs): +8 px */
        wr16_flags(a0 + obScreenY, 0x80 + 0xB0);
        wr32_flags(a0 + obMap, S1_Map_PSB);
        wr16_flags(a0 + obGfx, 0x0200);                 /* ArtTile_Title_Foreground */
        ccr_cmp(m68k_rd8(a0 + obFrame), 2, 8);
        if (flag(M68K_SR_C)) t = S1_PSB_PrsStart;       /* "PRESS START" */
        else {
            addq_routine();
            ccr_cmp(m68k_rd8(a0 + obFrame), 3, 8);
            if (flag(M68K_SR_Z)) {                      /* "TM" */
                wr16_flags(a0 + obGfx, 0x2510);         /* ArtTile_Title_Trademark | Tile_Pal2 */
                wr16_flags(a0 + obX, FIX(0x80 + 0xF8, 0x80 + 0xF0));   /* MOD(fixbugs): +8 px */
                wr16_flags(a0 + obScreenY, 0x80 + 0x78);
            }
            t = S1_PSB_Exit;
        }
    }
    if (t == S1_PSB_PrsStart) {
        A(1) = S1_Ani_PSBTM;
        abi_AnimateSprite();
    } else if (t != S1_PSB_Exit) call_routine(t);
    abi_DisplaySprite();
}

/* ---- CreditsText (object $8A): a credits page, or "SONIC TEAM PRESENTS" ---------------- */
void obj_CreditsText(void)
{
    uint32_t a0 = A(0);
    uint32_t t = s1_routine_target(S1_Cred_Index, obRoutine);
    if (t == S1_Cred_Main) {
        addq_routine();
        wr16_flags(a0 + obX, 320 / 2 + 0x80);
        wr16_flags(a0 + obScreenY, 224 / 2 + 0x80);
        wr32_flags(a0 + obMap, S1_Map_Cred);
        wr16_flags(a0 + obGfx, 0x05A0);                 /* ArtTile_Credits_Font */
        move_w(D(0), m68k_rd16(S1_v_creditsnum));
        wr8_flags(a0 + obFrame, M68K.d[0]);
        wr8_flags(a0 + obRender, 0);                    /* sprite_cam_screen */
        wr8_flags(a0 + obPriority, 0);
        ccr_cmp(m68k_rd8(S1_v_gamemode), 0x04, 8);      /* the title screen? */
        if (flag(M68K_SR_Z)) {
            wr16_flags(a0 + obGfx, 0x00A6);             /* ArtTile_Sonic_Team_Font */
            wr8_flags(a0 + obFrame, 0x0A);              /* "SONIC TEAM PRESENTS" */
            if (tst8(S1_f_creditscheat)) {
                ccr_cmp(m68k_rd8(S1_v_jpadhold1), 0x72, 8);   /* exactly A+B+C+Down */
                if (flag(M68K_SR_Z)) {                  /* the hidden Japanese credits */
                    wr16_flags(S1_v_palette_fading_line_3, 0x0EEE);
                    wr16_flags(S1_v_palette_fading_line_3 + 2, 0x0880);
                    abi_DeleteObject();
                    return;
                }
            }
        }
        t = S1_Cred_Display;
    }
    if (t == S1_Cred_Display) abi_DisplaySprite();
    else jump_routine(t);
}

/* ======================================================================================
 * Level select
 * ====================================================================================== */

enum { LINES = 21, LINE_LEN = 24, SNDTEST_ROW = LINES - 1, WHITE = 0xE680, YELLOW = 0xC680 };

static void levsel_chg_line(void)                      /* LevSel_ChgLine: 24 characters from a1 */
{
    moveq(D(2), LINE_LEN - 1);
    do {
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(A(1)));
        A(1) += 1;
        if (flag(M68K_SR_N)) wr16_flags(A(6), 0);       /* not a character: blank */
        else {
            add_w(D(0), M68K.d[3]);
            wr16_flags(A(6), M68K.d[0]);
        }
    } while (dbf(2));
}

static void levsel_chg_snd(void)                       /* LevSel_ChgSnd: one hex digit */
{
    and_w(D(0), 0xF);
    cmp_b(M68K.d[0], 0xA);
    if (!flag(M68K_SR_C)) add_b(D(0), 7);               /* A-F: the letters */
    add_w(D(0), M68K.d[3]);
    wr16_flags(A(6), M68K.d[0]);
}

void abi_LevSelTextLoad(void)
{
    A(1) = S1_LevelMenuText;
    A(6) = VDP_DATA;
    move_l(D(4), 0x62100003u);                          /* levsel_vram_main */
    move_w(D(3), WHITE);
    moveq(D(1), LINES - 1);
    do {
        wr32_flags(A(6) + 4, M68K.d[4]);
        levsel_chg_line();
        add_l(D(4), 0x00800000u);
    } while (dbf(1));
    moveq(D(0), 0);                                     /* the selected line again, in yellow */
    move_w(D(0), m68k_rd16(S1_v_levselitem));
    move_w(D(1), M68K.d[0]);
    move_l(D(4), 0x62100003u);
    lsl_w(D(0), 7);
    swap_l(D(0));
    add_l(D(4), M68K.d[0]);
    A(1) = S1_LevelMenuText;
    lsl_w(D(1), 3);
    move_w(D(0), M68K.d[1]);
    add_w(D(1), M68K.d[1]);
    add_w(D(1), M68K.d[0]);                             /* line * 24 */
    A(1) += sext_w(M68K.d[1]);
    move_w(D(3), YELLOW);
    wr32_flags(A(6) + 4, M68K.d[4]);
    levsel_chg_line();
    move_w(D(3), WHITE);
    ccr_cmp(m68k_rd16(S1_v_levselitem), SNDTEST_ROW, 16);
    if (flag(M68K_SR_Z)) move_w(D(3), YELLOW);
    wr32_flags(VDP_CTRL, 0x6C300003u);                  /* LevSel_DrawSnd: levsel_vram_sndtestnum */
    move_w(D(0), m68k_rd16(S1_v_levselsound));
    add_w(D(0), 0x80);
    move_b(D(2), M68K.d[0]);
    lsr_b(D(0), 4);
    levsel_chg_snd();
    move_b(D(0), M68K.d[2]);
    levsel_chg_snd();
}

void abi_LevSelControls(void)
{
    move_b(D(1), m68k_rd8(S1_v_jpadpress1));
    and_b(D(1), 0x03);                                  /* up or down pressed? */
    bool move = !flag(M68K_SR_Z);
    if (!move) {
        sub_m16(S1_v_levseldelay, 1);                   /* held: repeat after a delay */
        move = flag(M68K_SR_N);
    }
    if (move) {                                         /* LevSel_UpDown */
        wr16_flags(S1_v_levseldelay, 12 - 1);
        move_b(D(1), m68k_rd8(S1_v_jpadhold1));
        and_b(D(1), 0x03);
        if (!flag(M68K_SR_Z)) {
            move_w(D(0), m68k_rd16(S1_v_levselitem));
            if (btst(M68K.d[1], 0)) {                   /* up */
                sub_w(D(0), 1);
                if (flag(M68K_SR_C)) moveq(D(0), LINES - 1);
            }
            if (btst(M68K.d[1], 1)) {                   /* LevSel_Down */
                add_w(D(0), 1);
                cmp_w(M68K.d[0], LINES);
                if (!flag(M68K_SR_C)) moveq(D(0), 0);
            }
            wr16_flags(S1_v_levselitem, M68K.d[0]);     /* LevSel_Refresh */
            abi_LevSelTextLoad();
            return;
        }
    }
    ccr_cmp(m68k_rd16(S1_v_levselitem), SNDTEST_ROW, 16);   /* LevSel_SndTest */
    if (!flag(M68K_SR_Z)) return;
    move_b(D(1), m68k_rd8(S1_v_jpadpress1));
    and_b(D(1), 0x0C);                                  /* left or right pressed? */
    if (flag(M68K_SR_Z)) return;
    move_w(D(0), m68k_rd16(S1_v_levselsound));
    if (btst(M68K.d[1], 2)) {                           /* left */
        sub_w(D(0), 1);
        if (flag(M68K_SR_C)) moveq(D(0), 0x4F);         /* sfx__Last - $80 */
    }
    if (btst(M68K.d[1], 3)) {                           /* LevSel_Right */
        add_w(D(0), 1);
        cmp_w(M68K.d[0], 0x50);
        if (!flag(M68K_SR_C)) moveq(D(0), 0);
    }
    wr16_flags(S1_v_levselsound, M68K.d[0]);            /* LevSel_Refresh2 */
    abi_LevSelTextLoad();
}

/* ======================================================================================
 * GM_Title
 * ====================================================================================== */

static void clear_ram(uint32_t start, uint16_t longs)  /* clearRAM */
{
    A(1) = sext_w(start & 0xFFFF);
    moveq(D(0), 0);
    move_w(D(1), longs - 1u);
    do {
        wr32_flags(A(1), M68K.d[0]);
        A(1) += 4;
    } while (dbf(1));
}

static void copy_tilemap(uint32_t src, uint32_t cmd, int8_t w, int8_t h)
{
    A(1) = src;
    move_l(D(0), cmd);
    moveq(D(1), (int8_t)(w - 1));
    moveq(D(2), (int8_t)(h - 1));
    abi_TilemapToVRAM();
}

static void nem_to(uint32_t cmd, uint32_t art)         /* locVRAM; lea art,a0; NemDec */
{
    wr32_flags(VDP_CTRL, cmd);
    A(0) = art;
    abi_NemDec();
}

static void wait_vblank_routine(uint8_t id)
{
    wr8_flags(S1_v_vblank_routine, id);
    abi_WaitForVBlank();
}

/* move.w (v_player+obX).w,d0; addq.w #2,d0; move.w d0,(...); cmpi.w #$1C00,d0: true when
 * the title has run its course (back to the Sega screen). */
static bool scroll_title(void)
{
    move_w(D(0), m68k_rd16(S1_v_player + obX));
    add_w(D(0), 2);
    wr16_flags(S1_v_player + obX, M68K.d[0]);
    cmp_w(M68K.d[0], 0x1C00);
    if (flag(M68K_SR_C)) return false;
    wr8_flags(S1_v_gamemode, 0x00);                     /* id_Sega */
    return true;
}

static void new_game_counters(void)                    /* lives, rings, time, score */
{
    wr8_flags(S1_v_lives, 3);
    moveq(D(0), 0);
    wr16_flags(S1_v_rings, M68K.d[0]);
    wr32_flags(S1_v_time, M68K.d[0]);
    wr32_flags(S1_v_score, M68K.d[0]);
}

static void vdp_mode2_on(void)                         /* enable_display */
{
    move_w(D(0), m68k_rd16(S1_v_vdp_buffer1));
    move_b(D(0), lo_b(M68K.d[0]) | 0x40);
    wr16_flags(VDP_CTRL, M68K.d[0]);
}

void abi_GM_Title(void)
{
    move_b(D(0), 0xE4);                                 /* bgm_Stop */
    abi_QueueSound2();
    abi_ClearPLC();
    abi_PaletteFadeOut();
    M68K.sr = 0x2700;
    abi_DACDriverLoad();
    A(6) = VDP_CTRL;
    wr16_flags(A(6), 0x8004);                           /* 8-colour mode */
    wr16_flags(A(6), 0x8230);                           /* plane A at $C000 */
    wr16_flags(A(6), 0x8407);                           /* plane B at $E000 */
    wr16_flags(A(6), 0x9001);                           /* 64x32 planes */
    wr16_flags(A(6), 0x9200);                           /* window: none */
    wr16_flags(A(6), 0x8B03);                           /* line scroll */
    wr16_flags(A(6), 0x8720);                           /* background colour: line 2, 0 */
    m68k_clr8(S1_f_wtr_state);
    ccr_logic(0, 8);
    abi_ClearScreen();
    clear_ram(S1_v_player, 0x2000 / 4);                 /* v_objspace */
    nem_to(0x40000000u, S1_Nem_JapNames);               /* the hidden Japanese credits */
    nem_to(0x54C00000u, S1_Nem_CreditText);             /* "SONIC TEAM PRESENTS" font */
    A(1) = V_RAM_START;
    A(0) = S1_Eni_JapNames;
    move_w(D(0), FIX(0x4000, 0x0000));                  /* ArtTile_Title_Japanese_Text | Tile_Pal1 (MOD(fixbugs): Pal3, cyan) */
    abi_EniDec();
    copy_tilemap(V_RAM_START, 0x40000003u, 40, 28);
    clear_ram(S1_v_palette_fading, 0x80 / 4);           /* fade in from black */
    moveq(D(0), 3);                                     /* palid_Sonic */
    abi_PalLoad_Fade();
    wr8_flags(S1_v_sonicteam, 0x8A);                    /* id_CreditsText */
    abi_ExecuteObjects();
    abi_BuildSprites();
    abi_PaletteFadeIn();
    M68K.sr = 0x2700;
    nem_to(0x40000001u, S1_Nem_TitleFg);                /* the emblem */
    nem_to(0x60000001u, S1_Nem_TitleSonic);             /* the big Sonic */
    nem_to(0x62000002u, S1_Nem_TitleTM);                /* "TM" */
    A(6) = VDP_DATA;
    wr32_flags(A(6) + 4, 0x50000003u);                  /* the level select font */
    A(5) = S1_Art_Text;
    move_w(D(1), 0x28F);
    do {                                                /* Tit_LoadText */
        uint16_t w = m68k_rd16(A(5));
        A(5) += 2;
        wr16_flags(A(6), w);
    } while (dbf(1));
    wr8_flags(S1_v_lastlamp, 0);
    wr16_flags(S1_v_debuguse, 0);
    wr16_flags(S1_f_demo, 0);
    wr16_flags(S1_v_unused2, 0);
    wr16_flags(S1_v_zone, 0x0000);                      /* id_GHZ_act1 */
    wr16_flags(S1_v_pcyc_time, 0);
    abi_LevelSizeLoad();
    abi_DeformLayers();
    A(1) = sext_w(S1_v_16x16 & 0xFFFF);
    A(0) = S1_Blk16_GHZ;
    move_w(D(0), 0);                                    /* ArtTile_Level */
    abi_EniDec();
    A(0) = S1_Blk256_GHZ;
    A(1) = S1_v_256x256;
    abi_KosDec();
    abi_LevelLayoutLoad();
    abi_PaletteFadeOut();
    M68K.sr = 0x2700;
    abi_ClearScreen();
    A(5) = VDP_CTRL;
    A(6) = VDP_DATA;
    A(3) = sext_w(S1_v_bgscreenposx & 0xFFFF);
    A(4) = sext_w(S1_v_lvllayout_bg & 0xFFFF);
    move_w(D(2), 0x6000);
    abi_DrawChunks();                                   /* the background */
    A(1) = V_RAM_START;
    A(0) = S1_Eni_Title;
    move_w(D(0), 0);
    abi_EniDec();
    copy_tilemap(V_RAM_START, FIX(0x42080003u, 0x42060003u), 34, 22);   /* the emblem (FixBugs = 0: off-centre; MOD(fixbugs)) */
    nem_to(0x40000000u, S1_Nem_GHZ_1st);
    moveq(D(0), 1);                                     /* palid_Title */
    abi_PalLoad_Fade();
    move_b(D(0), 0x8A);                                 /* bgm_Title */
    abi_QueueSound2();
    wr8_flags(S1_f_debugmode, 0);
    wr16_flags(S1_v_generictimer, 376);
    clear_ram(S1_v_sonicteam, FIX(0x40 / 4, 0x40 / 2 / 4));   /* FixBugs = 0: half the object (MOD(fixbugs)) */
    wr8_flags(S1_v_titlesonic, 0x0E);                   /* id_TitleSonic */
    wr8_flags(S1_v_pressstart, 0x0F);                   /* id_PSBTM */
    if (tst8(S1_v_megadrive) & 0x80) {                  /* not Japanese: "TM" */
        wr8_flags(S1_v_titletm, 0x0F);
        wr8_flags(S1_v_titletm + obFrame, 3);
    }
    wr8_flags(S1_v_ttlsonichide, 0x0F);                 /* .isjap: the mask over Sonic's torso */
    wr8_flags(S1_v_ttlsonichide + obFrame, 2);
    abi_ExecuteObjects();
    abi_DeformLayers();
    abi_BuildSprites();
    moveq(D(0), 0);                                     /* plcid_Main */
    abi_NewPLC();
    wr16_flags(S1_v_title_dcount, 0);
    wr16_flags(S1_v_title_ccount, 0);
    vdp_mode2_on();
    abi_PaletteFadeIn();

tit_main_loop:
    wait_vblank_routine(0x04);                          /* id_VBlank_Title */
    abi_ExecuteObjects();
    abi_DeformLayers();
    abi_BuildSprites();
    abi_PalCycle_Title();
    abi_RunPLC();
    if (scroll_title()) return;
    A(0) = (tst8(S1_v_megadrive) & 0x80) ? S1_LevSelCode_US : S1_LevSelCode_J;   /* Tit_ChkRegion */
tit_enter_cheat:
    move_w(D(0), m68k_rd16(S1_v_title_dcount));        /* Tit_EnterCheat */
    A(0) += sext_w(M68K.d[0]);
    move_b(D(0), m68k_rd8(S1_v_jpadpress1));
    and_b(D(0), 0x0F);                                  /* the D-pad */
    cmp_b(M68K.d[0], m68k_rd8(A(0)));
    if (flag(M68K_SR_Z)) {
        add_m16(S1_v_title_dcount, 1);
        ccr_logic(lo_b(M68K.d[0]), 8);
        if (!flag(M68K_SR_Z)) goto tit_count_c;
        if (s1_fixbugs) m68k_clr16(S1_v_title_dcount);  /* MOD(fixbugs): more cheats after one */
        A(0) = sext_w(S1_f_levselcheat & 0xFFFF);       /* Tit_ActivateCheat */
        move_w(D(1), m68k_rd16(S1_v_title_ccount));
        lsr_w(D(1), 1);
        and_w(D(1), 3);
        if (!flag(M68K_SR_Z) && (tst8(S1_v_megadrive) & 0x80)) {
            moveq(D(1), 1);                             /* not Japanese: debug and slow motion */
            wr8_flags(A(0) + sext_w(M68K.d[1]) + 1, M68K.d[1]);
        }
        wr8_flags(A(0) + sext_w(M68K.d[1]), 1);         /* Tit_PlayRing */
        move_b(D(0), 0xB5);                             /* sfx_Ring */
        abi_QueueSound2();
    } else {                                            /* Tit_ResetCheat */
        ccr_logic(lo_b(M68K.d[0]), 8);
        if (!flag(M68K_SR_Z)) {
            ccr_cmp(m68k_rd16(S1_v_title_dcount), 9, 16);
            if (!flag(M68K_SR_Z)) {
                wr16_flags(S1_v_title_dcount, 0);
                if (s1_fixbugs) {                       /* MOD(fixbugs): a wrong press that is */
                    A(0) = (tst8(S1_v_megadrive) & 0x80) ? S1_LevSelCode_US : S1_LevSelCode_J;
                    cmp_b(M68K.d[0], m68k_rd8(A(0)));   /* the code's first: counted at once */
                    if (flag(M68K_SR_Z)) goto tit_enter_cheat;
                }
            }
        }
    }
tit_count_c:
    move_b(D(0), m68k_rd8(S1_v_jpadpress1));
    and_b(D(0), 0x20);                                  /* C pressed */
    if (!flag(M68K_SR_Z)) add_m16(S1_v_title_ccount, 1);
    if (!tst16(S1_v_generictimer)) goto goto_demo;      /* Tit_ChkStartOrDemo */
    if (!andi_m8_(S1_v_jpadpress1, 0x80)) goto tit_main_loop;

tit_chk_lev_sel:
    if (!tst8(S1_f_levselcheat)) goto play_level;
    if (!btst(m68k_rd8(S1_v_jpadhold1), 6)) goto play_level;   /* A held with Start? */
    if (s1_fixbugs) wait_vblank_routine(0x04);          /* MOD(fixbugs): the level select's art */
    moveq(D(0), 2);                                     /* palid_LevelSel */
    abi_PalLoad();
    clear_ram(S1_v_hscrolltablebuffer, 0x380 / 4);
    wr32_flags(S1_v_scrposy_vdp, M68K.d[0]);
    M68K.sr = 0x2700;
    A(6) = VDP_DATA;
    wr32_flags(VDP_CTRL, 0x60000003u);                  /* plane B */
    move_w(D(1), 0x1000 / 4 - 1);
    do wr32_flags(A(6), M68K.d[0]); while (dbf(1));     /* .LevSelClearBG */
    abi_LevSelTextLoad();
level_select:
    for (;;) {
        wait_vblank_routine(0x04);
        abi_LevSelControls();
        abi_RunPLC();
        uint32_t q = m68k_rd32(S1_v_plc_buffer);
        ccr_logic(q, 32);
        if (q) continue;                                /* PLCs still loading */
        if (!andi_m8_(S1_v_jpadpress1, 0xF0)) continue; /* A, B, C or Start */
        move_w(D(0), m68k_rd16(S1_v_levselitem));       /* LevSel_SelectionMade */
        cmp_w(M68K.d[0], SNDTEST_ROW);
        if (!flag(M68K_SR_Z)) break;                    /* a level */
        move_w(D(0), m68k_rd16(S1_v_levselsound));      /* the sound test */
        add_w(D(0), 0x80);
        if (tst8(S1_f_creditscheat)) {
            cmp_w(M68K.d[0], 0x9F);
            if (flag(M68K_SR_Z)) {                      /* LevSel_Ending */
                wr8_flags(S1_v_gamemode, 0x18);
                wr16_flags(S1_v_zone, 0x0600);          /* id_EndZ_good */
                return;
            }
            cmp_w(M68K.d[0], 0x9E);
            if (flag(M68K_SR_Z)) {                      /* LevSel_Credits */
                wr8_flags(S1_v_gamemode, 0x1C);
                move_b(D(0), 0x91);                     /* bgm_Credits */
                abi_QueueSound2();
                wr16_flags(S1_v_creditsnum, 0);
                return;
            }
        }
        cmp_w(M68K.d[0], 0x94);                         /* LevSel_NoCheat (FixBugs = 0) */
        if (!s1_fixbugs && !flag(M68K_SR_C)) {          /* MOD(fixbugs): any sound */
            cmp_w(M68K.d[0], 0xA0);
            if (flag(M68K_SR_C)) continue;              /* $94-$9F: nothing */
        }
        abi_QueueSound2();                              /* LevSel_PlaySnd */
    }
    add_w(D(0), M68K.d[0]);                             /* LevSel_Level_SS */
    move_w(D(0), m68k_rd16(S1_LevSel_Ptrs + sext_w(M68K.d[0])));
    if (flag(M68K_SR_N)) goto level_select;             /* an empty entry */
    cmp_w(M68K.d[0], 0x0700);                           /* the special stage */
    if (flag(M68K_SR_Z)) {
        wr8_flags(S1_v_gamemode, 0x10);
        m68k_clr16(S1_v_zone);
        ccr_logic(0, 16);
        new_game_counters();
        wr32_flags(S1_v_scorelife, 5000);
        return;
    }
    and_w(D(0), 0x3FFF);                                /* LevSel_Level */
    wr16_flags(S1_v_zone, M68K.d[0]);

play_level:
    wr8_flags(S1_v_gamemode, 0x0C);                     /* id_Level */
    new_game_counters();
    wr8_flags(S1_v_lastspecial, M68K.d[0]);
    wr8_flags(S1_v_emeralds, M68K.d[0]);
    wr32_flags(S1_v_emldlist, M68K.d[0]);
    wr32_flags(S1_v_emldlist + 4, M68K.d[0]);
    wr8_flags(S1_v_continues, M68K.d[0]);
    wr32_flags(S1_v_scorelife, 5000);
    move_b(D(0), 0xE0);                                 /* bgm_Fade */
    abi_QueueSound2();
    return;

goto_demo:
    wr16_flags(S1_v_generictimer, 30);                  /* half a second on Sonic's wag */
    for (;;) {                                          /* GotoDemo_PreDelayLoop */
        wait_vblank_routine(0x04);
        abi_DeformLayers();
        abi_PaletteCycle();
        abi_RunPLC();
        if (scroll_title()) return;
        if (andi_m8_(S1_v_jpadpress1, 0x80)) goto tit_chk_lev_sel;   /* Start: play instead */
        if (!tst16(S1_v_generictimer)) break;
    }
    move_b(D(0), 0xE0);                                 /* bgm_Fade */
    abi_QueueSound2();
    move_w(D(0), m68k_rd16(S1_v_demonum));
    and_w(D(0), 7);
    add_w(D(0), M68K.d[0]);
    move_w(D(0), m68k_rd16(S1_Demo_Levels + sext_w(M68K.d[0])));
    wr16_flags(S1_v_zone, M68K.d[0]);
    add_m16(S1_v_demonum, 1);
    ccr_cmp(m68k_rd16(S1_v_demonum), 4, 16);
    if (!flag(M68K_SR_C)) wr16_flags(S1_v_demonum, 0);
    wr16_flags(S1_f_demo, 1);                           /* GotoDemo_NoReset */
    wr8_flags(S1_v_gamemode, 0x08);                     /* id_Demo */
    cmp_w(M68K.d[0], 0x600);
    if (flag(M68K_SR_Z)) {                              /* the special stage demo */
        wr8_flags(S1_v_gamemode, 0x10);
        m68k_clr16(S1_v_zone);
        ccr_logic(0, 16);
        m68k_clr8(S1_v_lastspecial);
        ccr_logic(0, 8);
    }
    new_game_counters();                                /* GotoDemo_NotSS */
    wr32_flags(S1_v_scorelife, 5000);
}
