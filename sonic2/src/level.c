/*
 * level.c - the level game mode (s2disasm: s2.asm Level, Level_MainLoop, the demo's end and
 * fade-out, Level_SetPlayerMode, InitPlayers; REV01, fixBugs = 0).
 *
 * Level waits for frames and never returns while the level runs: a hybrid-run check only.
 * Level_SetPlayerMode and InitPlayers return: routine suites. The callees get the registers
 * the original gives them. Every address and immediate checked against the ROM's
 * bytes (nmd-disasm 3EC4-450E), not the listing.
 */
#include "sonic2.h"

#include "ops.h"

#define D(n) (&M68K.d[n])

#define VDP_CTRL 0xC00004u

/* RAM (s2.sym) */
enum {
    Level_frame_counter = 0xFFFE04, Object_Display_Lists = 0xFFAC00, LevelOnly_Object_RAM = 0xFFB000,
    MiscLevelVariables = 0xFFF628, Oscillating_Data = 0xFFFE60, CNZ_saucer_data = 0xFFE700,
    Current_ZoneAndAct = 0xFFFE10, Debug_options_flag = 0xFFFFD2, Ctrl_1_Held = 0xFFF604,
    Debug_mode_flag = 0xFFFFFA, VDP_Command_Buffer = 0xFFDC00, VDP_Command_Buffer_Slot = 0xFFDCFC,
    Water_Level_1 = 0xFFF646, Water_Level_2 = 0xFFF648, Water_Level_3 = 0xFFF64A,
    Water_routine = 0xFFF64D, Water_on = 0xFFF64C, Last_star_pole_hit = 0xFFFE30,
    Saved_Water_move = 0xFFFE53, Demo_mode_flag = 0xFFFFF0, Level_Music = 0xFFFF90,
    TitleCard = 0xFFB080, TitleCard_Background = 0xFFB140, TitleCard_Left = 0xFFB1C0,
    Plc_Buffer = 0xFFF680, Vscroll_Factor_FG = 0xFFF616, Vscroll_Factor_P2_FG = 0xFFF61E,
    Ctrl_1_Logical = 0xFFF602, Ctrl_2_Logical = 0xFFF66A, Ctrl_2 = 0xFFF606,
    Control_Locked = 0xFFF7CC, Control_Locked_P2 = 0xFFF7CF, Level_started_flag = 0xFFF711,
    WaterSurface1 = 0xFFB380, WaterSurface2 = 0xFFB3C0, CPZPylon = 0xFFB340, Oil = 0xFFB380,
    Ring_count = 0xFFFE20, Timer = 0xFFFE22, Extra_life_flags = 0xFFFE1B, Ring_count_2P = 0xFFFED0,
    Timer_2P = 0xFFFED2, Extra_life_flags_2P = 0xFFFEC7, Time_Over_flag = 0xFFFE1A,
    Time_Over_flag_2P = 0xFFFECC, SlotMachine_Routine = 0xFFFF4E, SlotMachineInUse = 0xFFFF4C,
    Debug_placement_mode = 0xFFFE08, Level_Inactive_flag = 0xFFFE02, Rings_Collected = 0xFFFEF0,
    Rings_Collected_2P = 0xFFFEF2, Monitors_Broken = 0xFFFEF4, Monitors_Broken_2P = 0xFFFEF6,
    Loser_Time_Left = 0xFFFEF8, Update_HUD_score = 0xFFFE1F, Update_HUD_rings = 0xFFFE1D,
    Update_HUD_timer = 0xFFFE1E, Update_HUD_timer_2P = 0xFFFECA, Demo_button_index = 0xFFF790,
    Demo_button_index_2P = 0xFFF732, Ending_demo_number = 0xFFFFF4, Demo_press_counter = 0xFFF792,
    Demo_press_counter_2P = 0xFFF734, Palette_fade_range = 0xFFF626, PalChangeSpeed = 0xFFF794,
    Player_option = 0xFFFF72, Sonic_Dust = 0xFFD100, Tails_Dust = 0xFFD140,
};
/* Object fields (s2.constants.asm) */
enum { o_x_pos = 0x08, o_y_pos = 0x0C, o_anim_frame_duration = 0x1E, o_routine = 0x24,
       titlecard_x_target = 0x30, titlecard_location = 0x34, titlecard_leaveflag = 0x3E };
