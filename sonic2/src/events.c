/*
 * events.c - the level events (s2disasm: s2.asm RunDynamicLevelEvents and the zones'
 * LevEvents_*; REV01, fixBugs = 0).
 *
 * RunDynamicLevelEvents runs the zone's events, then moves Camera_Max_Y_pos toward its target.
 * run_target lists every zone's events. Calls through the JmpTo_* stubs keep the stubs'
 * addresses (the engine follows their jmp). Every address, immediate and offset
 * table checked against the ROM's bytes (nmd-disasm E5D0-F66C).
 */
#include "sonic2.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A    M68K.a
#define W(a) (0xFFFF0000u | (a))

/* RAM (s2.sym) */
#define Camera_X_pos               W(0xEE00)
#define Camera_Y_pos               W(0xEE04)
#define Level_Music                0xFFFFFF90u
#define Animal_PLCTable            0x013F62u
#define PLCID_Explosion            0x41
#define Camera_Max_Y_pos_target    W(0xEEC6)
#define Camera_Min_X_pos           W(0xEEC8)
#define Camera_Max_X_pos           W(0xEECA)
#define Camera_Min_Y_pos           W(0xEECC)
#define Camera_Max_Y_pos           W(0xEECE)
#define Camera_Max_Y_Pos_Changing  W(0xEEDE)
#define Dynamic_Resize_Routine     W(0xEEDF)
#define Tails_Min_X_pos            W(0xEEF8)
#define Tails_Max_X_pos            W(0xEEFA)
#define Tails_Min_Y_pos            W(0xEEFC)
#define Tails_Max_Y_pos_target     W(0xEEFE)
#define Boss_spawn_delay           W(0xF73A)
#define Current_Boss_ID            W(0xF7AA)
#define Boss_defeated_flag         W(0xF7A7)
#define Current_Act                W(0xFE11)
#define MainCharacter_status       W(0xB022)

/* ROM */
#define DynamicLevelEventIndex     0x00E636u
#define JmpTo_AllocateObject       0x00F64Cu
#define JmpTo2_LoadPLC             0x00F65Eu
#define JmpTo3_PlayMusic           0x00F664u
#define LevEvents_EHZ              0x00E658u
#define LevEvents_001              0x00E752u           /* these six: only an rts */
#define LevEvents_WZ               0x00E754u
#define LevEvents_003              0x00E756u
#define LevEvents_MTZ              0x00E758u
#define LevEvents_HPZ              0x00F05Au
#define LevEvents_009              0x00F05Cu
#define LevEvents_EHZ2_Index       0x00E66Eu
#define LevEvents_EHZ2_Routine1    0x00E676u
#define LevEvents_EHZ2_Routine2    0x00E6B0u
#define LevEvents_EHZ2_Routine3    0x00E6EEu
#define LevEvents_EHZ2_Routine4    0x00E738u
#define LevEvents_MTZ3             0x00E75Au
#define LevEvents_MTZ3_Index       0x00E768u
#define LevEvents_MTZ3_Routine1    0x00E772u
#define LevEvents_MTZ3_Routine2    0x00E792u
#define LevEvents_MTZ3_Routine3    0x00E7B8u
#define LevEvents_MTZ3_Routine4    0x00E7F6u
#define LevEvents_MTZ3_Routine5    0x00E82Eu

#define JmpTo3_PlaySound           0x00F652u
#define JmpTo2_PalLoad_Now         0x00F658u
#define VDP_DATA                   0xC00000u
#define VDP_CTRL                   0xC00004u
#define MCZ_BossArt                0x0894E4u   /* ArtUnc_FallingRocks */
#define LevEvents_OOZ              0x00F05Eu
#define LevEvents_OOZ2_Index       0x00F074u
#define LevEvents_OOZ2_Routine1    0x00F07Cu
#define LevEvents_OOZ2_Routine2    0x00F0A8u
#define LevEvents_OOZ2_Routine3    0x00F0ECu
#define LevEvents_OOZ2_Routine4    0x00F124u
#define LevEvents_MCZ              0x00F13Eu
#define LevEvents_MCZ2_Index       0x00F154u
#define LevEvents_MCZ2_Routine1    0x00F15Cu
#define LevEvents_MCZ2_Routine2    0x00F196u
#define LevEvents_MCZ2_Routine3    0x00F206u
#define LevEvents_MCZ2_Routine4    0x00F23Eu
#define LevEvents_CNZ              0x00F26Au
#define LevEvents_CNZ2_Index       0x00F286u
#define LevEvents_CNZ2_Routine1    0x00F28Eu
#define LevEvents_CNZ2_Routine2    0x00F2CEu
#define LevEvents_CNZ2_Routine3    0x00F318u
#define LevEvents_CNZ2_Routine4    0x00F350u
#define LevEvents_CPZ              0x00F378u
#define LevEvents_CPZ2_Index       0x00F38Eu
#define LevEvents_CPZ2_Routine1    0x00F396u
#define LevEvents_CPZ2_Routine2    0x00F3BCu
#define LevEvents_CPZ2_Routine3    0x00F3FAu
#define LevEvents_CPZ2_Routine4    0x00F432u
#define LevEvents_DEZ              0x00F446u
#define LevEvents_DEZ_Index        0x00F454u
#define LevEvents_DEZ_Routine1     0x00F45Eu
#define LevEvents_DEZ_Routine2     0x00F490u
#define LevEvents_DEZ_Routine5     0x00F4CEu
#define LevEvents_DEZ_Routine3     0x00F492u
#define LevEvents_DEZ_Routine4     0x00F4ACu
#define LevEvents_ARZ              0x00F4D0u
#define LevEvents_ARZ2_Index       0x00F4E6u
#define LevEvents_ARZ2_Routine1    0x00F4EEu
#define LevEvents_ARZ2_Routine2    0x00F520u
#define LevEvents_ARZ2_Routine3    0x00F55Cu
#define LevEvents_ARZ2_Routine4    0x00F58Au
#define LevEvents_SCZ              0x00F59Eu
#define LevEvents_SCZ_Index        0x00F5B4u
#define LevEvents_SCZ_Routine1     0x00F5BEu
#define LevEvents_SCZ_Routine2     0x00F5D0u
#define LevEvents_SCZ_Routine3     0x00F5F0u
#define LevEvents_SCZ_Routine4     0x00F60Au
#define LevEvents_SCZ_RoutineNull 0x00F622u

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static void wr8_flags(uint32_t a, uint32_t v)  { m68k_wr8(a, (uint8_t)v); ccr_logic(v & 0xFF, 8); }
static void wr16_flags(uint32_t a, uint32_t v) { m68k_wr16(a, (uint16_t)v); ccr_logic(v & 0xFFFF, 16); }
static void move_m16(uint32_t dst, uint32_t src) { wr16_flags(dst, m68k_rd16(src)); }
static bool lo16(uint32_t a, uint16_t v) { ccr_cmp(m68k_rd16(a), v, 16); return flag(M68K_SR_C); }  /* cmpi.w; bcs */
static bool dbf(int n)
{
    uint16_t c = (uint16_t)(M68K.d[n] - 1);
    M68K.d[n] = set_w(M68K.d[n], c);
    return c != 0xFFFF;
}
static bool lt(void) { return flag(M68K_SR_N) != flag(M68K_SR_V); }
static bool gt(void) { return !flag(M68K_SR_Z) && !lt(); }
static bool cmpi16(uint32_t a, uint16_t v) { ccr_cmp(m68k_rd16(a), v, 16); return flag(M68K_SR_Z); }   /* true: equal */
static bool lo8(uint32_t a, uint8_t v)   { ccr_cmp(m68k_rd8(a), v, 8); return flag(M68K_SR_C); }

