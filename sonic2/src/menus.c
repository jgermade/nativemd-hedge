/*
 * menus.c - the menus (s2disasm: s2.asm MenuScreen): the two players' level select, the
 * options and the level select of the cheat, with the codes of the sound test (REV01).
 *
 * MenuScreen waits for frames: a hybrid-run check. Every register and flag as the original
 * leaves them. Every address and immediate checked against the ROM's bytes (nmd-disasm
 * 8BD4-97CA).
 */
#include "screen.h"

#define Chunk_Table             0xFFFF0000u             /* the maps being written */
#define Object_Display_Lists    W(0xAC00)
#define Object_RAM              W(0xB000)
#define VDP_Command_Buffer      W(0xDC00)
#define VDP_Command_Buffer_Slot W(0xDCFC)
#define Camera_X_pos            W(0xEE00)
#define Camera_Y_pos            W(0xEE04)
#define Game_Mode               W(0xF600)
#define Ctrl_1_Held             W(0xF604)
#define Ctrl_1_Press            W(0xF605)
#define Ctrl_2_Press            W(0xF607)
#define Demo_Time_left          W(0xF614)
#define Level_started_flag      W(0xF711)
#define Anim_Counters           W(0xF7F0)
#define Normal_palette_line3    W(0xFB40)
#define Target_palette_line3    W(0xFBC0)
#define Current_ZoneAndAct      W(0xFE10)
#define Life_count              W(0xFE12)
#define Current_Special_Stage   W(0xFE16)
#define Continue_count          W(0xFE18)
#define Ring_count              W(0xFE20)
#define Timer                   W(0xFE22)
#define Score                   W(0xFE26)
#define Last_star_pole_hit      W(0xFE30)
#define Life_count_2P           W(0xFEC6)
#define Ring_count_2P           W(0xFED0)
#define Timer_2P                W(0xFED2)
#define Score_2P                W(0xFED6)
#define Last_star_pole_hit_2P   W(0xFEE0)
#define Results_Screen_2P       W(0xFF10)
#define Results_Data_2P         W(0xFF20)
#define Player_mode             W(0xFF70)
#define Player_option           W(0xFF72)
#define LevSel_HoldTimer        W(0xFF80)
#define Level_select_zone       W(0xFF82)
#define Sound_test_sound        W(0xFF84)
#define Current_Zone_2P         W(0xFF88)
#define Current_Act_2P          W(0xFF89)
#define Two_player_mode_copy    W(0xFF8A)
#define Options_menu_box        W(0xFF8C)
#define Game_Over_2P            W(0xFF98)
#define Got_Emerald             W(0xFFB0)
#define Next_Extra_life_score   W(0xFFC0)
#define Next_Extra_life_score_2P W(0xFFC4)
#define Level_select_flag       W(0xFFD0)
#define Debug_options_flag      W(0xFFD2)
#define Correct_cheat_entries   W(0xFFD4)
#define Correct_cheat_entries_2 W(0xFFD6)
#define Graphics_Flags          W(0xFFF8)

#define Anim_SonicMilesBG       0x0087C6u
#define LevelSelect2P_LevelOrder 0x008E52u
#define LevSel2PIconData        0x008F7Eu               /* a name, "zone", a VDP command, the icon */
#define OptionScreen_Choices    0x00917Au               /* the last choice, where it is */
#define OptScrBoxData           0x0092BAu               /* a title, a VDP command */
#define off_92D2                0x0092D2u               /* the players' names: Miles, Tails */
#define off_92DE                0x0092DEu
#define off_92EA                0x0092EAu
#define off_92F2                0x0092F2u
#define LevelSelect_Order       0x009454u
#define LevelSelect_SwitchTable 0x0095A2u
#define LevelSelect_IconTable   0x0096D8u
#define LevSel_MarkTable        0x0096EEu               /* two fields: line, column */
#define level_select_cheat      0x0097B2u
#define continues_cheat         0x0097B7u
#define debug_cheat             0x0097BCu
#define super_sonic_cheat       0x0097C5u
#define Pal_LevelIcons          0x009880u
#define MapEng_LevSel2P         0x009A60u
#define MapEng_Options          0x009AB2u
#define MapEng_LevSel           0x009ADEu
#define MapEng_LevSelIcon       0x009C32u
#define ArtNem_FontStuff        0x07C43Au
#define MapEng_MenuBack         0x07CB80u
#define ArtNem_MenuBox          0x07D990u
#define ArtNem_LevelSelectPics  0x07DA10u

