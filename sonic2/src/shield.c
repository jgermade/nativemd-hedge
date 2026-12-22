/*
 * shield.c - Sonic 2's objects 38, 35 and 7E: the shield, the invincibility stars and Super
 * Sonic's (s2disasm Obj38 / Obj35 / Obj7E; REV01). The stars: a first pair turning fast around
 * the player, and three more pairs following the player's past places.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 1D8F2-1DB42, 1E0F0-1E1BE).
 */
#include "objops.h"

#define Obj38_Index             0x01D900u
#define Ani_obj38               0x01DBD6u
#define Obj38_MapUnc_1DBE4      0x01DBE4u
#define Obj35_Index             0x01D98Cu
#define Obj35_MapUnc_1DCBC      0x01DCBCu
#define Obj35_Layer0Frames      0x01DB82u
#define Obj35_PositionOffsetTable 0x01DB42u
#define Obj7E_Index             0x01E0FEu
#define Obj7E_MapUnc_1E1BE      0x01E1BEu
#define Adjust2PArtPointer2     0x016D8Au
#define Player_mode             W(0xFF70)
#define Sonic_Pos_Record_Index  W(0xEED2)
#define Tails_Pos_Record_Index  W(0xEED6)
#define Sonic_Pos_Record_Buf    W(0xE500)
#define Tails_Pos_Record_Buf    W(0xE600)
#define Super_Sonic_flag        W(0xFE19)

enum { o_parent = 0x3E, p_status_secondary = 0x2B, m_routine = 0x0A, m_width = 0x0E,
       m_children = 0x0F, m_sub2 = 0x10, o_frames = 0x30, o_star_angle = 0x34, o_second = 0x35,
       o_layer = 0x36, o_star_frame = 0x38, o_flying = 0x30, o_left_behind = 0x31 };

static void shield(void)
{
    uint32_t a0 = A[0];
    movea_w(2, m68k_rd16(a0 + o_parent));
    uint32_t a2 = A[2];
    if (btst(m68k_rd8(a2 + p_status_secondary), 1)) return;     /* invincible */
    if (!btst(m68k_rd8(a2 + p_status_secondary), 0)) {
        jump_routine(S2_DeleteObject);
        return;
    }
    mv16(a0 + o_x_pos, m68k_rd16(a2 + o_x_pos));
    mv16(a0 + o_y_pos, m68k_rd16(a2 + o_y_pos));
    mv8(a0 + o_status, m68k_rd8(a2 + o_status));
    uint16_t tile = m68k_rd16(a0 + o_art_tile) & 0x7FFF;
    mv16(a0 + o_art_tile, tile);
    tst16(a2 + o_art_tile);
    if (f_mi()) {
        tile = m68k_rd16(a0 + o_art_tile) | 0x8000;
        mv16(a0 + o_art_tile, tile);
    }
    animate(Ani_obj38);
    jump_routine(S2_DisplaySprite);
}

void abi_Obj38(void)
{
    uint32_t t = indexed(Obj38_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x01D904:
        addi_m8(a0 + o_routine, 2);
        mv32(a0 + o_mappings, Obj38_MapUnc_1DBE4);
        mv8(a0 + o_render_flags, 4);
        mv8(a0 + o_priority, 1);
        mv8(a0 + o_width_pixels, 0x18);
        mv16(a0 + o_art_tile, 0x04BE);
        call_routine(Adjust2PArtPointer);
        shield();
        break;
    case 0x01D92C: shield(); break;
    default: jump_routine(t); break;
    }
}

/* Obj35_GetSpriteParams: d2, d3 = the place at the angle d6 around d0, d1; and its piece,
 * the frame d5 */
static void star(void)
{
    and_w(D(6), 0x3E);
    move_b(D(2), m68k_rd8(A[6] + idx(M68K.d[6])));
    move_b(D(3), m68k_rd8(A[6] + 1 + idx(M68K.d[6])));
    ext_w(D(2));
    ext_w(D(3));
    add_w(D(2), M68K.d[0]);
    add_w(D(3), M68K.d[1]);
}
static void star_piece(void)
{
    mv16(A[2], lo_w(M68K.d[2]));
    mv16(A[2] + 2, lo_w(M68K.d[3]));
    mv16(A[2] + 4, lo_w(M68K.d[5]));
    A[2] += 6;
}

