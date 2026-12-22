/*
 * demo.c - the pads of a demo, from its recording (s2disasm: s2.asm MoveSonicInDemo,
 * MoveDemo_On; REV01). The recorder (MoveDemo_Record) has no way in and stays out.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 481E-4948).
 */
#include "objops.h"

#define Game_Mode                W(0xF600)
#define Ctrl_1                   W(0xF604)              /* held, pressed */
#define Ctrl_2                   W(0xF606)
#define Demo_button_index        W(0xF790)
#define Demo_press_counter       W(0xF792)
#define Demo_button_index_2P     W(0xF732)
#define Demo_press_counter_2P    W(0xF734)
#define Demo_mode_flag           W(0xFFF0)

#define DemoScriptPointers       0x004948u
#define Demo_EHZ_Tails           0x004D08u

enum { GameModeID_TitleScreen = 0x04, GameModeID_SpecialStage = 0x10, emerald_hill_zone = 0x00 };

/* The entry of the script at a1 (buttons, frames - 1), held and newly pressed, to the pad;
 * its last frame moves to the next one */
static void play(uint32_t index, uint32_t counter, uint32_t pad)
{
    move_w(D(0), m68k_rd16(index));
    A[1] += idx(M68K.d[0]);
    move_b(D(0), m68k_rd8(A[1]));
    A[0] = pad;
    move_b(D(1), M68K.d[0]);
    moveq(D(2), 0);                                     /* (not the pad before: all pressed) */
    move_b(D(0), M68K.d[0] ^ M68K.d[2]);
    mv8(A[0], lo_b(M68K.d[1]));
    A[0] += 1;
    move_b(D(0), M68K.d[0] & M68K.d[1]);
    mv8(A[0], lo_b(M68K.d[0]));
    A[0] += 1;
    subi_m8(counter, 1);
    if (!f_cs()) return;
    mv8(counter, m68k_rd8(A[1] + 3));
    add_m16(index, 2);
}

void abi_MoveSonicInDemo(void)
{
    if (!tst16(Demo_mode_flag)) return;
    move_b(D(0), m68k_rd8(Ctrl_1 + 1));                 /* start: to the title screen */
    or_b(D(0), m68k_rd8(Ctrl_2 + 1));
    and_b(D(0), 0x80);
    if (!f_eq()) {
        tst16(Demo_mode_flag);
        if (!f_mi()) mv8(Game_Mode, GameModeID_TitleScreen);    /* but in an ending's demo */
    }
    A[1] = DemoScriptPointers;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(Current_Zone));
    cmp_m8(Game_Mode, GameModeID_SpecialStage);
    if (f_eq()) moveq(D(0), 6);
    lsl_w(D(0), 2);
    A[1] = m68k_rd32(A[1] + idx(M68K.d[0]));
    play(Demo_button_index, Demo_press_counter, Ctrl_1);
    cmp_m8(Current_Zone, emerald_hill_zone);
    if (!f_eq()) { mv16(Ctrl_2, 0); return; }
    A[1] = Demo_EHZ_Tails;
    play(Demo_button_index_2P, Demo_press_counter_2P, Ctrl_2);
}