static void run_target(uint32_t target, bool jump);

/* moveq #0,d0 / move.b (Dynamic_Resize_Routine).w,d0 / move.w Index(pc,d0.w),d0 / jmp Index(pc,d0.w) */
static void resize_routine(uint32_t index)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(Dynamic_Resize_Routine));
    move_w(D(0), m68k_rd16(index + sext_w(lo_w(M68K.d[0]))));
    run_target(index + sext_w(lo_w(M68K.d[0])), true);
}

/* The boss: its music, the delay, its art (d0: the PLC). */
static void boss_start(uint8_t boss, int8_t plc)
{
    addi_m8(Dynamic_Resize_Routine, 2);
    move_w(D(0), 0xF9);                                 /* MusID_FadeOut */
    call_routine(JmpTo3_PlayMusic);
    m68k_clr8(Boss_spawn_delay); ccr_logic(0, 8);
    wr8_flags(Current_Boss_ID, boss);
    moveq(D(0), plc);
    call_routine(JmpTo2_LoadPLC);
}

/* The boss's delay: 90 frames, then the boss object (AllocateObject: Z when one is free). */
static bool boss_delay(void)                            /* false: still waiting */
{
    addi_m8(Boss_spawn_delay, 1);
    if (lo8(Boss_spawn_delay, 0x5A)) return false;
    call_routine(JmpTo_AllocateObject);
    return true;
}

static void boss_music(void)
{
    addi_m8(Dynamic_Resize_Routine, 2);
    move_w(D(0), 0x93);                                 /* MusID_Boss */
    call_routine(JmpTo3_PlayMusic);
}

/* After the boss: the left edge follows the camera (both players), the right edge kept. */
static void boss_defeated_bounds(void)
{
    move_m16(Camera_Min_X_pos, Camera_X_pos);
    move_m16(Tails_Max_X_pos, Camera_Max_X_pos);
    move_m16(Tails_Min_X_pos, Camera_X_pos);
}

/* ---- Emerald Hill ---------------------------------------------------------------------- */

void abi_LevEvents_EHZ(void)
{
    uint8_t act = m68k_rd8(Current_Act);
    ccr_logic(act, 8);
    if (!act) return;
    resize_routine(LevEvents_EHZ2_Index);
}

static void ehz2_routine1(void)
{
    uint16_t two = m68k_rd16(S2_Two_player_mode);
    ccr_logic(two, 16);
    if (two) {                                          /* the two players' end */
        wr16_flags(Camera_Max_X_pos, 0x2920);
        wr16_flags(Tails_Max_X_pos, 0x2920);
        return;
    }
    if (lo16(Camera_X_pos, 0x2780)) return;
    move_m16(Camera_Min_X_pos, Camera_X_pos);
    move_m16(Tails_Min_X_pos, Camera_X_pos);
    wr16_flags(Camera_Max_Y_pos_target, 0x390);
    wr16_flags(Tails_Max_Y_pos_target, 0x390);
    addi_m8(Dynamic_Resize_Routine, 2);
}

static void ehz2_routine2(void)
{
    if (lo16(Camera_X_pos, 0x28F0)) return;
    wr16_flags(Camera_Min_X_pos, 0x28F0);
    wr16_flags(Camera_Max_X_pos, 0x2940);
    wr16_flags(Tails_Min_X_pos, 0x28F0);
    wr16_flags(Tails_Max_X_pos, 0x2940);
    boss_start(0x02, 0x29);                             /* PLCID_EhzBoss */
}

static void ehz2_routine3(void)
{
    if (!lo16(Camera_Y_pos, 0x388)) {
        wr16_flags(Camera_Min_Y_pos, 0x388);
        wr16_flags(Tails_Min_Y_pos, 0x388);
    }
    if (!boss_delay()) return;
    if (flag(M68K_SR_Z)) {
        wr8_flags(A[1], 0x56);                          /* ObjID_EHZBoss */
        wr8_flags(A[1] + 0x28, 0x81);                   /* subtype */
        wr16_flags(A[1] + 0x08, 0x29D0);
        wr16_flags(A[1] + 0x0C, 0x426);
    }
    boss_music();
}

static void ehz2_routine4(void)
{
    uint8_t f = m68k_rd8(Boss_defeated_flag);
    ccr_logic(f, 8);
    if (f) boss_defeated_bounds();
}

/* ---- Metropolis 3 ---------------------------------------------------------------------- */

void abi_LevEvents_MTZ3(void)
{
    resize_routine(LevEvents_MTZ3_Index);
}

static void mtz3_routine1(void)
{
    if (lo16(Camera_X_pos, 0x2530)) return;
    wr16_flags(Camera_Max_Y_pos, 0x500);
    wr16_flags(Camera_Max_Y_pos_target, 0x450);
    wr16_flags(Tails_Max_Y_pos_target, 0x450);
    addi_m8(Dynamic_Resize_Routine, 2);
}

static void mtz3_routine2(void)
{
    if (lo16(Camera_X_pos, 0x2980)) return;
    move_m16(Camera_Min_X_pos, Camera_X_pos);
    move_m16(Tails_Min_X_pos, Camera_X_pos);
    wr16_flags(Camera_Max_Y_pos_target, 0x400);
    wr16_flags(Tails_Max_Y_pos_target, 0x400);
    addi_m8(Dynamic_Resize_Routine, 2);
}

