/*
 * hexbumper.c - Sonic 2's object D7: Casino Night's hexagonal bumpers (s2disasm ObjD7; REV01,
 * fixBugs = 0). Init (the touch response, the way it moves first by the flip, its range: $60
 * pixels either side), and the bumper: each player that touched it is bounced off the side it
 * hit (by the angle between them: sideways at $800, or up or down at $800 with the x speed
 * nudged by $200 away from the centre), airborne, the bumper's animation started, the bumper
 * sound played; then it animates, and, a moving bumper (subtype set), slides a pixel a frame
 * between its ends, and is displayed while its range is in view, else deleted (its respawn
 * entry cleared) outside two-player mode.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 2C448-2C6AC).
 */
#include "sonic2.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A    M68K.a
#define W(a) (0xFFFF0000u | (a))

#define Two_player_mode         W(0xFFD8)
#define Camera_X_pos_coarse     W(0xF7DA)
#define Object_Respawn_Table    W(0xFC00)
#define MainCharacter           W(0xB000)
#define Sidekick                W(0xB040)

#define ObjD7_Index             0x02C456u
#define ObjD7_MapUnc_2C626      0x02C626u
#define Ani_objD7               0x02C610u
#define PlaySound               0x001370u
#define JmpTo30_DisplaySprite   0x02C694u
#define JmpTo30_MarkObjGone     0x02C69Au
#define JmpTo11_AnimateSprite   0x02C6A0u
#define JmpTo55_Adjust2PArtPointer 0x02C6A6u

enum { o_render_flags = 0x01, o_art_tile = 0x02, o_mappings = 0x04, o_x_pos = 0x08,
       o_y_pos = 0x0C, o_x_vel = 0x10, o_y_vel = 0x12, o_priority = 0x18,
       o_width_pixels = 0x19, o_anim = 0x1C, o_collision_flags = 0x20,
       o_collision_property = 0x21, o_status = 0x22, o_respawn_index = 0x23, o_routine = 0x24,
       o_subtype = 0x28, o_left = 0x30, o_right = 0x32, o_leftward = 0x34,
       o_jumping = 0x3C };

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static void mv8(uint32_t a, uint8_t v)   { m68k_wr8(a, v);  ccr_logic(v, 8); }
static void mv16(uint32_t a, uint16_t v) { m68k_wr16(a, v); ccr_logic(v, 16); }
static uint8_t tst8(uint32_t a)  { uint8_t v = m68k_rd8(a);   ccr_logic(v, 8);  return v; }
static uint16_t tst16(uint32_t a) { uint16_t v = m68k_rd16(a); ccr_logic(v, 16); return v; }
static void clr8(uint32_t a) { (void)m68k_rd8(a); mv8(a, 0); }

/* x speed nudged $200 away from the bumper's centre (d1: bumper x - player x) */
static void nudge(uint32_t a1)
{
    sub_m16(a1 + o_x_vel, 0x200);
    tst_w(M68K.d[1]);
    if (flag(M68K_SR_N)) add_m16(a1 + o_x_vel, 0x400);
}

/* ObjD7_BouncePlayerOff: the player at a1 */
static void bounce(void)
{
    uint32_t a0 = A[0], a1 = A[1];
    move_w(D(1), m68k_rd16(a0 + o_x_pos));
    move_w(D(2), m68k_rd16(a0 + o_y_pos));
    sub_w(D(1), m68k_rd16(a1 + o_x_pos));
    sub_w(D(2), m68k_rd16(a1 + o_y_pos));
    call_routine(S2_CalcAngle);
    a0 = A[0];
    a1 = A[1];
    addi_b(D(0), 0x20);
    and_w(D(0), 0xC0);
    cmp_w(M68K.d[0], 0x40);
    if (flag(M68K_SR_Z)) {                          /* down */
        nudge(a1);
        mv16(a1 + o_y_vel, 0xF800);
        mv8(a0 + o_anim, 1);
    } else {
        cmp_w(M68K.d[0], 0x80);
        if (flag(M68K_SR_Z)) {                      /* right */
            mv16(a1 + o_x_vel, 0x0800);
            mv8(a0 + o_anim, 2);
        } else {
            cmp_w(M68K.d[0], 0xC0);
            if (flag(M68K_SR_Z)) {                  /* up */
                nudge(a1);
                mv16(a1 + o_y_vel, 0x0800);
                mv8(a0 + o_anim, 1);
            } else {                                /* left */
                mv16(a1 + o_x_vel, 0xF800);
                mv8(a0 + o_anim, 2);
            }
        }
    }
    bset_m8(a1 + o_status, 1);
    bclr_m8(a1 + o_status, 4);
    bclr_m8(a1 + o_status, 5);
    clr8(a1 + o_jumping);
    move_w(D(0), 0xB4);
    call_routine(PlaySound);
}

