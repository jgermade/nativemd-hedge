/* game_addrs.h - where Sonic 2 (REV01) keeps what the shared code (common/) uses. */
#ifndef GAME_ADDRS_H
#define GAME_ADDRS_H

#include "nativemd/nativemd.h"

#define GA_NGFX_BUFFER        0xFFAA00u                 /* Decomp_Buffer */
#define GA_NEM_WRITE_ROW_VDP  0x0015A0u                 /* NemPCD_WriteRowToVDP */
#define GA_ENIDEC_MASKS       0x00190Au                 /* EniDec_Masks */
#define GA_SINE_DATA          0x0033CEu                 /* Sine_Data */
#define GA_ANGLE_DATA         0x0036B4u                 /* Angle_Data */
#define GA_RNG_SEED           0xFFF636u                 /* RNG_seed */
#define GA_ART_LOAD_CUES      0x042660u                 /* ArtLoadCues */
#define GA_PLC_BUFFER         0xFFF680u                 /* Plc_Buffer */
#define GA_SPRITE_QUEUE       0xFFAC00u                 /* Object_Display_Lists */
#define GA_OBJ_DYN_END        0xFFD000u                 /* Dynamic_Object_RAM_End */
#define GA_PLC_FRAME_TILES    6                         /* ProcessDPLC */

/* Level collision (collide.c). */
#define GA_FIND_TILE          abi_FindTile              /* Find_Tile */
#define GA_COL_BLOCK_MASK     0x3FFu                    /* block id bits of a block entry */
#define GA_COL_XFLIP_BIT      0xA                       /* X flip; Y flip is the next bit */
#define GA_COL_INDEX          0xFFF796u                 /* Collision_addr */
#define GA_COL_ANGLE_MAP      0x042D50u                 /* ColCurveMap */
#define GA_COL_HEIGHTS_V      0x042E50u                 /* ColArrayVertical */
#define GA_COL_HEIGHTS_H      0x043E50u                 /* ColArrayHorizontal */

/* Sonic 1's FixBugs mods: none here. */
#define GA_FIXBUGS            false
#define GA_PLC_SKIP(list, entry) ((void)(list), false)

#endif
