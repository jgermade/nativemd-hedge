/* s1-play: play Sonic 1 on nativemd with every routine that has C (play.h). The game's
 * VBlank wait loop is WaitForVBlank's (the idle loop of the original code). */
#include "play.h"
#include "sonic1.h"

int main(int argc, char **argv)
{
    s1_mods_play_defaults();                            /* playing: the shield's smooth shine */
    s1_mods_from_args(argc, argv);
    /* The HUD drawn over the host's menu: its tiles (score, time, rings, their digits:
     * ArtTile_HUD $6CA on) and the lives counter's ($7D4 on). */
    static const uint16_t hud[2][2] = { { 0x6CA, 0x71F }, { 0x7D4, 0x7E3 } };
    nmd_set_overlay_tiles(hud, 2);
    nmd_set_status_tiles(&hud[1], 1);                   /* the lives: the menu's status (its bar hides them) */
    return nmd_play_main(argc, argv, &sonic1_game, "29A4:29AA");
}
