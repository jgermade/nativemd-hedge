/*
 * collapse.c - Sonic 2's collapsing platforms: object 1A (s2disasm Obj1A: HPZ, OOZ and the
 * sloped default) and object 1F (Obj1F: ARZ, MCZ, OOZ and the default), REV01, fixBugs = 0.
 * Init (mappings, art, width, slope data and the fragments' delays by zone; Obj1F's delays
 * by the subtype's low bit), the platform (stood on: the collapse starts, a countdown, then
 * the fragments), the fragments (waiting with their delay, the players dropped when the last
 * one under them goes, then falling until off screen), and the fragments' creation (one
 * object per piece of the next frame, the delays from the table; the pieces before the
 * platform's slot displayed at once; the sound).
 *
 * Every register and flag as the original leaves them; the tables are read from the ROM like
 * the original. Every address and immediate checked against the ROM's bytes
 * (nmd-disasm 108BC-10C3C).
 */
#include "sonic2.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A    M68K.a
#define W(a) (0xFFFF0000u | (a))

#define Current_Zone            W(0xFE10)
#define MainCharacter           W(0xB000)
#define Sidekick                W(0xB040)

#define Obj1A_Index             0x0108CAu
#define Obj1F_Index             0x010A16u
#define JmpTo_SlopedPlatform    0x0111C8u
#define JmpTo2_PlatformObject   0x0111CEu
#define Adjust2PArtPointer      0x016D6Eu

enum { o_id = 0x00, o_render_flags = 0x01, o_art_tile = 0x02, o_mappings = 0x04,
       o_x_pos = 0x08, o_y_pos = 0x0C, o_y_radius = 0x16, o_priority = 0x18,
       o_width_pixels = 0x19, o_mapping_frame = 0x1A, o_prev_anim = 0x1D, o_status = 0x22,
       o_routine = 0x24, o_subtype = 0x28, o_delays = 0x34, o_timer = 0x38,
       o_collapsing = 0x3A, o_slope = 0x3C };

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static void mv8(uint32_t a, uint8_t v)   { m68k_wr8(a, v);  ccr_logic(v, 8); }
static void mv16(uint32_t a, uint16_t v) { m68k_wr16(a, v); ccr_logic(v, 16); }
static void mv32(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static uint8_t tst8(uint32_t a)  { uint8_t v = m68k_rd8(a);   ccr_logic(v, 8);  return v; }
static bool zone_is(uint8_t z) { ccr_cmp(m68k_rd8(Current_Zone), z, 8); return flag(M68K_SR_Z); }

/* Obj1F_CreateFragments / Obj1A_CreateFragments: the frame advanced by step first */
static void create_fragments(uint8_t step)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_mapping_frame, step);
    A[4] = m68k_rd32(a0 + o_delays);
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
        mv8(a1 + o_y_radius, m68k_rd8(a0 + o_y_radius));
        mv8(a1 + o_timer, m68k_rd8(A[4]));
        A[4]++;
        ccr_cmp(a1, a0, 32);                        /* cmpa.l a0,a1 */
        if (flag(M68K_SR_C)) call_routine(S2_DisplaySprite2);
        uint16_t n = (uint16_t)(lo_w(M68K.d[1]) - 1);  /* dbra */
        M68K.d[1] = (M68K.d[1] & 0xFFFF0000u) | n;
        if (n == 0xFFFF) break;
        call_routine(S2_AllocateObject);
        if (!flag(M68K_SR_Z)) break;
        A[3] += 8;
    }
    call_routine(S2_DisplaySprite);
    move_w(D(0), 0xB9);
    jump_routine(S2_PlaySound);
}

/* sub_1099E / sub_10AF8: the platform's body, then MarkObjGone */
static void body(bool sloped)
{
    uint32_t a0 = A[0];
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a0 + o_width_pixels));
    if (sloped) {
        A[2] = m68k_rd32(a0 + o_slope);
    } else {
        move_w(D(3), 0x10);
    }
    move_w(D(4), m68k_rd16(a0 + o_x_pos));
    call_routine(sloped ? JmpTo_SlopedPlatform : JmpTo2_PlatformObject);
    jump_routine(S2_MarkObjGone);
}

/* Obj1A_Main / Obj1F_Main */
static void platform(bool sloped)
{
    uint32_t a0 = A[0];
    if (tst8(a0 + o_collapsing) != 0) {
        if (tst8(a0 + o_timer) == 0) { create_fragments(sloped ? 2 : 1); return; }
        subi_m8(a0 + o_timer, 1);
    }
    move_b(D(0), m68k_rd8(a0 + o_status));
    and_b(D(0), 0x18);
    if (!flag(M68K_SR_Z)) mv8(a0 + o_collapsing, 1);
    body(sloped);
}

/* sub_109DC / sub_10B36: a player standing on the platform is dropped */
static void drop(void)
{
    uint32_t a1 = A[1];
    if (!btst(m68k_rd8(a1 + o_status), 3)) return;
    bclr_m8(a1 + o_status, 3);
    bclr_m8(a1 + o_status, 5);
    mv8(a1 + o_prev_anim, 1);
}

