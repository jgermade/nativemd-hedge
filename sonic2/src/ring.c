/*
 * ring.c - Sonic 2's objects 25 and DC: a ring and Casino Night's ring prize, flying to the
 * slot machine's cage (s2disasm Obj25 / ObjDC and CollectRing; REV01), with the count of
 * rings for either player and its lives at 100 and 200.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 11F44-12078, 125E6-12660).
 */
#include "objops.h"

#define Obj25_Index             0x011F52u
#define Obj25_MapUnc_12382      0x012382u
#define Ani_Ring                0x01237Au
#define ObjDC_Index             0x0125F4u
#define Ani_objDC               0x01265Eu
#define Life_count              W(0xFE12)
#define Extra_life_flags        W(0xFE1B)
#define Update_HUD_lives        W(0xFE1C)
#define Update_HUD_rings        W(0xFE1D)
#define Ring_count              W(0xFE20)
#define Rings_anim_frame        W(0xFEA3)
#define Life_count_2P           W(0xFEC6)
#define Extra_life_flags_2P     W(0xFEC7)
#define Update_HUD_lives_2P     W(0xFEC8)
#define Update_HUD_rings_2P     W(0xFEC9)
#define Ring_count_2P           W(0xFED0)
#define Rings_Collected         W(0xFEF0)
#define Rings_Collected_2P      W(0xFEF2)

enum { o_counter = 0x2A, o_x = 0x30, o_x_home = 0x32, o_y = 0x34, o_x_to = 0x38, o_y_to = 0x3A,
       o_time = 0x3C, o_player = 0x3F };

/* One more, to 999; false at it */
static bool one_more(uint32_t count)
{
    cmp_m16(count, 0x3E7);
    if (!f_cs()) return false;
    add_m16(count, 1);
    return true;
}

/* A life at 100 and at 200, once each: the sound to d0 */
static void lives(uint32_t rings, uint32_t flags, uint32_t count, uint32_t update)
{
    cmp_m16(rings, 0x64);
    if (f_cs()) return;
    if (bset_m8(flags, 1)) {
        cmp_m16(rings, 0xC8);
        if (f_cs()) return;
        if (bset_m8(flags, 2)) return;
    }
    addi_m8(count, 1);
    addi_m8(update, 1);
    move_w(D(0), 0x98);
}

void abi_CollectRing_1P(void)
{
    move_w(D(0), 0xB5);
    if (one_more(Ring_count)) {
        ori_m8(Update_HUD_rings, 1);
        lives(Ring_count, Extra_life_flags, Life_count, Update_HUD_lives);
    }
    jump_routine(S2_PlaySound2);
}

void abi_CollectRing_Sonic(void)
{
    one_more(Rings_Collected);
    abi_CollectRing_1P();
}

void abi_CollectRing_Tails(void)
{
    one_more(Rings_Collected_2P);
    one_more(Ring_count_2P);
    if (tst16(Two_player_mode) == 0) {
        abi_CollectRing_1P();
        return;
    }
    ori_m8(Update_HUD_rings_2P, 1);
    move_w(D(0), 0xB5);
    lives(Ring_count_2P, Extra_life_flags_2P, Life_count_2P, Update_HUD_lives_2P);
    jump_routine(S2_PlaySound2);
}

void abi_CollectRing(void)
{
    if (tst8(A[0] + o_player) != 0) abi_CollectRing_Tails();
    else abi_CollectRing_Sonic();
}

static void sparkle(void)
{
    animate(Ani_Ring);
    jump_routine(S2_DisplaySprite);
}

void abi_Obj25(void)
{
    uint32_t t = indexed(Obj25_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x011F5C:
        addi_m8(a0 + o_routine, 2);
        mv16(a0 + o_x_home, m68k_rd16(a0 + o_x_pos));
        mv32(a0 + o_mappings, Obj25_MapUnc_12382);
        mv16(a0 + o_art_tile, 0x26BC);
        call_routine(Adjust2PArtPointer);
        mv8(a0 + o_render_flags, 4);
        mv8(a0 + o_priority, 2);
        mv8(a0 + o_collision_flags, 0x47);
        mv8(a0 + o_width_pixels, 8);
        /* fall through */
    case 0x011F90:
        mv8(a0 + o_mapping_frame, m68k_rd8(Rings_anim_frame));
        move_w(D(0), m68k_rd16(a0 + o_x_home));
        jump_routine(S2_MarkObjGone2);
        break;
    case 0x011F9E:
        addi_m8(a0 + o_routine, 2);
        mv8(a0 + o_collision_flags, 0);
        mv8(a0 + o_priority, 1);
        abi_CollectRing();
        /* fall through */
    case 0x011FB0: sparkle(); break;
    case 0x011FBE: jump_routine(S2_DeleteObject); break;
    default: jump_routine(t); break;
    }
}

/* A sixteenth nearer to the target's place */
static void approach(uint32_t place, uint32_t target, uint32_t pos)
{
    moveq(D(1), 0);
    move_w(D(1), m68k_rd16(target));
    swap_l(D(1));
    M68K.d[0] = m68k_rd32(place);
    ccr_logic(M68K.d[0], 32);
    sub_l(D(0), M68K.d[1]);
    asr_l(D(0), 4);
    sub_m32(place, M68K.d[0]);
    mv16(pos, m68k_rd16(place));
}

void abi_ObjDC(void)
{
    uint32_t t = indexed(ObjDC_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x0125FA:
        approach(a0 + o_x, a0 + o_x_to, a0 + o_x_pos);
        approach(a0 + o_y, a0 + o_y_to, a0 + o_y_pos);
        animate(Ani_objDC);
        sub_m16(a0 + o_time, 1);
        if (!f_eq()) {
            jump_routine(S2_DisplaySprite);
            break;
        }
        A[1] = m68k_rd32(a0 + o_counter);
        sub_m16(A[1], 1);
        abi_CollectRing();
        addi_m8(a0 + o_routine, 2);
        /* fall through */
    case 0x01264E: sparkle(); break;
    case 0x01265A: jump_routine(S2_DeleteObject); break;
    default: jump_routine(t); break;
    }
}
