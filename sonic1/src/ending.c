/*
 * ending.c - the ending sequence (s1disasm: sonic.asm GM_Ending, End_MoveSonic; _incObj/87,
 * 88, 89 Ending Sequence Sonic, Emeralds, Logo.asm; REV01, FixBugs = 0, UnusedOptimization
 * = 0): Sonic runs into the ending's Green Hill, stops; with all six emeralds they spin
 * around him, the screen whitens and the flowers bloom; then the logo, then the credits.
 * GM_Ending waits for VBlank: hybrid runs only, as the other game modes. Registers, bus
 * accesses and flags as the original.
 */
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])

#define VDP_DATA 0xC00000u
#define VDP_CTRL 0xC00004u

enum { obID = 0x00, obRender = 0x01, obGfx = 0x02, obMap = 0x04, obX = 0x08, obScreenY = 0x0A,
       obY = 0x0C, obInertia = 0x14, obPriority = 0x18, obFrame = 0x1A, obAnim = 0x1C,
       obTimeFrame = 0x1E, obStatus = 0x22, obRoutine = 0x24, ob2ndRout = 0x25, obAngle = 0x26 };
enum { eson_time = 0x30, echa_origX = 0x38, echa_origY = 0x3A, echa_radius = 0x3C, echa_angle = 0x3E,
       esth_time = 0x30 };

#define MAP_ESON        0x00568Eu
#define MAP_ECHA        0x005788u
#define MAP_ESTH        0x0057C0u
#define V_ENDEMERALDS   0xFFD400u                       /* also v_endlogo */
#define V_SONICEND      0xFFF7D7u
#define F_LOCKCTRL      0xFFF7CCu
#define F_PLAYERCTRL    0xFFF7C8u
#define KOS_ENDFLOWERS  0x061822u
#define COL_GHZ         0x064A00u
#define V_COLLINDEX     0xFFF796u
#define V_CREDITSNUM    0xFFFFF4u
enum { ID_ENDING = 0x18, ID_CREDITS = 0x1C };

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
static uint16_t tst16(uint32_t a) { uint16_t v = m68k_rd16(a); ccr_logic(v, 16); return v; }

/* ---- EndSonic (object $87) ----------------------------------------------------------------- */
static void eson_animate(void)
{
    M68K.a[1] = S1_Ani_ESon;
    abi_AnimateSprite();
}

static void eson_setup(uint32_t a0, uint8_t frame)     /* the ending Sonic's art and mappings */
{
    addi_m8(a0 + ob2ndRout, 2);
    wr32_flags(a0 + obMap, MAP_ESON);
    wr16_flags(a0 + obGfx, 0x3E1);                      /* ArtTile_Ending_Sonic */
    wr8_flags(a0 + obRender, 4);                        /* sprite_cam_field */
    m68k_clr8(a0 + obStatus); ccr_logic(0, 8);
    wr8_flags(a0 + obPriority, 2);
    wr8_flags(a0 + obFrame, frame);
}

static bool eson_timer(uint32_t a0)                    /* subq.w #1,eson_time(a0); bne .return */
{
    sub_m16(a0 + eson_time, 1);
    return flag(M68K_SR_Z);
}

static void eson_make_emeralds(uint32_t a0)
{
    if (!eson_timer(a0)) return;
    addi_m8(a0 + ob2ndRout, 2);
    wr16_flags(a0 + obAnim, (0 << 8) + 1);
    wr8_flags(V_ENDEMERALDS, 0x88);                     /* id_EndChaos */
}