/* ROM */
enum {
    LevelArtPointers = 0x042594, WaterHeight = 0x004584, MusicList = 0x003EA0, MusicList2 = 0x003EB2,
    DemoScriptPointers = 0x004948, EndingDemoScriptPointers = 0x00498C, Demo_EHZ_Tails = 0x004D08,
    LoadPLC = 0x00161E, LoadTitleCard = 0x0157D2, PalLoad_Now = 0x00272E, PalLoad_Water_Now = 0x002746,
    PalLoad_Water_ForFade = 0x002764, Hud_Base = 0x04106E, LevelSizeLoad = 0x00BFBC,
    JmpTo_DeformBgLayer = 0x004F52, LoadZoneTiles = 0x004E98, JmpTo_loadZoneBlockMaps = 0x004F4C,
    LoadAnimatedBlocks = 0x0402D4, JmpTo_DrawInitialBG = 0x004F5E, ConvertCollisionArray = 0x01EAF0,
    LoadCollisionIndexes = 0x0049BC, WaterEffects = 0x00450E, OscillateNumInit = 0x004A70,
    ObjectsManager = 0x017AA4, RingsManager = 0x016F88, SpecialCNZBumpers = 0x0173BC,
    JmpTo_AniArt_Load = 0x004F58, SetLevelEndType = 0x004BD2, PauseGame = 0x001388,
    MoveSonicInDemo = 0x00481E, UpdateWaterSurface = 0x0044E4, PalCycle_Load = 0x0019DC,
    OscillateNumDo = 0x004AC6, ChangeRingFrame = 0x004B64, CheckLoadSignpostArt = 0x004C48,
    Pal_FadeToBlack_UpdateAllColours = 0x00248A,
};
/* Zones, game modes, objects, sounds, palettes, PLCs, VBlank routines (s2.constants.asm) */
enum {
    hidden_palace_zone = 0x08, oil_ocean_zone = 0x0A, casino_night_zone = 0x0C,
    chemical_plant_zone = 0x0D, aquatic_ruin_zone = 0x0F, wing_fortress_zone = 0x06,
    death_egg_zone = 0x0E, sky_chase_zone = 0x10, chemical_plant_zone_act_2 = 0x0D01,
    GameModeID_Demo = 0x08, GameModeID_Level = 0x0C, GameModeID_SegaScreen = 0x00,
    ObjID_Sonic = 0x01, ObjID_Tails = 0x02, ObjID_WaterSurface = 0x04, ObjID_Oil = 0x07,
    ObjID_SpindashDust = 0x08, ObjID_TitleCard = 0x34, ObjID_CPZPylon = 0x7C,
    MusID_FadeOut = 0xF9, PalID_BGND = 0x03, PalID_HPZ_U = 0x15, PalID_CPZ_U = 0x16, PalID_ARZ_U = 0x17,
    PLCID_Std2 = 0x01, PLCID_MilesLife2P = 0x06, VintID_Level = 0x08, VintID_TitleCard = 0x0C,
};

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
static uint8_t tst8(uint32_t a)   { uint8_t v = m68k_rd8(a); ccr_logic(v, 8); return v; }
static uint16_t tst16(uint32_t a) { uint16_t v = m68k_rd16(a); ccr_logic(v, 16); return v; }
static uint32_t tst32(uint32_t a) { uint32_t v = m68k_rd32(a); ccr_logic(v, 32); return v; }
static void clr8(uint32_t a)  { m68k_clr8(a); ccr_logic(0, 8); }
static void clr16(uint32_t a) { m68k_clr16(a); ccr_logic(0, 16); }
static bool cmpi8(uint32_t a, uint8_t v)   { ccr_cmp(m68k_rd8(a), v, 8); return flag(M68K_SR_Z); }   /* true: equal */
static bool cmpi16(uint32_t a, uint16_t v) { ccr_cmp(m68k_rd16(a), v, 16); return flag(M68K_SR_Z); }
static void move_m8(uint32_t dst, uint32_t src)  { wr8_flags(dst, m68k_rd8(src)); }
static void move_m16(uint32_t dst, uint32_t src) { wr16_flags(dst, m68k_rd16(src)); }