static void mtz3_routine3(void)
{
    if (lo16(Camera_X_pos, 0x2A80)) return;
    wr16_flags(Camera_Min_X_pos, 0x2AB0);
    wr16_flags(Camera_Max_X_pos, 0x2AB0);
    wr16_flags(Tails_Min_X_pos, 0x2AB0);
    wr16_flags(Tails_Max_X_pos, 0x2AB0);
    boss_start(0x07, 0x2E);                             /* PLCID_MtzBoss */
}

static void mtz3_routine4(void)
{
    if (!lo16(Camera_Y_pos, 0x400)) {
        wr16_flags(Camera_Min_Y_pos, 0x400);
        wr16_flags(Tails_Min_Y_pos, 0x400);
    }
    if (!boss_delay()) return;
    if (flag(M68K_SR_Z)) wr8_flags(A[1], 0x54);         /* ObjID_MTZBoss */
    boss_music();
}

/* ---- shared steps -------------------------------------------------------------------- */

/* The left edge locked at the camera, the bottom at max_y (both players). */
static void lock_left(void)
{
    move_m16(Camera_Min_X_pos, Camera_X_pos);
    move_m16(Tails_Min_X_pos, Camera_X_pos);
}
static void max_y_target(uint16_t y)
{
    wr16_flags(Camera_Max_Y_pos_target, y);
    wr16_flags(Tails_Max_Y_pos_target, y);
}
/* The arena's edges, in the order each zone writes them. */
static void arena_min_first(uint16_t min, uint16_t max)
{
    wr16_flags(Camera_Min_X_pos, min); wr16_flags(Camera_Max_X_pos, max);
    wr16_flags(Tails_Min_X_pos, min);  wr16_flags(Tails_Max_X_pos, max);
}
static void arena_max_first(uint16_t x)
{
    wr16_flags(Camera_Max_X_pos, x); wr16_flags(Camera_Min_X_pos, x);
    wr16_flags(Tails_Max_X_pos, x);  wr16_flags(Tails_Min_X_pos, x);
}
static void two_player_end(uint16_t x)
{
    wr16_flags(Camera_Max_X_pos, x);
    wr16_flags(Tails_Max_X_pos, x);
}
static bool two_players(void)
{
    uint16_t two = m68k_rd16(S2_Two_player_mode);
    ccr_logic(two, 16);
    return two != 0;
}
/* The top edge at the arena's floor, then the boss after its delay (id; 0: none written). */
static void boss_wait(uint16_t min_y, uint8_t id)
{
    if (!lo16(Camera_Y_pos, min_y)) {
        wr16_flags(Camera_Min_Y_pos, min_y);
        wr16_flags(Tails_Min_Y_pos, min_y);
    }
    if (!boss_delay()) return;
    if (flag(M68K_SR_Z)) wr8_flags(A[1], id);
    boss_music();
}
static void fade_music(void)
{
    addi_m8(Dynamic_Resize_Routine, 2);
    move_w(D(0), 0xF9);
    call_routine(JmpTo3_PlayMusic);
    m68k_clr8(Boss_spawn_delay); ccr_logic(0, 8);
}
static void act2_gate(uint32_t index)                    /* tst.b (Current_Act).w / bne / rts */
{
    uint8_t act = m68k_rd8(Current_Act);
    ccr_logic(act, 8);
    if (act) resize_routine(index);
}

/* ---- Oil Ocean 2 --------------------------------------------------------------------- */

static void ooz2_routine1(void)
{
    if (lo16(Camera_X_pos, 0x2668)) return;
    lock_left();
    wr16_flags(W(0xB38C), 0x2D8);                       /* an object's y: the oil's surface */
    max_y_target(0x1E0);
    addi_m8(Dynamic_Resize_Routine, 2);
}
static void ooz2_routine2(void)
{
    if (lo16(Camera_X_pos, 0x2880)) return;
    arena_min_first(0x2880, 0x28C0);
    fade_music();
    wr8_flags(Current_Boss_ID, 0x08);
    moveq(D(0), 0x2F);                                  /* PLCID_OozBoss */
    call_routine(JmpTo2_LoadPLC);
    moveq(D(0), 0x25);                                  /* PalID_OOZ_B */
    call_routine(JmpTo2_PalLoad_Now);
}
static void ooz2_routine4(void) { ehz2_routine4(); }    /* the same code at another address */

/* ---- Mystic Cave 2 ------------------------------------------------------------------- */

static void mcz2_routine1(void)
{
    if (two_players()) { two_player_end(0x2100); return; }
    if (lo16(Camera_X_pos, 0x2080)) return;
    lock_left();
    max_y_target(0x5D0);
    addi_m8(Dynamic_Resize_Routine, 2);
}
static void mcz2_routine2(void)
{
    if (lo16(Camera_X_pos, 0x20F0)) return;
    arena_max_first(0x20F0);
    fade_music();
    m68k_wr32(VDP_CTRL, 0x6C000002u); ccr_logic(0x6C000002u, 32);   /* VRAM $2C00: the boss's art */
    A[6] = VDP_DATA;
    A[2] = MCZ_BossArt;
    moveq(D(0), 7);
    do {
        for (int k = 0; k < 8; k++) {
            uint32_t v = m68k_rd32(A[2]); A[2] += 4;
            m68k_wr32(A[6], v); ccr_logic(v, 32);
        }
    } while (dbf(0));
    wr8_flags(Current_Boss_ID, 0x05);
    moveq(D(0), 0x2C);                                  /* PLCID_MczBoss */
    call_routine(JmpTo2_LoadPLC);
    moveq(D(0), 0x19);                                  /* PalID_MCZ_B */
    call_routine(JmpTo2_PalLoad_Now);
}
static void mcz2_routine4(void)
{
    uint8_t shake = m68k_rd8(W(0xEEBD));                /* Screen_Shaking_Flag */
    ccr_logic(shake, 8);
    if (shake) {
        move_w(D(0), m68k_rd16(W(0xFE04)));             /* Timer_frames */
        and_w(D(0), 0x1F);
        if (flag(M68K_SR_Z)) {
            move_w(D(0), 0xE1);                         /* SndID_Rumbling */
            call_routine(JmpTo3_PlaySound);
        }
    }
    boss_defeated_bounds();
}

/* ---- Casino Night 2 ------------------------------------------------------------------ */

