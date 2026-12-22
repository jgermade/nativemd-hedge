/* play.c - play Sonic 2 on nativemd in C (an address without C, were there one, as original
 * code; play.h). The frame wait is WaitForVint's loop; the two-player sprites' wait for the
 * mid-screen HINT is a line wait (given unless the command line has its own). */
#include <stdlib.h>
#include <string.h>

#include "play.h"
#include "sonic2.h"

int s2_play(int argc, char **argv)
{
    s2_mods_play_defaults();
    static const char *const window[] = { "fullscreen=1", "smoothing=1", "statistics=2", NULL };   /* soft edges, compact */
    nmd_play_set_defaults(window);
    s2_mods_from_args(argc, argv);
    bool given = false;
    for (int i = 1; i < argc; i++) given |= !strcmp(argv[i], "--line-wait");
    char **args = malloc(((size_t)argc + 3) * sizeof *args);
    if (!args) return 2;
    int n = 0;
    for (int i = 0; i < argc; i++) args[n++] = argv[i];
    if (!given) { args[n++] = (char *)"--line-wait"; args[n++] = (char *)"16A7A:16A80"; }
    args[n] = NULL;
    /* The HUD drawn over the host's menu: its tiles (score, time, rings, their digits:
     * ArtTile_ArtNem_HUD $6CA to the rings' digits, $6FF) and the lives counter's ($7D4 on:
     * the head, the name, the count). */
    static const uint16_t hud[2][2] = { { 0x6CA, 0x6FF }, { 0x7D4, 0x7E3 } };
    nmd_set_overlay_tiles(hud, 2);
    nmd_set_status_tiles(&hud[1], 1);                   /* the lives: the menu's status (its bar hides them) */
    int rc = nmd_play_main(n, args, &sonic2_game, "3388:338E");
    free(args);
    return rc;
}
