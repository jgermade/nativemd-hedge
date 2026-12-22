/*
 * credits.c - the credits (s1disasm: sonic.asm GM_Credits, EndingDemoLoad, TryAgainEnd;
 * _incObj/8B, 8C Try Again, End Eggman, End Emeralds.asm; REV01, FixBugs = 0): each credit
 * screen, then a demo of a level (eight of them); after the last one Eggman juggling the
 * emeralds Sonic did not get ("TRY AGAIN") or "END". GM_Credits waits for VBlank: hybrid
 * runs only, as the other game modes. The credits text is object $8A (screens.c).
 * Registers, bus accesses and flags as the original.
 */
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])

#define VDP_CTRL 0xC00004u

enum { obID = 0x00, obRender = 0x01, obGfx = 0x02, obMap = 0x04, obX = 0x08, obScreenY = 0x0A,
       obPriority = 0x18, obFrame = 0x1A, obAnim = 0x1C, obTimeFrame = 0x1E, obDelayAni = 0x1F,
       obRoutine = 0x24, obAngle = 0x26 };
enum { eegg_time = 0x30, tcha_origX = 0x38, tcha_origY = 0x3A, tcha_radius = 0x3C, tcha_juggledir = 0x3E };

#define MAP_EEGG         0x005BCAu
#define MAP_ECHA         0x005788u
#define V_CREDITSNUM     0xFFFFF4u
#define V_EGGMANCHAOS    0xFFD800u
#define V_PALETTE_FADING 0xFFFB80u
#define NEM_CREDITTEXT   0x06203Au
#define LEVELHEADERS     0x01DD16u
enum { ID_SEGA = 0x00, ID_DEMO = 0x08, ID_CREDITS = 0x1C };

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

/* ---- EndEggman (object $8B) ---------------------------------------------------------------- */
static void eegg_animate(void)
{
    M68K.a[1] = S1_Ani_EEgg;
    abi_AnimateSprite();
}

static void eegg_wait(uint32_t a0)
{
    sub_m16(a0 + eegg_time, 1);
    if (!flag(M68K_SR_N)) return;
    bchg_m8(a0 + obAnim, 0);
    wr8_flags(a0 + obRoutine, 2);
}

void obj_EndEggman(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_EEgg_Index, obRoutine);
    if (t == S1_EEgg_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr16_flags(a0 + obX, 0x80 + 0xA0);
        wr16_flags(a0 + obScreenY, 0x80 + 0x74);
        wr32_flags(a0 + obMap, MAP_EEGG);
        wr16_flags(a0 + obGfx, 0x3E1);                  /* ArtTile_Try_Again_Eggman */
        wr8_flags(a0 + obRender, 0);                    /* sprite_cam_screen */
        wr8_flags(a0 + obPriority, 2);
        wr8_flags(a0 + obAnim, 2);                      /* "END" */
        ccr_cmp(m68k_rd8(S1_v_emeralds), 6, 8);
        if (!flag(M68K_SR_Z)) {                         /* "TRY AGAIN", the missing emeralds */
            wr8_flags(0xFFD0C0u, 0x8A);                 /* v_tryagain: id_CreditsText */
            wr16_flags(V_CREDITSNUM, 9);
            wr8_flags(V_EGGMANCHAOS, 0x8C);             /* id_TryChaos */
            wr8_flags(a0 + obAnim, 0);
        }
        eegg_animate();
    } else if (t == S1_EEgg_Animate) {
        eegg_animate();
    } else if (t == S1_EEgg_Juggle) {
        addi_m8(a0 + obRoutine, 2);
        moveq(D(0), 2);
        if (btst(m68k_rd8(a0 + obAnim), 0)) neg_w(D(0));
        M68K.a[1] = sext_w(V_EGGMANCHAOS & 0xFFFF);
        moveq(D(1), 6 - 1);
        do {
            wr8_flags(M68K.a[1] + tcha_juggledir, M68K.d[0]);   /* a byte: the word's high half */
            move_w(D(2), M68K.d[0]);
            asl_w_reg(D(2), 3);
            uint8_t v = m68k_rd8(M68K.a[1] + obAngle);  /* add.b d2,obAngle(a1) */
            ccr_add(v, lo_b(M68K.d[2]), 8);
            m68k_wr8(M68K.a[1] + obAngle, (uint8_t)(v + lo_b(M68K.d[2])));
            M68K.a[1] += 0x40;
        } while (dbf(1));
        addi_m8(a0 + obFrame, 1);
        wr16_flags(a0 + eegg_time, 2 * 60 - 8);
        eegg_wait(a0);
    } else if (t == S1_EEgg_Wait) {
        eegg_wait(a0);
    } else {
        call_routine(t);
    }
    abi_DisplaySprite();
}

