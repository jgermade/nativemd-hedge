/*
 * title.c - the title screen (s2disasm: s2.asm TitleScreen, TitleScreen_Loop, the choice of
 * one player / two players / options, TitleScreen_Demo, TailsNameCheat; REV01, fixBugs = 0).
 *
 * TitleScreen waits for frames: a hybrid-run check only. TailsNameCheat returns: a routine
 * suite. The callees get the registers the original gives them. Every address and immediate checked against the ROM's bytes.
 */
#include "sonic2.h"

#include "ops.h"

#define D(n) (&M68K.d[n])

#define VDP_CTRL 0xC00004u

/* RAM (s2.sym) */
enum {
    Object_Display_Lists = 0xFFAC00, IntroSonic = 0xFFB040, Camera_RAM = 0xFFEE00,
    Camera_X_pos = 0xFFEE00, Sonic_Pos_Record_Index = 0xFFEED2, Sonic_Pos_Record_Buf = 0xFFE500,
    Target_palette = 0xFFFB80, Normal_palette = 0xFFFB00, Debug_placement_mode = 0xFFFE08,
    Current_ZoneAndAct = 0xFFFE10, Life_count = 0xFFFE12, Current_Special_StageAndAct = 0xFFFE16,
    Continue_count = 0xFFFE18, Ring_count = 0xFFFE20, Timer = 0xFFFE22, Score = 0xFFFE26,
    Last_star_pole_hit = 0xFFFE30, Life_count_2P = 0xFFFEC6, Ring_count_2P = 0xFFFED0,
    Timer_2P = 0xFFFED2, Score_2P = 0xFFFED6, Last_star_pole_hit_2P = 0xFFFEE0,
    Results_Data_2P = 0xFFFF20, Title_screen_option = 0xFFFF86, Current_Zone_2P = 0xFFFF88,
    Two_player_mode_copy = 0xFFFF8A, Options_menu_box = 0xFFFF8C, Got_Emerald = 0xFFFFB0,
    Got_Emeralds_array = 0xFFFFB2, Next_Extra_life_score = 0xFFFFC0,
    Next_Extra_life_score_2P = 0xFFFFC4, Level_select_flag = 0xFFFFD0,
    Correct_cheat_entries = 0xFFFFD4, Correct_cheat_entries_2 = 0xFFFFD6, unk_FFDA = 0xFFFFDA,
    Demo_mode_flag = 0xFFFFF0, Demo_number = 0xFFFFF2, Debug_mode_flag = 0xFFFFFA,
    Level_started_flag = 0xFFF711,
};
/* ROM */
enum {
    ArtNem_CreditText = 0x00BD26, off_B2B0 = 0x00B2B0, loc_B272 = 0x00B272,
    ArtNem_Title = 0x074F6C, ArtNem_TitleSprites = 0x07667A, ArtNem_MenuJunk = 0x078CBC,
    ArtNem_Player1VS2 = 0x003DF4, ArtNem_FontStuff = 0x07C43A, MapEng_TitleScreen = 0x074DC6,
    MapEng_TitleBack = 0x074E3A, MapEng_TitleLogo = 0x074E86, CopyrightText = 0x003E82,
    DemoLevels = 0x003DAC, TailsNameCheat_Buttons = 0x003DEE,
};
enum { obj0e_intro_complete = 0x2F };

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static bool dbf(int n)
{
    uint16_t c = (uint16_t)(M68K.d[n] - 1);
    M68K.d[n] = set_w(M68K.d[n], c);
    return c != 0xFFFF;
}
static void wr8_flags(uint32_t a, uint32_t v)  { m68k_wr8(a, (uint8_t)v); ccr_logic(v, 8); }
static void wr16_flags(uint32_t a, uint32_t v) { m68k_wr16(a, (uint16_t)v); ccr_logic(v, 16); }
static void wr32_flags(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }

static void clear_ram(uint32_t start, uint16_t longs)  /* clearRAM: a1, d0 = 0, d1 = count - 1 */
{
    M68K.a[1] = sext_w(start & 0xFFFF);
    moveq(D(0), 0);
    move_w(D(1), longs - 1);
    do {
        wr32_flags(M68K.a[1], M68K.d[0]);
        M68K.a[1] += 4;
    } while (dbf(1));
}

static void nem_dec(uint32_t vdp_cmd, uint32_t art)
{
    wr32_flags(VDP_CTRL, vdp_cmd);
    M68K.a[0] = art;
    call_routine(S2_NemDec);
}

