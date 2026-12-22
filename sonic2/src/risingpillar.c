/*
 * risingpillar.c - Sonic 2's object 2B: Aquatic Ruin's rising pillar (s2disasm Obj2B; REV01).
 * Init, the pillar (solid; once a player comes within $40 pixels it grows 4 pixels every 4
 * frames up to its sixth frame) and, stood on, broken: the players thrown off rolling, its
 * pieces flying, each after its own delay.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 25A5A-25C6E). The original keeps the pillar's x on the
 * stack; a C local here.
 */
#include "objops.h"

#define Obj2B_Index                 0x025A68u
#define Obj2B_Modes                 0x025B36u
#define Obj2B_Delays                0x025BB0u
#define Obj2B_Speeds                0x025BBEu
#define Obj2B_MapUnc_25C6E          0x025C6Eu
#define JmpTo17_DisplaySprite       0x0260D8u
#define JmpTo32_DeleteObject        0x0260DEu
#define JmpTo13_MarkObjGone         0x0260E4u
#define JmpTo9_AllocateObjectAfterCurrent 0x0260EAu
#define JmpTo27_Adjust2PArtPointer  0x0260F0u
#define JmpTo5_SolidObject          0x0260F6u
#define JmpTo12_ObjectMove          0x0260FCu

enum { o_timer = 0x34, o_delay = 0x3F };

/* loc_25B4C: grows if the player at a1 is near */
static void near(void)
{
    move_w(D(0), m68k_rd16(A[0] + o_x_pos));
    sub_w(D(0), m68k_rd16(A[1] + o_x_pos));
    if (f_cs()) neg_w(D(0));
    cmp_w(M68K.d[0], 0x40);
    if (f_cs()) mv8(A[0] + o_routine_secondary, 2);
}

static void mode(uint32_t t)
{
    uint32_t a0 = A[0];
    switch (t) {
    case 0x025B3C:
        if (tst16(Debug_placement_mode) != 0) break;
        A[1] = MainCharacter;
        near();
        A[1] = Sidekick;
        near();
        break;
    case 0x025B66:
        sub_m16(a0 + o_timer, 1);
        if (!f_cs()) break;
        mv16(a0 + o_timer, 3);
        sub_m16(a0 + o_y_pos, 4);
        addi_m8(a0 + o_y_radius, 4);
        addi_m8(a0 + o_mapping_frame, 1);
        cmp_m8(a0 + o_mapping_frame, 6);
        if (f_eq()) mv8(a0 + o_routine_secondary, 4);
        break;
    case 0x025B64: break;
    default: call_routine(t); break;
    }
}

/* loc_25BF6: the frame's pieces, this object the first; delays a2, speeds a4 */
static void break_up(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_mapping_frame));
    add_w(D(0), M68K.d[0]);
    A[3] = m68k_rd32(a0 + o_mappings);
    A[3] += sext_w(m68k_rd16(A[3] + idx(M68K.d[0])));
    move_w(D(1), m68k_rd16(A[3]));
    A[3] += 2;
    sub_w(D(1), 1);
    bset_m8(a0 + o_render_flags, 5);
    move_b(D(4), m68k_rd8(a0 + o_id));
    move_b(D(5), m68k_rd8(a0 + o_render_flags));
    A[1] = a0;
    for (;;) {
        a0 = A[0];
        uint32_t a1 = A[1];
        mv8(a1 + o_routine, 4);
        mv8(a1 + o_id, lo_b(M68K.d[4]));
        mv32(a1 + o_mappings, A[3]);
        mv8(a1 + o_render_flags, lo_b(M68K.d[5]));
        mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
        mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
        mv16(a1 + o_art_tile, m68k_rd16(a0 + o_art_tile));
        mv8(a1 + o_priority, m68k_rd8(a0 + o_priority));
        mv8(a1 + o_width_pixels, m68k_rd8(a0 + o_width_pixels));
        mv16(a1 + o_x_vel, m68k_rd16(A[4]));
        mv16(a1 + o_y_vel, m68k_rd16(A[4] + 2));
        A[4] += 4;
        mv8(a1 + o_delay, m68k_rd8(A[2]));
        A[2]++;
        M68K.d[1] = set_w(M68K.d[1], M68K.d[1] - 1);
        if (lo_w(M68K.d[1]) == 0xFFFF) break;
        call_routine(JmpTo9_AllocateObjectAfterCurrent);
        if (!f_eq()) break;
        A[3] += 8;
    }
    move_w(D(0), 0xCB);
    call_routine(S2_PlaySound);
}

/* loc_25AF6: the player at a1 off it, if its standing bit d6 is set */
static void throw_off(void)
{
    uint32_t a1 = A[1];
    if (!bclr_m8(A[0] + o_status, M68K.d[6] & 7)) return;
    bset_m8(a1 + o_status, 2);
    mv8(a1 + o_y_radius, 0x0E);
    mv8(a1 + o_x_radius, 7);
    mv8(a1 + o_anim, 2);
    bset_m8(a1 + o_status, 1);
    bclr_m8(a1 + o_status, 3);
    mv8(a1 + o_routine, 2);
}

static void piece(void)
{
    uint32_t a0 = A[0];
    if (tst8(a0 + o_delay) != 0) {
        subi_m8(a0 + o_delay, 1);
    } else {
        call_routine(JmpTo12_ObjectMove);
        add_m16(A[0] + o_y_vel, 0x18);
    }
    tst8(A[0] + o_render_flags);
    jump_routine(f_mi() ? JmpTo17_DisplaySprite : JmpTo32_DeleteObject);
}

static void pillar(void)
{
    uint16_t x = m68k_rd16(A[0] + o_x_pos);
    mode(indexed(Obj2B_Modes, A[0] + o_routine_secondary));
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(A[0] + o_width_pixels));
    add_w(D(1), 0x0B);
    moveq(D(2), 0);
    move_b(D(2), m68k_rd8(A[0] + o_y_radius));
    move_w(D(3), M68K.d[2]);
    add_w(D(3), 1);
    move_w(D(4), x);
    call_routine(JmpTo5_SolidObject);
    move_b(D(0), m68k_rd8(A[0] + o_status));
    and_b(D(0), 0x18);
    if (f_eq()) {
        jump_routine(JmpTo13_MarkObjGone);
        return;
    }
    A[4] = Obj2B_Speeds;                            /* loc_25ACE */
    A[2] = Obj2B_Delays;
    addi_m8(A[0] + o_mapping_frame, 7);
    break_up();
    A[1] = MainCharacter;
    moveq(D(6), 3);
    throw_off();
    A[1] = Sidekick;
    addi_b(D(6), 1);
    throw_off();
    piece();
}

static void init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv32(a0 + o_mappings, Obj2B_MapUnc_25C6E);
    mv16(a0 + o_art_tile, 0x2000);
    call_routine(JmpTo27_Adjust2PArtPointer);
    a0 = A[0];
    ori_m8(a0 + o_render_flags, 4);
    mv8(a0 + o_width_pixels, 0x10);
    mv8(a0 + o_y_radius, 0x18);
    mv8(a0 + o_priority, 4);
    pillar();
}

void abi_Obj2B(void)
{
    uint32_t t = indexed(Obj2B_Index, A[0] + o_routine);
    switch (t) {
    case 0x025A6E: init(); break;
    case 0x025A9C: pillar(); break;
    case 0x025B8E: piece(); break;
    default: jump_routine(t); break;
    }
}