/* ---- TryChaos (object $8C): the emeralds Eggman juggles ------------------------------------- */
static void tcha_juggle(uint32_t a0)
{
    if (!tst16(a0 + tcha_juggledir)) return;
    ccr_logic(m68k_rd8(a0 + obTimeFrame), 8);
    bool move = flag(M68K_SR_Z);
    if (!move) {
        subi_m8(a0 + obTimeFrame, 1);
        move = flag(M68K_SR_Z);
    }
    if (move) {                                         /* .moveEmerald */
        move_w(D(0), m68k_rd16(a0 + tcha_juggledir));
        add_m16(a0 + obAngle, lo_w(M68K.d[0]));
    }
    move_b(D(0), m68k_rd8(a0 + obAngle));               /* .checkInHand */
    bool landed = flag(M68K_SR_Z);
    if (!landed) {
        cmp_b(M68K.d[0], 0x80);
        landed = flag(M68K_SR_Z);
    }
    if (landed) {
        m68k_clr16(a0 + tcha_juggledir); ccr_logic(0, 16);
        wr8_flags(a0 + obTimeFrame, m68k_rd8(a0 + obDelayAni));
    }
    abi_CalcSine();                                     /* .juggleRadius */
    moveq(D(4), 0);
    move_b(D(4), m68k_rd8(a0 + tcha_radius));
    muls_w(D(1), (int16_t)lo_w(M68K.d[4]));
    asr_l(D(1), 8);
    muls_w(D(0), (int16_t)lo_w(M68K.d[4]));
    asr_l(D(0), 8);
    add_w(D(1), m68k_rd16(a0 + tcha_origX));
    add_w(D(0), m68k_rd16(a0 + tcha_origY));
    wr16_flags(a0 + obX, M68K.d[1]);
    wr16_flags(a0 + obScreenY, M68K.d[0]);
}