static void cnz2_routine1(void)
{
    if (two_players()) { two_player_end(0x26A0); return; }
    if (lo16(Camera_X_pos, 0x27C0)) return;
    lock_left();
    max_y_target(0x62E);
    wr8_flags(W(0x8C54), 0xF9);                         /* the level layout: a wall */
    addi_m8(Dynamic_Resize_Routine, 2);
}
static void cnz2_routine2(void)
{
    if (lo16(Camera_X_pos, 0x2890)) return;
    wr8_flags(W(0x8C50), 0xF9);
    arena_min_first(0x2860, 0x28E0);
    fade_music();
    wr8_flags(Current_Boss_ID, 0x06);
    moveq(D(0), 0x2D);                                  /* PLCID_CnzBoss */
    call_routine(JmpTo2_LoadPLC);
    moveq(D(0), 0x1A);                                  /* PalID_CNZ_B */
    call_routine(JmpTo2_PalLoad_Now);
}
static void cnz2_routine4(void)
{
    if (lo16(Camera_X_pos, 0x2A00)) return;
    max_y_target(0x5D0);
    boss_defeated_bounds();
}
void abi_LevEvents_CNZ(void)
{
    call_routine(S2_SlotMachine);
    act2_gate(LevEvents_CNZ2_Index);
}

/* ---- Chemical Plant 2 ---------------------------------------------------------------- */

static void cpz2_routine1(void)
{
    if (lo16(Camera_X_pos, 0x2680)) return;
    lock_left();
    max_y_target(0x450);
    addi_m8(Dynamic_Resize_Routine, 2);
}
static void cpz2_routine2(void)
{
    if (lo16(Camera_X_pos, 0x2A20)) return;
    arena_min_first(0x2A20, 0x2A20);
    fade_music();
    wr8_flags(Current_Boss_ID, 0x01);
    moveq(D(0), 0x28);                                  /* PLCID_CpzBoss */
    jump_routine(JmpTo2_LoadPLC);                       /* bra.w */
}

/* ---- Death Egg ----------------------------------------------------------------------- */

static void dez_routine1(void)
{
    move_w(D(0), 0x140);
    cmp_w(M68K.d[0], m68k_rd16(Camera_X_pos));
    if (!flag(M68K_SR_C) && !flag(M68K_SR_Z)) return;  /* bhi */
    addi_m8(Dynamic_Resize_Routine, 2);
    call_routine(JmpTo_AllocateObject);
    if (!flag(M68K_SR_Z)) return;
    wr8_flags(A[1], 0xAF);                              /* ObjID_MechaSonic */
    wr8_flags(A[1] + 0x28, 0x48);
    wr16_flags(A[1] + 0x08, 0x348);
    wr16_flags(A[1] + 0x0C, 0x0A0);
    moveq(D(0), 0x30);                                  /* PLCID_FieryExplosion */
    jump_routine(JmpTo2_LoadPLC);
}
static void dez_routine3(void)
{
    move_m16(Camera_Min_X_pos, Camera_X_pos);
    if (lo16(Camera_X_pos, 0x300)) return;
    addi_m8(Dynamic_Resize_Routine, 2);
    moveq(D(0), 0x31);                                  /* PLCID_DezBoss */
    jump_routine(JmpTo2_LoadPLC);
}
static void dez_routine4(void)
{
    move_m16(Camera_Min_X_pos, Camera_X_pos);
    move_w(D(0), 0x680);
    cmp_w(M68K.d[0], m68k_rd16(Camera_X_pos));
    if (!flag(M68K_SR_C) && !flag(M68K_SR_Z)) return;  /* bhi */
    addi_m8(Dynamic_Resize_Routine, 2);
    wr16_flags(Camera_Min_X_pos, M68K.d[0]);
    add_w(D(0), 0xC0);
    wr16_flags(Camera_Max_X_pos, M68K.d[0]);
}

/* ---- Aquatic Ruin 2 ------------------------------------------------------------------ */

static void arz2_routine1(void)
{
    if (lo16(Camera_X_pos, 0x2810)) return;
    lock_left();
    max_y_target(0x400);
    addi_m8(Dynamic_Resize_Routine, 2);
    wr8_flags(Current_Boss_ID, 0x04);
    moveq(D(0), 0x2B);                                  /* PLCID_ArzBoss */
    call_routine(JmpTo2_LoadPLC);
}
static void arz2_routine2(void)
{
    if (lo16(Camera_X_pos, 0x2A40)) return;
    arena_max_first(0x2A40);
    fade_music();
    call_routine(JmpTo_AllocateObject);
    if (flag(M68K_SR_Z)) wr8_flags(A[1], 0x89);         /* ObjID_ARZBoss */
}
static void arz2_routine3(void)
{
    if (!lo16(Camera_Y_pos, 0x3F8)) {
        wr16_flags(Camera_Min_Y_pos, 0x3F8);
        wr16_flags(Tails_Min_Y_pos, 0x3F8);
    }
    addi_m8(Boss_spawn_delay, 1);
    if (lo8(Boss_spawn_delay, 0x5A)) return;
    boss_music();
}

/* ---- Sky Chase ----------------------------------------------------------------------- */

static void scz_speed(uint16_t x, uint16_t y)            /* Tornado_Velocity_X / _Y */
{
    wr16_flags(W(0xF736), x);
    wr16_flags(W(0xF738), y);
}
static void scz_routine1(void) { scz_speed(1, 0); addi_m8(Dynamic_Resize_Routine, 2); }
static void scz_routine2(void)
{
    if (lo16(Camera_X_pos, 0x1180)) return;
    scz_speed(0xFFFF, 1);
    wr16_flags(Camera_Max_Y_pos_target, 0x500);
    addi_m8(Dynamic_Resize_Routine, 2);
}
static void scz_routine3(void)
{
    if (lo16(Camera_Y_pos, 0x500)) return;
    scz_speed(1, 0);
    addi_m8(Dynamic_Resize_Routine, 2);
}
static void scz_routine4(void)
{
    if (lo16(Camera_X_pos, 0x1400)) return;
    scz_speed(0, 0);
    addi_m8(Dynamic_Resize_Routine, 2);
}
void abi_LevEvents_SCZ(void)
{
    uint8_t act = m68k_rd8(Current_Act);
    ccr_logic(act, 8);
    if (act) return;                                    /* bne.w LevEvents_SCZ2: rts */
    resize_routine(LevEvents_SCZ_Index);
}

/* ---- the moving background: Hill Top's lava, Wing Fortress' ship -------------------- */