/* The next frame of the list a3 to d5, its place in it in d2 */
static void star_frame(void)
{
    uint32_t a0 = A[0];
    for (;;) {
        move_w(D(2), m68k_rd16(a0 + o_star_frame));
        move_b(D(5), m68k_rd8(A[3] + idx(M68K.d[2])));
        if (!f_mi()) return;
        clr16(a0 + o_star_frame);
    }
}

/* The angle d0 on, against the player's side */
static void turn(int8_t n)
{
    moveq(D(0), n);
    if (btst(m68k_rd8(A[1] + o_status), 0)) neg_w(D(0));
    addi_m8(A[0] + o_star_angle, lo_b(M68K.d[0]));
    move_w(D(0), 0x80);
    jump_routine(S2_DisplaySprite3);
}

/* The player's to a1: false (and deleted) when no longer invincible */
static bool invincible(void)
{
    movea_w(1, m68k_rd16(A[0] + o_parent));
    if (btst(m68k_rd8(A[1] + p_status_secondary), 1)) return true;
    jump_routine(S2_DeleteObject);
    return false;
}

static void layer0(void)
{
    if (!invincible()) return;
    uint32_t a0 = A[0], a1 = A[1];
    move_w(D(0), m68k_rd16(a1 + o_x_pos));
    mv16(a0 + o_x_pos, lo_w(M68K.d[0]));
    move_w(D(1), m68k_rd16(a1 + o_y_pos));
    mv16(a0 + o_y_pos, lo_w(M68K.d[1]));
    A[2] = a0 + m_sub2;
    A[3] = Obj35_Layer0Frames;
    moveq(D(5), 0);
    star_frame();
    add_m16(a0 + o_star_frame, 1);
    A[6] = Obj35_PositionOffsetTable;
    move_b(D(6), m68k_rd8(a0 + o_star_angle));
    star();
    star_piece();
    add_w(D(6), 0x20);
    star();
    star_piece();
    turn(0x12);
}

static void other_layers(void)
{
    if (!invincible()) return;
    uint32_t a0 = A[0];
    cmp_m16(Player_mode, 2);
    bool tails = f_eq();
    if (!tails) {
        A[5] = Sonic_Pos_Record_Index;
        A[6] = Sonic_Pos_Record_Buf;
        tails = tst8(a0 + o_parent + 1) != 0;
    }
    if (tails) {
        A[5] = Tails_Pos_Record_Index;
        A[6] = Tails_Pos_Record_Buf;
    }
    move_b(D(1), m68k_rd8(a0 + o_layer));
    lsl_b(D(1), 2);
    move_w(D(2), M68K.d[1]);
    add_w(D(1), M68K.d[1]);
    add_w(D(1), M68K.d[2]);
    move_w(D(0), m68k_rd16(A[5]));
    sub_b(D(0), M68K.d[1]);
    A[2] = A[6] + idx(M68K.d[0]);
    move_w(D(0), next_word());
    move_w(D(1), next_word());
    mv16(a0 + o_x_pos, lo_w(M68K.d[0]));
    mv16(a0 + o_y_pos, lo_w(M68K.d[1]));
    A[2] = a0 + m_sub2;
    A[3] = m68k_rd32(a0 + o_frames);
    star_frame();
    swap_l(D(5));
    add_b(D(2), m68k_rd8(a0 + o_second));
    move_b(D(5), m68k_rd8(A[3] + idx(M68K.d[2])));
    add_m16(a0 + o_star_frame, 1);
    A[6] = Obj35_PositionOffsetTable;
    move_b(D(6), m68k_rd8(a0 + o_star_angle));
    star();
    star_piece();
    add_w(D(6), 0x20);
    swap_l(D(5));
    star();
    star_piece();
    turn(2);
}

