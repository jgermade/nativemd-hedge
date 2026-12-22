/*
 * cont.c - the continue screen (s1disasm: sonic.asm GM_Continue; _incObj/80, 81 Continue
 * Screen Elements and Sonic.asm; _inc/HUD Update.asm ContScrCounter; REV01, FixBugs = 0):
 * the countdown, the text, the mini Sonics (one per continue left), Sonic falling in,
 * waiting, and running off when Start is pressed. GM_Continue waits for VBlank: hybrid runs
 * only, as the other game modes. Registers, bus accesses and flags as the original.
 */
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])

#define VDP_DATA 0xC00000u
#define VDP_CTRL 0xC00004u

enum { obID = 0x00, obRender = 0x01, obGfx = 0x02, obMap = 0x04, obX = 0x08, obScreenY = 0x0A,
       obY = 0x0C, obVelX = 0x10, obVelY = 0x12, obInertia = 0x14, obPriority = 0x18,
       obActWid = 0x19, obFrame = 0x1A, obAnim = 0x1C, obRoutine = 0x24, obSubtype = 0x28 };

#define MAP_CONTSCR    0x005062u
#define NEM_TITLECARD  0x039204u
#define NEM_CONTSONIC  0x03B39Au
#define NEM_MINISONIC  0x03B64Au
#define HUD_10         0x01D16Cu

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static bool dbf(int n)
{
    uint16_t c = (uint16_t)(M68K.d[n] - 1);
    M68K.d[n] = set_w(M68K.d[n], c);
    return c != 0xFFFF;
}
static void wr8_flags(uint32_t a, uint32_t v)  { m68k_wr8(a, (uint8_t)v); ccr_logic(v & 0xFF, 8); }
static void wr16_flags(uint32_t a, uint32_t v) { m68k_wr16(a, (uint16_t)v); ccr_logic(v & 0xFFFF, 16); }
static void wr32_flags(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static void move_l(uint32_t *d, uint32_t v) { *d = v; ccr_logic(v, 32); }

/* ---- ContScrCounter: d1 (0-99) as two 8x16 digits at the countdown's tiles -------------- */
void abi_ContScrCounter(void)
{
    wr32_flags(VDP_CTRL, 0x5F800003u);                  /* locVRAM ArtTile_Continue_Number */
    M68K.a[6] = VDP_DATA;
    M68K.a[2] = HUD_10;
    moveq(D(6), 2 - 1);
    moveq(D(4), 0);                                     /* Hud_Write_8x16Digits_WithLeading_Continuous */
    M68K.a[1] = S1_Art_Hud;
    do {
        moveq(D(2), 0);
        move_l(D(3), m68k_rd32(M68K.a[2])); M68K.a[2] += 4;
        for (;;) {                                      /* .finddigit */
            sub_l(D(1), M68K.d[3]);
            if (flag(M68K_SR_C)) break;
            add_w(D(2), 1);
        }
        add_l(D(1), M68K.d[3]);
        lsl_w(D(2), 6);
        M68K.a[3] = M68K.a[1] + sext_w(M68K.d[2]);
        for (int k = 0; k < 16; k++) {
            wr32_flags(M68K.a[6], m68k_rd32(M68K.a[3]));
            M68K.a[3] += 4;
        }
    } while (dbf(6));
}

/* ---- ContScrItem (object $80): the text, the light, the icon; the mini Sonics ------------ */
static void csi_show_mini(uint32_t a0)
{
    ccr_logic(m68k_rd8(a0 + obSubtype), 8);
    if (!flag(M68K_SR_Z)) {                             /* the last one: gone when Sonic runs */
        ccr_cmp(m68k_rd8(S1_v_player + obRoutine), 6, 8);
        if (!flag(M68K_SR_C)) {
            move_b(D(0), m68k_rd8(S1_v_vblank_byte));
            and_b(D(0), 1);
            if (flag(M68K_SR_Z)) {
                uint16_t v = m68k_rd16(S1_v_player + obVelX);
                ccr_logic(v, 16);
                if (v) { abi_DeleteObject(); return; }
                return;
            }
        }
    }
    move_b(D(0), m68k_rd8(S1_v_vblank_byte));          /* .animate */
    and_b(D(0), 0xF);
    if (flag(M68K_SR_Z)) bchg_m8(a0 + obFrame, 0);
    abi_DisplaySprite();
}

void obj_ContScrItem(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_CSI_Index, obRoutine);
    if (t == S1_CSI_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr32_flags(a0 + obMap, MAP_CONTSCR);
        wr16_flags(a0 + obGfx, 0x8500);                 /* ArtTile_Continue_Sonic | Tile_Prio */
        wr8_flags(a0 + obRender, 0);                    /* sprite_cam_screen */
        wr8_flags(a0 + obActWid, 120 / 2);
        wr16_flags(a0 + obX, 0x80 + 320 / 2);
        wr16_flags(a0 + obScreenY, 0x80 + 64);
        wr16_flags(S1_v_rings, 0);
        abi_DisplaySprite();
    } else if (t == S1_CSI_Display) {
        abi_DisplaySprite();
    } else if (t == S1_CSI_MakeMiniSonic) {
        M68K.a[1] = a0;
        M68K.a[2] = S1_CSI_MinSonXPos;
        moveq(D(1), 0);
        move_b(D(1), m68k_rd8(S1_v_continues));
        sub_b(D(1), 1 + 1);
        if (flag(M68K_SR_C)) { abi_DeleteObject(); return; }   /* one continue (this one) */
        moveq(D(3), 1);                                 /* CSI_CreateMiniSonics */
        cmp_b(M68K.d[1], 15 - 1);
        if (!flag(M68K_SR_C)) {                         /* at most 15 */
            moveq(D(3), 0);
            moveq(D(1), 15 - 1);
        }
        move_b(D(2), M68K.d[1]);                        /* .checkEven */
        and_b(D(2), 1);
        do {
            uint32_t a1 = M68K.a[1];
            wr8_flags(a1 + obID, 0x80);                 /* id_ContScrItem */
            wr16_flags(a1 + obX, m68k_rd16(M68K.a[2])); M68K.a[2] += 2;
            ccr_logic(lo_b(M68K.d[2]), 8);              /* tst.b d2: an odd count, 10 px left */
            if (!flag(M68K_SR_Z)) sub_m16(a1 + obX, 10);
            wr16_flags(a1 + obScreenY, 0x80 + 0x50);
            wr8_flags(a1 + obFrame, 6);
            wr8_flags(a1 + obRoutine, 6);
            wr32_flags(a1 + obMap, MAP_CONTSCR);
            wr16_flags(a1 + obGfx, 0x8551);             /* ArtTile_Mini_Sonic | Tile_Prio */
            wr8_flags(a1 + obRender, 0);
            M68K.a[1] += 0x40;
        } while (dbf(1));
        M68K.a[1] -= 0x40;
        wr8_flags(M68K.a[1] + obSubtype, M68K.d[3]);
        csi_show_mini(a0);
    } else if (t == S1_CSI_ShowMiniSonic) {
        csi_show_mini(a0);
    } else {
        jump_routine(t);
    }
}

