/*
 * planeswitch.c - Sonic 2's object 03: the layer (plane) switcher (s2disasm Obj03; REV01,
 * fixBugs = 0). Init (the size and frame by the subtype, horizontal or vertical, each
 * player's side), and the two checks: a player crossing the line within its size (and on
 * the ground when the subtype's bit 7 says so) gets the layer's collision bits and the
 * sprite priority of the side it crossed to, unless the object is flipped (priority only);
 * nothing in debug mode. The object's MarkObjGone3 after each routine, like the original.
 *
 * Every register and flag as the original leaves them; the size table is read from the ROM
 * like the original. Every address and immediate checked against the ROM's bytes
 * (nmd-disasm 1FCDC-1FFB8).
 */
#include "sonic2.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A    M68K.a
#define W(a) (0xFFFF0000u | (a))

#define Debug_placement_mode    W(0xFE08)
#define MainCharacter           W(0xB000)
#define Sidekick                W(0xB040)

#define Obj03_Index             0x01FCF0u
#define Obj03_MapUnc_1FFB8      0x01FFB8u
#define word_1FD68              0x01FD68u
#define JmpTo_Adjust2PArtPointer 0x020094u
#define MarkObjGone3            0x01643Eu

enum { o_render_flags = 0x01, o_art_tile = 0x02, o_mappings = 0x04, o_x_pos = 0x08,
       o_y_pos = 0x0C, o_priority = 0x18, o_width_pixels = 0x19, o_mapping_frame = 0x1A,
       o_status = 0x22, o_routine = 0x24, o_subtype = 0x28, o_size = 0x32, o_side = 0x34,
       o_top_solid_bit = 0x3E, o_lrb_solid_bit = 0x3F };

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static void mv8(uint32_t a, uint8_t v)   { m68k_wr8(a, v);  ccr_logic(v, 8); }
static void mv16(uint32_t a, uint16_t v) { m68k_wr16(a, v); ccr_logic(v, 16); }
static uint8_t tst8(uint32_t a)  { uint8_t v = m68k_rd8(a);   ccr_logic(v, 8);  return v; }
static uint16_t tst16(uint32_t a) { uint16_t v = m68k_rd16(a); ccr_logic(v, 16); return v; }

/* one player (a1) against the line; pos = the axis crossed, other = the one sized; alt: the
   player was past the line (the subtype's bits 4 and 6 instead of 3 and 5) */
static void check(uint32_t pos, uint32_t other)
{
    uint32_t a0 = A[0], a1 = A[1];
    bool alt = tst8(A[2]) != 0;
    A[2]++;
    cmp_w(M68K.d[1], m68k_rd16(a1 + pos));
    if (!alt) {
        if (!flag(M68K_SR_C) && !flag(M68K_SR_Z)) return;   /* bhi */
        mv8(A[2] - 1, 1);
    } else {
        if (flag(M68K_SR_C) || flag(M68K_SR_Z)) return;     /* bls */
        mv8(A[2] - 1, 0);
    }
    move_w(D(2), m68k_rd16(a0 + other));
    move_w(D(3), M68K.d[2]);
    move_w(D(4), m68k_rd16(a0 + o_size));
    sub_w(D(2), M68K.d[4]);
    add_w(D(3), M68K.d[4]);
    move_w(D(4), m68k_rd16(a1 + other));
    cmp_w(M68K.d[4], M68K.d[2]);
    if (flag(M68K_SR_N) != flag(M68K_SR_V)) return;          /* blt */
    cmp_w(M68K.d[4], M68K.d[3]);
    if (flag(M68K_SR_N) == flag(M68K_SR_V)) return;          /* bge */
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    if (flag(M68K_SR_N) && btst(m68k_rd8(a1 + o_status), 1)) return;
    if (!btst(m68k_rd8(a0 + o_render_flags), 0)) {
        mv8(a1 + o_top_solid_bit, 0x0C);
        mv8(a1 + o_lrb_solid_bit, 0x0D);
        if (btst(M68K.d[0], alt ? 4 : 3)) {
            mv8(a1 + o_top_solid_bit, 0x0E);
            mv8(a1 + o_lrb_solid_bit, 0x0F);
        }
    }
    uint16_t v = (uint16_t)(m68k_rd16(a1 + o_art_tile) & 0x7FFF);
    ccr_logic(v, 16);
    m68k_wr16(a1 + o_art_tile, v);
    if (!btst(M68K.d[0], alt ? 6 : 5)) return;
    v = (uint16_t)(m68k_rd16(a1 + o_art_tile) | 0x8000);
    ccr_logic(v, 16);
    m68k_wr16(a1 + o_art_tile, v);
}