/* clearRAM: lea start,a1; moveq #0,d0; move.w #longs-1,d1; move.l d0,(a1)+ / dbf */
static void clear_ram(uint32_t start, uint16_t longs)
{
    M68K.a[1] = sext_w(start & 0xFFFF);
    moveq(D(0), 0);
    move_w(D(1), longs - 1);
    do {
        wr32_flags(M68K.a[1], M68K.d[0]);
        M68K.a[1] += 4;
    } while (dbf(1));
}

static void wait_vint(uint8_t routine)
{
    wr8_flags(S2_Vint_routine, routine);
    call_routine(S2_WaitForVint);
}

/* The underwater palette's ID (HPZ, CPZ, else ARZ): moveq, cmpi.b, beq. */
static void water_pal_id(void)
{
    moveq(D(0), PalID_HPZ_U);
    if (cmpi8(S2_Current_Zone, hidden_palace_zone)) return;
    moveq(D(0), PalID_CPZ_U);
    if (cmpi8(S2_Current_Zone, chemical_plant_zone)) return;
    moveq(D(0), PalID_ARZ_U);
}

/* ---- Level_SetPlayerMode: the Options screen's player choice, or Sonic and Tails in the
 *      pre-level demo and in two players ------------------------------------------------- */
void abi_Level_SetPlayerMode(void)
{
    if (!cmpi8(S2_Game_Mode, 0x80 | GameModeID_Demo) && !tst16(S2_Two_player_mode)) {
        move_m16(S2_Player_mode, Player_option);
        return;
    }
    wr16_flags(S2_Player_mode, 0);
}

/* ---- InitPlayers: Sonic (and Tails behind him, but not in Wing Fortress, the Death Egg nor
 *      Sky Chase), or one of them alone; their spindash dust ------------------------------ */
void abi_InitPlayers(void)
{
    move_w(D(0), m68k_rd16(S2_Player_mode));
    if (!lo_w(M68K.d[0])) {
        wr8_flags(S2_MainCharacter, ObjID_Sonic);
        wr8_flags(Sonic_Dust, ObjID_SpindashDust);
        if (cmpi8(S2_Current_Zone, wing_fortress_zone)) return;
        if (cmpi8(S2_Current_Zone, death_egg_zone)) return;
        if (cmpi8(S2_Current_Zone, sky_chase_zone)) return;
        wr8_flags(S2_Sidekick, ObjID_Tails);
        move_m16(S2_Sidekick + o_x_pos, S2_MainCharacter + o_x_pos);
        move_m16(S2_Sidekick + o_y_pos, S2_MainCharacter + o_y_pos);
        sub_m16(S2_Sidekick + o_x_pos, 0x20);
        add_m16(S2_Sidekick + o_y_pos, 4);
        wr8_flags(Tails_Dust, ObjID_SpindashDust);
        return;
    }
    sub_w(D(0), 1);                                     /* InitPlayers_Alone */
    if (lo_w(M68K.d[0])) {                              /* InitPlayers_TailsAlone */
        wr8_flags(S2_MainCharacter, ObjID_Tails);
        wr8_flags(Tails_Dust, ObjID_SpindashDust);
        add_m16(S2_MainCharacter + o_y_pos, 4);
        return;
    }
    wr8_flags(S2_MainCharacter, ObjID_Sonic);
    wr8_flags(Sonic_Dust, ObjID_SpindashDust);
}

/* ---- Level ------------------------------------------------------------------------------ */

/* From the music fade to the PLCs of the zone and the player's lives (until Level_ClrRam). */
static void level_load_art(void)
{
    M68K.sr = 0x2700;
    call_routine(S2_ClearScreen);
    call_routine(LoadTitleCard);
    M68K.sr = 0x2300;
    moveq(D(0), 0);
    wr16_flags(Level_frame_counter, M68K.d[0]);
    move_b(D(0), m68k_rd8(S2_Current_Zone));
    add_w(D(0), M68K.d[0]);                             /* x 12: a LevelArtPointers entry */
    add_w(D(0), M68K.d[0]);
    move_w(D(1), M68K.d[0]);
    add_w(D(0), M68K.d[0]);
    add_w(D(0), M68K.d[1]);
    M68K.a[2] = LevelArtPointers;
    M68K.a[2] += sext_w(lo_w(M68K.d[0]));
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(M68K.a[2]));
    if (lo_b(M68K.d[0])) call_routine(LoadPLC);         /* the zone's first PLC */
    moveq(D(0), PLCID_Std2);
    call_routine(LoadPLC);
    call_routine(S2_Level_SetPlayerMode);
    moveq(D(0), PLCID_MilesLife2P);
    if (!tst16(S2_Two_player_mode)) {
        if (!cmpi16(S2_Player_mode, 2)) return;         /* Sonic: his lives art is standard */
        add_w(D(0), 1);                                 /* PLCID_MilesLife */
    }
    if (tst8(S2_Graphics_Flags) & 0x80) add_w(D(0), 2); /* overseas: Tails' */
    call_routine(LoadPLC);
}