#define GameModeID_Level        0x0C
#define GameModeID_SpecialStage 0x10
#define GameModeID_2PLevelSelect 0x1C
#define GameModeID_OptionsMenu  0x24
#define GameModeID_LevelSelect  0x28
#define VintID_Menu             0x16
#define MusID_Options           0x91

enum { UP = 0, DOWN = 1, LEFT = 2, RIGHT = 3, A_BUTTON = 6 };   /* a pad's bits */

/* ---- in common --------------------------------------------------------------------------- */

void menu_start(void)
{
    call_routine(S2_Pal_FadeToBlack);
    M68K.sr = 0x2700;
    display_off();
    call_routine(S2_ClearScreen);
    static const uint16_t regs[] = { 0x8004, 0x8230, 0x8407, 0x8230, 0x8700, 0x8C81, 0x9001 };
    A[6] = VDP_CTRL;
    for (unsigned i = 0; i < sizeof regs / sizeof regs[0]; i++) mv16(A[6], regs[i]);
    clear_ram(Object_Display_Lists, 0x100);
    clear_ram(Object_RAM, 0x800);
}
void menu_background(void)
{
    eni_dec(Chunk_Table, MapEng_MenuBack, 0x6000);
    plane_map(Chunk_Table, 0x60000003u, 0x27, 0x1B);
}
void menu_animate(void)
{
    A[2] = Anim_SonicMilesBG;
    call_routine(S2_Dynamic_Normal);
}

/* The last steps before the fade: the background's art, the palette and the music */
static void still_art(void)
{
    clr8(Level_started_flag);
    clr16(Anim_Counters);
}
static void menu_palette(void)
{
    menu_animate();
    moveq(D(0), 0x26);                                  /* PalID_Menu */
    call_routine(S2_PalLoad_ForFade);
}
static void icon_palette_fades(void)                    /* the third line, drawn already, fades too */
{
    A[1] = Normal_palette_line3;
    A[2] = Target_palette_line3;
    moveq(D(1), 7);
    do {
        mv32(A[2], m68k_rd32(A[1]));
        A[2] += 4;
        clr32(A[1]);
        A[1] += 4;
    } while (dbra(D(1)));
}
static void menu_music(void)
{
    move_b(D(0), MusID_Options);
    call_routine(S2_PlayMusic);
}
static void menu_show(void)
{
    wait_vint(VintID_Menu);
    display_on();
    call_routine(S2_Pal_FadeFromBlack);
}
static bool start_pressed(void)
{
    move_b(D(0), m68k_rd8(Ctrl_1_Press));
    or_b(D(0), m68k_rd8(Ctrl_2_Press));
    and_b(D(0), 0x80);
    return !f_eq();
}
static void both_modes(void)                            /* one or two players, by d0 */
{
    mv16(Two_player_mode, lo_w(M68K.d[0]));
    mv16(Two_player_mode_copy, lo_w(M68K.d[0]));
}
static void extra_lives(void)
{
    mv32(Next_Extra_life_score, 5000);
    mv32(Next_Extra_life_score_2P, 5000);
}
static void icon_palette(void)                          /* the icon's at a3, on the third line */
{
    A[1] = Pal_LevelIcons;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[3]));
    lsl_w(D(0), 5);
    A[1] += idx(M68K.d[0]);
    A[2] = Normal_palette_line3;
    moveq(D(1), 7);
    do {
        mv32(A[2], m68k_rd32(A[1]));
        A[1] += 4;
        A[2] += 4;
    } while (dbra(D(1)));
}