#define Camera_BG_X_pos            W(0xEE08)
#define Camera_BG_Y_pos            W(0xEE0C)
#define Camera_X_pos_diff          W(0xEEB0)
#define Camera_Y_pos_diff          W(0xEEB2)
#define Camera_BG_X_pos_diff       W(0xEEB4)
#define Camera_BG_Y_pos_diff       W(0xEEB6)
#define Screen_Shaking_Flag_HTZ    W(0xEEBC)
#define Screen_Shaking_Flag        W(0xEEBD)
#define Camera_BG_X_offset         W(0xEEE2)
#define Camera_BG_Y_offset         W(0xEEE4)
#define HTZ_Terrain_Delay          W(0xEEE6)
#define HTZ_Terrain_Direction      W(0xEEE8)
#define Timer_frames               W(0xFE04)
#define WFZ_LevEvent_Subrout       W(0xF660)
#define WFZ_BG_Y_Speed             W(0xF662)
#define Tornado_follow             W(0xF7CC)
#define PlaySound                  0x001370u
#define LevEvents_HTZ              0x00E986u
#define LevEvents_HTZ_Index        0x00E99Cu
#define LevEvents_HTZ_Routine1     0x00E9A2u
#define LevEvents_HTZ_Routine2     0x00EA0Eu
#define LevEvents_HTZ_Routine3     0x00EB14u
#define LevEvents_HTZ2             0x00EBEAu
#define LevEvents_HTZ2_Index       0x00EBFCu
#define LevEvents_HTZ2_Routine1    0x00EC0Eu
#define LevEvents_HTZ2_Routine2    0x00EC90u
#define LevEvents_HTZ2_Routine3    0x00ED96u
#define LevEvents_HTZ2_Routine4    0x00EDFAu
#define LevEvents_HTZ2_Routine5    0x00EEF8u
#define LevEvents_HTZ2_Routine6    0x00EF84u
#define LevEvents_HTZ2_Routine7    0x00EFAAu
#define LevEvents_HTZ2_Routine8    0x00EFE8u
#define LevEvents_HTZ2_Routine9    0x00F020u
#define LevEvents_WFZ              0x00E842u
#define LevEvents_WFZ_Index2       0x00E85Cu
#define LevEvents_WFZ_Index        0x00E862u
#define LevEvents_WFZ_Routine1     0x00E86Au
#define LevEvents_WFZ_Routine2     0x00E88Eu
#define LevEvents_WFZ_Routine3     0x00E8C0u
#define LevEvents_WFZ_Routine4     0x00E904u
#define LevEvents_WFZ_Routine5     0x00E94Au
#define LevEvents_WFZ_Routine6     0x00E96Cu
#define LevEvents_WFZ_RoutineNull 0x00E984u

static void move_m32(uint32_t dst, uint32_t src) { uint32_t v = m68k_rd32(src); m68k_wr32(dst, v); ccr_logic(v, 32); }

/* ScrollBG: d0 / d1 the camera's x / y; the background's step toward them, 16 at most. */
static void scroll_bg_axis(int r, uint32_t pos, uint32_t offset, uint32_t out)
{
    sub_w(D(r), m68k_rd16(pos));
    sub_w(D(r), m68k_rd16(offset));
    if (flag(M68K_SR_N)) {
        cmp_w(M68K.d[r], 0xFFF0);
        if (!gt()) move_w(D(r), 0xFFF0);
    } else {
        cmp_w(M68K.d[r], 0x10);
        if (!flag(M68K_SR_C)) move_w(D(r), 0x10);
    }
    wr8_flags(out, lo_b(M68K.d[r]));                    /* move.b: the diff's high byte */
}
static void scroll_bg(void)
{
    scroll_bg_axis(0, Camera_BG_X_pos, Camera_BG_X_offset, Camera_BG_X_pos_diff);
    scroll_bg_axis(1, Camera_BG_Y_pos, Camera_BG_Y_offset, Camera_BG_Y_pos_diff);
}
/* The background follows the camera: its diffs copied, then ScrollBG (bra). */
static void bg_follow(void)
{
    move_m16(Camera_BG_X_pos_diff, Camera_X_pos_diff);
    move_m16(Camera_BG_Y_pos_diff, Camera_Y_pos_diff);
    move_w(D(0), m68k_rd16(Camera_X_pos));
    move_w(D(1), m68k_rd16(Camera_Y_pos));
    scroll_bg();
}

/* The earthquake starts: the background takes the camera's place (offsets, its y $100 up). */
static void quake_start(bool far, uint16_t y_offset, int8_t step)
{
    wr8_flags(Screen_Shaking_Flag_HTZ, 1);
    move_m32(Camera_BG_X_pos, Camera_X_pos);
    move_m32(Camera_BG_Y_pos, Camera_Y_pos);
    moveq(D(0), 0);
    wr16_flags(Camera_BG_X_pos_diff, M68K.d[0]);
    wr16_flags(Camera_BG_Y_pos_diff, M68K.d[0]);
    if (far) {                                          /* the lava's far section */
        wr16_flags(Camera_BG_X_offset, 0xF980);
        add_m16(Camera_BG_X_pos, 0x480);
    } else {
        wr16_flags(Camera_BG_X_offset, M68K.d[0]);
    }
    wr16_flags(Camera_BG_Y_offset, y_offset);
    sub_m16(Camera_BG_Y_pos, 0x100);
    wr16_flags(HTZ_Terrain_Delay, 0);
    if (step > 0) addi_m8(Dynamic_Resize_Routine, (uint8_t)step);
    else subi_m8(Dynamic_Resize_Routine, (uint8_t)-step);
}
/* Before the earthquake: the background catches up with the camera, then the flag clears. */
static void quake_catch_up(void)
{
    uint8_t f = m68k_rd8(Screen_Shaking_Flag_HTZ);
    ccr_logic(f, 8);
    if (!f) return;
    move_w(D(0), 0x200);
    moveq(D(1), 0);
    wr16_flags(Camera_BG_X_pos_diff, M68K.d[1]);
    wr16_flags(Camera_BG_Y_pos_diff, M68K.d[1]);
    scroll_bg();
    move_w(D(1), lo_w(M68K.d[1]) | lo_w(M68K.d[0]));   /* or.w d0,d1 */
    if (!flag(M68K_SR_Z)) return;
    wr8_flags(Screen_Shaking_Flag_HTZ, 0);
}
/* The ground rising (to top) or sinking (to bottom), a step every 4 frames, a rumble every
 * 64; at either end a pause of $78 frames, then the other way. */