/* ---- ContSonic (object $81): falls in, waits for Start, runs off --------------------------- */
static void cson_run_right(uint32_t a0)
{
    ccr_cmp(m68k_rd16(a0 + obInertia), 0x40 * 0x20, 16);
    if (flag(M68K_SR_Z)) wr16_flags(a0 + obVelX, 0x1000);
    else add_m16(a0 + obInertia, 0x20);
    abi_SpeedToPos();                                   /* .showRun */
    abi_Sonic_Animate();
    abi_Sonic_LoadGfx();
}

static void cson_animate(uint32_t a0)
{
    ccr_logic(m68k_rd8(S1_v_jpadpress1), 8);
    if (!flag(M68K_SR_N)) {                             /* no Start: tapping his foot */
        M68K.a[1] = S1_Ani_CSon;
        abi_AnimateSprite();
        return;
    }
    addi_m8(a0 + obRoutine, 2);                         /* .continueUsed */
    wr32_flags(a0 + obMap, S1_Map_Sonic);
    wr16_flags(a0 + obGfx, 0x780);                      /* ArtTile_Sonic */
    wr8_flags(a0 + obAnim, 0x1E);                       /* id_Float4 */
    m68k_clr16(a0 + obInertia); ccr_logic(0, 16);
    sub_m16(a0 + obY, 8);
    move_b(D(0), 0xE0);                                 /* bgm_Fade */
    abi_QueueSound2();
    cson_run_right(a0);
}