void abi_MenuScreenTextToRAM(void)                      /* a1: its length and letters; to a2 */
{
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(A[1]));
    A[1] += 1;
    do {
        move_b(D(0), m68k_rd8(A[1]));
        A[1] += 1;
        mv16(A[2], lo_w(M68K.d[0]));
        A[2] += 2;
    } while (dbra(D(1)));
}
static void text(uint32_t at)                           /* the next one at a3 */
{
    A[2] = Chunk_Table + at;
    A[1] = m68k_rd32(A[3]);
    A[3] += 4;
    abi_MenuScreenTextToRAM();
}
/* A digit d as the menus' font has it: letters four after the numbers */
static void hex_digit(uint32_t *d)
{
    and_w(d, 0x0F);
    cmp_b(*d, 0x0A);
    if (!f_cs()) addi_b(d, 4);
    addi_b(d, 0x10);
}

/* ---- the two players' level select ------------------------------------------------------- */

void abi_Chk2PZoneCompletion(void)                      /* negative: still to play */
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(Current_Zone_2P));
    move_w(D(1), M68K.d[0]);
    add_w(D(0), M68K.d[0]);
    add_w(D(0), M68K.d[1]);
    add_w(D(0), M68K.d[0]);
    A[5] = Results_Data_2P;
    A[5] += idx(M68K.d[0]);
    move_w(D(0), m68k_rd16(A[5]));
    add_w(D(0), m68k_rd16(A[5] + 2));
}

static void zone_data(void)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(Current_Zone_2P));
    lsl_w(D(0), 4);
    A[3] = LevSel2PIconData;
    A[3] += idx(M68K.d[0]);
}
static void icon(void)                                  /* three lines of three tiles, a1 to a2 */
{
    moveq(D(1), 2);
    do {
        mv32(A[2], m68k_rd32(A[1]));
        mv32(A[2] + 4, m68k_rd32(A[1] + 4));
        A[1] += 8;
        A[2] += 8 + 0x1A;
    } while (dbra(D(1)));
}

void abi_Update2PLevSelSelection(void)                  /* the current zone's box, lit */
{
    zone_data();
    move_w(D(0), 0x6000);
    text(0x48);
    text(0x94);
    A[2] = Chunk_Table + 0xD8;
    A[1] = m68k_rd32(A[3] + 4);
    abi_Chk2PZoneCompletion();
    if (!f_mi()) A[1] = Chunk_Table + 0x468;            /* a cross */
    icon();
    A[1] = Chunk_Table;
    M68K.d[0] = m68k_rd32(A[3]);
    ccr_logic(M68K.d[0], 32);
    A[3] += 4;
    moveq(D(1), 0x10);
    moveq(D(2), 0x0B);
    call_routine(S2_PlaneMapToVRAM_H40);
    icon_palette();
}

void abi_ClearOld2PLevSelSelection(void)                /* ... and dark */
{
    zone_data();
    moveq(D(0), 0);
    text(0x1E0);
    text(0x22C);
    A[2] = Chunk_Table + 0x270;
    A[1] = Chunk_Table + 0x498;
    abi_Chk2PZoneCompletion();
    if (!f_mi()) A[1] = Chunk_Table + 0x468;
    icon();
    A[1] = Chunk_Table + 0x198;
    M68K.d[0] = m68k_rd32(A[3]);
    ccr_logic(M68K.d[0], 32);
    A[3] += 4;
    moveq(D(1), 0x10);
    moveq(D(2), 0x0B);
    jump_routine(S2_PlaneMapToVRAM_H40);
}

void abi_LevelSelect2P_Controls(void)                   /* two by two: either pad */
{
    move_b(D(0), m68k_rd8(Ctrl_1_Press));
    or_b(D(0), m68k_rd8(Ctrl_2_Press));
    move_b(D(1), M68K.d[0]);
    and_b(D(0), 1 << UP | 1 << DOWN);
    if (!f_eq()) bchg_m8(Current_Zone_2P, 1);
    and_b(D(1), 1 << LEFT | 1 << RIGHT);
    if (!f_eq()) bchg_m8(Current_Zone_2P, 0);
}

