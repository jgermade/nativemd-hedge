/* decomp.h - the decompressors Sonic 1 and Sonic 2 share (decomp.c), and the parts of
 * Nemesis their pattern load cues use. The row writers' addresses come from the including
 * game's game_addrs.h (GA_NEM_WRITE_ROW_VDP: NemPCD_WriteRowToVDP; the others follow it). */
#ifndef COMMON_DECOMP_H
#define COMMON_DECOMP_H

#include <stdbool.h>

#include "game_addrs.h"

enum {
    Nem_WriteRowToVDP     = GA_NEM_WRITE_ROW_VDP,
    Nem_WriteRowToVDP_XOR = GA_NEM_WRITE_ROW_VDP + 0x0A,
    Nem_WriteRowToRAM     = GA_NEM_WRITE_ROW_VDP + 0x16,
    Nem_WriteRowToRAM_XOR = GA_NEM_WRITE_ROW_VDP + 0x20,
};

/* NemDec_BuildCodeTable: a0 = the code table description, a1 = the table. */
void sc_nem_build_code_table(void);
/* The decompression loop (new_row: from NemPCD_NewRow), until a5 (rows left) is 0; a3 is
 * the row writer. */
void sc_nem_process(bool new_row);

void abi_NemDec(void);
void abi_NemDecToRAM(void);
void abi_KosDec(void);
void abi_EniDec(void);

#endif
