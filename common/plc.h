/* plc.h - the pattern load cues Sonic 1 and Sonic 2 share (plc.c). */
#ifndef COMMON_PLC_H
#define COMMON_PLC_H

void abi_AddPLC(void);              /* Sonic 2: LoadPLC */
void abi_NewPLC(void);              /* Sonic 2: LoadPLC2 */
void abi_ClearPLC(void);
void abi_RunPLC(void);              /* Sonic 2: RunPLC_RAM */
void abi_ProcessPLC_Frame(void);    /* GA_PLC_FRAME_TILES a frame: Sonic 1's ProcessPLC_9Tiles,
                                       Sonic 2's ProcessDPLC (6) */
void abi_ProcessPLC_3Tiles(void);   /* Sonic 2: ProcessDPLC2 */
void abi_QuickPLC(void);            /* Sonic 2: RunPLC_ROM */

#endif
