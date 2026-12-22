/*
 * pause.c - the pause (s2disasm: s2.asm PauseGame; REV01). It waits for frames while the game
 * is paused: the captured states where it does not, and the hybrid runs, check it.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 1388-140E).
 */
#include "objops.h"

#define Game_Mode          W(0xF600)
#define Ctrl_1_Held        W(0xF604)
#define Ctrl_1_Press       W(0xF605)
#define Ctrl_2_Press       W(0xF607)
#define Game_paused        W(0xF63A)
#define Life_count         W(0xFE12)
#define Slow_motion_flag   W(0xFFD1)
#define Music_to_play      W(0xFFE0)

enum { VintID_Pause = 0x10, MusID_Pause = 0xFE, MusID_Unpause = 0xFF, GameModeID_TitleScreen = 0x04,
       button_A = 6, button_B = 4, button_C = 5, button_start_mask = 0x80 };

static bool start_pressed(void)                         /* on either pad */
{
    move_b(D(0), m68k_rd8(Ctrl_1_Press));
    or_b(D(0), m68k_rd8(Ctrl_2_Press));
    and_b(D(0), button_start_mask);
    return !f_eq();
}

void abi_PauseGame(void)
{
    if (tst8(Life_count)) {
        if (!tst16(Game_paused) && !start_pressed()) return;
        mv16(Game_paused, 1);
        mv8(Music_to_play, MusID_Pause);
        do {
            mv8(S2_Vint_routine, VintID_Pause);
            call_routine(S2_WaitForVint);
            if (tst8(Slow_motion_flag)) {               /* the cheat: A leaves, B and C step a frame */
                if (btst(m68k_rd8(Ctrl_1_Press), button_A)) {
                    mv8(Game_Mode, GameModeID_TitleScreen);
                    break;
                }
                if (btst(m68k_rd8(Ctrl_1_Held), button_B) || btst(m68k_rd8(Ctrl_1_Press), button_C)) {
                    mv16(Game_paused, 1);
                    mv8(Music_to_play, MusID_Unpause);
                    return;
                }
            }
        } while (!start_pressed());
        mv8(Music_to_play, MusID_Unpause);
    }
    mv16(Game_paused, 0);
}
