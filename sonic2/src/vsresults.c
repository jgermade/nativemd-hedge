/*
 * vsresults.c - the two players' results: after an act, a zone, the game, a special stage and
 * all of them (s2disasm: s2.asm TwoPlayerResults, the Setup2PResults routines and object 21,
 * who won; REV01).
 *
 * The screen waits for frames: a hybrid-run check. Every register and flag as the original
 * leaves them. Every address and immediate checked against the ROM's bytes (nmd-disasm
 * 7D50-8146, 819A-8732).
 */
#include "screen.h"

#define Chunk_Table             0xFFFF0000u             /* the map being written */
#define Object_Display_Lists    W(0xAC00)
#define Object_RAM              W(0xB000)
#define VDP_Command_Buffer      W(0xDC00)
#define VDP_Command_Buffer_Slot W(0xDCFC)
#define Camera_X_pos            W(0xEE00)
#define Camera_Y_pos            W(0xEE04)
#define Camera_BG_X_offset      W(0xEEEC)
#define Game_Mode               W(0xF600)
#define Ctrl_1_Press            W(0xF605)
#define Ctrl_2_Press            W(0xF607)
#define Demo_Time_left          W(0xF614)
#define Vscroll_Factor          W(0xF616)
#define Vscroll_Factor_P2_HInt  W(0xF61E)
#define Plc_Buffer              W(0xF680)
#define Level_started_flag      W(0xF711)
#define SpecialStage_flag_2P    W(0xF7CD)
#define Anim_Counters           W(0xF7F0)
#define Vint_runcount_lo        W(0xFE0F)
#define Current_Act             W(0xFE11)
#define Life_count              W(0xFE12)
#define Current_Special_Stage   W(0xFE16)
#define Ring_count              W(0xFE20)
#define Timer                   W(0xFE22)               /* minutes a word, seconds, frames */
#define Score                   W(0xFE26)
#define Last_star_pole_hit      W(0xFE30)
#define Life_count_2P           W(0xFEC6)
#define Ring_count_2P           W(0xFED0)
#define Timer_2P                W(0xFED2)
#define Score_2P                W(0xFED6)
#define Last_star_pole_hit_2P   W(0xFEE0)
#define Rings_Collected         W(0xFEF0)
#define Rings_Collected_2P      W(0xFEF2)
#define Monitors_Broken         W(0xFEF4)
#define Monitors_Broken_2P      W(0xFEF6)
#define Results_Screen_2P       W(0xFF10)
#define Results_Data_2P         W(0xFF20)               /* six bytes a zone: both players' wins */
#define SS_Total_Won            W(0xFF38)               /* the first player's, the second's */
#define Current_Zone_2P         W(0xFF88)
#define Current_Act_2P          W(0xFF89)
#define Two_player_mode_copy    W(0xFF8A)
#define Level_Music             W(0xFF90)
#define Game_Over_2P            W(0xFF98)
#define SS2p_RingBuffer         W(0xFFA0)
#define Next_Extra_life_score   W(0xFFC0)
#define Next_Extra_life_score_2P W(0xFFC4)

#define Obj21_Index             0x0080CCu
#define Obj21_PositionTable     0x0080D0u
#define Obj21_MapUnc_8146       0x008146u
#define word_86F0               0x0086F0u               /* 100, 10, 1 */
#define dword_8732              0x008732u               /* 100000 to 1 */
#define Text2P_EmeraldHill      0x00874Au               /* the zones' names, 13 bytes each */
#define Text2P_GameOver         0x008798u
#define Text2P_NoGame           0x0087ACu
#define Text2P_Tied             0x0087B4u
#define Text2P_1P               0x0087B9u
#define Text2P_2P               0x0087BDu
#define Text2P_Blank            0x0087C1u
#define TwoPlayerResultsPointers 0x0087DCu              /* a map and its routine for each */
#define ArtNem_1P2PWins         0x07C9AEu

#define GameModeID_Level        0x0C
#define GameModeID_SpecialStage 0x10
#define GameModeID_2PResults    0x18
#define GameModeID_2PLevelSelect 0x1C

/* ---- numbers and words into the map ------------------------------------------------------ */

/* sub_86B0, sub_86F6: d1 in digits at the tile d2, blank before its first but the last; d0's
 * upper byte is their palette */
