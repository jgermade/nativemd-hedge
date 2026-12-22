#include "hybrid.h"
#include "sonic1.h"
int main(int argc, char **argv)
{
    s1_mods_from_args(argc, argv);
    return nmd_hybrid_main(argc, argv, &sonic1_game);
}