/* Obj03_MainX / Obj03_MainY */
static void main_check(uint32_t pos, uint32_t other)
{
    if (tst16(Debug_placement_mode) != 0) return;
    move_w(D(1), m68k_rd16(A[0] + pos));
    A[2] = A[0] + o_side;
    A[1] = MainCharacter;
    check(pos, other);
    A[1] = Sidekick;
    check(pos, other);
}

/* each player's side of the line at Init: $34 / $35 set when the player is before it */
static void init_sides(uint32_t pos)
{
    uint32_t a0 = A[0];
    move_w(D(1), m68k_rd16(a0 + pos));
    A[1] = MainCharacter;
    cmp_w(M68K.d[1], m68k_rd16(A[1] + pos));
    if (flag(M68K_SR_C)) mv8(a0 + o_side, 1);
    A[1] = Sidekick;
    cmp_w(M68K.d[1], m68k_rd16(A[1] + pos));
    if (flag(M68K_SR_C)) mv8(a0 + o_side + 1, 1);
}

static void init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    m68k_wr32(a0 + o_mappings, Obj03_MapUnc_1FFB8);
    ccr_logic(Obj03_MapUnc_1FFB8, 32);
    mv16(a0 + o_art_tile, 0x26BC);
    call_routine(JmpTo_Adjust2PArtPointer);
    a0 = A[0];
    ori_m8(a0 + o_render_flags, 4);
    mv8(a0 + o_width_pixels, 0x10);
    mv8(a0 + o_priority, 5);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    if (btst(M68K.d[0], 2)) {                       /* vertical line: crossed in y */
        addi_m8(a0 + o_routine, 2);
        and_w(D(0), 7);
        mv8(a0 + o_mapping_frame, lo_b(M68K.d[0]));
        and_w(D(0), 3);
        add_w(D(0), M68K.d[0]);
        mv16(a0 + o_size, m68k_rd16(word_1FD68 + (uint32_t)(int16_t)lo_w(M68K.d[0])));
        init_sides(o_y_pos);
        main_check(o_y_pos, o_x_pos);
        return;
    }
    and_w(D(0), 3);
    mv8(a0 + o_mapping_frame, lo_b(M68K.d[0]));
    add_w(D(0), M68K.d[0]);
    mv16(a0 + o_size, m68k_rd16(word_1FD68 + (uint32_t)(int16_t)lo_w(M68K.d[0])));
    init_sides(o_x_pos);
    main_check(o_x_pos, o_y_pos);
}

void abi_Obj03(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_routine));
    move_w(D(1), m68k_rd16(Obj03_Index + (uint32_t)(int16_t)lo_w(M68K.d[0])));
    uint32_t t = (Obj03_Index + (uint32_t)(int16_t)lo_w(M68K.d[1])) & 0xFFFFFFu;
    switch (t) {
    case 0x01FCF6: init(); break;
    case 0x01FDA4: main_check(o_x_pos, o_y_pos); break;
    case 0x01FEAE: main_check(o_y_pos, o_x_pos); break;
    default: call_routine(t); break;
    }
    jump_routine(MarkObjGone3);
}