static void quake_shake(uint16_t top, uint16_t bottom)
{
    uint8_t sinking = m68k_rd8(HTZ_Terrain_Direction);
    ccr_logic(sinking, 8);
    if (!sinking ? !cmpi16(Camera_BG_Y_offset, top) : !cmpi16(Camera_BG_Y_offset, bottom)) {
        move_w(D(0), m68k_rd16(Timer_frames));
        move_w(D(1), M68K.d[0]);
        and_w(D(0), 3);
        if (!flag(M68K_SR_Z)) return;
        if (!sinking) add_m16(Camera_BG_Y_offset, 1); else sub_m16(Camera_BG_Y_offset, 1);
        and_w(D(1), 0x3F);
        if (!flag(M68K_SR_Z)) return;
        move_w(D(0), 0xE1);                             /* SndID_Rumbling */
        call_routine(PlaySound);
        return;
    }
    wr8_flags(Screen_Shaking_Flag, 0);                  /* .flip_delay */
    sub_m16(HTZ_Terrain_Delay, 1);
    if (!flag(M68K_SR_N)) return;
    wr16_flags(HTZ_Terrain_Delay, 0x78);
    { uint8_t v = (uint8_t)(m68k_rd8(HTZ_Terrain_Direction) ^ 1); m68k_wr8(HTZ_Terrain_Direction, v); ccr_logic(v, 8); }
    wr8_flags(Screen_Shaking_Flag, 1);
}
/* _Continue: inside [left, right) the background follows; out of it, the earthquake ends
 * (the background back in place, the step back or on: left_step / right_step). */
static void quake_continue(uint16_t left, uint16_t right, int8_t left_step)
{
    int8_t step;
    if (lo16(Camera_X_pos, left)) step = left_step;
    else if (lo16(Camera_X_pos, right)) { bg_follow(); return; }
    else step = 2;
    m68k_wr32(Camera_BG_X_pos, 0x04000000u); ccr_logic(0x04000000u, 32);
    moveq(D(0), 0);
    m68k_wr32(Camera_BG_Y_pos, M68K.d[0]); ccr_logic(0, 32);
    m68k_wr32(Camera_BG_X_offset, M68K.d[0]); ccr_logic(0, 32);
    wr8_flags(HTZ_Terrain_Direction, M68K.d[0]);
    if (step > 0) addi_m8(Dynamic_Resize_Routine, (uint8_t)step);
    else subi_m8(Dynamic_Resize_Routine, (uint8_t)-step);
    move_w(D(0), 0xF8);                                 /* SndID_LavaBall: the rumble's end */
    call_routine(PlaySound);
}

/* ---- Hill Top 1 ---------------------------------------------------------------------- */

static void htz_routine1(void)
{
    if (!lo16(Camera_Y_pos, 0x400) && !lo16(Camera_X_pos, 0x1800)) { quake_start(false, 0x140, 2); return; }
    quake_catch_up();
}
static void htz_routine2(void)
{
    if (!lo16(Camera_X_pos, 0x1978)) {
        if (!lo16(Camera_X_pos, 0x1E00)) wr8_flags(Screen_Shaking_Flag, 0);
        else quake_shake(0x140, 0xE0);
    }
    quake_continue(0x1800, 0x1F00, -2);
}
static void htz_routine3(void)
{
    if (lo16(Camera_X_pos, 0x1F00)) { quake_start(false, 0x140, -2); return; }
    quake_catch_up();
}

/* ---- Hill Top 2 ---------------------------------------------------------------------- */

static void htz2_prepare(void)                          /* past the earthquakes: the boss's steps */
{
    if (lo16(Camera_X_pos, 0x2B00)) return;
    ccr_cmp(m68k_rd8(Dynamic_Resize_Routine), 0x0A, 8);
    if (!lt()) return;
    wr8_flags(Dynamic_Resize_Routine, 0x0A);
    wr8_flags(Screen_Shaking_Flag_HTZ, 0);
}
static void htz2_routine1(void)
{
    if (lo16(Camera_X_pos, 0x14C0)) { quake_catch_up(); return; }
    quake_start(false, 0x2C0, 2);
    if (lo16(Camera_Y_pos, 0x380)) return;
    wr16_flags(Camera_BG_X_offset, 0xF980);             /* the lower path: the far section */
    add_m16(Camera_BG_X_pos, 0x480);
    wr16_flags(Camera_BG_Y_offset, 0x300);
    addi_m8(Dynamic_Resize_Routine, 6);
}
static void htz2_routine2(void)
{
    if (!lo16(Camera_X_pos, 0x1678)) {
        if (!lo16(Camera_X_pos, 0x1A00)) wr8_flags(Screen_Shaking_Flag, 0);
        else quake_shake(0x2C0, 0);
    }
    quake_continue(0x14C0, 0x1B00, -2);
}
static void htz2_routine3(void)
{
    if (lo16(Camera_X_pos, 0x1B00)) { quake_start(false, 0x2C0, -2); return; }
    quake_catch_up();
}
static void htz2_routine4(void)
{
    if (!lo16(Camera_X_pos, 0x15F0) && lo16(Camera_X_pos, 0x1AC0)) quake_shake(0x300, 0);
    quake_continue(0x14C0, 0x1B00, -6);
}
static void htz2_routine5(void)
{
    if (lo16(Camera_X_pos, 0x1B00)) { quake_start(true, 0x300, -2); return; }
    quake_catch_up();
}
static void htz2_routine6(void)
{
    if (lo16(Camera_X_pos, 0x2C50)) return;
    lock_left();
    max_y_target(0x480);
    addi_m8(Dynamic_Resize_Routine, 2);
}
static void htz2_routine7(void)
{
    if (lo16(Camera_X_pos, 0x2EDF)) return;
    arena_min_first(0x2EE0, 0x2F5E);
    fade_music();
    wr8_flags(Current_Boss_ID, 0x03);
    moveq(D(0), 0x2A);                                  /* PLCID_HtzBoss */
    jump_routine(JmpTo2_LoadPLC);
}
static void htz2_routine9(void)
{
    uint8_t f = m68k_rd8(Boss_defeated_flag);
    ccr_logic(f, 8);
    if (!f) return;
    boss_defeated_bounds();
    if (lo16(Camera_X_pos, 0x30E0)) return;
    if (!lo16(Camera_Min_Y_pos, 0x428)) sub_m16(Camera_Min_Y_pos, 2);
    if (!lo16(Camera_Max_Y_pos_target, 0x430)) sub_m16(Camera_Max_Y_pos_target, 2);
}
void abi_LevEvents_HTZ(void)
{
    uint8_t act = m68k_rd8(Current_Act);
    ccr_logic(act, 8);
    if (act) { htz2_prepare(); resize_routine(LevEvents_HTZ2_Index); return; }   /* bne.w LevEvents_HTZ2 */
    resize_routine(LevEvents_HTZ_Index);
}