static void eni_dec(uint32_t map, uint16_t tile)        /* into Chunk_Table */
{
    M68K.a[1] = S2_Chunk_Table;
    M68K.a[0] = map;
    move_w(D(0), tile);
    call_routine(S2_EniDec);
}

static void plane_map(uint32_t cmd, int8_t w, int8_t h) /* Chunk_Table to a 64-cell plane */
{
    M68K.a[1] = S2_Chunk_Table;
    M68K.d[0] = cmd;
    ccr_logic(cmd, 32);
    moveq(D(1), w);
    moveq(D(2), h);
    call_routine(S2_PlaneMapToVRAM_H40);
}

/* The lives, rings, time and score of both players, and the next extra life (5000). */
static void reset_counters(void)
{
    wr8_flags(Life_count, 3);
    wr8_flags(Life_count_2P, 3);
    moveq(D(0), 0);
    wr16_flags(Ring_count, M68K.d[0]);
    wr32_flags(Timer, M68K.d[0]);
    wr32_flags(Score, M68K.d[0]);
    wr16_flags(Ring_count_2P, M68K.d[0]);
    wr32_flags(Timer_2P, M68K.d[0]);
    wr32_flags(Score_2P, M68K.d[0]);
}

static void clear_emeralds(void)                        /* d0 = 0 */
{
    wr16_flags(Got_Emerald, M68K.d[0]);
    wr32_flags(Got_Emeralds_array, M68K.d[0]);
    wr32_flags(Got_Emeralds_array + 4, M68K.d[0]);
}

/* ---- TailsNameCheat: up, down, down, down, up swaps the console's region flag ----------- */
void abi_TailsNameCheat(void)
{
    M68K.a[0] = TailsNameCheat_Buttons;
    move_w(D(0), m68k_rd16(Correct_cheat_entries));
    M68K.a[0] += sext_w(lo_w(M68K.d[0]));               /* adda.w d0,a0 */
    move_b(D(0), m68k_rd8(S2_Ctrl_1_Press));
    and_b(D(0), 0x0F);                                  /* the D-pad */
    if (!lo_b(M68K.d[0])) return;
    cmp_b(M68K.d[0], m68k_rd8(M68K.a[0]));
    if (flag(M68K_SR_Z)) {
        add_m16(Correct_cheat_entries, 1);              /* addq.w #1 */
        uint8_t next = m68k_rd8(M68K.a[0] + 1);         /* tst.b 1(a0) */
        ccr_logic(next, 8);
        if (next) return;
        bchg_m8(S2_Graphics_Flags, 7);                  /* Japan <-> overseas: TM, Tails / Miles */
        move_b(D(0), 0xB5);                             /* SndID_Ring */
        call_routine(S2_PlaySound);
    }
    wr16_flags(Correct_cheat_entries, 0);
}

/* ---- TitleScreen ------------------------------------------------------------------------ */
static void start_game(void)                            /* START on the title's menu */
{
    wr8_flags(S2_Game_Mode, 0x0C);                      /* GameModeID_Level */
    reset_counters();
    wr8_flags(Continue_count, M68K.d[0]);
    wr32_flags(Next_Extra_life_score, 5000);
    wr32_flags(Next_Extra_life_score_2P, 5000);
    move_b(D(0), 0xF9);                                 /* MusID_FadeOut */
    call_routine(S2_PlaySound);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(Title_screen_option));
    if (lo_b(M68K.d[0])) {                              /* TitleScreen_CheckIfChose2P */
        sub_b(D(0), 1);                                 /* subq.b #1,d0 */
        if (lo_b(M68K.d[0])) {                          /* TitleScreen_ChoseOptions */
            wr8_flags(S2_Game_Mode, 0x24);              /* GameModeID_OptionsMenu */
            wr8_flags(Options_menu_box, 0);
            return;
        }
        moveq(D(1), 1);
        wr16_flags(Two_player_mode_copy, M68K.d[1]);
        wr16_flags(S2_Two_player_mode, M68K.d[1]);
        moveq(D(0), 0);
        clear_emeralds();
        wr8_flags(S2_Game_Mode, 0x1C);                  /* GameModeID_2PLevelSelect */
        wr8_flags(Current_Zone_2P, 0);
        return;
    }
    moveq(D(0), 0);                                     /* one player */
    wr16_flags(Two_player_mode_copy, M68K.d[0]);
    wr16_flags(S2_Two_player_mode, M68K.d[0]);
    wr16_flags(Current_ZoneAndAct, M68K.d[0]);          /* emerald_hill_zone_act_1 */
    uint8_t ls = m68k_rd8(Level_select_flag);
    ccr_logic(ls, 8);
    if (ls && btst(m68k_rd8(S2_Ctrl_1), 6)) {           /* the level select cheat, A held */
        wr8_flags(S2_Game_Mode, 0x28);                  /* GameModeID_LevelSelect */
        return;
    }
    wr16_flags(Current_Special_StageAndAct, M68K.d[0]);
    clear_emeralds();
}

