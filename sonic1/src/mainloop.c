/*
 * mainloop.c - the level's frame loop (s1disasm: sonic.asm Level_MainLoop to Level_FDLoop,
 * WaitForVBlank; _inc/PauseGame.asm, _inc/MoveSonicInDemo.asm; REV01, FixBugs = 0).
 *
 * WaitForVBlank's busy loop is the game's wait point: it becomes wait_until (contract,
 * section 5). Level_MainLoop never returns to its caller except when the game mode changes
 * (rts to MainGameLoop); a level restart jumps back to GM_Level, which falls into
 * Level_MainLoop again: here a loop (GM_Level's set-up, then the frame loop, again while the
 * frame loop ends in a restart), so the C stack does not grow with every restart. Neither a
 * wait nor a loop that does not return fits a routine suite: those paths are checked by the
 * hybrid full runs (with and without C), the routine suites check the paths that return
 * without waiting. GM_Level (s1disasm: sonic.asm GM_Level to Level_StartGame) waits too
 * (the fades, the title cards, four VBlanks): hybrid runs only. LZWaterFeatures is in
 * lzwater.c.
 */
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])

enum { obRoutine = 0x24 };
enum { ID_SEGA = 0x00, ID_TITLE = 0x04, ID_DEMO = 0x08, ID_LEVEL = 0x0C, ID_SPECIAL = 0x10,
       ID_CREDITS = 0x1C };
enum { BIT_B = 4, BIT_C = 5, BIT_A = 6, BIT_START = 7 };

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static void wr8_flags(uint32_t a, uint32_t v)  { m68k_wr8(a, (uint8_t)v); ccr_logic(v, 8); }
static void wr16_flags(uint32_t a, uint32_t v) { m68k_wr16(a, (uint16_t)v); ccr_logic(v, 16); }
static uint8_t tst8(uint32_t a)   { uint8_t v = m68k_rd8(a); ccr_logic(v, 8); return v; }
static uint16_t tst16(uint32_t a) { uint16_t v = m68k_rd16(a); ccr_logic(v, 16); return v; }
static bool is_mode(uint8_t id) { ccr_cmp(m68k_rd8(S1_v_gamemode), id, 8); return flag(M68K_SR_Z); }

/* ---- WaitForVBlank: interrupts on, then wait until VBlank has run its routine ----------- */
static bool vblank_done(void *user)
{
    (void)user;
    return m68k_rd8(S1_v_vblank_routine) == 0;         /* tst.b (v_vblank_routine).w */
}

void abi_WaitForVBlank(void)
{
    M68K.sr = 0x2300;                                   /* enable_ints: move.w #$2300,sr */
    wait_until(vblank_done, NULL);                      /* .wait: tst.b / bne.s .wait */
    s1_read_joypads_pending();                          /* MOD(input-early): VBlank's read, here (also
                                                          * the last one deferred after it is turned off) */
    ccr_logic(0, 8);
}