/* ---- Wing Fortress ------------------------------------------------------------------- */

static void wfz_routine1(void)
{
    move_m32(Camera_BG_X_pos, Camera_X_pos);
    move_m32(Camera_BG_Y_pos, Camera_Y_pos);
    moveq(D(0), 0);
    wr16_flags(Camera_BG_X_pos_diff, M68K.d[0]);
    wr16_flags(Camera_BG_Y_pos_diff, M68K.d[0]);
    wr16_flags(Camera_BG_X_offset, M68K.d[0]);
    wr16_flags(Camera_BG_Y_offset, M68K.d[0]);
    addi_m8(Dynamic_Resize_Routine, 2);
}
static void wfz_routine2(void)
{
    if (!lo16(Camera_X_pos, 0x2BC0) && !lo16(Camera_Y_pos, 0x580)) {
        addi_m8(Dynamic_Resize_Routine, 2);
        wr16_flags(WFZ_BG_Y_Speed, 0);
    }
    bg_follow();
}
static void wfz_routine3(void)                          /* the ship rises away */
{
    if (!cmpi16(Camera_BG_X_offset, 0x800)) add_m16(Camera_BG_X_offset, 2);
    ccr_cmp(m68k_rd16(Camera_BG_X_offset), 0x600, 16);
    if (!lt()) {
        move_w(D(0), m68k_rd16(WFZ_BG_Y_Speed));
        moveq(D(1), 4);
        cmp_w(M68K.d[0], 0x840);
        if (flag(M68K_SR_C)) {
            add_w(D(0), M68K.d[1]);
            wr16_flags(WFZ_BG_Y_Speed, M68K.d[0]);
        }
        lsr_w(D(0), 8);
        add_m16(Camera_BG_Y_offset, lo_w(M68K.d[0]));
    }
    bg_follow();
}
static void wfz_routine4(void)
{
    if (!cmpi16(Camera_BG_X_offset, 0xFD40)) {
        sub_m16(Camera_BG_X_offset, 2);
        if (!cmpi16(Camera_BG_Y_offset, 0x1B81)) {
            move_w(D(0), m68k_rd16(WFZ_BG_Y_Speed));
            if (!flag(M68K_SR_Z)) {
                moveq(D(1), 4);
                neg_w(D(1));
                add_w(D(0), M68K.d[1]);
                wr16_flags(WFZ_BG_Y_Speed, M68K.d[0]);
                lsr_w(D(0), 8);
            }
            add_w(D(0), 1);
            add_m16(Camera_BG_Y_offset, lo_w(M68K.d[0]));
        }
    }
    bg_follow();
}
static void wfz_routine5(void)                          /* the second jump table (WFZ_LevEvent_Subrout) */
{
    if (lo16(Camera_X_pos, 0x2880)) return;
    if (lo16(Camera_Y_pos, 0x400)) return;
    add_m16(WFZ_LevEvent_Subrout, 2);
    moveq(D(0), 0x3E);                                  /* PLCID_WfzBoss */
    call_routine(JmpTo2_LoadPLC);
    wr16_flags(Camera_Min_X_pos, 0x2880);
}
static void wfz_routine6(void)
{
    if (lo16(Camera_Y_pos, 0x500)) return;
    add_m16(WFZ_LevEvent_Subrout, 2);
    m68k_wr8(Tornado_follow, 0xFF);                     /* st: no flags */
    moveq(D(0), 0x3F);                                  /* PLCID_Tornado */
    call_routine(JmpTo2_LoadPLC);
}
void abi_LevEvents_WFZ(void)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(Dynamic_Resize_Routine));
    move_w(D(0), m68k_rd16(LevEvents_WFZ_Index + sext_w(lo_w(M68K.d[0]))));
    run_target(LevEvents_WFZ_Index + sext_w(lo_w(M68K.d[0])), false);   /* jsr */
    move_w(D(0), m68k_rd16(WFZ_LevEvent_Subrout));
    move_w(D(0), m68k_rd16(LevEvents_WFZ_Index2 + sext_w(lo_w(M68K.d[0]))));
    run_target(LevEvents_WFZ_Index2 + sext_w(lo_w(M68K.d[0])), true);
}

/* ---- the dispatch ---------------------------------------------------------------------- */

