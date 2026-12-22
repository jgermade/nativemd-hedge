/*
 * endgame.c - after Death Egg: the ending's sequence, its credits and the logo that flashes
 * (s2disasm: s2.asm EndingSequence, EndgameCredits, EndgameLogoFlash, ShowCreditsScreen and
 * its text drawing, which the title's intro uses too; REV01, fixBugs = 0).
 *
 * The first two wait for frames: hybrid-run checks. Every register and flag as the original
 * leaves them. Every address and immediate checked against the ROM's bytes (nmd-disasm
 * 9C7C-A0FE, B262-B2B0).
 */
#include "screen.h"

#define Chunk_Table             0xFFFF0000u
#define Object_Display_Lists    W(0xAC00)
#define Horiz_Scroll_Buf        W(0xE000)
#define Camera_RAM              W(0xEE00)
#define Camera_X_pos            W(0xEE00)
#define Camera_Y_pos            W(0xEE04)
#define Camera_BG_X_pos         W(0xEE08)
#define Camera_BG_Y_pos         W(0xEE0C)
#define Horiz_block_crossed     W(0xEE42)
#define Verti_block_crossed     W(0xEE43)
#define Screen_Shaking_Flag     W(0xEEBD)
#define Camera_X_pos_copy       W(0xEEF0)
#define Camera_Y_pos_copy       W(0xEEF4)
#define Game_Mode               W(0xF600)
#define Ctrl_1_Press            W(0xF605)
#define Vscroll_Factor          W(0xF616)
#define unk_F61A                W(0xF61A)
#define Hint_counter_reserve    W(0xF624)
#define PalCycle_Timer          W(0xF634)
#define Water_fullscreen_flag   W(0xF64E)
#define Palette_frame           W(0xF65C)
#define Palette_timer           W(0xF65E)
#define Super_Sonic_palette     W(0xF65F)
#define Credits_Trigger         W(0xF660)
#define Ending_PalCycle_flag    W(0xF661)
#define EndingObject_flags      W(0xF662)
#define Misc_Variables          W(0xF700)
#define Ending_Routine          W(0xF750)   /* 0 Sonic, 2 Super Sonic, 4 Tails */
#define Normal_palette          W(0xFB00)
#define Target_palette          W(0xFB80)
#define Level_Inactive_flag     W(0xFE02)
#define Level_frame_counter     W(0xFE04)
#define Debug_placement_mode    W(0xFE08)
#define Current_ZoneAndAct      W(0xFE10)
#define Super_Sonic_flag        W(0xFE19)
#define CreditsScreenIndex      W(0xFF4C)   /* (SlotMachineInUse) */
#define Player_mode             W(0xFF70)
#define Emerald_count           W(0xFFB1)
#define Graphics_Flags          W(0xFFF8)
#define Object_RAM              W(0xB000)
#define CutScene                W(0xB100)

#define EndgameLogo_Frames      0x00A0ECu
#define Pal_EndgameLogo         0x00A0FEu   /* 24 bytes each */
#define Pal_AC7E                0x00AC7Eu
#define MapEng_EndGameLogo      0x00B23Au
#define off_B2CA                0x00B2CAu   /* the credits' screens */
#define ArtNem_CreditText_CredScr 0x00BD26u
#define ArtNem_EndingMiniTornado 0x0927E0u
#define ArtNem_EndingPics       0x091F3Cu
#define ArtNem_EndingFinalTornado 0x090992u
#define ArtNem_Tornado          0x08CC44u
#define ArtNem_Clouds           0x08DAFCu
#define ArtNem_EndingTitle      0x094B28u

#define VintID_Ending           0x18
#define MusID_Ending            0x95
#define MusID_Credits           0x9E
#define ObjID_CutScene          0xCA
enum { o_ca_time = 0x3C, o_ca_30 = 0x30, o_ca_2E = 0x2E };

/* ---- the texts --------------------------------------------------------------------------- */

static void vram_write_cmd(void)                        /* sub_B29E: d0 = the address, then its command */
{
    M68K.d[0] &= 0xFFFF;
    ccr_logic(M68K.d[0], 32);
    lsl_l(D(0), 2);
    lsr_w(D(0), 2);
    move_w(D(0), lo_w(M68K.d[0]) | 0x4000u);
    swap_l(D(0));
}
void abi_CreditsText(void)                              /* loc_B272: a1 = the texts and their places */
{
    M68K.sr = 0x2700;
    A[6] = VDP_DATA;
    for (;;) {
        M68K.d[0] = m68k_rd32(A[1]);
        ccr_logic(M68K.d[0], 32);
        A[1] += 4;
        if (f_mi()) break;
        A[2] = M68K.d[0];
        move_w(D(0), m68k_rd16(A[1]));
        A[1] += 2;
        vram_write_cmd();
        mv32(A[6] + 4, M68K.d[0]);
        move_b(D(0), m68k_rd8(A[2]));                   /* its palette, then its letters */
        A[2] += 1;
        lsl_w(D(0), 8);
        for (;;) {
            move_b(D(0), m68k_rd8(A[2]));
            A[2] += 1;
            if (f_mi()) break;
            mv16(A[6], lo_w(M68K.d[0]));
        }
    }
    M68K.sr = 0x2300;
}
void abi_ShowCreditsScreen(void)
{
    A[1] = off_B2CA;
    move_w(D(0), m68k_rd16(CreditsScreenIndex));
    lsl_w(D(0), 2);
    M68K.d[0] = m68k_rd32(A[1] + idx(M68K.d[0]));
    A[1] = M68K.d[0];
    abi_CreditsText();
}