/* ObjD7_Main */
static void bumper(void)
{
    uint32_t a0 = A[0];
    move_b(D(0), m68k_rd8(a0 + o_collision_property));
    if (!flag(M68K_SR_Z)) {
        A[1] = MainCharacter;
        if (bclr_m8(a0 + o_collision_property, 0)) bounce();
        A[1] = Sidekick;
        if (bclr_m8(A[0] + o_collision_property, 1)) bounce();
        clr8(A[0] + o_collision_property);
    }
    A[1] = Ani_objD7;
    call_routine(JmpTo11_AnimateSprite);
    a0 = A[0];
    if (tst8(a0 + o_subtype) == 0) { jump_routine(JmpTo30_MarkObjGone); return; }
    if (tst8(a0 + o_leftward) != 0) {
        move_w(D(0), m68k_rd16(a0 + o_x_pos));
        sub_w(D(0), 1);
        cmp_w(M68K.d[0], m68k_rd16(a0 + o_left));
        if (flag(M68K_SR_Z)) mv8(a0 + o_leftward, 0);
    } else {
        move_w(D(0), m68k_rd16(a0 + o_x_pos));
        add_w(D(0), 1);
        cmp_w(M68K.d[0], m68k_rd16(a0 + o_right));
        if (flag(M68K_SR_Z)) mv8(a0 + o_leftward, 1);
    }
    mv16(a0 + o_x_pos, lo_w(M68K.d[0]));
    if (tst16(Two_player_mode) != 0) { jump_routine(JmpTo30_DisplaySprite); return; }
    move_w(D(0), m68k_rd16(a0 + o_left));
    and_w(D(0), 0xFF80);
    sub_w(D(0), m68k_rd16(Camera_X_pos_coarse));
    cmp_w(M68K.d[0], 0x280);
    if (flag(M68K_SR_C) || flag(M68K_SR_Z)) { jump_routine(S2_DisplaySprite); return; }
    move_w(D(0), m68k_rd16(a0 + o_right));
    and_w(D(0), 0xFF80);
    sub_w(D(0), m68k_rd16(Camera_X_pos_coarse));
    cmp_w(M68K.d[0], 0x280);
    if (!flag(M68K_SR_C) && !flag(M68K_SR_Z)) {
        A[2] = Object_Respawn_Table;
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + o_respawn_index));
        if (!flag(M68K_SR_Z))
            bclr_m8(A[2] + 2 + (uint32_t)(int32_t)(int16_t)lo_w(M68K.d[0]), 7);
        jump_routine(S2_DeleteObject);
        return;
    }
    jump_routine(S2_DisplaySprite);
}

void abi_ObjD7(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_routine));
    move_w(D(1), m68k_rd16(ObjD7_Index + (uint32_t)(int16_t)lo_w(M68K.d[0])));
    uint32_t t = (ObjD7_Index + (uint32_t)(int16_t)lo_w(M68K.d[1])) & 0xFFFFFFu;
    switch (t) {
    case 0x02C45A:                                  /* Init */
        addi_m8(a0 + o_routine, 2);
        m68k_wr32(a0 + o_mappings, ObjD7_MapUnc_2C626);
        ccr_logic(ObjD7_MapUnc_2C626, 32);
        mv16(a0 + o_art_tile, 0x4394);
        call_routine(JmpTo55_Adjust2PArtPointer);
        a0 = A[0];
        mv8(a0 + o_render_flags, 4);
        mv8(a0 + o_width_pixels, 0x10);
        mv8(a0 + o_priority, 1);
        mv8(a0 + o_collision_flags, 0xCA);
        if (btst(m68k_rd8(a0 + o_status), 0)) mv8(a0 + o_leftward, 1);
        move_w(D(0), m68k_rd16(a0 + o_x_pos));
        move_w(D(1), M68K.d[0]);
        sub_w(D(0), 0x60);
        mv16(a0 + o_left, lo_w(M68K.d[0]));
        add_w(D(1), 0x60);
        mv16(a0 + o_right, lo_w(M68K.d[1]));
        bumper();
        break;
    case 0x02C4AC: bumper(); break;
    default: jump_routine(t); break;
    }
}
