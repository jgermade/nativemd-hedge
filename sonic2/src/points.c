/*
 * points.c - Sonic 2's score: AddPoints and AddPoints2 (d0 / 10 points to a player, a life
 * every 50000), and object 7D, the hidden bonus of points (s2disasm; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 40D06-40D8A, 1F624-1F6FE).
 */
#include "objops.h"

#define Obj7D_Index             0x01F632u
#define Obj7D_Points            0x01F6D2u
#define Obj7D_MapUnc_1F6FE      0x01F6FEu
#define f_bigring               W(0xF7CD)
#define Life_count              W(0xFE12)
#define Update_HUD_lives        W(0xFE1C)
#define Update_HUD_score        W(0xFE1F)
#define Score                   W(0xFE26)
#define Life_count_2P           W(0xFEC6)
#define Update_HUD_lives_2P     W(0xFEC8)
#define Update_HUD_score_2P     W(0xFECB)
#define Score_2P                W(0xFED6)
#define Next_Extra_life_score   W(0xFFC0)
#define Next_Extra_life_score_2P W(0xFFC4)

enum { o_time = 0x30 };

static void add_points(uint32_t update, uint32_t score, uint32_t next, uint32_t lives, uint32_t update_lives)
{
    mv8(update, 1);
    A[3] = score;
    uint32_t s = m68k_rd32(score);
    ccr_add(s, M68K.d[0], 32);
    m68k_wr32(score, s + M68K.d[0]);
    M68K.d[1] = 999999;
    ccr_cmp(M68K.d[1], m68k_rd32(score), 32);
    if (!f_hi()) mv32(score, M68K.d[1]);
    M68K.d[0] = m68k_rd32(score);
    ccr_cmp(M68K.d[0], m68k_rd32(next), 32);
    if (f_cs()) return;
    addi_m32(next, 5000);
    addi_m8(lives, 1);
    addi_m8(update_lives, 1);
    move_w(D(0), 0x98);
    jump_routine(S2_PlayMusic);
}

void abi_AddPoints(void)
{
    add_points(Update_HUD_score, Score, Next_Extra_life_score, Life_count, Update_HUD_lives);
}

/* For the player at a3 */
void abi_AddPoints2(void)
{
    if (tst16(Two_player_mode) != 0) {
        cmpa_w(3, 0xB000);
        if (!f_eq()) {
            add_points(Update_HUD_score_2P, Score_2P, Next_Extra_life_score_2P, Life_count_2P, Update_HUD_lives_2P);
            return;
        }
    }
    abi_AddPoints();
}

/* Within 16 pixels of the player, in one direction */
static bool near(unsigned n, uint32_t player, uint32_t own)
{
    move_w(D(n), m68k_rd16(player));
    sub_w(D(n), m68k_rd16(own));
    add_w(D(n), M68K.d[2]);
    cmp_w(M68K.d[n], M68K.d[3]);
    return f_cs();
}

static void hidden(void)
{
    uint32_t a0 = A[0];
    moveq(D(2), 0x10);
    move_w(D(3), M68K.d[2]);
    add_w(D(3), M68K.d[3]);
    A[1] = MainCharacter;
    if (near(0, A[1] + o_x_pos, a0 + o_x_pos) && near(1, A[1] + o_y_pos, a0 + o_y_pos) &&
        tst16(Debug_placement_mode) == 0 && tst8(f_bigring) == 0) {
        addi_m8(a0 + o_routine, 2);
        mv32(a0 + o_mappings, Obj7D_MapUnc_1F6FE);
        mv16(a0 + o_art_tile, 0x84B6);
        call_routine(Adjust2PArtPointer);
        ori_m8(a0 + o_render_flags, 4);
        mv8(a0 + o_priority, 0);
        mv8(a0 + o_width_pixels, 0x10);
        mv8(a0 + o_mapping_frame, m68k_rd8(a0 + o_subtype));
        mv16(a0 + o_time, 0x77);
        move_w(D(0), 0xC9);
        call_routine(S2_PlaySound);
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + o_subtype));
        add_w(D(0), M68K.d[0]);
        move_w(D(0), m68k_rd16(Obj7D_Points + idx(M68K.d[0])));
        call_routine(S2_AddPoints);
    }
    if (out_of_range(a0 + o_x_pos)) jump_routine(S2_DeleteObject);
}

void abi_Obj7D(void)
{
    uint32_t t = indexed(Obj7D_Index, A[0] + o_routine);
    switch (t) {
    case 0x01F636: hidden(); break;
    case 0x01F6DA:
        sub_m16(A[0] + o_time, 1);
        if (f_mi() || out_of_range(A[0] + o_x_pos)) jump_routine(S2_DeleteObject);
        else jump_routine(S2_DisplaySprite);
        break;
    default: jump_routine(t); break;
    }
}