static void cson_chk_land(uint32_t a0)
{
    ccr_cmp(m68k_rd16(a0 + obY), 0x1A0, 16);
    if (!flag(M68K_SR_Z)) {                             /* CSon_ShowFall */
        abi_SpeedToPos();
        abi_Sonic_Animate();
        abi_Sonic_LoadGfx();
        return;
    }
    addi_m8(a0 + obRoutine, 2);
    m68k_clr16(a0 + obVelY); ccr_logic(0, 16);
    wr32_flags(a0 + obMap, MAP_CONTSCR);
    wr16_flags(a0 + obGfx, 0x8500);                     /* ArtTile_Continue_Sonic | Tile_Prio */
    wr8_flags(a0 + obAnim, 0);
    cson_animate(a0);
}

void obj_ContSonic(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_CSon_Index, obRoutine);
    if (t == S1_CSon_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr16_flags(a0 + obX, 0xA0);
        wr16_flags(a0 + obY, 0xC0);
        wr32_flags(a0 + obMap, S1_Map_Sonic);
        wr16_flags(a0 + obGfx, 0x780);
        wr8_flags(a0 + obRender, 4);                    /* sprite_cam_field */
        wr8_flags(a0 + obPriority, 2);
        wr8_flags(a0 + obAnim, 0x1D);                   /* id_Float3 */
        wr16_flags(a0 + obVelY, 0x400);
        cson_chk_land(a0);
    } else if (t == S1_CSon_ChkLand) {
        cson_chk_land(a0);
    } else if (t == S1_CSon_Animate) {
        cson_animate(a0);
    } else if (t == S1_CSon_RunRight) {
        cson_run_right(a0);
    } else {
        call_routine(t);                                /* jsr CSon_Index(pc,d1.w) */
    }
    abi_DisplaySprite();
}

/* ======================================================================================
 * GM_Continue
 * ====================================================================================== */

static void display(bool on)                           /* enable_display / disable_display */
{
    move_w(D(0), m68k_rd16(S1_v_vdp_buffer1));
    if (on) move_b(D(0), lo_b(M68K.d[0]) | 0x40);
    else and_b(D(0), 0xBF);
    wr16_flags(VDP_CTRL, M68K.d[0]);
}

static void divu_w(uint32_t *d, uint16_t s)            /* divu.w #s,d (d's high word as it is) */
{
    uint32_t n = *d, q = n / s, r = n % s;
    if (q > 0xFFFF) {                                   /* overflow: d unchanged */
        ccr_set(M68K_SR_V, true);
        ccr_set(M68K_SR_N, true);
        ccr_set(M68K_SR_C, false);
        return;
    }
    *d = q | r << 16;
    ccr_logic(q, 16);
}