/* ---- MoveSonicInDemo: demo buttons from the demo data ----------------------------------- */
void abi_MoveSonicInDemo(void)
{
    uint16_t demo = tst16(S1_f_demo);
    if (!demo) return;
    if (tst8(S1_v_jpadhold1) & 0x80) {                  /* Start held: quit, except credits */
        if (!(tst16(S1_f_demo) & 0x8000)) wr8_flags(S1_v_gamemode, ID_TITLE);
    }
    M68K.a[1] = S1_DemoDataPtr;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(S1_v_zone));
    if (is_mode(ID_SPECIAL)) moveq(D(0), 6);
    lsl_w(D(0), 2);
    M68K.a[1] = m68k_rd32(M68K.a[1] + sext_w(lo_w(M68K.d[0])));
    if (tst16(S1_f_demo) & 0x8000) {                    /* ending sequence demos */
        M68K.a[1] = S1_DemoEndDataPtr;
        move_w(D(0), m68k_rd16(S1_v_creditsnum));
        sub_w(D(0), 1);
        lsl_w(D(0), 2);
        M68K.a[1] = m68k_rd32(M68K.a[1] + sext_w(lo_w(M68K.d[0])));
    }
    move_w(D(0), m68k_rd16(S1_v_btnpushtime1));
    M68K.a[1] += sext_w(lo_w(M68K.d[0]));
    move_b(D(0), m68k_rd8(M68K.a[1]));
    M68K.a[0] = sext_w(S1_v_jpadhold1 & 0xFFFF);
    move_b(D(1), M68K.d[0]);
    if (s1_fixbugs) move_b(D(2), m68k_rd8(M68K.a[0] + 2));   /* MOD(fixbugs): v_jpadhold2 */
    else moveq(D(2), 0);                                /* REV01 (FixBugs = 0) */
    move_b(D(0), lo_b(M68K.d[0]) ^ lo_b(M68K.d[2]));    /* eor.b d2,d0 */
    wr8_flags(M68K.a[0]++, M68K.d[1]);
    move_b(D(0), lo_b(M68K.d[0]) & lo_b(M68K.d[1]));    /* and.b d1,d0 */
    wr8_flags(M68K.a[0]++, M68K.d[0]);
    subi_m8(S1_v_btnpushtime2, 1);
    if (!flag(M68K_SR_C)) return;
    wr8_flags(S1_v_btnpushtime2, m68k_rd8(M68K.a[1] + 3));
    add_m16(S1_v_btnpushtime1, 2);
}

/* ---- PauseGame: Start pauses; while paused, Start resumes (slow motion with the cheat) --- */
void abi_PauseGame(void)
{
    if (!tst8(S1_v_lives)) { wr16_flags(S1_f_pause, 0); return; }   /* no pausing at game over */
    if (!tst16(S1_f_pause)) {
        if (!btst(m68k_rd8(S1_v_jpadpress1), BIT_START)) return;
    }
    wr16_flags(S1_f_pause, 1);
    wr8_flags(S1_f_pausemusic, 1);
    for (;;) {                                          /* .pauseLoop */
        wr8_flags(S1_v_vblank_routine, 0x10);           /* id_VBlank_Paused */
        abi_WaitForVBlank();
        if (tst8(S1_f_slomocheat)) {
            if (btst(m68k_rd8(S1_v_jpadpress1), BIT_A)) {
                wr8_flags(S1_v_gamemode, ID_TITLE);     /* A: back to the title screen */
                break;
            }
            if (btst(m68k_rd8(S1_v_jpadhold1), BIT_B) || btst(m68k_rd8(S1_v_jpadpress1), BIT_C)) {
                wr16_flags(S1_f_pause, 1);              /* slow motion: paused again next frame */
                wr8_flags(S1_f_pausemusic, 0x80);
                return;
            }
        }
        if (btst(m68k_rd8(S1_v_jpadpress1), BIT_START)) break;
    }
    wr8_flags(S1_f_pausemusic, 0x80);                   /* .unpauseMusic */
    wr16_flags(S1_f_pause, 0);
}

/* ---- Level_MainLoop ---------------------------------------------------------------------- */
static void level_fade_demo(void)   /* Level_FadeDemo / Level_FDLoop: one second of fade-out */
{
    wr16_flags(S1_v_generictimer, 60);
    wr16_flags(S1_v_pfade_start, 0x003F);
    m68k_clr16(S1_v_palchgspeed);
    ccr_logic(0, 16);
    do {
        wr8_flags(S1_v_vblank_routine, 0x08);
        abi_WaitForVBlank();
        abi_MoveSonicInDemo();
        abi_ExecuteObjects();
        abi_BuildSprites();
        abi_ObjPosLoad();
        sub_m16(S1_v_palchgspeed, 1);
        if (flag(M68K_SR_N)) {
            wr16_flags(S1_v_palchgspeed, 2);
            call_routine(S1_FadeOut_ToBlack);
        }
    } while (tst16(S1_v_generictimer));
}