void obj_TryChaos(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_TCha_Index, obRoutine);
    if (t == S1_TCha_LoadEmeralds) {
        M68K.a[1] = a0;
        moveq(D(2), 0);
        moveq(D(3), 0);
        moveq(D(1), 6 - 1);
        sub_b(D(1), m68k_rd8(S1_v_emeralds));           /* one per missing emerald */
        do {
            uint32_t a1 = M68K.a[1];
            wr8_flags(a1 + obID, 0x8C);
            addi_m8(a1 + obRoutine, 2);
            wr32_flags(a1 + obMap, MAP_ECHA);
            wr16_flags(a1 + obGfx, 0x3C5);              /* ArtTile_Try_Again_Emeralds */
            wr8_flags(a1 + obRender, 0);
            wr8_flags(a1 + obPriority, 1);
            wr16_flags(a1 + obX, 0x80 + 0x84);
            wr16_flags(a1 + tcha_origX, 0x80 + 0xA0);
            wr16_flags(a1 + obScreenY, 0x80 + 0x6C);
            wr16_flags(a1 + tcha_origY, m68k_rd16(a1 + obScreenY));
            wr8_flags(a1 + tcha_radius, 0x1C);
            M68K.a[3] = sext_w(S1_v_emldlist & 0xFFFF);
            for (;;) {                                  /* .check: the next emerald not got */
                moveq(D(0), 0);
                move_b(D(0), m68k_rd8(S1_v_emeralds));
                sub_w(D(0), 1);
                if (flag(M68K_SR_C)) break;
                bool got = false;
                do {
                    cmp_b(M68K.d[2], m68k_rd8(M68K.a[3] + sext_w(M68K.d[0])));
                    if (flag(M68K_SR_Z)) { got = true; break; }
                } while (dbf(0));
                if (!got) break;
                add_b(D(2), 1);
            }
            wr8_flags(a1 + obFrame, M68K.d[2]);         /* .showEmerald */
            addi_m8(a1 + obFrame, 1);
            add_b(D(2), 1);
            wr8_flags(a1 + obAngle, 0x80);
            wr8_flags(a1 + obTimeFrame, M68K.d[3]);
            wr8_flags(a1 + obDelayAni, M68K.d[3]);
            add_w(D(3), 10);
            M68K.a[1] += 0x40;
        } while (dbf(1));
        tcha_juggle(a0);
    } else if (t == S1_TCha_JuggleEmeralds) {
        tcha_juggle(a0);
    } else {
        call_routine(t);
    }
    abi_DisplaySprite();
}

/* ---- EndingDemoLoad: the next credits demo (or none after the eighth) ----------------------- */
void abi_EndingDemoLoad(void)
{
    move_w(D(0), m68k_rd16(V_CREDITSNUM));
    and_w(D(0), 0xF);
    add_w(D(0), M68K.d[0]);
    move_w(D(0), m68k_rd16(S1_EndDemo_Levels + sext_w(M68K.d[0])));
    wr16_flags(S1_v_zone, M68K.d[0]);
    add_m16(V_CREDITSNUM, 1);
    ccr_cmp(m68k_rd16(V_CREDITSNUM), 9, 16);
    if (!flag(M68K_SR_C)) return;
    wr16_flags(S1_f_demo, 0x8001);                      /* an ending demo */
    wr8_flags(S1_v_gamemode, ID_DEMO);
    wr8_flags(S1_v_lives, 3);
    moveq(D(0), 0);
    wr16_flags(S1_v_rings, M68K.d[0]);
    wr32_flags(S1_v_time, M68K.d[0]);
    wr32_flags(S1_v_score, M68K.d[0]);
    wr8_flags(S1_v_lastlamp, M68K.d[0]);
    ccr_cmp(m68k_rd16(V_CREDITSNUM), 4, 16);
    if (!flag(M68K_SR_Z)) return;
    M68K.a[1] = S1_EndDemo_LampVar;                     /* the fourth (LZ 3) starts at a lamppost */
    M68K.a[2] = sext_w(S1_v_lastlamp & 0xFFFF);
    move_w(D(0), 0x24 / 4 - 1);
    do {
        wr32_flags(M68K.a[2], m68k_rd32(M68K.a[1]));
        M68K.a[1] += 4; M68K.a[2] += 4;
    } while (dbf(0));
}

/* ======================================================================================
 * GM_Credits and TryAgainEnd
 * ====================================================================================== */

static void clear_ram(uint32_t start, uint16_t longs)  /* clearRAM */
{
    M68K.a[1] = sext_w(start & 0xFFFF);
    moveq(D(0), 0);
    move_w(D(1), longs - 1u);
    do { wr32_flags(M68K.a[1], M68K.d[0]); M68K.a[1] += 4; } while (dbf(1));
}