static void digits(uint32_t powers, unsigned count, bool longs)
{
    A[2] = Chunk_Table;
    A[2] += idx(M68K.d[2]);
    A[3] = powers;
    moveq(D(2), 0);
    moveq(D(5), (int8_t)(count - 1));
    do {
        moveq(D(3), 0);
        if (longs) {
            M68K.d[4] = m68k_rd32(A[3]);
            ccr_logic(M68K.d[4], 32);
            A[3] += 4;
        } else {
            move_w(D(4), m68k_rd16(A[3]));
            A[3] += 2;
        }
        for (;;) {
            if (longs) sub_l(D(1), M68K.d[4]);
            else sub_w(D(1), M68K.d[4]);
            if (f_cs()) break;
            add_w(D(3), 1);
        }
        if (longs) add_l(D(1), M68K.d[4]);
        else add_w(D(1), M68K.d[4]);
        bool last = false;
        if (!longs) {
            tst_w(M68K.d[5]);
            last = f_eq();
        }
        if (!last) {
            tst_w(M68K.d[3]);
            if (!f_eq()) moveq(D(2), 1);
            tst_w(M68K.d[2]);
        }
        if (last || !f_eq()) {
            addi_b(D(3), 0x10);
            move_b(D(0), M68K.d[3]);
            mv16(A[2], lo_w(M68K.d[0]));
        }
        A[2] += 2;
    } while (dbra(D(5)));
}

/* loc_8698: the word at a1 (its length, its letters) at the tile d2 */
static void word(void)
{
    A[2] = Chunk_Table;
    A[2] += idx(M68K.d[2]);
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

/* sub_8652: who won by the flags of the difference, counted at a4 */
static void winner(void)
{
    if (f_eq()) A[1] = Text2P_Tied;
    else if (!f_cs()) {
        A[1] = Text2P_1P;
        addi_m8(A[4], 1);
    } else {
        A[1] = Text2P_2P;
        addi_m8(A[4] + 1, 1);
    }
    word();
}

/* The current zone's of four, d the zone counted down to 0 */
static uint32_t of_zone(uint32_t *d, uint32_t first, uint32_t size)
{
    move_b(d, m68k_rd8(Current_Zone_2P));
    for (unsigned n = 0; n < 3 && !f_eq(); n++) {
        first += size;
        if (n < 2) sub_b(d, 1);
    }
    return first;
}
static void zone_name(void)                             /* sub_8672 */
{
    A[1] = of_zone(D(1), Text2P_EmeraldHill, 13);
    word();
}

/* ---- the lines of each screen ------------------------------------------------------------ */

static void difference8(void)                           /* of the pair at a5, in the first's color */
{
    move_w(D(0), 0x6000);
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(A[5]));
    sub_b(D(1), m68k_rd8(A[5] + 1));
    winner();
}
static void difference16(uint16_t at, uint32_t one, uint32_t two)
{
    move_w(D(2), at);
    moveq(D(1), 0);
    move_w(D(1), m68k_rd16(one));
    sub_w(D(1), m68k_rd16(two));
    winner();
}
static void byte_number(uint16_t at, uint32_t a)
{
    move_w(D(2), at);
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a));
    digits(word_86F0, 3, false);
}
static void both_numbers(uint16_t at, uint16_t at2, uint32_t one, uint32_t two)
{
    move_w(D(2), at);
    moveq(D(0), 0);
    move_w(D(1), m68k_rd16(one));
    digits(word_86F0, 3, false);
    move_w(D(2), at2);
    move_w(D(1), m68k_rd16(two));
    digits(word_86F0, 3, false);
}
static void act_number(uint16_t at)
{
    move_w(D(2), at);
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(Current_Act_2P));
    addi_b(D(1), 1);
    digits(word_86F0, 3, false);
}
static void time_of(uint16_t at, uint32_t timer)        /* minutes, seconds, hundredths */
{
    move_w(D(2), at);
    moveq(D(0), 0);
    move_w(D(1), m68k_rd16(timer));
    digits(word_86F0, 3, false);
    byte_number(at + 6, timer + 2);
    move_w(D(2), at + 12);
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(timer + 3));
    mulu_w(D(1), 0x1B0);
    lsr_l(D(1), 8);
    digits(word_86F0, 3, false);
}

/* The two players' wins at a5, d6 the line: sub_84C4 (the game's), sub_854A (a zone's),
 * sub_85CE (the special stages') differ in their columns */
typedef struct { uint16_t second, who, not_played, text; } columns;
static const columns game_columns = { 0x08, 0x12, 0x16, 4 }, zone_columns = { 0x08, 0x0C, 0x14, 0 },
                     stage_columns = { 0x0C, 0x10, 0x14, 0 };