static void start_demo(void)                            /* TitleScreen_Demo: the timer ran out */
{
    move_b(D(0), 0xF9);                                 /* MusID_FadeOut */
    call_routine(S2_PlaySound);
    move_w(D(0), m68k_rd16(Demo_number));
    and_w(D(0), 7);
    add_w(D(0), M68K.d[0]);
    move_w(D(0), m68k_rd16(DemoLevels + lo_w(M68K.d[0])));   /* move.w DemoLevels(pc,d0.w),d0 */
    wr16_flags(Current_ZoneAndAct, M68K.d[0]);
    add_m16(Demo_number, 1);
    ccr_cmp(m68k_rd16(Demo_number), 4, 16);             /* cmpi.w #4: four demos */
    if (!flag(M68K_SR_C)) wr16_flags(Demo_number, 0);
    wr16_flags(Demo_mode_flag, 1);
    wr8_flags(S2_Game_Mode, 0x08);                      /* GameModeID_Demo */
    ccr_cmp(m68k_rd16(Current_ZoneAndAct), 0, 16);      /* Emerald Hill: two players */
    if (flag(M68K_SR_Z)) wr16_flags(S2_Two_player_mode, 1);
    reset_counters();
    wr32_flags(Next_Extra_life_score, 5000);
    wr32_flags(Next_Extra_life_score_2P, 5000);
}

static void wait_vint(uint8_t routine)
{
    wr8_flags(S2_Vint_routine, routine);
    call_routine(S2_WaitForVint);
}

static void vdp_reg1_display_on(void)
{
    move_w(D(0), m68k_rd16(S2_VDP_Reg1_val));
    move_b(D(0), lo_b(M68K.d[0]) | 0x40);               /* ori.b #$40,d0 */
    wr16_flags(VDP_CTRL, M68K.d[0]);
}

