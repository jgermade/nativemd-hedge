/*
 * pinballmode.c - Sonic 2's object 84: Casino Night's switch of the "must roll" pinball mode
 * (s2disasm Obj84; REV01, fixBugs = 0). A line, vertical or horizontal (subtype bit 2), of
 * $20-$100 pixels each way: a player who crosses it gets the mode one way and loses it the
 * other (swapped when flipped), and starts rolling when it is given. Never while a debug
 * placement is on; the vertical line leaves Tails alone while the CPU flies him in.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 2115C-21392).
 */
#include "objops.h"

#define Tails_CPU_routine           W(0xF708)
#define Obj84_Index                 0x021170u
#define word_211E8                  0x0211E8u
#define Obj03_MapUnc_1FFB8          0x01FFB8u
#define JmpTo12_Adjust2PArtPointer  0x0214BEu

enum { o_length = 0x32, o_side1 = 0x34, o_side2 = 0x35 };

/* loc_212C4: the player at a1 starts rolling (Tails too, following a spin dash: players.c) */
void abi_loc_212C4(void)
{
    uint32_t a1 = A[1];
    if (btst(m68k_rd8(a1 + o_status), 2)) return;
    bset_m8(a1 + o_status, 2);
    mv8(a1 + o_y_radius, 0x0E);
    mv8(a1 + o_x_radius, 7);
    mv8(a1 + o_anim, 2);
    add_m16(a1 + o_y_pos, 5);
    move_w(D(0), 0xBE);
    call_routine(S2_PlaySound);
}

/* The player at a1, its side of the line at (a2)+; across: the axis crossed, along: the other. */
static void check_player(uint32_t across, uint32_t along)
{
    uint32_t a0 = A[0], a1 = A[1];
    bool past = tst8(A[2]++) != 0;
    cmp_w(M68K.d[1], m68k_rd16(a1 + across));
    if (f_hi() != past) return;                     /* not crossed */
    mv8(A[2] - 1, past ? 0 : 1);
    move_w(D(2), m68k_rd16(a0 + along));
    move_w(D(3), M68K.d[2]);
    move_w(D(4), m68k_rd16(a0 + o_length));
    sub_w(D(2), M68K.d[4]);
    add_w(D(3), M68K.d[4]);
    move_w(D(4), m68k_rd16(a1 + along));
    cmp_w(M68K.d[4], M68K.d[2]);
    if (f_cs()) return;
    cmp_w(M68K.d[4], M68K.d[3]);
    if (!f_cs()) return;
    if (btst(m68k_rd8(a0 + o_render_flags), 0) == past) {
        mv8(a1 + o_pinball_mode, 1);
        abi_loc_212C4();
    } else {
        mv8(a1 + o_pinball_mode, 0);
    }
}

static void main_x(void)
{
    if (tst16(Debug_placement_mode) != 0) return;
    move_w(D(1), m68k_rd16(A[0] + o_x_pos));
    A[2] = A[0] + o_side1;
    A[1] = MainCharacter;
    check_player(o_x_pos, o_y_pos);
    A[1] = Sidekick;
    cmp_m16(Tails_CPU_routine, 4);
    if (f_eq()) return;
    check_player(o_x_pos, o_y_pos);
}

static void main_y(void)
{
    if (tst16(Debug_placement_mode) != 0) return;
    move_w(D(1), m68k_rd16(A[0] + o_y_pos));
    A[2] = A[0] + o_side1;
    A[1] = MainCharacter;
    check_player(o_y_pos, o_x_pos);
    A[1] = Sidekick;
    check_player(o_y_pos, o_x_pos);
}

static void init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv32(a0 + o_mappings, Obj03_MapUnc_1FFB8);
    mv16(a0 + o_art_tile, 0x06BC);
    call_routine(JmpTo12_Adjust2PArtPointer);
    a0 = A[0];
    ori_m8(a0 + o_render_flags, 4);
    mv8(a0 + o_width_pixels, 0x10);
    mv8(a0 + o_priority, 5);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    bool y = btst(M68K.d[0], 2);
    if (y) {
        addi_m8(a0 + o_routine, 2);
        and_w(D(0), 7);
        mv8(a0 + o_mapping_frame, lo_b(M68K.d[0]));
        and_w(D(0), 3);
    } else {
        and_w(D(0), 3);
        mv8(a0 + o_mapping_frame, lo_b(M68K.d[0]));
    }
    add_w(D(0), M68K.d[0]);
    mv16(a0 + o_length, m68k_rd16(word_211E8 + idx(M68K.d[0])));
    uint32_t axis = y ? o_y_pos : o_x_pos;
    move_w(D(1), m68k_rd16(a0 + axis));
    A[1] = MainCharacter;
    cmp_w(M68K.d[1], m68k_rd16(A[1] + axis));
    if (f_cs()) mv8(a0 + o_side1, 1);
    A[1] = Sidekick;
    cmp_w(M68K.d[1], m68k_rd16(A[1] + axis));
    if (f_cs()) mv8(a0 + o_side2, 1);
    if (y) main_y(); else main_x();
}

void abi_Obj84(void)
{
    uint32_t t = indexed(Obj84_Index, A[0] + o_routine);
    switch (t) {
    case 0x021176: init(); break;
    case 0x021224: main_x(); break;
    case 0x0212F6: main_y(); break;
    default: call_routine(t); break;
    }
    jump_routine(S2_MarkObjGone3);
}