static bool dbf(int n)
{
    uint16_t c = (uint16_t)(M68K.d[n] - 1);
    M68K.d[n] = set_w(M68K.d[n], c);
    return c != 0xFFFF;
}

/* Savestates (nativemd's nmd_game.resume): true while the frame loop waits in its
 * WaitForVBlank, the one point a saved level is resumed from (Level_MainLoop_Resume). */
static bool at_resume_point;

/* The frame loop; true: the level restarts (REV01: at once, back to GM_Level). resumed: a
 * savestate loaded at the loop's wait: its first iteration starts after the wait. */
static bool level_main_loop(bool resumed)
{
    for (;;) {
        if (resumed) {                                  /* the end of WaitForVBlank */
            resumed = false;
            at_resume_point = false;
            s1_read_joypads_pending();
            ccr_logic(0, 8);
        } else {
            abi_PauseGame();
            wr8_flags(S1_v_vblank_routine, 0x08);       /* id_VBlank_Levels */
            at_resume_point = true;
            abi_WaitForVBlank();
            at_resume_point = false;
        }
        add_m16(S1_v_framecount, 1);
        abi_MoveSonicInDemo();
        abi_LZWaterFeatures();
        abi_ExecuteObjects();
        if (tst16(S1_f_restart)) {                      /* REV01: restart at once */
            if (s1_fixbugs) goto check_restart;         /* MOD(fixbugs): Level_CheckRestart */
            return true;                                /* bne.w GM_Level */
        }
        bool scroll = tst16(S1_v_debuguse) != 0;
        if (!scroll) {
            ccr_cmp(m68k_rd8(S1_v_player + obRoutine), 6, 8);
            scroll = flag(M68K_SR_C);                   /* not dying */
        }
        if (scroll) abi_DeformLayers();
        abi_BuildSprites();
        abi_ObjPosLoad();
        abi_PaletteCycle();
        call_routine(S1_RunPLC);
        abi_OscillateNumDo();
        abi_SynchroAnimate();
        abi_SignpostArtLoad();
    check_restart:
        if (!is_mode(ID_DEMO)) {                        /* Level_CheckRestart */
            if (s1_fixbugs && tst16(S1_f_restart)) return true;   /* MOD(fixbugs) */
            if (is_mode(ID_LEVEL)) continue;
            return false;                               /* game mode changed */
        }
        bool end = tst16(S1_f_restart) || !tst16(S1_v_generictimer);   /* Level_ChkDemo */
        if (!end) {
            if (is_mode(ID_DEMO)) continue;
            wr8_flags(S1_v_gamemode, ID_SEGA);
            return false;
        }
        if (is_mode(ID_DEMO)) {                         /* Level_EndDemo */
            wr8_flags(S1_v_gamemode, ID_SEGA);
            if (tst16(S1_f_demo) & 0x8000) wr8_flags(S1_v_gamemode, ID_CREDITS);
        }
        level_fade_demo();
        return false;
    }
}