void obj_EndSonic(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_ESon_Index, ob2ndRout);
    if (t == S1_ESon_Main) {
        ccr_cmp(m68k_rd8(S1_v_emeralds), 6, 8);
        if (!flag(M68K_SR_Z)) {                         /* the bad ending: wait, then the logo */
            uint8_t v = m68k_rd8(a0 + ob2ndRout);
            ccr_add(v, 0x10, 8);
            m68k_wr8(a0 + ob2ndRout, (uint8_t)(v + 0x10));
            wr16_flags(a0 + eson_time, 3 * 60 + 36);
        } else {                                        /* ESon_GoodEnding */
            eson_setup(a0, 0);
            wr16_flags(a0 + eson_time, 1 * 60 + 20);
            eson_make_emeralds(a0);
        }
    } else if (t == S1_ESon_MakeEmeralds) {
        eson_make_emeralds(a0);
    } else if (t == S1_ESon_Animate) {
        eson_animate();
    } else if (t == S1_ESon_LookUp) {
        ccr_cmp(m68k_rd16(V_ENDEMERALDS + echa_radius), 0x20 * 0x100, 16);
        if (flag(M68K_SR_Z)) {                          /* the emeralds at their widest */
            wr16_flags(S1_f_restart, 1);
            wr16_flags(a0 + eson_time, 1 * 60 + 30);
            addi_m8(a0 + ob2ndRout, 2);
        }
    } else if (t == S1_ESon_DeleteEmeralds) {
        if (eson_timer(a0)) {
            M68K.a[1] = sext_w(V_ENDEMERALDS & 0xFFFF);
            move_w(D(1), 0x400 / 4 - 1);
            do { m68k_clr32(M68K.a[1]); ccr_logic(0, 32); M68K.a[1] += 4; } while (dbf(1));
            wr16_flags(S1_f_restart, 1);
            addi_m8(a0 + ob2ndRout, 2);
            wr8_flags(a0 + obAnim, 1);
            wr16_flags(a0 + eson_time, 1 * 60);
        }
    } else if (t == S1_ESon_MakeLogo) {
        if (eson_timer(a0)) {
            addi_m8(a0 + ob2ndRout, 2);
            wr16_flags(a0 + eson_time, 3 * 60);
            wr8_flags(a0 + obAnim, 2);
            wr8_flags(V_ENDEMERALDS, 0x89);             /* v_endlogo: id_EndSTH */
        }
    } else if (t == S1_ESon_BadEnding) {
        if (eson_timer(a0)) {
            eson_setup(a0, 5);
            wr8_flags(a0 + obAnim, 2);
            wr8_flags(V_ENDEMERALDS, 0x89);
            eson_animate();
        }
    } else {
        call_routine(t);                                /* jsr ESon_Index(pc,d1.w) */
    }
    abi_DisplaySprite();
}

/* ---- EndChaos (object $88): six emeralds spinning out around Sonic and rising -------------- */
static void echa_move(uint32_t a0)
{
    move_w(D(0), m68k_rd16(a0 + echa_angle));
    add_m16(a0 + obAngle, lo_w(M68K.d[0]));
    move_b(D(0), m68k_rd8(a0 + obAngle));
    abi_CalcSine();
    moveq(D(4), 0);
    move_b(D(4), m68k_rd8(a0 + echa_radius));
    muls_w(D(1), (int16_t)lo_w(M68K.d[4]));
    asr_l(D(1), 8);
    muls_w(D(0), (int16_t)lo_w(M68K.d[4]));
    asr_l(D(0), 8);
    add_w(D(1), m68k_rd16(a0 + echa_origX));
    add_w(D(0), m68k_rd16(a0 + echa_origY));
    wr16_flags(a0 + obX, M68K.d[1]);
    wr16_flags(a0 + obY, M68K.d[0]);
    ccr_cmp(m68k_rd16(a0 + echa_radius), 0x20 * 0x100, 16);   /* ECha_Expand */
    if (!flag(M68K_SR_Z)) add_m16(a0 + echa_radius, 0x20);
    ccr_cmp(m68k_rd16(a0 + echa_angle), 0x20 * 0x100, 16);    /* ECha_Rotate */
    if (!flag(M68K_SR_Z)) add_m16(a0 + echa_angle, 0x20);
    ccr_cmp(m68k_rd16(a0 + echa_origY), 0x140, 16);           /* ECha_Rise */
    if (!flag(M68K_SR_Z)) sub_m16(a0 + echa_origY, 1);
}