static void wins(const columns *c, uint16_t line)
{
    move_w(D(6), line);
    move_w(D(0), m68k_rd16(A[5]));
    if (!f_mi()) {
        move_w(D(2), M68K.d[6]);
        moveq(D(0), 0);
        moveq(D(1), 0);
        move_b(D(1), m68k_rd8(A[5]));
        digits(word_86F0, 3, false);
        add_w(D(6), c->second);
        byte_number(lo_w(M68K.d[6]), A[5] + 1);
        add_w(D(6), c->who);
        move_w(D(2), M68K.d[6]);
        difference8();
    } else {
        add_w(D(6), c->text);
        not_w(D(0));
        bool game_over = !f_eq();
        if (game_over) moveq(D(0), 0);
        A[1] = game_over ? Text2P_GameOver : Text2P_NoGame;
        move_w(D(2), M68K.d[6]);
        if (!game_over && c == &stage_columns) add_w(D(2), 4);
        word();
        add_w(D(6), c->not_played);
        move_w(D(2), M68K.d[6]);
        if (game_over) difference8();
        else {
            A[1] = Text2P_Blank;
            word();
        }
    }
    A[5] += 2;
}

static void act_wins(void)                              /* sub_8476: a4 = the act's, cleared */
{
    A[4] = of_zone(D(0), Results_Data_2P, 6);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(Current_Act_2P));
    add_w(D(0), M68K.d[0]);
    A[4] += idx(M68K.d[0]);
    clr16(A[4]);
}
static void zone_wins(void)                             /* sub_84A4: a5 = the zone's, a4 = the total */
{
    A[5] = of_zone(D(0), Results_Data_2P, 6);
    A[4] = SS_Total_Won;
    clr16(A[4]);
}
static void total(uint16_t at, uint16_t at2)
{
    move_w(D(2), at);
    moveq(D(0), 0);
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(A[4]));
    digits(word_86F0, 3, false);
    byte_number(at2, A[4] + 1);
}

/* ---- the five screens -------------------------------------------------------------------- */

void abi_Setup2PResults_Act(void)
{
    move_w(D(2), 0x1F2);
    moveq(D(0), 0);
    zone_name();
    act_number(0x216);
    move_w(D(2), 0x33E);
    M68K.d[1] = m68k_rd32(Score);
    digits(dword_8732, 6, true);
    move_w(D(2), 0x352);
    M68K.d[1] = m68k_rd32(Score_2P);
    digits(dword_8732, 6, true);
    time_of(0x3DA, Timer);
    time_of(0x3EE, Timer_2P);
    both_numbers(0x486, 0x49A, Ring_count, Ring_count_2P);
    both_numbers(0x526, 0x53A, Rings_Collected, Rings_Collected_2P);
    both_numbers(0x5C6, 0x5DA, Monitors_Broken, Monitors_Broken_2P);
    act_wins();
    move_w(D(2), 0x364);
    move_w(D(0), 0x6000);
    M68K.d[1] = m68k_rd32(Score);
    sub_l(D(1), m68k_rd32(Score_2P));
    winner();
    move_w(D(2), 0x404);                                /* the time: the least */
    M68K.d[1] = m68k_rd32(Timer_2P);
    sub_l(D(1), m68k_rd32(Timer));
    winner();
    difference16(0x4A4, Ring_count, Ring_count_2P);
    difference16(0x544, Rings_Collected, Rings_Collected_2P);
    difference16(0x5E4, Monitors_Broken, Monitors_Broken_2P);
    total(0x706, 0x70E);
    mv16(SS_Total_Won, m68k_rd16(A[4]));
}

void abi_Setup2PResults_Zone(void)
{
    move_w(D(2), 0x242);
    moveq(D(0), 0);
    zone_name();
    zone_wins();
    wins(&zone_columns, 0x398);
    wins(&zone_columns, 0x488);
    wins(&zone_columns, 0x618);
}

void abi_Setup2PResults_Game(void)
{
    static const uint16_t lines[12] = { 0x208, 0x258, 0x2A8, 0x348, 0x398, 0x3E8,
                                        0x488, 0x4D8, 0x528, 0x5C8, 0x618, 0x668 };
    A[5] = Results_Data_2P;
    A[4] = SS_Total_Won;
    clr16(A[4]);
    for (int i = 0; i < 12; i++) wins(&game_columns, lines[i]);
    total(0x70A, 0x710);
}

void abi_Setup2PResults_SpecialAct(void)
{
    act_number(0x266);
    for (uint32_t i = 0; i < 3; i++)
        both_numbers((uint16_t)(0x4D6 + 0xA0 * i), (uint16_t)(0x4E6 + 0xA0 * i), SS2p_RingBuffer + 4 * i,
                     SS2p_RingBuffer + 4 * i + 2);
    act_wins();
    move_w(D(0), 0x6000);
    for (uint32_t i = 0; i < 3; i++)
        difference16((uint16_t)(0x4F0 + 0xA0 * i), SS2p_RingBuffer + 4 * i, SS2p_RingBuffer + 4 * i + 2);
    mv16(SS_Total_Won, m68k_rd16(A[4]));
}

