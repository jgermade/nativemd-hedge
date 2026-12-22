/*
 * breakwall.c - Sonic 2's object 3C: the breakable wall (s2disasm Obj3C; REV01, fixBugs = 0),
 * and BreakObjectToPieces, which other objects share. Init (the frame from the subtype), the
 * solid wall broken by the leader pushing it while rolling at $480 or more (the speed kept,
 * moved back from the wall, the pieces' speeds by the side), the pieces falling until off
 * screen; the object's own MarkObjGone after each routine, like the original.
 *
 * BreakObjectToPieces: one object per piece of the current frame's mappings (the first piece
 * the object itself), each piece's speed from a4's table, the sound at the end or when no slot
 * is free.
 *
 * Every register and flag as the original leaves them; the tables are read from the ROM like
 * the original. Every address and immediate checked against the ROM's bytes
 * (nmd-disasm 15D44-15ECC).
 */
#include "sonic2.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A    M68K.a
#define W(a) (0xFFFF0000u | (a))

#define MainCharacter           W(0xB000)

#define Obj3C_Index             0x015D56u
#define Obj3C_MapUnc_15ECC      0x015ECCu
#define Speeds_LeftToRight      0x015E8Cu
#define Speeds_RightToLeft      0x015EACu
#define Adjust2PArtPointer      0x016D6Eu

enum { o_id = 0x00, o_render_flags = 0x01, o_art_tile = 0x02, o_mappings = 0x04,
       o_x_pos = 0x08, o_y_pos = 0x0C, o_x_vel = 0x10, o_y_vel = 0x12, o_inertia = 0x14,
       o_priority = 0x18, o_width_pixels = 0x19, o_mapping_frame = 0x1A, o_anim = 0x1C,
       o_status = 0x22, o_routine = 0x24, o_subtype = 0x28, o_speed = 0x30 };

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static void mv8(uint32_t a, uint8_t v)   { m68k_wr8(a, v);  ccr_logic(v, 8); }
static void mv16(uint32_t a, uint16_t v) { m68k_wr16(a, v); ccr_logic(v, 16); }
static void mv32(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }

void abi_BreakObjectToPieces(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_mapping_frame));
    add_w(D(0), M68K.d[0]);
    A[3] = m68k_rd32(a0 + o_mappings);
    A[3] += (uint32_t)(int16_t)m68k_rd16(A[3] + (uint32_t)(int16_t)lo_w(M68K.d[0]));
    move_w(D(1), m68k_rd16(A[3]));
    A[3] += 2;
    sub_w(D(1), 1);
    bset_m8(a0 + o_render_flags, 5);
    move_b(D(4), m68k_rd8(a0 + o_id));
    move_b(D(5), m68k_rd8(a0 + o_render_flags));
    A[1] = a0;
    for (;;) {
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
        A[4] += 2;
        mv16(a1 + o_y_vel, m68k_rd16(A[4]));
        A[4] += 2;
        uint16_t n = (uint16_t)(lo_w(M68K.d[1]) - 1);  /* dbra */
        M68K.d[1] = (M68K.d[1] & 0xFFFF0000u) | n;
        if (n == 0xFFFF) break;
        call_routine(S2_AllocateObjectAfterCurrent);
        if (!flag(M68K_SR_Z)) break;
        A[3] += 8;
    }
    move_w(D(0), 0xCB);
    jump_routine(S2_PlaySound);
}

/* Obj3C_Fragment: falls, gone off screen */
static void fragment(void)
{
    call_routine(S2_ObjectMove);
    uint32_t a0 = A[0];
    add_m16(a0 + o_y_vel, 0x70);
    uint8_t r = m68k_rd8(a0 + o_render_flags);
    ccr_logic(r, 8);
    jump_routine((r & 0x80) ? S2_DisplaySprite : S2_DeleteObject);
}

/* Obj3C_Main */
static void wall(void)
{
    uint32_t a0 = A[0];
    mv16(a0 + o_speed, m68k_rd16(MainCharacter + o_x_vel));
    move_w(D(1), 0x1B);
    move_w(D(2), 0x20);
    move_w(D(3), 0x20);
    move_w(D(4), m68k_rd16(a0 + o_x_pos));
    call_routine(S2_SolidObject);
    a0 = A[0];
    if (!btst(m68k_rd8(a0 + o_status), 5)) return;
    A[1] = MainCharacter;
    uint32_t a1 = A[1];
    ccr_cmp(m68k_rd8(a1 + o_anim), 2, 8);
    if (!flag(M68K_SR_Z)) return;
    move_w(D(0), m68k_rd16(a0 + o_speed));
    if (flag(M68K_SR_N)) neg_w(D(0));
    cmp_w(M68K.d[0], 0x480);
    if (flag(M68K_SR_C)) return;
    mv16(a1 + o_x_vel, m68k_rd16(a0 + o_speed));
    add_m16(a1 + o_x_pos, 4);
    A[4] = Speeds_LeftToRight;
    move_w(D(0), m68k_rd16(a0 + o_x_pos));
    cmp_w(M68K.d[0], m68k_rd16(a1 + o_x_pos));
    if (!flag(M68K_SR_C)) {
        sub_m16(a1 + o_x_pos, 8);
        A[4] = Speeds_RightToLeft;
    }
    mv16(a1 + o_inertia, m68k_rd16(a1 + o_x_vel));
    bclr_m8(a0 + o_status, 5);
    bclr_m8(a1 + o_status, 5);
    call_routine(S2_BreakObjectToPieces);
    fragment();
}

void abi_Obj3C(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_routine));
    move_w(D(1), m68k_rd16(Obj3C_Index + (uint32_t)(int16_t)lo_w(M68K.d[0])));
    uint32_t t = (Obj3C_Index + (uint32_t)(int16_t)lo_w(M68K.d[1])) & 0xFFFFFFu;
    switch (t) {
    case 0x015D5C:                                  /* Init, then the wall */
        addi_m8(a0 + o_routine, 2);
        mv32(a0 + o_mappings, Obj3C_MapUnc_15ECC);
        mv16(a0 + o_art_tile, 0x4590);
        call_routine(Adjust2PArtPointer);
        a0 = A[0];
        mv8(a0 + o_render_flags, 4);
        mv8(a0 + o_width_pixels, 0x10);
        mv8(a0 + o_priority, 4);
        mv8(a0 + o_mapping_frame, m68k_rd8(a0 + o_subtype));
        wall();
        break;
    case 0x015D8A: wall(); break;
    case 0x015E02: fragment(); break;
    default: call_routine(t); break;
    }
    jump_routine(S2_MarkObjGone);
}