/* Level_ClrRam to the title card's start (the RAM, the water, the VDP, the palettes, music). */
static bool level_setup(void)                           /* false: a credits demo (no title card) */
{
    clear_ram(Object_Display_Lists, 0x100);
    clear_ram(LevelOnly_Object_RAM, 0x900);
    clear_ram(MiscLevelVariables, 0x16);
    clear_ram(S2_Misc_Variables, 0x40);
    clear_ram(Oscillating_Data, 0x14);
    clear_ram(CNZ_saucer_data, 0x40);                   /* $C0 bytes too many (fixBugs = 0) */

    if (cmpi16(Current_ZoneAndAct, chemical_plant_zone_act_2) || cmpi8(S2_Current_Zone, aquatic_ruin_zone) ||
        cmpi8(S2_Current_Zone, hidden_palace_zone)) {   /* Level_InitWater */
        wr8_flags(S2_Water_flag, 1);
        wr16_flags(S2_Two_player_mode, 0);
    }
    M68K.a[6] = VDP_CTRL;
    static const uint16_t regs[] = { 0x8B03, 0x8230, 0x8407, 0x857C, 0x9001, 0x8004, 0x8720, 0x8C81 };
    for (unsigned i = 0; i < sizeof regs / sizeof regs[0]; i++) wr16_flags(M68K.a[6], regs[i]);
    if (tst8(Debug_options_flag)) {
        if (btst(m68k_rd8(Ctrl_1_Held), 5)) wr16_flags(M68K.a[6], 0x8C89);   /* C: shadow / highlight */
        if (btst(m68k_rd8(Ctrl_1_Held), 6)) wr8_flags(Debug_mode_flag, 1);    /* A: debug mode */
    }
    wr16_flags(S2_Hint_counter_reserve, 0x8ADF);        /* Level_Chk2P */
    if (tst16(S2_Two_player_mode)) {
        wr16_flags(S2_Hint_counter_reserve, 0x8A6B);
        wr16_flags(M68K.a[6], 0x8014);
        wr16_flags(M68K.a[6], 0x8C87);
    }
    move_m16(M68K.a[6], S2_Hint_counter_reserve);       /* Level_ChkWater */
    clr16(VDP_Command_Buffer);
    wr32_flags(VDP_Command_Buffer_Slot, 0xFFFFDC00u);
    if (tst8(S2_Water_flag)) {
        wr16_flags(M68K.a[6], 0x8014);
        moveq(D(0), 0);
        move_w(D(0), m68k_rd16(Current_ZoneAndAct));
        sub_w(D(0), 0x0800);                            /* subi.w #hidden_palace_zone_act_1 */
        uint8_t b = lo_b(M68K.d[0]);                    /* ror.b #1,d0 */
        move_b(D(0), (uint8_t)(b >> 1 | b << 7));
        ccr_set(M68K_SR_C, (b & 1) != 0);
        lsr_w(D(0), 6);
        and_w(D(0), 0xFFFE);
        M68K.a[1] = WaterHeight;
        move_w(D(0), m68k_rd16(M68K.a[1] + sext_w(lo_w(M68K.d[0]))));
        wr16_flags(Water_Level_1, M68K.d[0]);
        wr16_flags(Water_Level_2, M68K.d[0]);
        wr16_flags(Water_Level_3, M68K.d[0]);
        clr8(Water_routine);
        clr8(S2_Water_fullscreen_flag);
        wr8_flags(Water_on, 1);
    }
    moveq(D(0), PalID_BGND);                            /* Level_LoadPal */
    call_routine(PalLoad_Now);
    if (tst8(S2_Water_flag)) {
        water_pal_id();
        call_routine(PalLoad_Water_Now);
        if (tst8(Last_star_pole_hit)) move_m8(S2_Water_fullscreen_flag, Saved_Water_move);
    }
    if (tst16(Demo_mode_flag) & 0x8000) return false;   /* Level_GetBgm: a credits demo */
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(S2_Current_Zone));
    M68K.a[1] = MusicList;
    if (tst16(S2_Two_player_mode)) M68K.a[1] = MusicList2;
    move_b(D(0), m68k_rd8(M68K.a[1] + sext_w(lo_w(M68K.d[0]))));
    wr16_flags(Level_Music, M68K.d[0]);
    call_routine(S2_PlayMusic);
    wr8_flags(TitleCard, ObjID_TitleCard);
    return true;
}