void obj_EndChaos(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_ECha_Index, obRoutine);
    if (t == S1_ECha_Main) {
        ccr_cmp(m68k_rd8(S1_v_player + obFrame), 2, 8);
        if (!flag(M68K_SR_Z)) return;                   /* addq.l #4,sp: not even displayed */
        wr16_flags(a0 + obX, m68k_rd16(S1_v_player + obX));   /* ECha_CreateEms */
        wr16_flags(a0 + obY, m68k_rd16(S1_v_player + obY));
        M68K.a[1] = a0;
        moveq(D(3), 0);
        moveq(D(2), 1);
        moveq(D(1), 6 - 1);
        do {
            uint32_t a1 = M68K.a[1];
            wr8_flags(a1 + obID, 0x88);
            addi_m8(a1 + obRoutine, 2);
            wr32_flags(a1 + obMap, MAP_ECHA);
            wr16_flags(a1 + obGfx, 0x3C5);              /* ArtTile_Ending_Emeralds */
            wr8_flags(a1 + obRender, 4);
            wr8_flags(a1 + obPriority, 1);
            wr16_flags(a1 + echa_origX, m68k_rd16(a0 + obX));
            wr16_flags(a1 + echa_origY, m68k_rd16(a0 + obY));
            wr8_flags(a1 + obAnim, M68K.d[2]);
            wr8_flags(a1 + obFrame, M68K.d[2]);
            add_b(D(2), 1);
            wr8_flags(a1 + obAngle, M68K.d[3]);
            add_b(D(3), 0x100 / 6);
            M68K.a[1] += 0x40;
        } while (dbf(1));
        echa_move(a0);
    } else if (t == S1_ECha_Move) {
        echa_move(a0);
    } else {
        call_routine(t);
    }
    abi_DisplaySprite();
}

/* ---- EndSTH (object $89): "SONIC THE HEDGEHOG" slides in; five seconds, then the credits --- */
static void esth_goto_credits(uint32_t a0)
{
    sub_m16(a0 + esth_time, 1);
    if (flag(M68K_SR_N)) wr8_flags(S1_v_gamemode, ID_CREDITS);
}

static void esth_move(uint32_t a0)
{
    ccr_cmp(m68k_rd16(a0 + obX), 0x80 + 0x40, 16);
    if (!flag(M68K_SR_Z)) { add_m16(a0 + obX, 0x10); return; }
    addi_m8(a0 + obRoutine, 2);                         /* ESth_Delay */
    wr16_flags(a0 + esth_time, 5 * 60);                 /* REV01 */
    esth_goto_credits(a0);
}

void obj_EndSTH(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_ESth_Index, obRoutine);
    if (t == S1_ESth_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr16_flags(a0 + obX, (uint16_t)(0x80 - 0xA0));
        wr16_flags(a0 + obScreenY, 0x80 + 0x58);
        wr32_flags(a0 + obMap, MAP_ESTH);
        wr16_flags(a0 + obGfx, 0x5C5);                  /* ArtTile_Ending_STH */
        wr8_flags(a0 + obRender, 0);                    /* sprite_cam_screen */
        wr8_flags(a0 + obPriority, 0);
        esth_move(a0);
    } else if (t == S1_ESth_Move) {
        esth_move(a0);
    } else if (t == S1_ESth_GotoCredits) {
        esth_goto_credits(a0);
    } else {
        call_routine(t);
    }
    abi_DisplaySprite();                                /* REV01: jsr, then DisplaySprite */
}

/* ---- End_MoveSonic: run right to the middle, stop, become the ending Sonic ------------------ */
void abi_End_MoveSonic(void)
{
    move_b(D(0), m68k_rd8(V_SONICEND));
    if (flag(M68K_SR_Z)) {
        ccr_cmp(m68k_rd16(S1_v_player + obX), 320 / 2 - 16, 16);
        if (!flag(M68K_SR_C)) return;
        addi_m8(V_SONICEND, 2);
        wr8_flags(F_LOCKCTRL, 1);
        wr16_flags(S1_v_jpadhold2, 0x08 << 8);          /* btnR held */
        return;
    }
    sub_b(D(0), 2);                                     /* End_MoveSon2 */
    if (flag(M68K_SR_Z)) {
        ccr_cmp(m68k_rd16(S1_v_player + obX), 320 / 2, 16);
        if (flag(M68K_SR_C)) return;
        addi_m8(V_SONICEND, 2);
        moveq(D(0), 0);
        wr8_flags(F_LOCKCTRL, M68K.d[0]);
        wr16_flags(S1_v_jpadhold2, M68K.d[0]);
        wr16_flags(S1_v_player + obInertia, M68K.d[0]);
        wr8_flags(F_PLAYERCTRL, 0x81);
        wr8_flags(S1_v_player + obFrame, 3);            /* fr_Wait2 */
        wr16_flags(S1_v_player + obAnim, (5 << 8) + 5); /* id_Wait, not restarted */
        wr8_flags(S1_v_player + obTimeFrame, 3);
        return;
    }
    sub_b(D(0), 2);                                     /* End_MoveSon3 */
    if (!flag(M68K_SR_Z)) return;
    addi_m8(V_SONICEND, 2);
    wr16_flags(S1_v_player + obX, 320 / 2);
    wr8_flags(S1_v_player, 0x87);                       /* id_EndSonic */
    m68k_clr16(S1_v_player + obRoutine); ccr_logic(0, 16);
}