static void run_target(uint32_t target, bool jump)
{
    switch (target) {
    case LevEvents_EHZ:           abi_LevEvents_EHZ(); break;
    case LevEvents_EHZ2_Routine1: ehz2_routine1(); break;
    case LevEvents_EHZ2_Routine2: ehz2_routine2(); break;
    case LevEvents_EHZ2_Routine3: ehz2_routine3(); break;
    case LevEvents_EHZ2_Routine4: ehz2_routine4(); break;
    case LevEvents_MTZ3:          abi_LevEvents_MTZ3(); break;
    case LevEvents_MTZ3_Routine1: mtz3_routine1(); break;
    case LevEvents_MTZ3_Routine2: mtz3_routine2(); break;
    case LevEvents_MTZ3_Routine3: mtz3_routine3(); break;
    case LevEvents_MTZ3_Routine4: mtz3_routine4(); break;
    case LevEvents_MTZ3_Routine5: boss_defeated_bounds(); break;
    case LevEvents_OOZ:           act2_gate(LevEvents_OOZ2_Index); break;
    case LevEvents_OOZ2_Routine1: ooz2_routine1(); break;
    case LevEvents_OOZ2_Routine2: ooz2_routine2(); break;
    case LevEvents_OOZ2_Routine3: boss_wait(0x1D8, 0x55); break;   /* ObjID_OOZBoss */
    case LevEvents_OOZ2_Routine4: ooz2_routine4(); break;
    case LevEvents_MCZ:           act2_gate(LevEvents_MCZ2_Index); break;
    case LevEvents_MCZ2_Routine1: mcz2_routine1(); break;
    case LevEvents_MCZ2_Routine2: mcz2_routine2(); break;
    case LevEvents_MCZ2_Routine3: boss_wait(0x5C8, 0x57); break;   /* ObjID_MCZBoss */
    case LevEvents_MCZ2_Routine4: mcz2_routine4(); break;
    case LevEvents_CNZ:           abi_LevEvents_CNZ(); break;
    case LevEvents_CNZ2_Routine1: cnz2_routine1(); break;
    case LevEvents_CNZ2_Routine2: cnz2_routine2(); break;
    case LevEvents_CNZ2_Routine3: boss_wait(0x4E0, 0x51); break;   /* ObjID_CNZBoss */
    case LevEvents_CNZ2_Routine4: cnz2_routine4(); break;
    case LevEvents_CPZ:           act2_gate(LevEvents_CPZ2_Index); break;
    case LevEvents_CPZ2_Routine1: cpz2_routine1(); break;
    case LevEvents_CPZ2_Routine2: cpz2_routine2(); break;
    case LevEvents_CPZ2_Routine3: boss_wait(0x448, 0x5D); break;   /* ObjID_CPZBoss */
    case LevEvents_CPZ2_Routine4: boss_defeated_bounds(); break;
    case LevEvents_DEZ:           resize_routine(LevEvents_DEZ_Index); break;
    case LevEvents_DEZ_Routine1:  dez_routine1(); break;
    case LevEvents_DEZ_Routine3:  dez_routine3(); break;
    case LevEvents_DEZ_Routine4:  dez_routine4(); break;
    case LevEvents_ARZ:           act2_gate(LevEvents_ARZ2_Index); break;
    case LevEvents_ARZ2_Routine1: arz2_routine1(); break;
    case LevEvents_ARZ2_Routine2: arz2_routine2(); break;
    case LevEvents_ARZ2_Routine3: arz2_routine3(); break;
    case LevEvents_ARZ2_Routine4: boss_defeated_bounds(); break;
    case LevEvents_SCZ:           abi_LevEvents_SCZ(); break;
    case LevEvents_SCZ_Routine1:  scz_routine1(); break;
    case LevEvents_SCZ_Routine2:  scz_routine2(); break;
    case LevEvents_SCZ_Routine3:  scz_routine3(); break;
    case LevEvents_SCZ_Routine4:  scz_routine4(); break;
    case LevEvents_WFZ:           abi_LevEvents_WFZ(); break;
    case LevEvents_WFZ_Routine1:  wfz_routine1(); break;
    case LevEvents_WFZ_Routine2:  wfz_routine2(); break;
    case LevEvents_WFZ_Routine3:  wfz_routine3(); break;
    case LevEvents_WFZ_Routine4:  wfz_routine4(); break;
    case LevEvents_WFZ_Routine5:  wfz_routine5(); break;
    case LevEvents_WFZ_Routine6:  wfz_routine6(); break;
    case LevEvents_HTZ:           abi_LevEvents_HTZ(); break;
    case LevEvents_HTZ_Routine1:  htz_routine1(); break;
    case LevEvents_HTZ_Routine2:  htz_routine2(); break;
    case LevEvents_HTZ_Routine3:  htz_routine3(); break;
    case LevEvents_HTZ2_Routine1: htz2_routine1(); break;
    case LevEvents_HTZ2_Routine2: htz2_routine2(); break;
    case LevEvents_HTZ2_Routine3: htz2_routine3(); break;
    case LevEvents_HTZ2_Routine4: htz2_routine4(); break;
    case LevEvents_HTZ2_Routine5: htz2_routine5(); break;
    case LevEvents_HTZ2_Routine6: htz2_routine6(); break;
    case LevEvents_HTZ2_Routine7: htz2_routine7(); break;
    case LevEvents_HTZ2_Routine8: boss_wait(0x478, 0x52); break;   /* ObjID_HTZBoss */
    case LevEvents_HTZ2_Routine9: htz2_routine9(); break;
    case LevEvents_001: case LevEvents_WZ: case LevEvents_003: case LevEvents_MTZ: case LevEvents_HPZ:
    case LevEvents_009: case LevEvents_DEZ_Routine2: case LevEvents_DEZ_Routine5:
    case LevEvents_WFZ_RoutineNull: case LevEvents_SCZ_RoutineNull: break;
    default:                      if (jump) jump_routine(target); else call_routine(target); break;
    }
}

void abi_RunDynamicLevelEvents(void)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(S2_Current_Zone));
    add_w(D(0), M68K.d[0]);
    move_w(D(0), m68k_rd16(DynamicLevelEventIndex + sext_w(lo_w(M68K.d[0]))));
    run_target(DynamicLevelEventIndex + sext_w(lo_w(M68K.d[0])), false);   /* jsr Index(pc,d0.w) */
    moveq(D(1), 2);
    move_w(D(0), m68k_rd16(Camera_Max_Y_pos_target));
    sub_w(D(0), m68k_rd16(Camera_Max_Y_pos));
    if (flag(M68K_SR_Z)) return;
    if (!flag(M68K_SR_C)) {                             /* down: faster in the air */
        move_w(D(0), m68k_rd16(Camera_Y_pos));
        add_w(D(0), 8);
        cmp_w(M68K.d[0], m68k_rd16(Camera_Max_Y_pos));
        if (!flag(M68K_SR_C) && btst(m68k_rd8(MainCharacter_status), 1)) {
            add_w(D(1), M68K.d[1]);
            add_w(D(1), M68K.d[1]);
        }
    } else {
        neg_w(D(1));                                    /* up */
        move_w(D(0), m68k_rd16(Camera_Y_pos));
        cmp_w(M68K.d[0], m68k_rd16(Camera_Max_Y_pos_target));
        if (!flag(M68K_SR_C) && !flag(M68K_SR_Z)) {     /* bls: not when lower or same */
            wr16_flags(Camera_Max_Y_pos, M68K.d[0]);
            wr16_flags(Camera_Max_Y_pos, m68k_rd16(Camera_Max_Y_pos) & 0xFFFE);
        }
    }
    add_m16(Camera_Max_Y_pos, lo_w(M68K.d[1]));
    wr8_flags(Camera_Max_Y_Pos_Changing, 1);
}

/* ---- After a boss (or a super Sonic): the level's music again, its animals and explosions -- */
void abi_PlayLevelMusic(void)
{
    move_w(D(0), m68k_rd16(Level_Music));
    jump_routine(S2_PlayMusic);
}
void abi_LoadPLC_AnimalExplosion(void)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(S2_Current_Zone));
    A[2] = Animal_PLCTable;
    move_b(D(0), m68k_rd8(A[2] + sext_w(lo_w(M68K.d[0]))));
    call_routine(S2_LoadPLC);
    moveq(D(0), PLCID_Explosion);
    call_routine(S2_LoadPLC);
}