static void level_select_2p(void)
{
    eni_dec(Chunk_Table, MapEng_LevSel2P, 0x0070);
    eni_dec(Chunk_Table + 0x198, MapEng_LevSel2P, 0x2070);
    eni_dec(Chunk_Table + 0x330, MapEng_LevSelIcon, 0x0090);
    A[2] = Chunk_Table + 0x498;                         /* no icon */
    moveq(D(1), 15);
    do { mv16(A[2], 0x207B); A[2] += 2; } while (dbra(D(1)));
    abi_Update2PLevSelSelection();
    for (int zone = 0; zone < 4; zone++) {
        addi_m8(Current_Zone_2P, 1);
        andi_m8(Current_Zone_2P, 3);
        if (zone < 3) abi_ClearOld2PLevSelSelection();
    }
    clr16(Player_mode);
    clr8(Current_Act_2P);
    clr16(Results_Screen_2P);
    still_art();
    clr16(Game_Over_2P);
    menu_palette();
    icon_palette_fades();
    menu_music();
    mv16(Demo_Time_left, 0x707);
    clr16(Two_player_mode);
    clr32(Camera_X_pos);
    clr32(Camera_Y_pos);
    menu_show();
    for (;;) {
        wait_vint(VintID_Menu);
        M68K.sr = 0x2700;
        abi_ClearOld2PLevSelSelection();
        abi_LevelSelect2P_Controls();
        abi_Update2PLevSelSelection();
        M68K.sr = 0x2300;
        menu_animate();
        if (!start_pressed()) continue;
        abi_Chk2PZoneCompletion();
        if (f_mi()) break;
        move_w(D(0), 0xED);                             /* SndID_Error: played already */
        call_routine(S2_PlaySound);
    }
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(Current_Zone_2P));
    add_w(D(0), M68K.d[0]);
    move_w(D(0), m68k_rd16(LevelSelect2P_LevelOrder + idx(M68K.d[0])));
    if (f_mi()) {                                       /* the special stages */
        mv8(Current_Special_Stage, 4);
        mv8(Game_Mode, GameModeID_SpecialStage);
        moveq(D(0), 1);
        both_modes();
        return;
    }
    mv16(Current_ZoneAndAct, lo_w(M68K.d[0]));
    mv16(Two_player_mode, 1);
    mv8(Game_Mode, GameModeID_Level);
    mv8(Last_star_pole_hit, 0);
    mv8(Last_star_pole_hit_2P, 0);
    moveq(D(0), 0);
    mv32(Score, M68K.d[0]);
    mv32(Score_2P, M68K.d[0]);
    extra_lives();
}

/* ---- the codes --------------------------------------------------------------------------- */

/* The sound just played, against the next of each code (a0, a2): the first turns the flags at
 * a1 on, the second gives 15 continues (d2 = 0) or the seven emeralds */
void abi_CheckCheats(void)
{
    move_w(D(0), m68k_rd16(Correct_cheat_entries));
    A[0] += idx(M68K.d[0]);
    move_w(D(0), m68k_rd16(Sound_test_sound));
    cmp_b(M68K.d[0], m68k_rd8(A[0]));
    bool restart = !f_eq();
    if (!restart) {
        add_m16(Correct_cheat_entries, 1);
        if (!tst8(A[0] + 1)) {
            mv16(A[1], 0x101);
            move_b(D(0), 0xB5);                         /* SndID_Ring */
            call_routine(S2_PlaySound);
            restart = true;
        }
    }
    if (restart) mv16(Correct_cheat_entries, 0);
    move_w(D(0), m68k_rd16(Correct_cheat_entries_2));
    A[2] += idx(M68K.d[0]);
    move_w(D(0), m68k_rd16(Sound_test_sound));
    cmp_b(M68K.d[0], m68k_rd8(A[2]));
    if (f_eq()) {
        add_m16(Correct_cheat_entries_2, 1);
        if (tst8(A[2] + 1)) return;
        tst_w(M68K.d[2]);
        if (f_eq()) {
            mv8(Continue_count, 15);
            move_b(D(0), 0x3F);                         /* SndID_ContinueJingle - $80 */
        } else {
            mv16(Got_Emerald, 7);
            move_b(D(0), 0x9D);                         /* MusID_Emerald */
        }
        call_routine(S2_PlayMusic);
    }
    mv16(Correct_cheat_entries_2, 0);
}
static void play_test(uint32_t code, uint32_t flags, uint32_t code2, uint8_t second)
{
    move_w(D(0), m68k_rd16(Sound_test_sound));
    add_w(D(0), 0x80);
    call_routine(S2_PlayMusic);
    A[0] = code;
    A[2] = code2;
    A[1] = flags;
    moveq(D(2), (int8_t)second);
    abi_CheckCheats();
}

