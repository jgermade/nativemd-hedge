/*
 * creditstext.c - Sonic 2's object 8A: Sonic 1's leftover "Sonic Team presents" and credits
 * text (s2disasm Obj8A; REV01), unused.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 3EAC8-3EB4E).
 */
#include "objops.h"

#define Obj8A_Index             0x03EAD6u
#define Obj8A_MapUnc_3EB4E      0x03EB4Eu
#define Ctrl_1_Held             W(0xF604)
#define Game_Mode               W(0xF600)
#define Target_palette_line3    W(0xFBC0)
#define Credits_index           W(0xFFF4)
#define Hidden_credits_flag     W(0xFFD3)

enum { o_y_pixel = 0x0A };

static void init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv16(a0 + o_x_pos, 0x120);
    mv16(a0 + o_y_pixel, 0xF0);
    mv32(a0 + o_mappings, Obj8A_MapUnc_3EB4E);
    mv16(a0 + o_art_tile, 0x05A0);
    call_routine(Adjust2PArtPointer);
    move_w(D(0), m68k_rd16(Credits_index));
    mv8(a0 + o_mapping_frame, lo_b(M68K.d[0]));
    mv8(a0 + o_render_flags, 0);
    mv8(a0 + o_priority, 0);
    cmp_m8(Game_Mode, 4);
    if (f_eq()) {
        mv16(a0 + o_art_tile, 0x0300);
        call_routine(Adjust2PArtPointer);
        mv8(a0 + o_mapping_frame, 0x0A);
        if (tst8(Hidden_credits_flag) != 0) {
            cmp_m8(Ctrl_1_Held, 0x72);
            if (f_eq()) {
                mv16(Target_palette_line3, 0x0EEE);
                mv16(Target_palette_line3 + 2, 0x0880);
                jump_routine(S2_DeleteObject);
                return;
            }
        }
    }
    jump_routine(S2_DisplaySprite);
}

void abi_Obj8A(void)
{
    uint32_t t = indexed(Obj8A_Index, A[0] + o_routine);
    switch (t) {
    case 0x03EADA: init(); break;
    case 0x03EB48: jump_routine(S2_DisplaySprite); break;
    default: jump_routine(t); break;
    }
}