/* ======================================================================================
 * GM_Ending
 * ====================================================================================== */

static void clear_ram(uint32_t start, uint16_t longs)  /* clearRAM */
{
    M68K.a[1] = sext_w(start & 0xFFFF);
    moveq(D(0), 0);
    move_w(D(1), longs - 1u);
    do { wr32_flags(M68K.a[1], M68K.d[0]); M68K.a[1] += 4; } while (dbf(1));
}

static void display(bool on)                           /* enable_display / disable_display */
{
    move_w(D(0), m68k_rd16(S1_v_vdp_buffer1));
    if (on) move_b(D(0), lo_b(M68K.d[0]) | 0x40);
    else and_b(D(0), 0xBF);
    wr16_flags(VDP_CTRL, M68K.d[0]);
}

static void end_frame(void)                            /* the frame both loops share, up to ObjPosLoad */
{
    abi_PauseGame();
    wr8_flags(S1_v_vblank_routine, 0x18);               /* id_VBlank_Ending */
    abi_WaitForVBlank();
    add_m16(S1_v_framecount, 1);
    abi_End_MoveSonic();
    abi_ExecuteObjects();
    abi_DeformLayers();
    abi_BuildSprites();
    abi_ObjPosLoad();
}

void abi_GM_Ending(void)
{
    move_b(D(0), 0xE4);                                 /* bgm_Stop */
    abi_QueueSound2();
    abi_PaletteFadeOut();
    clear_ram(S1_v_player, 0x2000 / 4);                 /* v_objspace */
    clear_ram(0xFFF628u, 0x58 / 4);                     /* v_misc_variables */
    clear_ram(0xFFF700u, 0x100 / 4);                    /* v_levelvariables */
    clear_ram(0xFFFE60u, 0x120 / 4);                    /* v_timingandscreenvariables */
    M68K.sr = 0x2700;
    display(false);
    abi_ClearScreen();
    M68K.a[6] = VDP_CTRL;
    wr16_flags(M68K.a[6], 0x8B03);                      /* line scroll */
    wr16_flags(M68K.a[6], 0x8230);
    wr16_flags(M68K.a[6], 0x8407);
    wr16_flags(M68K.a[6], 0x857C);                      /* sprites at $F800 */
    wr16_flags(M68K.a[6], 0x9001);
    wr16_flags(M68K.a[6], 0x8004);
    wr16_flags(M68K.a[6], 0x8720);                      /* background colour: line 2, 0 */
    wr16_flags(S1_v_hblank_hreg, 0x8ADF);
    wr16_flags(M68K.a[6], m68k_rd16(S1_v_hblank_hreg));
    wr16_flags(0xFFFE14u, 30);                          /* v_air */
    wr16_flags(S1_v_zone, 0x0600);                      /* id_EndZ_good */
    ccr_cmp(m68k_rd8(S1_v_emeralds), 6, 8);
    if (!flag(M68K_SR_Z)) wr16_flags(S1_v_zone, 0x0601);   /* id_EndZ_bad */
    moveq(D(0), 0x1C);                                  /* End_LoadData: plcid_Ending */
    abi_QuickPLC();
    abi_Hud_Base();
    abi_LevelSizeLoad();
    abi_DeformLayers();
    bset_m8(S1_v_fg_scroll_flags, 2);
    abi_LevelDataLoad();
    abi_LoadTilesFromStart();
    wr32_flags(V_COLLINDEX, COL_GHZ);
    M68K.sr = 0x2300;
    M68K.a[0] = KOS_ENDFLOWERS;
    M68K.a[1] = 0xFFFF9400u;                            /* v_256x256_def + $4A * chunk_size */
    abi_KosDec();
    moveq(D(0), 3);                                     /* palid_Sonic */
    abi_PalLoad_Fade();
    move_w(D(0), 0x8B);                                 /* bgm_Ending */
    abi_QueueSound1();
    if ((!s1_fixbugs || m68k_rd8(S1_f_debugcheat)) &&       /* MOD(fixbugs): the debug cheat needed */
        btst(m68k_rd8(S1_v_jpadhold1), 6))              /* FixBugs = 0: A alone, no cheat needed */
        wr8_flags(S1_f_debugmode, 1);
    wr8_flags(S1_v_player, 0x01);                       /* End_LoadSonic: id_SonicPlayer */
    bset_m8(S1_v_player + obStatus, 0);
    wr8_flags(F_LOCKCTRL, 1);
    wr16_flags(S1_v_jpadhold2, 0x04 << 8);              /* btnL held */
    wr16_flags(S1_v_player + obInertia, (uint16_t)-0x800);
    wr8_flags(0xFFD040u, 0x21);                         /* v_hud: id_HUD */
    abi_ObjPosLoad();
    abi_ExecuteObjects();
    abi_BuildSprites();
    moveq(D(0), 0);
    wr16_flags(S1_v_rings, M68K.d[0]);
    wr32_flags(S1_v_time, M68K.d[0]);
    wr8_flags(S1_v_lifecount, M68K.d[0]);
    wr8_flags(0xFFFE2Cu, M68K.d[0]);                    /* v_shield */
    wr8_flags(0xFFFE2Du, M68K.d[0]);                    /* v_invinc */
    wr8_flags(0xFFFE2Eu, M68K.d[0]);                    /* v_shoes */
    wr8_flags(0xFFFE2Fu, M68K.d[0]);                    /* v_unused1 */
    wr16_flags(S1_v_debuguse, M68K.d[0]);
    wr16_flags(S1_f_restart, M68K.d[0]);
    wr16_flags(S1_v_framecount, M68K.d[0]);
    abi_OscillateNumInit();
    wr8_flags(S1_f_scorecount, 1);
    wr8_flags(0xFFFE1Du, 1);                            /* f_ringcount */
    wr8_flags(0xFFFE1Eu, 0);                            /* f_timecount */
    wr16_flags(S1_v_generictimer, 1800);
    wr8_flags(S1_v_vblank_routine, 0x18);
    abi_WaitForVBlank();
    display(true);
    wr16_flags(S1_v_pfade_start, 0x003F);
    abi_PaletteFadeIn();
    for (;;) {
        end_frame();                                    /* End_MainLoop */
        abi_PaletteCycle();
        abi_OscillateNumDo();
        abi_SynchroAnimate();
        ccr_cmp(m68k_rd8(S1_v_gamemode), ID_ENDING, 8);
        if (!flag(M68K_SR_Z)) {                         /* End_GoToCredits */
        go_to_credits:
            wr8_flags(S1_v_gamemode, ID_CREDITS);
            move_b(D(0), 0x91);                         /* bgm_Credits */
            abi_QueueSound2();
            wr16_flags(V_CREDITSNUM, 0);
            return;
        }
        if (!tst16(S1_f_restart)) continue;             /* End_ChkEmerald */
        m68k_clr16(S1_f_restart); ccr_logic(0, 16);
        wr16_flags(S1_v_pfade_start, 0x003F);
        m68k_clr16(S1_v_palchgspeed); ccr_logic(0, 16);
        do {                                            /* End_AllEmlds: the slow white-out */
            end_frame();
            abi_OscillateNumDo();
            abi_SynchroAnimate();
            sub_m16(S1_v_palchgspeed, 1);
            if (flag(M68K_SR_N)) {
                wr16_flags(S1_v_palchgspeed, 2);
                abi_WhiteOut_ToWhite();
            }
            if (s1_fixbugs) {                           /* MOD(fixbugs): Sonic dead: the credits */
                ccr_cmp(m68k_rd8(S1_v_player + obRoutine), 6, 8);
                if (!flag(M68K_SR_C)) goto go_to_credits;
            }
        } while (!tst16(S1_f_restart));                 /* End_SlowFade */
        m68k_clr16(S1_f_restart); ccr_logic(0, 16);
        wr16_flags(0xFFFFA480u, 0x2E2F);                /* v_lvllayout_fg + layout_row: the flowers */
        M68K.a[5] = VDP_CTRL;
        M68K.a[6] = VDP_DATA;
        M68K.a[3] = sext_w(S1_v_screenposx & 0xFFFF);
        M68K.a[4] = 0xFFFFA400u;                        /* v_lvllayout_fg */
        move_w(D(2), 0x4000);
        abi_DrawChunks();
        moveq(D(0), 0x13);                              /* palid_Ending */
        abi_PalLoad_Fade();
        abi_PaletteWhiteIn();
    }
}