/* ---- the options ------------------------------------------------------------------------- */

static void option_texts(void)                          /* OptionScreen_SelectTextPtr: a4 */
{
    A[4] = off_92D2;
    if (tst8(Graphics_Flags) & 0x80) A[4] = off_92DE;   /* overseas: Tails */
    if (tst8(Options_menu_box)) A[4] = off_92EA;
    cmp_m8(Options_menu_box, 2);
    if (f_eq()) A[4] = off_92F2;
}
static void hex_digit_out(void)
{
    hex_digit(D(1));
    move_b(D(0), M68K.d[1]);
    mv16(A[2], lo_w(M68K.d[0]));
    A[2] += 2;
}
static void option_box(uint32_t map, bool lit)
{
    option_texts();
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(Options_menu_box));
    lsl_w(D(1), 3);
    A[3] = OptScrBoxData;
    A[3] += idx(M68K.d[1]);
    if (lit) move_w(D(0), 0x6000);
    else moveq(D(0), 0);
    text(map + 0x30);
    A[2] = Chunk_Table + map + 0xB6;
    moveq(D(1), 0);
    cmp_m8(Options_menu_box, 2);
    if (!f_eq()) {
        move_b(D(1), m68k_rd8(Options_menu_box));
        lsl_w(D(1), 2);
        A[1] = OptionScreen_Choices;
        A[1] = m68k_rd32(A[1] + idx(M68K.d[1]));
        move_w(D(1), m68k_rd16(A[1]));
        lsl_w(D(1), 2);
    }
    A[1] = m68k_rd32(A[4] + idx(M68K.d[1]));
    abi_MenuScreenTextToRAM();
    cmp_m8(Options_menu_box, 2);
    if (f_eq()) {                                       /* OptionScreen_HexDumpSoundTest */
        A[2] = Chunk_Table + map + 0xC2;
        move_w(D(1), m68k_rd16(Sound_test_sound));
        move_b(D(2), M68K.d[1]);
        lsr_b(D(1), 4);
        hex_digit_out();
        move_b(D(1), M68K.d[2]);
        hex_digit_out();
    }
    A[1] = Chunk_Table + map;
    M68K.d[0] = m68k_rd32(A[3]);
    ccr_logic(M68K.d[0], 32);
    A[3] += 4;
    moveq(D(1), 0x15);
    moveq(D(2), 7);
    jump_routine(S2_PlaneMapToVRAM_H40);
}
void abi_OptionScreen_DrawSelected(void)   { option_box(0, true); }
void abi_OptionScreen_DrawUnselected(void) { option_box(0x160, false); }

void abi_OptionScreen_Controls(void)
{
    moveq(D(2), 0);
    move_b(D(2), m68k_rd8(Options_menu_box));
    move_b(D(0), m68k_rd8(Ctrl_1_Press));
    or_b(D(0), m68k_rd8(Ctrl_2_Press));
    if (btst(M68K.d[0], UP)) {
        sub_b(D(2), 1);
        if (f_cs()) move_b(D(2), 2);
    }
    if (btst(M68K.d[0], DOWN)) {
        add_b(D(2), 1);
        cmp_b(M68K.d[2], 3);
        if (!f_cs()) moveq(D(2), 0);
    }
    mv8(Options_menu_box, lo_b(M68K.d[2]));
    lsl_w(D(2), 2);
    move_b(D(3), m68k_rd8(OptionScreen_Choices + idx(M68K.d[2])));
    A[1] = m68k_rd32(OptionScreen_Choices + idx(M68K.d[2]));
    move_w(D(2), m68k_rd16(A[1]));
    if (btst(M68K.d[0], LEFT)) {
        sub_b(D(2), 1);
        if (f_cs()) move_b(D(2), M68K.d[3]);
    }
    if (btst(M68K.d[0], RIGHT)) {
        add_b(D(2), 1);
        cmp_b(M68K.d[2], M68K.d[3]);
        if (f_hi()) moveq(D(2), 0);
    }
    if (btst(M68K.d[0], A_BUTTON)) {
        addi_b(D(2), 0x10);
        cmp_b(M68K.d[2], M68K.d[3]);
        if (f_hi()) moveq(D(2), 0);
    }
    mv16(A[1], lo_w(M68K.d[2]));
    cmp_m8(Options_menu_box, 2);
    if (!f_eq()) return;
    and_w(D(0), 0x30);                                  /* B or C: the sound */
    if (f_eq()) return;
    play_test(level_select_cheat, Level_select_flag, continues_cheat, 0);
}