static void credits_screen_setup(void)                 /* shared by GM_Credits and TryAgainEnd */
{
    abi_ClearPLC();
    abi_PaletteFadeOut();
    M68K.a[6] = VDP_CTRL;
    wr16_flags(M68K.a[6], 0x8004);
    wr16_flags(M68K.a[6], 0x8230);
    wr16_flags(M68K.a[6], 0x8407);
    wr16_flags(M68K.a[6], 0x9001);
    wr16_flags(M68K.a[6], 0x9200);                      /* window: none */
    wr16_flags(M68K.a[6], 0x8B03);
    wr16_flags(M68K.a[6], 0x8720);
    m68k_clr8(S1_f_wtr_state); ccr_logic(0, 8);
    abi_ClearScreen();
    clear_ram(S1_v_player, 0x2000 / 4);                 /* v_objspace */
}

static void try_again_end(void)
{
    credits_screen_setup();
    moveq(D(0), 0x1D);                                  /* plcid_TryAgain */
    abi_QuickPLC();
    clear_ram(V_PALETTE_FADING, 0x80 / 4);
    moveq(D(0), 0x13);                                  /* palid_Ending */
    abi_PalLoad_Fade();
    m68k_clr16(0xFFFBC0u); ccr_logic(0, 16);            /* v_palette_fading_line_3 */
    wr8_flags(0xFFD080u, 0x8B);                         /* v_endeggman: id_EndEggman */
    abi_ExecuteObjects();
    abi_BuildSprites();
    wr16_flags(S1_v_generictimer, 1800);
    abi_PaletteFadeIn();
    for (;;) {                                          /* TryAg_MainLoop */
        abi_PauseGame();
        wr8_flags(S1_v_vblank_routine, 0x04);           /* id_VBlank_Title */
        abi_WaitForVBlank();
        abi_ExecuteObjects();
        abi_BuildSprites();
        uint8_t p = (uint8_t)(m68k_rd8(S1_v_jpadpress1) & 0x80);   /* andi.b #btnStart,(...) */
        m68k_wr8(S1_v_jpadpress1, p);
        ccr_logic(p, 8);
        if (p) break;
        if (!tst16(S1_v_generictimer)) break;
        ccr_cmp(m68k_rd8(S1_v_gamemode), ID_CREDITS, 8);
        if (!flag(M68K_SR_Z)) break;
    }
    wr8_flags(S1_v_gamemode, ID_SEGA);                  /* TryAg_Exit */
}

void abi_GM_Credits(void)
{
    credits_screen_setup();
    wr32_flags(VDP_CTRL, 0x74000002u);                  /* ArtTile_Credits_Font */
    M68K.a[0] = NEM_CREDITTEXT;
    abi_NemDec();
    clear_ram(V_PALETTE_FADING, 0x80 / 4);
    moveq(D(0), 3);                                     /* palid_Sonic */
    abi_PalLoad_Fade();
    wr8_flags(0xFFD080u, 0x8A);                         /* v_credits: id_CreditsText */
    abi_ExecuteObjects();
    abi_BuildSprites();
    abi_EndingDemoLoad();
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(S1_v_zone));
    lsl_w(D(0), 4);
    M68K.a[2] = LEVELHEADERS + sext_w(M68K.d[0]);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(M68K.a[2]));                  /* the zone's object art */
    if (!flag(M68K_SR_Z)) abi_AddPLC();
    moveq(D(0), 1);                                     /* Cred_SkipObjGfx: plcid_Main2 */
    abi_AddPLC();
    wr16_flags(S1_v_generictimer, 120);
    abi_PaletteFadeIn();
    for (;;) {                                          /* Cred_WaitLoop */
        wr8_flags(S1_v_vblank_routine, 0x04);           /* id_VBlank_Title */
        abi_WaitForVBlank();
        abi_RunPLC();
        if (tst16(S1_v_generictimer)) continue;
        uint32_t p = m68k_rd32(S1_v_plc_buffer);
        ccr_logic(p, 32);
        if (!p) break;
    }
    ccr_cmp(m68k_rd16(V_CREDITSNUM), 9, 16);
    if (flag(M68K_SR_Z)) try_again_end();               /* beq.w TryAgainEnd */
}