void abi_Obj35(void)
{
    uint32_t t = indexed(Obj35_Index, A[0] + m_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x01D9A4:
        moveq(D(2), 0);
        A[2] = Obj35_Index;                         /* six bytes early: the first is replaced */
        A[1] = a0;
        moveq(D(1), 3);
        do {
            mv8(A[1] + o_id, m68k_rd8(a0 + o_id));
            mv8(A[1] + m_routine, 4);
            mv32(A[1] + o_mappings, Obj35_MapUnc_1DCBC);
            mv16(A[1] + o_art_tile, 0x04DE);
            call_routine(Adjust2PArtPointer2);
            uint32_t a1 = A[1];
            mv8(a1 + o_render_flags, 4);
            bset_m8(a1 + o_render_flags, 6);
            mv8(a1 + m_width, 0x10);
            mv8(a1 + m_children, 2);
            mv16(a1 + o_parent, m68k_rd16(a0 + o_parent));
            mv8(a1 + o_layer, lo_b(M68K.d[2]));
            add_w(D(2), 1);
            mv32(a1 + o_frames, m68k_rd32(A[2]));
            A[2] += 4;
            mv16(a1 + o_star_angle, next_word());
            A[1] += 0x40;
        } while (dbra(D(1)));
        mv8(a0 + m_routine, 2);
        mv8(a0 + o_star_angle, 4);
        layer0();
        break;
    case 0x01DA0C: layer0(); break;
    case 0x01DA80: other_layers(); break;
    default: jump_routine(t); break;
    }
}

/* At Sonic's place, unless left behind */
static void follow(void)
{
    mv16(A[0] + o_x_pos, m68k_rd16(MainCharacter + o_x_pos));
    mv16(A[0] + o_y_pos, m68k_rd16(MainCharacter + o_y_pos));
    jump_routine(S2_DisplaySprite);
}

static void super_stars(void)
{
    uint32_t a0 = A[0];
    if (tst8(Super_Sonic_flag) == 0) {
        jump_routine(S2_DeleteObject);
        return;
    }
    if (tst8(a0 + o_flying) != 0) {
        subi_m8(a0 + o_anim_frame_duration, 1);
        if (f_mi()) {
            mv8(a0 + o_anim_frame_duration, 1);
            addi_m8(a0 + o_mapping_frame, 1);
            cmp_m8(a0 + o_mapping_frame, 6);
            if (!f_cs()) {
                mv8(a0 + o_mapping_frame, 0);
                mv8(a0 + o_flying, 0);
                mv8(a0 + o_left_behind, 1);
                return;
            }
        }
        if (tst8(a0 + o_left_behind) != 0) jump_routine(S2_DisplaySprite);
        else follow();
        return;
    }
    if (tst8(MainCharacter + o_obj_control) == 0) {
        move_w(D(0), m68k_rd16(MainCharacter + o_inertia));
        if (f_mi()) neg_w(D(0));
        cmp_w(M68K.d[0], 0x800);
        if (!f_cs()) {
            mv8(a0 + o_mapping_frame, 0);
            mv8(a0 + o_flying, 1);
            follow();
            return;
        }
    }
    mv8(a0 + o_flying, 0);
    mv8(a0 + o_left_behind, 0);
}

void abi_Obj7E(void)
{
    uint32_t t = indexed(Obj7E_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x01E102:
        addi_m8(a0 + o_routine, 2);
        mv32(a0 + o_mappings, Obj7E_MapUnc_1E1BE);
        mv8(a0 + o_render_flags, 4);
        mv8(a0 + o_priority, 1);
        mv8(a0 + o_width_pixels, 0x18);
        mv16(a0 + o_art_tile, 0x05F2);
        call_routine(Adjust2PArtPointer);
        if (btst(m68k_rd8(MainCharacter + o_art_tile), 7)) bset_m8(a0 + o_art_tile, 7);
        super_stars();
        break;
    case 0x01E138: super_stars(); break;
    default: jump_routine(t); break;
    }
}