void abi_Setup2PResults_SpecialZone(void)
{
    zone_wins();
    wins(&stage_columns, 0x4D4);
    wins(&stage_columns, 0x574);
    wins(&stage_columns, 0x614);
}

/* ---- Obj21: "player 1 wins", "player 2 wins", "tied" -------------------------------------- */

void abi_Obj21(void)
{
    uint32_t a0 = A[0], t = indexed(Obj21_Index, a0 + o_routine);
    switch (t) {
    case 0x0080E4:
        addi_m8(a0 + o_routine, 2);
        move_w(D(0), m68k_rd16(Results_Screen_2P));
        add_w(D(0), M68K.d[0]);
        add_w(D(0), M68K.d[0]);
        mv32(a0 + o_x_pos, m68k_rd32(Obj21_PositionTable + idx(M68K.d[0])));
        mv32(a0 + o_mappings, Obj21_MapUnc_8146);
        mv16(a0 + o_art_tile, 0x0070);
        call_routine(S2_Adjust2PArtPointer);
        mv8(a0 + o_render_flags, 0);
        mv8(a0 + o_priority, 0);
        moveq(D(1), 2);
        move_b(D(0), m68k_rd8(SS_Total_Won));
        sub_b(D(0), m68k_rd8(SS_Total_Won + 1));
        if (!f_eq()) moveq(D(1), f_cs() ? 1 : 0);
        mv8(a0 + o_mapping_frame, lo_b(M68K.d[1]));
        /* fall through */
    case 0x00812C:                                      /* it blinks, in another palette */
        andi_m16(a0 + o_art_tile, 0x7FF);
        if (btst(m68k_rd8(Vint_runcount_lo), 3)) mv16(a0 + o_art_tile, m68k_rd16(a0 + o_art_tile) | 0x2000u);
        jump_routine(S2_DisplaySprite);
        break;
    default: jump_routine(t); break;
    }
}

/* ---- TwoPlayerResults -------------------------------------------------------------------- */

static void to_mode(uint8_t mode) { mv8(Game_Mode, mode); }
static void to_results(uint16_t which)
{
    mv16(Results_Screen_2P, which);
    to_mode(GameModeID_2PResults);
}
static void two_players(void)                           /* d0 = 1 */
{
    moveq(D(0), 1);
    mv16(Two_player_mode, lo_w(M68K.d[0]));
    mv16(Two_player_mode_copy, lo_w(M68K.d[0]));
}
static void no_star_poles(void)
{
    mv8(Last_star_pole_hit, 0);
    mv8(Last_star_pole_hit_2P, 0);
}
/* The first two acts' wins: true when each player won as many */
static bool tied(void)
{
    zone_wins();
    for (int i = 0; i < 2; i++) {
        moveq(D(1), 0);
        move_b(D(1), m68k_rd8(A[5]));
        sub_b(D(1), m68k_rd8(A[5] + 1));
        if (!f_eq()) addi_m8(A[4] + (f_cs() ? 1 : 0), 1);
        A[5] += 2;
    }
    move_b(D(1), m68k_rd8(A[4]));
    sub_b(D(1), m68k_rd8(A[4] + 1));
    return f_eq();
}

static void act_done(void)
{
    if (!tst8(Current_Act)) {                           /* the second act */
        addi_m8(Current_Act, 1);
        mv8(Current_Act_2P, 1);
        to_mode(GameModeID_Level);
        no_star_poles();
        two_players();
        moveq(D(0), 0);
        mv32(Score, M68K.d[0]);
        mv32(Score_2P, M68K.d[0]);
        mv32(Next_Extra_life_score, 5000);
        mv32(Next_Extra_life_score_2P, 5000);
        return;
    }
    mv8(Current_Act_2P, 2);
    if (!tied()) { to_results(1); return; }
    move_b(D(0), m68k_rd8(Current_Zone_2P));            /* a special stage for the third */
    addi_b(D(0), 1);
    mv8(Current_Special_Stage, lo_b(M68K.d[0]));
    mv16(Results_Screen_2P, 3);
    mv8(SpecialStage_flag_2P, 1);
    to_mode(GameModeID_SpecialStage);
    two_players();
    no_star_poles();
}

