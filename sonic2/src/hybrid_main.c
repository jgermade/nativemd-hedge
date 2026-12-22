#include "hybrid.h"
#include "sonic2.h"
int main(int argc, char **argv) {
    s2_mods_from_args(argc, argv);
    return nmd_hybrid_main(argc, argv, &sonic2_game);
}