void abi_TitleScreen(void)
{
    move_b(D(0), 0xFD);                                 /* MusID_Stop */
    call_routine(S2_PlayMusic);
    call_routine(S2_ClearPLC);
    call_routine(S2_Pal_FadeToBlack);
    M68K.sr = 0x2700;
    M68K.a[6] = VDP_CTRL;
    static const uint16_t regs[] = { 0x8004, 0x8230, 0x8407, 0x9001, 0x9200, 0x8B03, 0x8720 };
    for (unsigned i = 0; i < sizeof regs / sizeof regs[0]; i++) wr16_flags(M68K.a[6], regs[i]);
    m68k_clr8(S2_Water_fullscreen_flag);
    ccr_logic(0, 8);
    wr16_flags(M68K.a[6], 0x8C81);
    call_routine(S2_ClearScreen);
    clear_ram(Object_Display_Lists, 0x100);
    clear_ram(S2_Object_RAM, 0x800);
    clear_ram(S2_Misc_Variables, 0x40);
    clear_ram(Camera_RAM, 0x40);

    nem_dec(0x60000002u, ArtNem_CreditText);            /* "Sonic and Miles 'Tails' Prower in" */
    M68K.a[1] = off_B2B0;
    call_routine(loc_B272);
    clear_ram(Target_palette, 0x20);
    moveq(D(0), 3);                                     /* PalID_BGND */
    call_routine(S2_PalLoad_ForFade);
    call_routine(S2_Pal_FadeFromBlack);
    M68K.sr = 0x2700;

    nem_dec(0x40000000u, ArtNem_Title);                 /* the art, while the text shows */
    nem_dec(0x6A000000u, ArtNem_TitleSprites);
    nem_dec(0x7E400001u, ArtNem_MenuJunk);
    nem_dec(0x40400002u, ArtNem_Player1VS2);
    nem_dec(0x50000003u, ArtNem_FontStuff);
    wr8_flags(Last_star_pole_hit, 0);
    wr8_flags(Last_star_pole_hit_2P, 0);
    wr16_flags(Debug_placement_mode, 0);
    wr16_flags(Demo_mode_flag, 0);
    wr16_flags(unk_FFDA, 0);
    wr16_flags(S2_PalCycle_Timer, 0);
    wr16_flags(S2_Two_player_mode, 0);
    wr8_flags(Level_started_flag, 0);
    call_routine(S2_Pal_FadeToBlack);
    M68K.sr = 0x2700;

    eni_dec(MapEng_TitleScreen, 0x4000);                /* the background: plane B, $E000 */
    plane_map(0x60000003u, 40 - 1, 28 - 1);
    eni_dec(MapEng_TitleBack, 0x4000);                  /* its right part, column 40 */
    plane_map(0x60500003u, 24 - 1, 28 - 1);
    eni_dec(MapEng_TitleLogo, 0xE000);                  /* the emblem: plane A, $C000 */
    M68K.a[1] = S2_Chunk_Table + 0x858;                 /* planeLoc(40,28,26): the copyright */
    M68K.a[2] = CopyrightText;
    moveq(D(6), 11 - 1);
    do {
        wr16_flags(M68K.a[1], m68k_rd16(M68K.a[2]));    /* move.w (a2)+,(a1)+ */
        M68K.a[1] += 2;
        M68K.a[2] += 2;
    } while (dbf(6));
    plane_map(0x40000003u, 40 - 1, 28 - 1);

    clear_ram(Normal_palette, 0x40);                    /* Normal_palette to Target_palette_End */
    moveq(D(0), 1);                                     /* PalID_Title */
    call_routine(S2_PalLoad_ForFade);
    wr8_flags(Debug_mode_flag, 0);
    wr16_flags(S2_Two_player_mode, 0);
    wr16_flags(S2_Demo_Time_left, 60 * 10 + 40);
    m68k_clr16(S2_Ctrl_1);                              /* no leftover input skips the intro */
    ccr_logic(0, 16);
    wr8_flags(IntroSonic, 0x0E);                        /* ObjID_TitleIntro */
    wr8_flags(IntroSonic + 0x28, 2);                    /* subtype */
    call_routine(S2_RunObjects);
    call_routine(S2_BuildSprites);
    moveq(D(0), 0);                                     /* PLCID_Std1 */
    call_routine(S2_LoadPLC2);
    wr16_flags(Correct_cheat_entries, 0);
    wr16_flags(Correct_cheat_entries_2, 0);
    wr16_flags(Sonic_Pos_Record_Index, 4);              /* (six nops before: Beta 4's debug flags) */
    wr16_flags(Sonic_Pos_Record_Buf, 0);
    M68K.a[1] = sext_w(Results_Data_2P & 0xFFFF);
    moveq(D(0), 12 - 1);
    do {
        wr16_flags(M68K.a[1], 0xFFFF);                  /* move.w #-1,(a1)+ */
        M68K.a[1] += 2;
    } while (dbf(0));
    wr16_flags(Camera_X_pos, 0xFD80);                   /* -$280 */
    vdp_reg1_display_on();
    call_routine(S2_Pal_FadeFromBlack);

    for (;;) {                                          /* TitleScreen_Loop */
        wait_vint(0x04);                                /* VintID_Title */
        call_routine(S2_RunObjects);
        call_routine(S2_JmpTo_SwScrl_Title);
        call_routine(S2_BuildSprites);
        /* The masking sprite (art tile 0) at X 0, after one at X 4: the emblem in front. */
        M68K.a[1] = sext_w((S2_Sprite_Table + 4) & 0xFFFF);
        moveq(D(0), 0);
        moveq(D(6), 0x50 - 1);
        do {
            uint16_t tile = m68k_rd16(M68K.a[1]);       /* tst.w (a1) */
            ccr_logic(tile, 16);
            if (!tile) {
                ccr_set(M68K_SR_Z, !(M68K.d[0] & 4));   /* bchg #2,d0 */
                M68K.d[0] ^= 4;
                wr16_flags(M68K.a[1] + 2, M68K.d[0]);
            }
            M68K.a[1] += 8;                             /* addq.w #8,a1 */
        } while (dbf(6));
        call_routine(S2_RunPLC_RAM);
        call_routine(S2_TailsNameCheat);
        uint16_t t = m68k_rd16(S2_Demo_Time_left);
        ccr_logic(t, 16);
        if (!t) { start_demo(); return; }
        uint8_t done = m68k_rd8(IntroSonic + obj0e_intro_complete);
        ccr_logic(done, 8);
        if (!done) continue;                            /* START only once the intro has played */
        move_b(D(0), m68k_rd8(S2_Ctrl_1_Press));
        move_b(D(0), lo_b(M68K.d[0]) | m68k_rd8(S2_Ctrl_2_Press));
        and_b(D(0), 0x80);                              /* button_start_mask */
        if (lo_b(M68K.d[0])) { start_game(); return; }
    }
}
