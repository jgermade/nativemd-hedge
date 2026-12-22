/*
 * gate.c - Sonic 2's object 2D: the one-way barrier (s2disasm Obj2D; REV01, fixBugs = 0).
 * Init (art and width by zone, the frame by the subtype, the trigger area: $200 pixels
 * before the gate to $18 after, mirrored when flipped), and the gate: it rises (8 pixels a
 * frame, up to $40) while a player not under object control is in the area, falls back
 * otherwise; solid.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 1169A-1188C).
 */
#include "sonic2.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A    M68K.a
#define W(a) (0xFFFF0000u | (a))

#define Current_Zone            W(0xFE10)
#define MainCharacter           W(0xB000)
#define Sidekick                W(0xB040)

#define Obj2D_Index             0x0116A8u
#define Obj2D_MapUnc_11822      0x011822u
#define JmpTo2_SolidObject      0x011884u
#define Adjust2PArtPointer      0x016D6Eu

enum { o_render_flags = 0x01, o_art_tile = 0x02, o_mappings = 0x04, o_x_pos = 0x08,
       o_y_pos = 0x0C, o_priority = 0x18, o_width_pixels = 0x19, o_mapping_frame = 0x1A,
       o_status = 0x22, o_routine = 0x24, o_open = 0x25, o_subtype = 0x28,
       o_obj_control = 0x2A, o_rise = 0x30, o_y_home = 0x32, o_left = 0x38, o_right = 0x3A };

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static void mv8(uint32_t a, uint8_t v)   { m68k_wr8(a, v);  ccr_logic(v, 8); }
static void mv16(uint32_t a, uint16_t v) { m68k_wr16(a, v); ccr_logic(v, 16); }
static uint8_t tst8(uint32_t a)  { uint8_t v = m68k_rd8(a);   ccr_logic(v, 8);  return v; }
static uint16_t tst16(uint32_t a) { uint16_t v = m68k_rd16(a); ccr_logic(v, 16); return v; }
static bool zone_is(uint8_t z) { ccr_cmp(m68k_rd8(Current_Zone), z, 8); return flag(M68K_SR_Z); }

/* Obj2D_CheckCharacter: the player at a1 in d2-d3 x d4-d5 opens the gate */
static void check_character(void)
{
    uint32_t a1 = A[1];
    move_w(D(0), m68k_rd16(a1 + o_x_pos));
    cmp_w(M68K.d[0], M68K.d[2]);
    if (flag(M68K_SR_N) != flag(M68K_SR_V)) return;
    cmp_w(M68K.d[0], M68K.d[3]);
    if (!flag(M68K_SR_C)) return;
    move_w(D(0), m68k_rd16(a1 + o_y_pos));
    cmp_w(M68K.d[0], M68K.d[4]);
    if (flag(M68K_SR_C)) return;
    cmp_w(M68K.d[0], M68K.d[5]);
    if (!flag(M68K_SR_C)) return;
    if (tst8(a1 + o_obj_control) & 0x80) return;
    mv8(A[0] + o_open, 2);
}

/* Obj2D_Main */
static void gate(void)
{
    uint32_t a0 = A[0];
    if (!btst(m68k_rd8(a0 + o_status), 0)) {
        move_w(D(2), m68k_rd16(a0 + o_left));
        move_w(D(3), m68k_rd16(a0 + o_x_pos));
        if (tst8(a0 + o_open) != 0) move_w(D(3), m68k_rd16(a0 + o_right));
    } else {
        move_w(D(2), m68k_rd16(a0 + o_x_pos));
        move_w(D(3), m68k_rd16(a0 + o_right));
        if (tst8(a0 + o_open) != 0) move_w(D(2), m68k_rd16(a0 + o_left));
    }
    move_w(D(4), m68k_rd16(a0 + o_y_home));
    move_w(D(5), M68K.d[4]);
    sub_w(D(4), 0x20);
    add_w(D(5), 0x20);
    mv8(a0 + o_open, 0);
    A[1] = MainCharacter;
    check_character();
    A[1] = Sidekick;
    check_character();
    bool move = true;
    if (tst8(a0 + o_open) != 0) {
        ccr_cmp(m68k_rd16(a0 + o_rise), 0x40, 16);
        if (flag(M68K_SR_Z)) move = false;
        else add_m16(a0 + o_rise, 8);
    } else if (tst16(a0 + o_rise) == 0) {
        move = false;
    } else {
        sub_m16(a0 + o_rise, 8);
    }
    if (move) {
        move_w(D(0), m68k_rd16(a0 + o_y_home));
        sub_w(D(0), m68k_rd16(a0 + o_rise));
        mv16(a0 + o_y_pos, lo_w(M68K.d[0]));
    }
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a0 + o_width_pixels));
    add_w(D(1), 0x0B);
    move_w(D(2), 0x20);
    move_w(D(3), M68K.d[2]);
    add_w(D(3), 1);
    move_w(D(4), m68k_rd16(a0 + o_x_pos));
    call_routine(JmpTo2_SolidObject);
    jump_routine(S2_MarkObjGone);
}

static void init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    m68k_wr32(a0 + o_mappings, Obj2D_MapUnc_11822);
    ccr_logic(Obj2D_MapUnc_11822, 32);
    mv16(a0 + o_art_tile, 0x2426);
    mv8(a0 + o_width_pixels, 8);
    if (zone_is(4) || zone_is(5)) {
        mv16(a0 + o_art_tile, 0x6000);
        mv8(a0 + o_width_pixels, 0x0C);
    }
    if (zone_is(0x0D)) { mv16(a0 + o_art_tile, 0x2394); mv8(a0 + o_width_pixels, 8); }
    if (zone_is(0x0E)) { mv16(a0 + o_art_tile, 0x2328); mv8(a0 + o_width_pixels, 8); }
    if (zone_is(0x0F)) { mv16(a0 + o_art_tile, 0x23F8); mv8(a0 + o_width_pixels, 8); }
    call_routine(Adjust2PArtPointer);
    a0 = A[0];
    ori_m8(a0 + o_render_flags, 4);
    mv8(a0 + o_priority, 4);
    mv16(a0 + o_y_home, m68k_rd16(a0 + o_y_pos));
    mv8(a0 + o_mapping_frame, m68k_rd8(a0 + o_subtype));
    move_w(D(2), m68k_rd16(a0 + o_x_pos));
    move_w(D(3), M68K.d[2]);
    sub_w(D(2), 0x200);
    add_w(D(3), 0x18);
    if (btst(m68k_rd8(a0 + o_status), 0)) {
        sub_w(D(2), 0xFE18);
        add_w(D(3), 0x1E8);
    }
    mv16(a0 + o_left, lo_w(M68K.d[2]));
    mv16(a0 + o_right, lo_w(M68K.d[3]));
    gate();
}

void abi_Obj2D(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_routine));
    move_w(D(1), m68k_rd16(Obj2D_Index + (uint32_t)(int16_t)lo_w(M68K.d[0])));
    uint32_t t = (Obj2D_Index + (uint32_t)(int16_t)lo_w(M68K.d[1])) & 0xFFFFFFu;
    switch (t) {
    case 0x0116AC: init(); break;
    case 0x01175E: gate(); break;
    default: jump_routine(t); break;
    }
}