/* The logo's colors, one of its nine every other frame */
void abi_EndgameLogoFlash(void)
{
    A[2] = Normal_palette + 2;
    move_w(D(0), m68k_rd16(CreditsScreenIndex));
    cmp_w(M68K.d[0], 0x24);
    if (!f_cs()) return;
    if (btst(M68K.d[0], 0)) return;
    lsr_w(D(0), 1);
    move_b(D(0), m68k_rd8(EndgameLogo_Frames + idx(M68K.d[0])));
    mulu_w(D(0), 24);
    A[1] = Pal_EndgameLogo + idx(M68K.d[0]);
    moveq(D(0), 5);
    do {
        mv32(A[2], m68k_rd32(A[1]));
        A[1] += 4;
        A[2] += 4;
    } while (dbra(D(0)));
}

/* ---- the credits ------------------------------------------------------------------------- */

static void clear_camera(uint16_t bg_y)
{
    mv16(Camera_X_pos, lo_w(M68K.d[0]));
    mv16(Camera_Y_pos, lo_w(M68K.d[0]));
    mv16(Camera_X_pos_copy, lo_w(M68K.d[0]));
    mv16(Camera_Y_pos_copy, lo_w(M68K.d[0]));
    mv16(Camera_BG_X_pos, lo_w(M68K.d[0]));
    mv16(Camera_BG_Y_pos, bg_y);
    mv32(Vscroll_Factor, M68K.d[0]);
    mv8(Horiz_block_crossed, lo_b(M68K.d[0]));
    mv8(Verti_block_crossed, lo_b(M68K.d[0]));
    mv16(EndingObject_flags, lo_w(M68K.d[0]));
    mv16(Credits_Trigger, lo_w(M68K.d[0]));
    clear_ram(Horiz_Scroll_Buf, 0x101);
}

void abi_EndgameCredits(void)                           /* every frame of the ending */
{
    if (!tst8(Credits_Trigger)) return;
    call_routine(S2_Pal_FadeToBlack);
    A[6] = VDP_CTRL;
    static const uint16_t regs[] = { 0x8004, 0x8230, 0x8407, 0x9001, 0x9200, 0x8B03, 0x8700 };
    for (unsigned i = 0; i < sizeof regs / sizeof regs[0]; i++) mv16(A[6], regs[i]);
    clr8(Water_fullscreen_flag);
    mv16(A[6], 0x8C81);
    call_routine(S2_ClearScreen);
    clear_ram(Object_Display_Lists, 0x100);
    clear_ram(Object_RAM, 0x800);
    clear_ram(Misc_Variables, 0x40);
    clear_ram(Camera_RAM, 0x40);
    clr8(Screen_Shaking_Flag);
    moveq(D(0), 0);
    mv16(Level_Inactive_flag, lo_w(M68K.d[0]));
    mv16(Level_frame_counter, lo_w(M68K.d[0]));
    clear_camera(0);
    moveq(D(0), (int8_t)MusID_Credits);
    call_routine(S2_PlaySound);
    clr16(Target_palette);
    mv16(Target_palette + 0x0C, 0x0EEE);
    mv16(Target_palette + 0x2C, 0x00EE);
    nem_dec(0x40200000u, ArtNem_CreditText_CredScr);
    clr16(CreditsScreenIndex);
    do {                                                /* each screen */
        call_routine(S2_ClearScreen);
        call_routine(S2_ShowCreditsScreen);
        call_routine(S2_Pal_FadeFromBlack);
        move_w(D(0), 0x18E);
        if (btst(m68k_rd8(Graphics_Flags), 6)) move_w(D(0), 0x144);     /* PAL */
        do wait_vint(VintID_Ending); while (dbra(D(0)));
        call_routine(S2_Pal_FadeToBlack);
        A[1] = off_B2CA;
        add_m16(CreditsScreenIndex, 1);
        move_w(D(0), m68k_rd16(CreditsScreenIndex));
        lsl_w(D(0), 2);
        M68K.d[0] = m68k_rd32(A[1] + idx(M68K.d[0]));
        ccr_logic(M68K.d[0], 32);
    } while (!f_mi());
    call_routine(S2_Pal_FadeToBlack);

    call_routine(S2_ClearScreen);                       /* the logo */
    nem_dec(0x40000000u, ArtNem_EndingTitle);
    A[0] = MapEng_EndGameLogo;
    A[1] = Chunk_Table;
    move_w(D(0), 0);
    call_routine(S2_EniDec);
    A[1] = Chunk_Table;
    M68K.d[0] = 0x45980003u;
    ccr_logic(M68K.d[0], 32);
    moveq(D(1), 16 - 1);
    moveq(D(2), 6 - 1);
    call_routine(S2_PlaneMapToVRAM_H40);
    clr16(CreditsScreenIndex);
    abi_EndgameLogoFlash();
    move_w(D(0), 0x3B);
    do wait_vint(VintID_Ending); while (dbra(D(0)));
    move_w(D(6), 0x257);
    for (;;) {
        wait_vint(VintID_Ending);
        add_m16(CreditsScreenIndex, 1);
        abi_EndgameLogoFlash();
        cmp_m16(CreditsScreenIndex, 0x5E);
        if (f_cs()) continue;
        move_b(D(1), m68k_rd8(Ctrl_1_Press));
        and_b(D(1), 0xF0);                              /* START, A, B, C */
        if (!f_eq() || !dbra(D(6))) break;
    }
    st8(Level_Inactive_flag);
    mv8(Game_Mode, 0);
}