static void options(void)
{
    eni_dec(Chunk_Table, MapEng_Options, 0x0070);
    eni_dec(Chunk_Table + 0x160, MapEng_Options, 0x2070);
    clr8(Options_menu_box);
    abi_OptionScreen_DrawSelected();
    addi_m8(Options_menu_box, 1);
    abi_OptionScreen_DrawUnselected();
    addi_m8(Options_menu_box, 1);
    abi_OptionScreen_DrawUnselected();
    clr8(Options_menu_box);
    still_art();
    menu_palette();
    menu_music();
    clr16(Two_player_mode);
    clr32(Camera_X_pos);
    clr32(Camera_Y_pos);
    clr16(Correct_cheat_entries);
    clr16(Correct_cheat_entries_2);
    menu_show();
    do {
        wait_vint(VintID_Menu);
        M68K.sr = 0x2700;
        abi_OptionScreen_DrawUnselected();
        abi_OptionScreen_Controls();
        abi_OptionScreen_DrawSelected();
        M68K.sr = 0x2300;
        menu_animate();
    } while (!start_pressed());
    move_b(D(0), m68k_rd8(Options_menu_box));
    if (f_eq()) {                                       /* one player */
        moveq(D(0), 0);
        both_modes();
        mv16(Current_ZoneAndAct, lo_w(M68K.d[0]));
        mv8(Game_Mode, GameModeID_Level);
        return;
    }
    sub_b(D(0), 1);
    if (f_eq()) {                                       /* two */
        moveq(D(0), 1);
        both_modes();
        mv8(Game_Mode, GameModeID_2PLevelSelect);
        mv8(Current_Zone_2P, 0);
        mv16(Player_mode, 0);
        return;
    }
    mv8(Game_Mode, 0);                                  /* the sound test: the SEGA screen */
}

/* ---- the level select -------------------------------------------------------------------- */

void abi_LevelSelect_DrawSoundNumber(void)              /* d3 = its palette */
{
    mv32(VDP_CTRL, 0x49440003u);
    move_w(D(0), m68k_rd16(Sound_test_sound));
    move_b(D(2), M68K.d[0]);
    lsr_b(D(0), 4);
    hex_digit(D(0));
    add_w(D(0), M68K.d[3]);
    mv16(A[6], lo_w(M68K.d[0]));
    move_b(D(0), M68K.d[2]);
    hex_digit(D(0));
    add_w(D(0), M68K.d[3]);
    mv16(A[6], lo_w(M68K.d[0]));
}

