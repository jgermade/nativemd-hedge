/*
 * watersurface.c - Sonic 2's object 04: the surface of the water, Chemical Plant's and Aquatic
 * Ruin's (s2disasm Obj04; REV01). At the water's level, animated; a frame with the gaps filled
 * while the game is paused.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 208DC-20A0E).
 */
#include "objops.h"

#define Obj04_Index             0x0208EAu
#define Anim_obj04              0x020982u
#define Obj04_MapUnc_20A0E      0x020A0Eu
#define Obj04_MapUnc_20AFE      0x020AFEu
#define Ctrl_1_Press            W(0xF605)
#define Game_paused             W(0xF63A)
#define Water_Level_1           W(0xF646)

enum { o_base_x = 0x30, o_paused = 0x32 };

/* At the water's level; the paused frames n on. False on the frame it pauses, and paused. */
static bool pause(uint8_t n)
{
    uint32_t a0 = A[0];
    move_w(D(1), m68k_rd16(Water_Level_1));
    mv16(a0 + o_y_pos, lo_w(M68K.d[1]));
    if (tst8(a0 + o_paused) == 0) {
        if (!btst(m68k_rd8(Ctrl_1_Press), 7)) return true;
        addi_m8(a0 + o_mapping_frame, n);
        mv8(a0 + o_paused, 1);
        return false;
    }
    if (tst16(Game_paused) != 0) return false;
    mv8(a0 + o_paused, 0);
    subi_m8(a0 + o_mapping_frame, n);
    return true;
}

static void cpz(void)
{
    uint32_t a0 = A[0];
    pause(3);
    A[1] = Anim_obj04;
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a0 + o_anim_frame));
    mv8(a0 + o_mapping_frame, m68k_rd8(A[1] + idx(M68K.d[1])));
    addi_m8(a0 + o_anim_frame, 1);
    andi_m8(a0 + o_anim_frame, 0x3F);
    jump_routine(S2_DisplaySprite);
}

static void arz(void)
{
    uint32_t a0 = A[0];
    if (pause(2)) {
        subi_m8(a0 + o_anim_frame_duration, 1);
        if (f_mi()) {
            mv8(a0 + o_anim_frame_duration, 5);
            addi_m8(a0 + o_mapping_frame, 1);
            andi_m8(a0 + o_mapping_frame, 1);
        }
    }
    jump_routine(S2_DisplaySprite);
}

void abi_Obj04(void)
{
    uint32_t t = indexed(Obj04_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x0208F0:
        addi_m8(a0 + o_routine, 2);
        mv32(a0 + o_mappings, Obj04_MapUnc_20A0E);
        mv16(a0 + o_art_tile, 0x8400);
        call_routine(Adjust2PArtPointer);
        a0 = A[0];
        mv8(a0 + o_render_flags, 4);
        mv8(a0 + o_width_pixels, 0x80);
        mv16(a0 + o_base_x, m68k_rd16(a0 + o_x_pos));
        cmp_m8(Current_Zone, 0x0F);
        if (f_eq()) {
            addi_m8(a0 + o_routine, 2);
            mv32(a0 + o_mappings, Obj04_MapUnc_20AFE);
            arz();
        } else {
            cpz();
        }
        break;
    case 0x020930: cpz(); break;
    case 0x0209C2: arz(); break;
    default: jump_routine(t); break;
    }
}