/* ---- the ending -------------------------------------------------------------------------- */

void abi_EndingSequence(void)
{
    clear_ram(Object_RAM, 0x800);
    clear_ram(Misc_Variables, 0x40);
    clear_ram(Camera_RAM, 0x40);
    M68K.sr = 0x2700;
    display_off();
    stop_z80();
    dma_fill_vram(0x940F93FFu, 0x40000083u);            /* plane A, $C000 */
    clr32(Vscroll_Factor);
    clr32(unk_F61A);
    start_z80();
    A[6] = VDP_CTRL;
    static const uint16_t regs[] = { 0x8B03, 0x8230, 0x8407, 0x857C, 0x9001, 0x8004, 0x8720 };
    for (unsigned i = 0; i < sizeof regs / sizeof regs[0]; i++) mv16(A[6], regs[i]);
    mv16(Hint_counter_reserve, 0x8ADF);
    mv16(A[6], m68k_rd16(Hint_counter_reserve));
    clr8(Super_Sonic_flag);
    cmp_m8(Emerald_count, 7);
    if (f_eq()) {
        cmp_m16(Player_mode, 2);
        if (!f_eq()) {
            st8(Super_Sonic_flag);
            mv8(Super_Sonic_palette, 0xFF);
            mv8(Palette_timer, 0x0F);
            mv16(Palette_frame, 0x30);
        }
    }
    moveq(D(0), 0);
    cmp_m16(Player_mode, 2);
    if (f_eq()) {
        add_w(D(0), 2);
        add_w(D(0), 2);
    } else if (tst8(Super_Sonic_flag)) add_w(D(0), 2);
    mv16(Ending_Routine, lo_w(M68K.d[0]));
    call_routine(S2_EndingSequence_LoadCharacterArt);
    call_routine(S2_EndingSequence_LoadFlickyArt);
    nem_dec(0x6AC00000u, ArtNem_EndingPics);
    nem_dec(0x65000001u, ArtNem_EndingFinalTornado);
    nem_dec(0x52600002u, ArtNem_EndingMiniTornado);
    nem_dec(0x60000002u, ArtNem_Tornado);
    nem_dec(0x69E00002u, ArtNem_Clouds);
    mv16(Current_ZoneAndAct, 0x0E00);
    M68K.sr = 0x2300;
    moveq(D(0), (int8_t)MusID_Ending);
    call_routine(S2_PlayMusic);
    M68K.d[1] = 0x0EEE0EEE;                             /* white */
    ccr_logic(M68K.d[1], 32);
    A[1] = Normal_palette;
    moveq(D(0), 31);
    do { mv32(A[1], M68K.d[1]); A[1] += 4; } while (dbra(D(0)));
    A[1] = Pal_AC7E;
    A[2] = Target_palette;
    moveq(D(0), 31);
    do {
        mv32(A[2], m68k_rd32(A[1]));
        A[1] += 4;
        A[2] += 4;
    } while (dbra(D(0)));
    clr8(Screen_Shaking_Flag);
    moveq(D(0), 0);
    mv16(Debug_placement_mode, lo_w(M68K.d[0]));
    mv16(Level_Inactive_flag, lo_w(M68K.d[0]));
    mv16(Level_frame_counter, lo_w(M68K.d[0]));
    clear_camera(0xC8);
    mv16(PalCycle_Timer, 0x7FFF);
    A[1] = CutScene;
    mv8(A[1], ObjID_CutScene);
    mv8(A[1] + o_routine, 6);
    mv16(A[1] + o_ca_time, 0x60);
    mv16(A[1] + o_ca_30, 1);
    cmp_m16(Ending_Routine, 4);
    if (f_eq()) {
        mv16(A[1] + o_ca_2E, 0x10);
        mv16(A[1] + o_ca_time, 0x100);
    }
    wait_vint(VintID_Ending);
    display_on();
    do {
        wait_vint(VintID_Ending);
        add_m16(Level_frame_counter, 1);
        call_routine(S2_RandomNumber);
        call_routine(S2_RunObjects);
        call_routine(S2_BuildSprites);
        if (tst8(Ending_PalCycle_flag)) call_routine(S2_PalCycle_Load);
        call_routine(S2_EndgameCredits);
    } while (!tst16(Level_Inactive_flag));
}