/* Sonic 1's tool to turn the collision blocks, left with an rts at its start */
void abi_ConvertCollisionArray(void) {}

/* Level_SkipTtlCard to the title card's way out: the level loaded, its objects, the demo. */
static void level_load(void)
{
    moveq(D(0), PalID_BGND);
    call_routine(S2_PalLoad_ForFade);
    call_routine(LevelSizeLoad);
    call_routine(JmpTo_DeformBgLayer);
    clr16(Vscroll_Factor_FG);
    wr16_flags(Vscroll_Factor_P2_FG, 0xFF20);           /* -screen_height */
    clear_ram(S2_Horiz_Scroll_Buf, 0x100);
    call_routine(LoadZoneTiles);
    call_routine(JmpTo_loadZoneBlockMaps);
    call_routine(LoadAnimatedBlocks);
    call_routine(JmpTo_DrawInitialBG);
    call_routine(ConvertCollisionArray);
    call_routine(LoadCollisionIndexes);
    call_routine(WaterEffects);
    call_routine(S2_InitPlayers);
    wr16_flags(Ctrl_1_Logical, 0);
    wr16_flags(Ctrl_2_Logical, 0);
    wr16_flags(S2_Ctrl_1, 0);
    wr16_flags(Ctrl_2, 0);
    wr8_flags(Control_Locked, 1);
    wr8_flags(Control_Locked_P2, 1);
    wr8_flags(Level_started_flag, 0);
    if (tst8(S2_Water_flag)) {
        wr8_flags(WaterSurface1, ObjID_WaterSurface);
        wr16_flags(WaterSurface1 + o_x_pos, 0x60);
        wr8_flags(WaterSurface2, ObjID_WaterSurface);
        wr16_flags(WaterSurface2 + o_x_pos, 0x120);
    }
    if (cmpi8(S2_Current_Zone, chemical_plant_zone)) wr8_flags(CPZPylon, ObjID_CPZPylon);
    if (cmpi8(S2_Current_Zone, oil_ocean_zone)) wr8_flags(Oil, ObjID_Oil);
    moveq(D(0), 0);                                     /* Level_ClrHUD */
    if (!tst8(Last_star_pole_hit)) {
        wr16_flags(Ring_count, M68K.d[0]);
        wr32_flags(Timer, M68K.d[0]);
        wr8_flags(Extra_life_flags, M68K.d[0]);
        wr16_flags(Ring_count_2P, M68K.d[0]);
        wr32_flags(Timer_2P, M68K.d[0]);
        wr8_flags(Extra_life_flags_2P, M68K.d[0]);
    }
    wr8_flags(Time_Over_flag, M68K.d[0]);               /* Level_FromCheckpoint */
    wr8_flags(Time_Over_flag_2P, M68K.d[0]);
    wr8_flags(SlotMachine_Routine, M68K.d[0]);
    wr16_flags(SlotMachineInUse, M68K.d[0]);
    wr16_flags(Debug_placement_mode, M68K.d[0]);
    wr16_flags(Level_Inactive_flag, M68K.d[0]);
    wr8_flags(S2_Teleport_timer, M68K.d[0]);
    wr8_flags(S2_Teleport_flag, M68K.d[0]);
    wr16_flags(Rings_Collected, M68K.d[0]);
    wr16_flags(Rings_Collected_2P, M68K.d[0]);
    wr16_flags(Monitors_Broken, M68K.d[0]);
    wr16_flags(Monitors_Broken_2P, M68K.d[0]);
    wr16_flags(Loser_Time_Left, M68K.d[0]);
    call_routine(OscillateNumInit);
    wr8_flags(Update_HUD_score, 1);
    wr8_flags(Update_HUD_rings, 1);
    wr8_flags(Update_HUD_timer, 1);
    wr8_flags(Update_HUD_timer_2P, 1);
    call_routine(ObjectsManager);
    call_routine(RingsManager);
    call_routine(SpecialCNZBumpers);
    call_routine(S2_RunObjects);
    call_routine(S2_BuildSprites);
    call_routine(JmpTo_AniArt_Load);
    call_routine(SetLevelEndType);

    wr16_flags(Demo_button_index, 0);
    wr16_flags(Demo_button_index_2P, 0);
    M68K.a[1] = DemoScriptPointers;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(S2_Current_Zone));
    lsl_w(D(0), 2);
    M68K.a[1] = m68k_rd32(M68K.a[1] + sext_w(lo_w(M68K.d[0])));
    if (tst16(Demo_mode_flag) & 0x8000) {               /* the (dummied out) ending demos */
        M68K.a[1] = EndingDemoScriptPointers;
        move_w(D(0), m68k_rd16(Ending_demo_number));
        sub_w(D(0), 1);
        lsl_w(D(0), 2);
        M68K.a[1] = m68k_rd32(M68K.a[1] + sext_w(lo_w(M68K.d[0])));
    }
    move_m8(Demo_press_counter, M68K.a[1] + 1);         /* Level_Demo */
    if (!tst8(S2_Current_Zone)) {                       /* Emerald Hill: Tails' inputs */
        M68K.a[1] = Demo_EHZ_Tails;
        move_m8(Demo_press_counter_2P, M68K.a[1] + 1);
    }
    wr16_flags(S2_Demo_Time_left, 1640);
    if (tst16(Demo_mode_flag) & 0x8000) {
        wr16_flags(S2_Demo_Time_left, 540);
        if (cmpi16(Ending_demo_number, 4)) wr16_flags(S2_Demo_Time_left, 510);
    }
    if (tst8(S2_Water_flag)) {
        water_pal_id();
        call_routine(PalLoad_Water_ForFade);
    }
}

