/*
 * lostrings.c - Sonic 2's object 37: the rings a player scatters when hurt (s2disasm Obj37;
 * REV01, fixBugs = 0). Init (up to $20 rings from the player's count, the object itself the
 * first; each ring's speed from the angle table walk: CalcSine shifted by the high byte of d4,
 * the left / right pairs; the sound; the count cleared, the HUD updated: the first player's
 * or the second's by $3F), the bounce (the frame shared through the ring spin, the floor
 * checked every eighth frame by the frame counter plus the object loop's d7, only on screen,
 * or the ring gone in two-player mode off screen), the lifetime, the collection (CollectRing,
 * the sparkle) and the deletion.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 12078-12200).
 */
#include "sonic2.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A    M68K.a
#define W(a) (0xFFFF0000u | (a))

#define Ring_count              W(0xFE20)
#define Ring_count_2P           W(0xFED0)
#define Update_HUD_rings        W(0xFE1D)
#define Extra_life_flags        W(0xFE1B)
#define Update_HUD_rings_2P     W(0xFEC9)
#define Extra_life_flags_2P     W(0xFEC7)
#define Ring_spill_anim_counter W(0xFEA6)
#define Ring_spill_anim_frame   W(0xFEA7)
#define Vint_runcount_3         W(0xFE0F)
#define Camera_Max_Y_pos_now    W(0xEECE)
#define Two_player_mode         W(0xFFD8)

#define Obj37_Index             0x012086u
#define Obj37_MapUnc_12382      0x012382u
#define Ani_obj25               0x01237Au
#define JmpTo4_CalcSine         0x012668u
#define CollectRing             0x011FC2u
#define Adjust2PArtPointer2     0x016D8Au