/* ---- GM_Level: the level start ----------------------------------------------------------- */
enum {
    obX = 0x08, card_mainX = 0x30, id_TitleCard = 0x34, id_SonicPlayer = 0x01, id_HUD = 0x21,
    id_WaterSurface = 0x1B, plcid_Main2 = 0x01, plcid_Explode = 0x02, plcid_GHZAnimals = 0x15,
    palid_Sonic = 0x03, palid_LZSonWater = 0x0F, palid_SBZ3SonWat = 0x10, palid_LZWater = 0x0B,
    palid_SBZ3Water = 0x0D, bgm_Fade = 0xE0, ID_VBLANK_TITLECARDS = 0x0C, ID_VBLANK_LEVELS = 0x08,
};
#define VDP_CTRL            0xC00004u
#define V_OBJSPACE          0xFFD000u   /* v_player */
#define V_HUD               0xFFD040u
#define V_TITLECARD         0xFFD080u   /* the four cards: name, ZONE, ACT, oval */
#define V_TTLCARDACT        0xFFD100u
#define V_WATERSURFACE1     0xFFD780u
#define V_WATERSURFACE2     0xFFD7C0u
#define V_MISC_VARIABLES    0xFFF628u
#define V_LEVELVARIABLES    0xFFF700u
#define V_TIMINGANDSCREEN   0xFFFE60u
#define V_HBLANK_HREG       0xFFF624u
#define V_WATERPOS1         0xFFF646u
#define V_WATERPOS2         0xFFF648u
#define V_WATERPOS3         0xFFF64Au
#define F_WATER             0xFFF64Cu
#define V_WTR_ROUTINE       0xFFF64Du
#define F_WTR_STATE         0xFFF64Eu
#define V_FG_SCROLL_FLAGS   0xFFF754u
#define V_AIR               0xFFFE14u
#define V_LAMP_WTRSTAT      0xFFFE53u
#define F_RESTART           0xFFFE02u
#define V_DEBUGUSE          0xFFFE08u
#define F_TIMEOVER          0xFFFE1Au
#define V_LIFECOUNT         0xFFFE1Bu
#define F_RINGCOUNT         0xFFFE1Du
#define F_TIMECOUNT         0xFFFE1Eu
#define F_SCORECOUNT        0xFFFE1Fu
#define V_RINGS             0xFFFE20u
#define V_TIME              0xFFFE22u
#define V_SHIELD            0xFFFE2Cu
#define V_INVINC            0xFFFE2Du
#define V_SHOES             0xFFFE2Eu
#define V_UNUSED1           0xFFFE2Fu
#define V_JPADHOLD2         0xFFF602u
#define F_DEBUGCHEAT        0xFFFFE2u
#define F_DEBUGMODE         0xFFFFFAu
#define WATERHEIGHT         0x003C2Cu
#define MUSICLIST           0x003796u
#define NEM_TITLECARD       0x039204u