/* Where the field at a3 is, in the map (a1) and on the plane (the VDP's command); d0 = its line */
static void field(void)
{
    mulu_w(D(0), 0x50);
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(A[3] + 1));
    add_w(D(0), M68K.d[1]);
    A[1] = A[4] + idx(M68K.d[0]);
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(A[3]));
    lsl_w(D(1), 7);
    add_b(D(1), m68k_rd8(A[3] + 1));
    add_w(D(1), 0xC000);
    lsl_l(D(1), 2);
    lsr_w(D(1), 2);
    move_w(D(1), lo_w(M68K.d[1]) | 0x4000u);
    swap_l(D(1));
    mv32(A[6] + 4, M68K.d[1]);
}
static void field_tile(void)
{
    move_w(D(0), m68k_rd16(A[1]));
    A[1] += 2;
    add_w(D(0), M68K.d[3]);
    mv16(A[6], lo_w(M68K.d[0]));
}
void abi_LevelSelect_MarkFields(void)                   /* the zone's name and act, in d3's palette */
{
    A[4] = Chunk_Table;
    A[5] = LevSel_MarkTable;
    A[6] = VDP_DATA;
    moveq(D(0), 0);
    move_w(D(0), m68k_rd16(Level_select_zone));
    lsl_w(D(0), 2);
    A[3] = A[5] + idx(M68K.d[0]);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[3]));
    field();
    moveq(D(2), 13);
    do field_tile(); while (dbra(D(2)));
    A[3] += 2;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[3]));
    if (!f_eq()) {
        field();
        field_tile();
    }
    cmp_m16(Level_select_zone, 0x15);
    if (f_eq()) abi_LevelSelect_DrawSoundNumber();
}

void abi_LevelSelect_DrawIcon(void)
{
    move_w(D(0), m68k_rd16(Level_select_zone));
    A[3] = LevelSelect_IconTable;
    A[3] += idx(M68K.d[0]);
    A[1] = Chunk_Table + 0x8C0;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[3]));
    lsl_w(D(0), 3);
    move_w(D(1), M68K.d[0]);
    add_w(D(0), M68K.d[0]);
    add_w(D(0), M68K.d[1]);
    plane_map(A[1] + idx(M68K.d[0]), 0x4B360003u, 3, 2);
    icon_palette();
}

void abi_LevSelControls(void)
{
    move_b(D(1), m68k_rd8(Ctrl_1_Press));
    and_b(D(1), 1 << UP | 1 << DOWN);
    bool move = !f_eq();
    if (!move) {
        sub_m16(LevSel_HoldTimer, 1);
        move = f_mi();
    }
    if (move) {                                         /* pressed, or held a while */
        mv16(LevSel_HoldTimer, 11);
        move_b(D(1), m68k_rd8(Ctrl_1_Held));
        and_b(D(1), 1 << UP | 1 << DOWN);
        if (!f_eq()) {
            move_w(D(0), m68k_rd16(Level_select_zone));
            if (btst(M68K.d[1], UP)) {
                sub_w(D(0), 1);
                if (f_cs()) moveq(D(0), 0x15);
            }
            if (btst(M68K.d[1], DOWN)) {
                add_w(D(0), 1);
                cmp_w(M68K.d[0], 0x16);
                if (!f_cs()) moveq(D(0), 0);
            }
            mv16(Level_select_zone, lo_w(M68K.d[0]));
            return;
        }
    }
    cmp_m16(Level_select_zone, 0x15);
    if (!f_eq()) {                                      /* the other column */
        move_b(D(1), m68k_rd8(Ctrl_1_Press));
        and_b(D(1), 1 << LEFT | 1 << RIGHT);
        if (f_eq()) return;
        move_w(D(0), m68k_rd16(Level_select_zone));
        move_b(D(0), m68k_rd8(LevelSelect_SwitchTable + idx(M68K.d[0])));
        mv16(Level_select_zone, lo_w(M68K.d[0]));
        return;
    }
    move_w(D(0), m68k_rd16(Sound_test_sound));          /* the sound test */
    move_b(D(1), m68k_rd8(Ctrl_1_Press));
    if (btst(M68K.d[1], LEFT)) {
        sub_b(D(0), 1);
        if (f_cs()) moveq(D(0), 0x7F);
    }
    if (btst(M68K.d[1], RIGHT)) {
        add_b(D(0), 1);
        cmp_w(M68K.d[0], 0x80);
        if (!f_cs()) moveq(D(0), 0);
    }
    if (btst(M68K.d[1], A_BUTTON)) {
        addi_b(D(0), 0x10);
        and_b(D(0), 0x7F);
    }
    mv16(Sound_test_sound, lo_w(M68K.d[0]));
    and_w(D(1), 0x30);
    if (f_eq()) return;
    play_test(debug_cheat, Debug_options_flag, super_sonic_cheat, 1);
}