enum { o_id = 0x00, o_render_flags = 0x01, o_art_tile = 0x02, o_mappings = 0x04,
       o_x_pos = 0x08, o_y_pos = 0x0C, o_x_vel = 0x10, o_y_vel = 0x12, o_y_radius = 0x16,
       o_x_radius = 0x17, o_priority = 0x18, o_width_pixels = 0x19, o_mapping_frame = 0x1A,
       o_collision_flags = 0x20, o_routine = 0x24, o_parent = 0x3F };

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static void mv8(uint32_t a, uint8_t v)   { m68k_wr8(a, v);  ccr_logic(v, 8); }
static void mv16(uint32_t a, uint16_t v) { m68k_wr16(a, v); ccr_logic(v, 16); }
static void mv32(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static uint8_t tst8(uint32_t a)  { uint8_t v = m68k_rd8(a);   ccr_logic(v, 8);  return v; }
static uint16_t tst16(uint32_t a) { uint16_t v = m68k_rd16(a); ccr_logic(v, 16); return v; }

/* Obj37_CheckBoundary, then DisplaySprite or DeleteObject */
static void check_boundary(void)
{
    if (tst8(Ring_spill_anim_counter) == 0) { jump_routine(S2_DeleteObject); return; }
    move_w(D(0), m68k_rd16(Camera_Max_Y_pos_now));
    add_w(D(0), 0xE0);
    cmp_w(M68K.d[0], m68k_rd16(A[0] + o_y_pos));
    jump_routine(flag(M68K_SR_C) ? S2_DeleteObject : S2_DisplaySprite);
}

/* Obj37_Main */
static void bounce(void)
{
    uint32_t a0 = A[0];
    mv8(a0 + o_mapping_frame, m68k_rd8(Ring_spill_anim_frame));
    call_routine(S2_ObjectMove);
    a0 = A[0];
    add_m16(a0 + o_y_vel, 0x18);
    if (!flag(M68K_SR_N)) {
        move_b(D(0), m68k_rd8(Vint_runcount_3));
        add_b(D(0), M68K.d[7]);
        and_b(D(0), 7);
        if (flag(M68K_SR_Z)) {
            if (!(tst8(a0 + o_render_flags) & 0x80)) {      /* loc_121D0 */
                if (tst16(Two_player_mode) != 0) { jump_routine(S2_DeleteObject); return; }
            } else {
                call_routine(S2_RingCheckFloorDist);
                tst_w(M68K.d[1]);
                if (flag(M68K_SR_N)) {
                    a0 = A[0];
                    add_m16(a0 + o_y_pos, lo_w(M68K.d[1]));
                    move_w(D(0), m68k_rd16(a0 + o_y_vel));
                    asr_w(D(0), 2);
                    sub_m16(a0 + o_y_vel, lo_w(M68K.d[0]));
                    neg_m16(a0 + o_y_vel);
                }
            }
        }
    }
    check_boundary();
}

/* Obj37_Init */
static void init(void)
{
    uint32_t a0 = A[0];
    A[1] = a0;
    moveq(D(5), 0);
    move_w(D(5), m68k_rd16(Ring_count));
    if (tst8(a0 + o_parent) != 0) move_w(D(5), m68k_rd16(Ring_count_2P));
    moveq(D(0), 0x20);
    cmp_w(M68K.d[5], M68K.d[0]);
    if (!flag(M68K_SR_C)) move_w(D(5), M68K.d[0]);
    sub_w(D(5), 1);
    move_w(D(4), 0x288);
    for (;;) {
        uint32_t a1 = A[1];
        mv8(a1 + o_id, 0x37);
        addi_m8(a1 + o_routine, 2);
        mv8(a1 + o_y_radius, 8);
        mv8(a1 + o_x_radius, 8);
        mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
        mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
        mv32(a1 + o_mappings, Obj37_MapUnc_12382);
        mv16(a1 + o_art_tile, 0x26BC);
        call_routine(Adjust2PArtPointer2);
        a0 = A[0];
        a1 = A[1];
        mv8(a1 + o_render_flags, 0x84);
        mv8(a1 + o_priority, 3);
        mv8(a1 + o_collision_flags, 0x47);
        mv8(a1 + o_width_pixels, 8);
        mv8(Ring_spill_anim_counter, 0xFF);
        tst_w(M68K.d[4]);
        if (!flag(M68K_SR_N)) {
            move_w(D(0), M68K.d[4]);
            call_routine(JmpTo4_CalcSine);
            move_w(D(2), M68K.d[4]);
            lsr_w(D(2), 8);
            asl_w_reg(D(0), M68K.d[2]);
            asl_w_reg(D(1), M68K.d[2]);
            move_w(D(2), M68K.d[0]);
            move_w(D(3), M68K.d[1]);
            addi_b(D(4), 0x10);
            if (flag(M68K_SR_C)) {
                sub_w(D(4), 0x80);
                if (flag(M68K_SR_C)) move_w(D(4), 0x288);
            }
        }
        a1 = A[1];
        mv16(a1 + o_x_vel, lo_w(M68K.d[2]));
        mv16(a1 + o_y_vel, lo_w(M68K.d[3]));
        neg_w(D(2));
        neg_w(D(4));
        uint16_t n = (uint16_t)(lo_w(M68K.d[5]) - 1);  /* dbra */
        M68K.d[5] = (M68K.d[5] & 0xFFFF0000u) | n;
        if (n == 0xFFFF) break;
        call_routine(S2_AllocateObject);
        if (!flag(M68K_SR_Z)) break;
    }
    move_w(D(0), 0xC6);
    call_routine(S2_PlaySound2);
    a0 = A[0];
    if (tst8(a0 + o_parent) == 0) {
        mv16(Ring_count, 0);
        mv8(Update_HUD_rings, 0x80);
        mv8(Extra_life_flags, 0);
    } else {
        mv16(Ring_count_2P, 0);
        mv8(Update_HUD_rings_2P, 0x80);
        mv8(Extra_life_flags_2P, 0);
    }
    bounce();
}

void abi_Obj37(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_routine));
    move_w(D(1), m68k_rd16(Obj37_Index + (uint32_t)(int16_t)lo_w(M68K.d[0])));
    uint32_t t = (Obj37_Index + (uint32_t)(int16_t)lo_w(M68K.d[1])) & 0xFFFFFFu;
    switch (t) {
    case 0x012090: init(); break;
    case 0x012178: bounce(); break;
    case 0x0121DA:                                  /* collected */
        addi_m8(a0 + o_routine, 2);
        mv8(a0 + o_collision_flags, 0);
        mv8(a0 + o_priority, 1);
        call_routine(CollectRing);
        __attribute__((fallthrough));               /* the sparkle */
    case 0x0121EE:
        A[1] = Ani_obj25;
        call_routine(S2_AnimateSprite);
        jump_routine(S2_DisplaySprite);
        break;
    case 0x0121FC: jump_routine(S2_DeleteObject); break;
    default: jump_routine(t); break;
    }
}