/* Obj1A_Fragment / Obj1F_Fragment, and the fall */
static void fragment(bool sloped)
{
    uint32_t a0 = A[0];
    if (tst8(a0 + o_timer) == 0) {
        call_routine(S2_ObjectMoveAndFall);
        uint8_t r = m68k_rd8(A[0] + o_render_flags);
        ccr_logic(r, 8);
        jump_routine((r & 0x80) ? S2_DisplaySprite : S2_DeleteObject);
        return;
    }
    if (tst8(a0 + o_collapsing) == 0) {
        subi_m8(a0 + o_timer, 1);
        jump_routine(S2_DisplaySprite);
        return;
    }
    body(sloped);
    subi_m8(A[0] + o_timer, 1);
    if (!flag(M68K_SR_Z)) return;
    A[1] = MainCharacter;
    drop();
    A[1] = Sidekick;
    drop();
}

/* Obj1A_Init */
static void init_1a(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv32(a0 + o_mappings, 0x010C6C);
    mv16(a0 + o_art_tile, 0x4000);
    call_routine(Adjust2PArtPointer);
    a0 = A[0];
    ori_m8(a0 + o_render_flags, 4);
    mv8(a0 + o_priority, 4);
    mv8(a0 + o_timer, 7);
    mv8(a0 + o_mapping_frame, m68k_rd8(a0 + o_subtype));
    mv32(a0 + o_delays, 0x010BF2);
    if (zone_is(8)) {                               /* HPZ */
        mv32(a0 + o_mappings, 0x01101C);
        mv16(a0 + o_art_tile, 0x434A);
        call_routine(Adjust2PArtPointer);
        a0 = A[0];
        mv8(a0 + o_width_pixels, 0x30);
        mv32(a0 + o_slope, 0x010FEC);
        mv32(a0 + o_delays, 0x010C0B);
    } else if (zone_is(0x0A)) {                     /* OOZ */
        mv32(a0 + o_mappings, 0x0110C6);
        mv16(a0 + o_art_tile, 0x639D);
        call_routine(Adjust2PArtPointer);
        a0 = A[0];
        mv8(a0 + o_width_pixels, 0x40);
        mv32(a0 + o_slope, 0x010FDC);
    } else {
        mv32(a0 + o_slope, 0x010C3C);
        mv8(a0 + o_width_pixels, 0x34);
        mv8(a0 + o_y_radius, 0x38);
        bset_m8(a0 + o_render_flags, 4);
    }
    platform(true);
}

/* Obj1F_Init */
static void init_1f(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv32(a0 + o_mappings, 0x010F0C);
    mv16(a0 + o_art_tile, 0x42B8);
    ori_m8(a0 + o_render_flags, 4);
    mv8(a0 + o_priority, 4);
    mv8(a0 + o_timer, 7);
    mv8(a0 + o_width_pixels, 0x44);
    A[4] = 0x010C17;
    if (btst(m68k_rd8(a0 + o_subtype), 0)) A[4] = 0x010C1F;
    mv32(a0 + o_delays, A[4]);
    if (zone_is(0x0A)) {                            /* OOZ */
        mv32(a0 + o_mappings, 0x0110C6);
        mv16(a0 + o_art_tile, 0x639D);
        call_routine(Adjust2PArtPointer);
        a0 = A[0];
        mv8(a0 + o_width_pixels, 0x40);
        mv32(a0 + o_delays, 0x010C27);
    }
    if (zone_is(0x0B)) {                            /* MCZ */
        mv32(a0 + o_mappings, 0x011106);
        mv16(a0 + o_art_tile, 0x63F4);
        call_routine(Adjust2PArtPointer);
        a0 = A[0];
        mv8(a0 + o_width_pixels, 0x20);
        mv32(a0 + o_delays, 0x010C2E);
    }
    if (zone_is(0x0F)) {                            /* ARZ */
        mv32(a0 + o_mappings, 0x01115E);
        mv16(a0 + o_art_tile, 0x4000);
        call_routine(Adjust2PArtPointer);
        a0 = A[0];
        mv8(a0 + o_width_pixels, 0x20);
        mv32(a0 + o_delays, 0x010C34);
    }
    platform(false);
}

static uint32_t dispatch(uint32_t table)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[0] + o_routine));
    move_w(D(1), m68k_rd16(table + (uint32_t)(int16_t)lo_w(M68K.d[0])));
    return (table + (uint32_t)(int16_t)lo_w(M68K.d[1])) & 0xFFFFFFu;
}

void abi_Obj1A(void)
{
    uint32_t t = dispatch(Obj1A_Index);
    switch (t) {
    case 0x0108D0: init_1a(); break;
    case 0x01097C: platform(true); break;
    case 0x0109B4: fragment(true); break;
    default: jump_routine(t); break;
    }
}

void abi_Obj1F(void)
{
    uint32_t t = dispatch(Obj1F_Index);
    switch (t) {
    case 0x010A1C: init_1f(); break;
    case 0x010AD6: platform(false); break;
    case 0x010B0E: fragment(false); break;
    default: jump_routine(t); break;
    }
}