static void new_game(void)                              /* d0 = 0 */
{
    mv8(Life_count, 3);
    mv8(Life_count_2P, 3);
    moveq(D(0), 0);
    mv16(Ring_count, lo_w(M68K.d[0]));
    mv32(Timer, M68K.d[0]);
    mv32(Score, M68K.d[0]);
    mv16(Ring_count_2P, lo_w(M68K.d[0]));
    mv32(Timer_2P, M68K.d[0]);
    mv32(Score_2P, M68K.d[0]);
}

static void level_select(void)
{
    eni_dec(Chunk_Table, MapEng_LevSel, 0);
    plane_map(Chunk_Table, 0x40000003u, 0x27, 0x1B);
    moveq(D(3), 0);
    abi_LevelSelect_DrawSoundNumber();
    eni_dec(Chunk_Table + 0x8C0, MapEng_LevSelIcon, 0x0090);
    abi_LevelSelect_DrawIcon();
    clr16(Player_mode);
    clr16(Results_Screen_2P);
    still_art();
    menu_palette();
    icon_palette_fades();
    menu_music();
    mv16(Demo_Time_left, 0x707);
    clr16(Two_player_mode);
    clr32(Camera_X_pos);
    clr32(Camera_Y_pos);
    clr16(Correct_cheat_entries);
    clr16(Correct_cheat_entries_2);
    menu_show();
    do {
        wait_vint(VintID_Menu);
        M68K.sr = 0x2700;
        moveq(D(3), 0);
        abi_LevelSelect_MarkFields();
        abi_LevSelControls();
        move_w(D(3), 0x6000);
        abi_LevelSelect_MarkFields();
        abi_LevelSelect_DrawIcon();
        M68K.sr = 0x2300;
        menu_animate();
    } while (!start_pressed());
    move_w(D(0), m68k_rd16(Level_select_zone));
    add_w(D(0), M68K.d[0]);
    move_w(D(0), m68k_rd16(LevelSelect_Order + idx(M68K.d[0])));
    if (f_mi()) { mv8(Game_Mode, 0); return; }          /* the sound test: the SEGA screen */
    cmp_w(M68K.d[0], 0x4000);
    if (f_eq()) {
        mv8(Game_Mode, GameModeID_SpecialStage);
        clr16(Current_ZoneAndAct);
        new_game();
        extra_lives();
        mv16(Player_mode, m68k_rd16(Player_option));
        return;
    }
    and_w(D(0), 0x3FFF);
    mv16(Current_ZoneAndAct, lo_w(M68K.d[0]));
    mv8(Game_Mode, GameModeID_Level);
    new_game();
    mv8(Continue_count, lo_b(M68K.d[0]));
    extra_lives();
    move_b(D(0), 0xF9);                                 /* MusID_FadeOut */
    call_routine(S2_PlaySound);
    moveq(D(0), 0);
    mv16(Two_player_mode_copy, lo_w(M68K.d[0]));
    mv16(Two_player_mode, lo_w(M68K.d[0]));
}

/* ---- MenuScreen -------------------------------------------------------------------------- */

void abi_MenuScreen(void)
{
    menu_start();
    clr16(VDP_Command_Buffer);
    mv32(VDP_Command_Buffer_Slot, VDP_Command_Buffer);
    nem_dec(0x42000000u, ArtNem_FontStuff);
    nem_dec(0x4E000000u, ArtNem_MenuBox);
    nem_dec(0x52000000u, ArtNem_LevelSelectPics);
    menu_background();
    cmp_m8(Game_Mode, GameModeID_OptionsMenu);
    if (f_eq()) { options(); return; }
    cmp_m8(Game_Mode, GameModeID_LevelSelect);
    if (f_eq()) level_select();
    else level_select_2p();
}
/* The game modes' table: three jumps to it */
void abi_LevelSelectMenu2P(void) { abi_MenuScreen(); }
void abi_OptionsMenu(void)       { abi_MenuScreen(); }
void abi_LevelSelectMenu(void)   { abi_MenuScreen(); }