void abi_GM_Continue(void)
{
    abi_PaletteFadeOut();
    M68K.sr = 0x2700;                                   /* disable_ints */
    display(false);
    M68K.a[6] = VDP_CTRL;
    wr16_flags(M68K.a[6], 0x8004);                      /* 8-colour mode */
    wr16_flags(M68K.a[6], 0x8700);                      /* background colour 0 */
    abi_ClearScreen();
    M68K.a[1] = sext_w(S1_v_player & 0xFFFF);           /* clearRAM v_objspace */
    moveq(D(0), 0);
    move_w(D(1), 0x2000 / 4 - 1);
    do { wr32_flags(M68K.a[1], M68K.d[0]); M68K.a[1] += 4; } while (dbf(1));
    wr32_flags(VDP_CTRL, 0x70000002u);                  /* ArtTile_Title_Card */
    M68K.a[0] = NEM_TITLECARD;
    abi_NemDec();
    wr32_flags(VDP_CTRL, 0x60000002u);                  /* ArtTile_Continue_Sonic */
    M68K.a[0] = NEM_CONTSONIC;
    abi_NemDec();
    wr32_flags(VDP_CTRL, 0x6A200002u);                  /* ArtTile_Mini_Sonic */
    M68K.a[0] = NEM_MINISONIC;
    abi_NemDec();
    moveq(D(1), 10);
    abi_ContScrCounter();
    moveq(D(0), 0x12);                                  /* palid_Continue */
    abi_PalLoad_Fade();
    move_b(D(0), 0x90);                                 /* bgm_Continue */
    abi_QueueSound1();
    wr16_flags(S1_v_generictimer, 11 * 60 - 1);
    m68k_clr32(S1_v_screenposx); ccr_logic(0, 32);
    wr32_flags(S1_v_screenposy, 0x1000000u);
    wr8_flags(S1_v_player, 0x81);                       /* id_ContSonic */
    wr8_flags(0xFFD040u, 0x80);                         /* v_continuetext: id_ContScrItem */
    wr8_flags(0xFFD080u, 0x80);                         /* v_continuelight */
    wr8_flags(0xFFD080u + obPriority, 3);
    wr8_flags(0xFFD080u + obFrame, 4);
    wr8_flags(0xFFD0C0u, 0x80);                         /* v_continueicon */
    wr8_flags(0xFFD0C0u + obRoutine, 4);
    abi_ExecuteObjects();
    abi_BuildSprites();
    display(true);
    abi_PaletteFadeIn();
    for (;;) {                                          /* Cont_MainLoop */
        wr8_flags(S1_v_vblank_routine, 0x16);           /* id_VBlank_Continue */
        abi_WaitForVBlank();
        ccr_cmp(m68k_rd8(S1_v_player + obRoutine), 6, 8);
        if (flag(M68K_SR_C)) {                          /* still counting down */
            M68K.sr = 0x2700;
            move_w(D(1), m68k_rd16(S1_v_generictimer));
            divu_w(D(1), 60);
            M68K.d[1] &= 0xF; ccr_logic(M68K.d[1], 32);
            abi_ContScrCounter();
            M68K.sr = 0x2300;
        }
        abi_ExecuteObjects();                           /* Cont_NoCountdown */
        abi_BuildSprites();
        ccr_cmp(m68k_rd16(S1_v_player + obX), 320 + 64, 16);
        if (!flag(M68K_SR_C)) break;                    /* Sonic ran off: Cont_GotoLevel */
        ccr_cmp(m68k_rd8(S1_v_player + obRoutine), 6, 8);
        if (!flag(M68K_SR_C)) continue;
        uint16_t t = m68k_rd16(S1_v_generictimer);
        ccr_logic(t, 16);
        if (t) continue;
        wr8_flags(S1_v_gamemode, 0x00);                 /* id_Sega */
        return;
    }
    wr8_flags(S1_v_gamemode, 0x0C);                     /* id_Level */
    wr8_flags(S1_v_lives, 3);
    moveq(D(0), 0);
    wr16_flags(S1_v_rings, M68K.d[0]);
    wr32_flags(S1_v_time, M68K.d[0]);
    wr32_flags(S1_v_score, M68K.d[0]);
    wr8_flags(S1_v_lastlamp, M68K.d[0]);
    subi_m8(S1_v_continues, 1);
}
