/*
 * continuescreen.c - the continue screen (s2disasm: s2.asm ContinueScreen and its letters;
 * REV01). Its objects: continue.c.
 *
 * The screen waits for frames: a hybrid-run check. Every register and flag as the original
 * leaves them. Every address and immediate checked against the ROM's bytes (nmd-disasm
 * 7870-7A68).
 */
#include "screen.h"

#define TitleCard2_letters      W(0x8000)
#define Object_RAM              W(0xB000)
#define MainCharacter_x         W(0xB008)
#define MainCharacter_routine   W(0xB024)
#define Camera_X_pos_copy       W(0xEEF0)
#define Camera_Y_pos_copy       W(0xEEF4)
#define Game_Mode               W(0xF600)
#define Demo_Time_left          W(0xF614)
#define Level_started_flag      W(0xF711)
#define Target_palette          W(0xFB80)
#define Life_count              W(0xFE12)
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
#define Player_mode             W(0xFF70)
#define Next_Extra_life_score   W(0xFFC0)
#define Next_Extra_life_score_2P W(0xFFC4)

#define ContinueScreen_AdditionalLetters 0x007A5Eu      /* a letter and its tiles, to a FF */
#define ArtNem_ContinueTails    0x07BDBEu
#define ArtNem_MiniSonic        0x07C0AAu
#define ArtNem_MiniTails        0x07C2F2u
#define ArtNem_TitleCard        0x07D22Cu
#define ArtNem_TitleCard2       0x07D58Au

void abi_ContinueScreen_LoadLetters(void)
{
    nem_dec(0x70000002u, ArtNem_TitleCard);
    A[4] = TitleCard2_letters;
    A[0] = ArtNem_TitleCard2;
    call_routine(S2_NemDecToRAM);
    A[0] = ContinueScreen_AdditionalLetters;
    mv32(VDP_CTRL, 0x72000002u);
    A[1] = TitleCard2_letters;
    A[6] = VDP_DATA;
    for (;;) {
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(A[0]));
        A[0] += 1;
        if (f_mi()) return;
        lsl_w(D(0), 5);
        A[2] = A[1] + idx(M68K.d[0]);
        moveq(D(1), 0);
        move_b(D(1), m68k_rd8(A[0]));
        A[0] += 1;
        lsl_w(D(1), 3);
        sub_w(D(1), 1);
        do { mv32(A[6], m68k_rd32(A[2])); A[2] += 4; } while (dbra(D(1)));
    }
}

static bool chosen(void)                                /* Sonic runs already */
{
    cmp_m8(MainCharacter_routine, 4);
    return !f_cs();
}

void abi_ContinueScreen(void)
{
    call_routine(S2_Pal_FadeToBlack);
    M68K.sr = 0x2700;
    display_off();
    A[6] = VDP_CTRL;
    mv16(A[6], 0x8004);
    mv16(A[6], 0x8700);
    call_routine(S2_ClearScreen);
    clear_ram(Object_RAM, 0x800);
    abi_ContinueScreen_LoadLetters();
    nem_dec(0x60000002u, ArtNem_ContinueTails);
    mv32(VDP_CTRL, 0x64800002u);
    A[0] = ArtNem_MiniSonic;
    cmp_m16(Player_mode, 2);
    if (f_eq()) A[0] = ArtNem_MiniTails;
    call_routine(S2_NemDec);
    moveq(D(1), 10);
    call_routine(S2_ContScrCounter);
    moveq(D(0), 0x1B);                                  /* PalID_SS1 */
    call_routine(S2_PalLoad_ForFade);
    mv16(Target_palette, 0);
    move_b(D(0), 0x9C);                                 /* MusID_Continue */
    call_routine(S2_PlayMusic);
    mv16(Demo_Time_left, 659);                          /* eleven seconds less a frame */
    clr8(Level_started_flag);
    clr32(Camera_X_pos_copy);
    mv32(Camera_Y_pos_copy, 0x01000000);
    mv8(Object_RAM, 0xDB);                              /* Sonic */
    mv8(Object_RAM + 0x40, 0xDB);                       /* Tails */
    mv8(Object_RAM + 0x40 + o_routine, 6);
    mv8(Object_RAM + 0x80, 0xDA);                       /* the text */
    mv8(Object_RAM + 0xC0, 0xDA);                       /* the icons */
    mv8(Object_RAM + 0xC0 + o_routine, 4);
    call_routine(S2_RunObjects);
    call_routine(S2_BuildSprites);
    wait_vint(0x16);                                    /* VintID_Menu */
    display_on();
    call_routine(S2_Pal_FadeFromBlack);
    for (;;) {
        wait_vint(0x16);
        if (!chosen()) {
            M68K.sr = 0x2700;
            move_w(D(1), m68k_rd16(Demo_Time_left));
            divu_w(D(1), 60);
            M68K.d[1] &= 0x0F;
            ccr_logic(M68K.d[1], 32);
            call_routine(S2_ContScrCounter);
            M68K.sr = 0x2300;
        }
        call_routine(S2_RunObjects);
        call_routine(S2_BuildSprites);
        cmp_m16(MainCharacter_x + 0x40, 0x180);         /* Tails gone after him */
        if (!f_cs()) break;
        if (chosen()) continue;
        if (!tst16(Demo_Time_left)) {
            mv8(Game_Mode, 0);                          /* the SEGA screen */
            return;
        }
    }
    mv8(Game_Mode, 0x0C);                               /* GameModeID_Level */
    mv8(Life_count, 3);
    mv8(Life_count_2P, 3);
    moveq(D(0), 0);
    mv16(Ring_count, lo_w(M68K.d[0]));
    mv32(Timer, M68K.d[0]);
    mv32(Score, M68K.d[0]);
    mv8(Last_star_pole_hit, lo_b(M68K.d[0]));
    mv16(Ring_count_2P, lo_w(M68K.d[0]));
    mv32(Timer_2P, M68K.d[0]);
    mv32(Score_2P, M68K.d[0]);
    mv8(Last_star_pole_hit_2P, lo_b(M68K.d[0]));
    mv32(Next_Extra_life_score, 5000);
    mv32(Next_Extra_life_score_2P, 5000);
    subi_m8(Continue_count, 1);
}