/* Level_MainLoop, then Level_EndDemo's fade. resumed: entered after the loop's wait (a
 * savestate's resume point, Level_MainLoop_AfterWait). */
enum { LOOP_RETURN, LOOP_RESTART };
static bool level_waiting;                              /* suspended in the main loop's wait */
bool s2_level_waiting(void) { return level_waiting; }
static int level_main_loop(bool resumed)
{
    for (;;) {                                      /* Level_MainLoop */
        if (!resumed) {
            call_routine(PauseGame);
            level_waiting = true;
            wait_vint(VintID_Level);
            level_waiting = false;
        }
        resumed = false;
        add_m16(Level_frame_counter, 1);
        call_routine(MoveSonicInDemo);
        call_routine(WaterEffects);
        call_routine(S2_RunObjects);
        if (tst16(Level_Inactive_flag)) return LOOP_RESTART;
        call_routine(JmpTo_DeformBgLayer);
        call_routine(UpdateWaterSurface);
        call_routine(RingsManager);
        if (cmpi8(S2_Current_Zone, casino_night_zone)) call_routine(SpecialCNZBumpers);
        call_routine(JmpTo_AniArt_Load);
        call_routine(PalCycle_Load);
        call_routine(S2_RunPLC_RAM);
        call_routine(OscillateNumDo);
        call_routine(ChangeRingFrame);
        call_routine(CheckLoadSignpostArt);
        call_routine(S2_BuildSprites);
        call_routine(ObjectsManager);
        if (cmpi8(S2_Game_Mode, GameModeID_Demo)) {
            /* Level_ChkDemo: on while the demo has time and no restart */
            if (!tst16(Level_Inactive_flag) && tst16(S2_Demo_Time_left)) {
                if (cmpi8(S2_Game_Mode, GameModeID_Demo)) continue;
                wr8_flags(S2_Game_Mode, GameModeID_SegaScreen);
                return LOOP_RETURN;
            }
            break;                                  /* Level_EndDemo */
        }
        if (cmpi8(S2_Game_Mode, GameModeID_Level)) continue;
        return LOOP_RETURN;                         /* another game mode: back to MainGameLoop */
    }

    if (cmpi8(S2_Game_Mode, GameModeID_Demo)) wr8_flags(S2_Game_Mode, GameModeID_SegaScreen);
    wr16_flags(S2_Demo_Time_left, 60);              /* Level_FadeDemo: a second */
    wr16_flags(Palette_fade_range, 0x3F);
    clr16(PalChangeSpeed);
    do {                                            /* Level_FDLoop */
        wait_vint(VintID_Level);
        call_routine(MoveSonicInDemo);
        call_routine(S2_RunObjects);
        call_routine(S2_BuildSprites);
        call_routine(ObjectsManager);
        sub_m16(PalChangeSpeed, 1);
        if (flag(M68K_SR_N)) {                      /* bpl: the delay ran out */
            wr16_flags(PalChangeSpeed, 2);
            call_routine(Pal_FadeToBlack_UpdateAllColours);
        }
    } while (tst16(S2_Demo_Time_left));
    return LOOP_RETURN;
}
void abi_Level(void)
{
    for (;;) {                                          /* Level_Inactive_flag: bne.w Level */
        bset_m8(S2_Game_Mode, 7);                       /* GameModeFlag_TitleCard */
        if (!(tst16(Demo_mode_flag) & 0x8000)) {
            move_b(D(0), MusID_FadeOut);
            call_routine(S2_PlaySound);
        }
        call_routine(S2_ClearPLC);                      /* Level_NoMusicFade */
        call_routine(S2_Pal_FadeToBlack);
        if (!(tst16(Demo_mode_flag) & 0x8000)) level_load_art();
        if (level_setup()) {
            for (;;) {                                  /* Level_TtlCard: until the name is in place and the PLCs are done */
                wait_vint(VintID_TitleCard);
                call_routine(S2_RunObjects);
                call_routine(S2_BuildSprites);
                call_routine(S2_RunPLC_RAM);
                move_w(D(0), m68k_rd16(TitleCard + o_x_pos));
                cmp_w(M68K.d[0], m68k_rd16(TitleCard + titlecard_x_target));
                if (!flag(M68K_SR_Z)) continue;
                if (!tst32(Plc_Buffer)) break;
            }
            wait_vint(VintID_TitleCard);
            call_routine(Hud_Base);
        }
        level_load();                                   /* Level_SkipTtlCard */

        wr16_flags(TitleCard + titlecard_leaveflag, 0xFFFF);
        wr8_flags(TitleCard_Left + o_routine, 0x0E);
        wr16_flags(TitleCard_Left + titlecard_location, 0x0A);
        do {                                            /* until the title card's background has gone */
            wait_vint(VintID_TitleCard);
            call_routine(S2_RunObjects);
            call_routine(S2_BuildSprites);
            call_routine(S2_RunPLC_RAM);
        } while (tst8(TitleCard_Background));
        M68K.a[1] = sext_w(TitleCard & 0xFFFF);
        wr8_flags(M68K.a[1] + 0x24, 0x16);              /* the name, "ZONE" and the act: leave in 45 frames */
        wr16_flags(M68K.a[1] + 0x1E, 0x2D);
        wr8_flags(M68K.a[1] + 0x64, 0x16);
        wr16_flags(M68K.a[1] + 0x5E, 0x2D);
        if (tst8(M68K.a[1] + 0x80)) {
            wr8_flags(M68K.a[1] + 0xA4, 0x16);
            wr16_flags(M68K.a[1] + 0x9E, 0x2D);
        }
        wr8_flags(Control_Locked, 0);
        wr8_flags(Control_Locked_P2, 0);
        wr8_flags(Level_started_flag, 1);
        bclr_m8(S2_Game_Mode, 7);                       /* Level_StartGame */

        if (level_main_loop(false) == LOOP_RESTART) continue;
        return;
    }
}

/* The savestates' resume point: Level_MainLoop after its WaitForVint, then the loop on (a
 * restart: Level again, as bne.w Level). */
void abi_Level_MainLoop_AfterWait(void)
{
    level_waiting = false;
    s2_mods_resumed();
    s2_read_joypads_pending();                          /* MOD(input-early): as WaitForVint's end */
    if (level_main_loop(true) == LOOP_RESTART) abi_Level();
}

