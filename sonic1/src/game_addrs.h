/* game_addrs.h - where Sonic 1 (REV01) keeps what the shared code (common/) uses. */
#ifndef GAME_ADDRS_H
#define GAME_ADDRS_H

#include "nativemd/nativemd.h"

#define GA_NGFX_BUFFER        0xFFAA00u                 /* v_ngfx_buffer */
#define GA_NEM_WRITE_ROW_VDP  0x0014FAu                 /* NemPCD_WriteRowToVDP */
#define GA_ENIDEC_MASKS       0x001864u                 /* EniDec_Masks */
#define GA_SINE_DATA          0x0029EAu                 /* Sine_Data */
#define GA_ANGLE_DATA         0x002CD0u                 /* Angle_Data */
#define GA_RNG_SEED           0xFFF636u                 /* v_random */
#define GA_ART_LOAD_CUES      0x01DD86u                 /* ArtLoadCues */
#define GA_PLC_BUFFER         0xFFF680u                 /* v_plc_buffer */
#define GA_SPRITE_QUEUE       0xFFAC00u                 /* v_spritequeue */
#define GA_OBJ_DYN_END        0xFFF000u                 /* v_lvlobjend */
#define GA_PLC_FRAME_TILES    9                         /* ProcessPLC_9Tiles */

/* Level collision (collide.c). */
#define GA_FIND_TILE          abi_FindNearestTile       /* FindNearestTile */
#define GA_COL_BLOCK_MASK     0x7FFu                    /* block id bits of a block entry */
#define GA_COL_XFLIP_BIT      0xB                       /* X flip; Y flip is the next bit */
#define GA_COL_INDEX          0xFFF796u                 /* v_collindex */
#define GA_COL_ANGLE_MAP      0x062900u                 /* AngleMap */
#define GA_COL_HEIGHTS_V      0x062A00u                 /* CollArray1 */
#define GA_COL_HEIGHTS_H      0x063A00u                 /* CollArray2 */

/* MOD(fixbugs): the disassembly's FixBugs branches (PLC queue order and pop). GA_PLC_SKIP:
 * an entry the FixBugs list lacks (PLC_SYZ2's Nem_Cater); entry is evaluated only then. */
extern bool s1_fixbugs;
#define GA_FIXBUGS            s1_fixbugs
#define GA_PLC_SKIP(list, entry) (s1_fixbugs && (list) == 0x01DFEAu && (entry) == 0x039076u)

#endif