static void zone_done(void)                             /* every zone played: the game's; else choose */
{
    A[4] = Results_Data_2P;
    moveq(D(0), 0);
    moveq(D(1), 0);
    for (int zone = 0; zone < 4; zone++) {              /* a word not played yet is FFFF: over 65535 */
        for (int act = 0; act < 2; act++) {
            move_w(D(0), m68k_rd16(A[4]));
            A[4] += 2;
            add_l(D(1), M68K.d[0]);
        }
        if (zone < 3) A[4] += 2;
    }
    swap_l(D(1));
    tst_w(M68K.d[1]);
    if (f_eq()) { to_results(2); return; }
    if (tst16(Game_Over_2P)) {                          /* begin again */
        A[1] = Results_Data_2P;
        moveq(D(0), 11);
        do { mv16(A[1], 0xFFFF); A[1] += 2; } while (dbra(D(0)));
        mv8(Life_count, 3);
        mv8(Life_count_2P, 3);
    }
    to_mode(GameModeID_2PLevelSelect);
}

static void stage_done(void)
{
    cmp_m8(Current_Zone_2P, 3);
    if (!f_eq()) { to_results(1); return; }             /* a zone's third act */
    bool more = tst8(Current_Act_2P) == 0;
    if (!more) {
        cmp_m8(Current_Act_2P, 2);
        more = !f_eq() && tied();
    }
    if (!more) { to_results(4); return; }
    addi_m8(Current_Act_2P, 1);
    addi_m8(Current_Special_Stage, 1);
    mv16(Results_Screen_2P, 3);
    mv8(SpecialStage_flag_2P, 1);
    to_mode(GameModeID_SpecialStage);
    mv16(Two_player_mode, 1);
    mv16(Level_Music, 0);
}

void abi_TwoPlayerResults(void)
{
    menu_start();
    nem_dec(0x42000000u, 0x07C43Au);                    /* ArtNem_FontStuff */
    nem_dec(0x4E000000u, ArtNem_1P2PWins);
    menu_background();
    move_w(D(0), m68k_rd16(Results_Screen_2P));
    for (int i = 0; i < 3; i++) add_w(D(0), M68K.d[0]);
    A[2] = TwoPlayerResultsPointers;
    A[0] = m68k_rd32(A[2] + idx(M68K.d[0]));
    A[2] = m68k_rd32(A[2] + 4 + idx(M68K.d[0]));
    A[1] = Chunk_Table;
    move_w(D(0), 0);
    call_routine(S2_EniDec);
    call_routine(A[2]);
    plane_map(Chunk_Table, 0x40000003u, 0x27, 0x1B);
    clr16(VDP_Command_Buffer);
    mv32(VDP_Command_Buffer_Slot, VDP_Command_Buffer);
    clr8(Level_started_flag);
    clr16(Anim_Counters);
    menu_animate();
    moveq(D(0), 0);                                     /* PLCID_Std1 */
    call_routine(S2_LoadPLC2);
    moveq(D(0), 0x26);                                  /* PalID_Menu */
    call_routine(S2_PalLoad_ForFade);
    moveq(D(0), 0);
    move_b(D(0), 0x81);                                 /* MusID_2PResult */
    cmp_w(M68K.d[0], m68k_rd16(Level_Music));
    if (!f_eq()) {
        mv16(Level_Music, lo_w(M68K.d[0]));
        call_routine(S2_PlayMusic);
    }
    mv16(Demo_Time_left, 0x707);
    clr16(Two_player_mode);
    clr32(Camera_X_pos);
    clr32(Camera_Y_pos);
    clr32(Vscroll_Factor);
    clr32(Vscroll_Factor_P2_HInt);
    clr32(Camera_BG_X_offset);
    mv8(Object_RAM, 0x21);
    wait_vint(0x16);                                    /* VintID_Menu */
    display_on();
    call_routine(S2_Pal_FadeFromBlack);
    do {                                                /* until its art is in and START */
        do {
            wait_vint(0x16);
            menu_animate();
            call_routine(S2_RunObjects);
            call_routine(S2_BuildSprites);
            call_routine(S2_RunPLC_RAM);
        } while (tst32(Plc_Buffer));
        move_b(D(0), m68k_rd8(Ctrl_1_Press));
        or_b(D(0), m68k_rd8(Ctrl_2_Press));
        and_b(D(0), 0x80);
    } while (f_eq());
    move_w(D(0), m68k_rd16(Results_Screen_2P));
    if (f_eq()) { act_done(); return; }
    sub_w(D(0), 1);
    if (f_eq()) { zone_done(); return; }
    sub_w(D(0), 1);
    if (f_eq()) { to_mode(0); return; }                 /* the game's: the SEGA screen */
    sub_w(D(0), 1);
    if (f_eq()) stage_done();
    else zone_done();
}