static void wr32_flags(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static bool demo_credits(void) { return (tst16(S1_f_demo) & 0x8000) != 0; }   /* tst.w / bmi */
static bool zone_is(uint8_t id) { ccr_cmp(m68k_rd8(S1_v_zone), id, 8); return flag(M68K_SR_Z); }
static bool act_is(uint8_t id)  { ccr_cmp(m68k_rd8(S1_v_act), id, 8); return flag(M68K_SR_Z); }
static bool zone_act_is(uint16_t id) { ccr_cmp(m68k_rd16(S1_v_zone), id, 16); return flag(M68K_SR_Z); }
static bool dbf_d1(void)
{
    uint16_t c = (uint16_t)(M68K.d[1] - 1);
    M68K.d[1] = set_w(M68K.d[1], c);
    return c != 0xFFFF;
}

static void clear_ram(uint32_t start, uint16_t longs)  /* clearRAM */
{
    M68K.a[1] = sext_w(start & 0xFFFF);
    moveq(D(0), 0);
    move_w(D(1), longs - 1u);
    do {
        wr32_flags(M68K.a[1], M68K.d[0]);
        M68K.a[1] += 4;
    } while (dbf_d1());
}

static void gm_level(void)
{
    bset_m8(S1_v_gamemode, 7);                          /* pre-level sequence */
    if (!demo_credits()) {
        move_b(D(0), bgm_Fade);
        abi_QueueSound2();
    }
    abi_ClearPLC();                                     /* Level_NoMusicFade */
    abi_PaletteFadeOut();
    if (!demo_credits()) {
        M68K.sr = 0x2700;                               /* disable_ints */
        wr32_flags(VDP_CTRL, 0x70000002u);              /* locVRAM ArtTile_Title_Card*tile_size */
        M68K.a[0] = NEM_TITLECARD;
        abi_NemDec();
        M68K.sr = 0x2300;                               /* enable_ints */
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(S1_v_zone));
        lsl_w(D(0), 4);
        M68K.a[2] = S1_LevelHeaders;
        M68K.a[2] += sext_w(M68K.d[0]);                 /* lea (a2,d0.w),a2 */
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(M68K.a[2]));              /* the level's first PLC */
        if (!flag(M68K_SR_Z)) abi_AddPLC();
        moveq(D(0), plcid_Main2);                       /* Level_NoPLC */
        abi_AddPLC();
    }
    clear_ram(V_OBJSPACE, 0x2000 / 4);                  /* Level_ClrRam */
    clear_ram(V_MISC_VARIABLES, 0x58 / 4);
    clear_ram(V_LEVELVARIABLES, 0x100 / 4);
    clear_ram(V_TIMINGANDSCREEN, 0x120 / 4);
    M68K.sr = 0x2700;
    abi_ClearScreen();
    M68K.a[6] = VDP_CTRL;
    wr16_flags(M68K.a[6], 0x8B03);                      /* line scroll H, full-screen V */
    wr16_flags(M68K.a[6], 0x8230);                      /* plane A at $C000 */
    wr16_flags(M68K.a[6], 0x8407);                      /* plane B at $E000 */
    wr16_flags(M68K.a[6], 0x857C);                      /* sprites at $F800 */
    wr16_flags(M68K.a[6], 0x9001);                      /* 64x32 planes */
    wr16_flags(M68K.a[6], 0x8004);                      /* 8-colour mode */
    wr16_flags(M68K.a[6], 0x8720);                      /* background colour: line 3, 0 */
    wr16_flags(V_HBLANK_HREG, 0x8ADF);                  /* H interrupt at line 223 */
    wr16_flags(M68K.a[6], m68k_rd16(V_HBLANK_HREG));
    if (zone_is(1)) {                                   /* id_LZ */
        wr16_flags(M68K.a[6], 0x8014);                  /* H interrupts on */
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(S1_v_act));
        add_w(D(0), M68K.d[0]);
        M68K.a[1] = WATERHEIGHT;
        move_w(D(0), m68k_rd16(M68K.a[1] + sext_w(M68K.d[0])));
        wr16_flags(V_WATERPOS1, M68K.d[0]);
        wr16_flags(V_WATERPOS2, M68K.d[0]);
        wr16_flags(V_WATERPOS3, M68K.d[0]);
        m68k_clr8(V_WTR_ROUTINE);
        m68k_clr8(F_WTR_STATE);
        ccr_logic(0, 8);
        wr8_flags(F_WATER, 1);
    }
    wr16_flags(V_AIR, 30);                              /* Level_LoadPal */
    M68K.sr = 0x2300;
    moveq(D(0), palid_Sonic);
    abi_PalLoad();
    if (zone_is(1)) {
        moveq(D(0), palid_LZSonWater);
        if (act_is(3)) moveq(D(0), palid_SBZ3SonWat);
        abi_PalLoad_Fade_Water();
        if (tst8(S1_v_lastlamp)) wr8_flags(F_WTR_STATE, m68k_rd8(V_LAMP_WTRSTAT));
    }
    if (!demo_credits()) {                              /* Level_GetBgm */
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(S1_v_zone));
        if (zone_act_is(0x0103)) moveq(D(0), 5);        /* SBZ 3: SBZ's music */
        if (zone_act_is(0x0502)) moveq(D(0), 6);        /* FZ */
        M68K.a[1] = MUSICLIST;
        move_b(D(0), m68k_rd8(M68K.a[1] + sext_w(M68K.d[0])));
        abi_QueueSound1();
        wr8_flags(V_TITLECARD, id_TitleCard);
        for (;;) {                                      /* Level_TtlCardLoop */
            wr8_flags(S1_v_vblank_routine, ID_VBLANK_TITLECARDS);
            abi_WaitForVBlank();
            abi_ExecuteObjects();
            abi_BuildSprites();
            abi_RunPLC();
            if (s1_fixbugs) {                           /* MOD(fixbugs): every element in place */
                M68K.a[0] = V_TITLECARD;
                moveq(D(1), 4 - 1);
                bool moving = false;
                do {
                    move_w(D(0), m68k_rd16(M68K.a[0] + obX));
                    cmp_w(M68K.d[0], m68k_rd16(M68K.a[0] + card_mainX));
                    if (!flag(M68K_SR_Z)) { moving = true; break; }
                    M68K.a[0] += 0x40;
                } while (dbf(1));
                if (moving) continue;
            } else {
            move_w(D(0), m68k_rd16(V_TTLCARDACT + obX));
            cmp_w(M68K.d[0], m68k_rd16(V_TTLCARDACT + card_mainX));
            if (!flag(M68K_SR_Z)) continue;             /* "ACT" still moving in */
            }
            uint32_t q = m68k_rd32(S1_v_plc_buffer);
            ccr_logic(q, 32);
            if (q == 0) break;                          /* every PLC decompressed */
        }
        if (s1_fixbugs) {                               /* MOD(fixbugs): one more VBlank */
            wr8_flags(S1_v_vblank_routine, ID_VBLANK_TITLECARDS);
            abi_WaitForVBlank();
        }
        abi_Hud_Base();
    }
    moveq(D(0), palid_Sonic);                           /* Level_SkipTtlCard */
    abi_PalLoad_Fade();
    abi_LevelSizeLoad();
    abi_DeformLayers();
    bset_m8(V_FG_SCROLL_FLAGS, 2);                      /* an extra column at the left */
    abi_LevelDataLoad();
    abi_LoadTilesFromStart();
    abi_ConvertCollisionArray();
    abi_ColIndexLoad();
    abi_LZWaterFeatures();
    wr8_flags(S1_v_player, id_SonicPlayer);
    if (!demo_credits()) wr8_flags(V_HUD, id_HUD);
    if (tst8(F_DEBUGCHEAT) && btst(m68k_rd8(S1_v_jpadhold1), 6))   /* Level_ChkDebug: A held */
        wr8_flags(F_DEBUGMODE, 1);
    wr16_flags(V_JPADHOLD2, 0);                         /* Level_ChkWater */
    wr16_flags(S1_v_jpadhold1, 0);
    if (zone_is(1)) {
        wr8_flags(V_WATERSURFACE1, id_WaterSurface);
        wr16_flags(V_WATERSURFACE1 + obX, 0x60);
        wr8_flags(V_WATERSURFACE2, id_WaterSurface);
        wr16_flags(V_WATERSURFACE2 + obX, 0x120);
    }
    abi_ObjPosLoad();                                   /* Level_LoadObj */
    abi_ExecuteObjects();
    abi_BuildSprites();
    moveq(D(0), 0);
    if (!tst8(S1_v_lastlamp)) {
        wr16_flags(V_RINGS, M68K.d[0]);
        wr32_flags(V_TIME, M68K.d[0]);
        wr8_flags(V_LIFECOUNT, M68K.d[0]);
    }
    wr8_flags(F_TIMEOVER, M68K.d[0]);                   /* Level_SkipClr */
    wr8_flags(V_SHIELD, M68K.d[0]);
    wr8_flags(V_INVINC, M68K.d[0]);
    wr8_flags(V_SHOES, M68K.d[0]);
    wr8_flags(V_UNUSED1, M68K.d[0]);
    wr16_flags(V_DEBUGUSE, M68K.d[0]);
    wr16_flags(F_RESTART, M68K.d[0]);
    wr16_flags(S1_v_framecount, M68K.d[0]);
    abi_OscillateNumInit();
    wr8_flags(F_SCORECOUNT, 1);
    wr8_flags(F_RINGCOUNT, 1);
    wr8_flags(F_TIMECOUNT, 1);
    wr16_flags(S1_v_btnpushtime1, 0);
    M68K.a[1] = S1_DemoDataPtr;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(S1_v_zone));
    lsl_w(D(0), 2);
    M68K.a[1] = m68k_rd32(M68K.a[1] + sext_w(M68K.d[0]));   /* movea: no flags */
    if (demo_credits()) {
        M68K.a[1] = S1_DemoEndDataPtr;
        move_w(D(0), m68k_rd16(S1_v_creditsnum));
        sub_w(D(0), 1);
        lsl_w(D(0), 2);
        M68K.a[1] = m68k_rd32(M68K.a[1] + sext_w(M68K.d[0]));
    }
    wr8_flags(S1_v_btnpushtime2, m68k_rd8(M68K.a[1] + 1));  /* Level_Demo */
    subi_m8(S1_v_btnpushtime2, 1);
    wr16_flags(S1_v_generictimer, 1800);                /* regular demos: 30 s */
    if (demo_credits()) {
        wr16_flags(S1_v_generictimer, 540);             /* credits demos: 9 s */
        ccr_cmp(m68k_rd16(S1_v_creditsnum), 4, 16);
        if (flag(M68K_SR_Z)) wr16_flags(S1_v_generictimer, 510);
    }
    if (zone_is(1)) {                                   /* Level_ChkWaterPal */
        moveq(D(0), palid_LZWater);
        if (act_is(3)) moveq(D(0), palid_SBZ3Water);
        abi_PalLoad_Water();
    }
    move_w(D(1), 4 - 1);                                /* Level_Delay */
    do {
        wr8_flags(S1_v_vblank_routine, ID_VBLANK_LEVELS);
        abi_WaitForVBlank();
    } while (dbf_d1());
    wr16_flags(S1_v_pfade_start, 0x202F);               /* palette lines 2-4 */
    abi_PalFadeIn_Alt();
    if (!demo_credits()) {
        addi_m8(V_TITLECARD + 0x24, 2);                 /* the cards move out */
        addi_m8(V_TITLECARD + 0x40 + 0x24, 4);
        addi_m8(V_TITLECARD + 0x80 + 0x24, 4);
        addi_m8(V_TITLECARD + 0xC0 + 0x24, 4);
    } else {                                            /* Level_ClrCardArt */
        moveq(D(0), plcid_Explode);
        abi_AddPLC();
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(S1_v_zone));
        add_w(D(0), plcid_GHZAnimals);
        abi_AddPLC();
    }
    bclr_m8(S1_v_gamemode, 7);                          /* Level_StartGame */
}

void abi_GM_Level(void)
{
    do gm_level();
    while (level_main_loop(false));
}

void abi_Level_MainLoop(void)
{
    if (level_main_loop(false)) abi_GM_Level();
}

/* Savestates: Level_MainLoop from the instruction after its bsr.w WaitForVBlank (3AEC; no
 * label), the registers as at the frame's end; returns to MainGameLoop as Level_MainLoop. */
void abi_Level_MainLoop_Resume(void)
{
    if (level_main_loop(true)) abi_GM_Level();
}

/* nmd_game.resume: only a level being played (game mode $0C, not a demo, nor the special
 * stage, title cards or Sonic's own pause). The C never moves A7: then_a7 is A7 as it is. */
const char *s1_resume(nmd_resume *r)
{
    if (!at_resume_point || nmd_ram()[S1_v_gamemode & 0xFFFF] != ID_LEVEL) return "only while playing a level";
    r->entry = S1_Level_MainLoop_Resume;
    r->then = S1_MainGameLoop;
    r->then_a7 = r->regs.a[7];
    return NULL;
}
