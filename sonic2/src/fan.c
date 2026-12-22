/*
 * fan.c - Sonic 2's object 3F: Oil Ocean's fans (s2disasm Obj3F; REV01, fixBugs = 0). Init
 * (horizontal, or vertical with its own mappings by the subtype's bit 7), and both fans: the
 * on / off cycle (unless the subtype's bit 1 keeps it on: $78 frames on, $B4 off; spinning down
 * when off), the blades' frame (the set by the subtype's bit 0), and the push: a horizontal fan
 * moves each player in front of it (the force by the distance, the direction by the flip and
 * the subtype), a vertical fan lifts each player above it (the force by the height, airborne,
 * the twirl started).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 2A7B0-2AA12).
 */
#include "sonic2.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A    M68K.a
#define W(a) (0xFFFF0000u | (a))

#define Oscillating_Data_74     W(0xFE74)
#define MainCharacter           W(0xB000)
#define Sidekick                W(0xB040)

#define Obj3F_Index             0x02A7BEu
#define Obj3F_MapUnc_2AA12      0x02AA12u
#define Obj3F_MapUnc_2AAC4      0x02AAC4u
#define JmpTo26_MarkObjGone     0x02AB78u
#define JmpTo_Adjust2PArtPointer 0x02AB7Eu

enum { o_render_flags = 0x01, o_art_tile = 0x02, o_mappings = 0x04, o_x_pos = 0x08,
       o_y_pos = 0x0C, o_y_vel = 0x12, o_inertia = 0x14, o_priority = 0x18,
       o_width_pixels = 0x19, o_mapping_frame = 0x1A, o_anim_frame = 0x1B, o_anim = 0x1C,
       o_anim_frame_duration = 0x1E, o_status = 0x22, o_routine = 0x24, o_flip_angle = 0x27,
       o_subtype = 0x28, o_obj_control = 0x2A, o_flips_remaining = 0x2C, o_flip_speed = 0x2D,
       o_timer = 0x30, o_off = 0x32, o_speed = 0x34 };

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static void mv8(uint32_t a, uint8_t v)   { m68k_wr8(a, v);  ccr_logic(v, 8); }
static void mv16(uint32_t a, uint16_t v) { m68k_wr16(a, v); ccr_logic(v, 16); }
static uint8_t tst8(uint32_t a)  { uint8_t v = m68k_rd8(a);   ccr_logic(v, 8);  return v; }

/* the player at a1 not hurt or dead nor under object control */
static bool can_push(void)
{
    uint32_t a1 = A[1];
    ccr_cmp(m68k_rd8(a1 + o_routine), 4, 8);
    if (!flag(M68K_SR_C)) return false;
    return tst8(a1 + o_obj_control) == 0;
}

/* loc_2A894: the horizontal fan's push */
static void push_horizontal(void)
{
    if (!can_push()) return;
    uint32_t a0 = A[0], a1 = A[1];
    move_w(D(0), m68k_rd16(a1 + o_x_pos));
    sub_w(D(0), m68k_rd16(a0 + o_x_pos));
    if (!btst(m68k_rd8(a0 + o_status), 0)) neg_w(D(0));
    add_w(D(0), 0x50);
    cmp_w(M68K.d[0], 0xF0);
    if (!flag(M68K_SR_C)) return;
    move_w(D(1), m68k_rd16(a1 + o_y_pos));
    add_w(D(1), 0x60);
    sub_w(D(1), m68k_rd16(a0 + o_y_pos));
    if (flag(M68K_SR_C)) return;
    cmp_w(M68K.d[1], 0x70);
    if (!flag(M68K_SR_C)) return;
    sub_w(D(0), 0x50);
    if (flag(M68K_SR_C)) {
        not_w(D(0));
        add_w(D(0), M68K.d[0]);
    }
    add_w(D(0), 0x60);
    if (!btst(m68k_rd8(a0 + o_status), 0)) neg_w(D(0));
    uint8_t b = lo_b(M68K.d[0]);                     /* neg.b d0 */
    ccr_sub(0, b, 8);
    M68K.d[0] = (M68K.d[0] & 0xFFFFFF00u) | (uint8_t)(0u - b);
    asr_w(D(0), 4);
    if (btst(m68k_rd8(a0 + o_subtype), 0)) neg_w(D(0));
    add_m16(a1 + o_x_pos, lo_w(M68K.d[0]));
}

/* loc_2A990: the vertical fan's lift */
static void push_vertical(void)
{
    if (!can_push()) return;
    uint32_t a0 = A[0], a1 = A[1];
    move_w(D(0), m68k_rd16(a1 + o_x_pos));
    sub_w(D(0), m68k_rd16(a0 + o_x_pos));
    add_w(D(0), 0x40);
    cmp_w(M68K.d[0], 0x80);
    if (!flag(M68K_SR_C)) return;
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(Oscillating_Data_74));
    add_w(D(1), m68k_rd16(a1 + o_y_pos));
    add_w(D(1), 0x60);
    sub_w(D(1), m68k_rd16(a0 + o_y_pos));
    if (flag(M68K_SR_C)) return;
    cmp_w(M68K.d[1], 0x90);
    if (!flag(M68K_SR_C)) return;
    sub_w(D(1), 0x60);
    if (!flag(M68K_SR_C)) {
        not_w(D(1));
        add_w(D(1), M68K.d[1]);
    }
    add_w(D(1), 0x60);
    neg_w(D(1));
    asr_w(D(1), 4);
    add_m16(a1 + o_y_pos, lo_w(M68K.d[1]));
    bset_m8(a1 + o_status, 1);
    mv16(a1 + o_y_vel, 0);
    mv16(a1 + o_inertia, 1);
    if (tst8(a1 + o_flip_angle) != 0) return;
    mv8(a1 + o_flip_angle, 1);
    mv8(a1 + o_anim, 0);
    mv8(a1 + o_flips_remaining, 0x7F);
    mv8(a1 + o_flip_speed, 8);
}

/* Obj3F_Horizontal / Obj3F_Vertical */
static void fan(void (*push)(void))
{
    uint32_t a0 = A[0];
    if (!btst(m68k_rd8(a0 + o_subtype), 1)) {
        sub_m16(a0 + o_timer, 1);
        if (flag(M68K_SR_N)) {
            mv16(a0 + o_speed, 0);
            mv16(a0 + o_timer, 0x78);
            if (bchg_m8(a0 + o_off, 0)) mv16(a0 + o_timer, 0xB4);
        }
    }
    bool anim = false;
    if (tst8(a0 + o_off) != 0) {                    /* off: spinning down */
        subi_m8(a0 + o_anim_frame_duration, 1);
        if (flag(M68K_SR_N)) {
            ccr_cmp(m68k_rd16(a0 + o_speed), 0x400, 16);
            if (flag(M68K_SR_C)) {
                add_m16(a0 + o_speed, 0x2A);
                mv8(a0 + o_anim_frame_duration, m68k_rd8(a0 + o_speed));
                anim = true;
            }
        }
    } else {
        A[1] = MainCharacter;
        push();
        A[1] = Sidekick;
        push();
        subi_m8(a0 + o_anim_frame_duration, 1);
        if (flag(M68K_SR_N)) {
            mv8(a0 + o_anim_frame_duration, 0);
            anim = true;
        }
    }
    if (anim) {
        addi_m8(a0 + o_anim_frame, 1);
        ccr_cmp(m68k_rd8(a0 + o_anim_frame), 6, 8);
        if (!flag(M68K_SR_C)) mv8(a0 + o_anim_frame, 0);
        moveq(D(0), 0);
        if (btst(m68k_rd8(a0 + o_subtype), 0)) moveq(D(0), 5);
        add_b(D(0), m68k_rd8(a0 + o_anim_frame));
        mv8(a0 + o_mapping_frame, lo_b(M68K.d[0]));
    }
    jump_routine(JmpTo26_MarkObjGone);
}

void abi_Obj3F(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_routine));
    move_w(D(1), m68k_rd16(Obj3F_Index + (uint32_t)(int16_t)lo_w(M68K.d[0])));
    uint32_t t = (Obj3F_Index + (uint32_t)(int16_t)lo_w(M68K.d[1])) & 0xFFFFFFu;
    switch (t) {
    case 0x02A7C4:                                  /* Init */
        addi_m8(a0 + o_routine, 2);
        m68k_wr32(a0 + o_mappings, Obj3F_MapUnc_2AA12);
        ccr_logic(Obj3F_MapUnc_2AA12, 32);
        mv16(a0 + o_art_tile, 0x6403);
        call_routine(JmpTo_Adjust2PArtPointer);
        a0 = A[0];
        ori_m8(a0 + o_render_flags, 4);
        mv8(a0 + o_width_pixels, 0x10);
        mv8(a0 + o_priority, 4);
        if (!(tst8(a0 + o_subtype) & 0x80)) { fan(push_horizontal); break; }
        addi_m8(a0 + o_routine, 2);
        m68k_wr32(a0 + o_mappings, Obj3F_MapUnc_2AAC4);
        ccr_logic(Obj3F_MapUnc_2AAC4, 32);
        fan(push_vertical);
        break;
    case 0x02A802: fan(push_horizontal); break;
    case 0x02A8FE: fan(push_vertical); break;
    default: jump_routine(t); break;
    }
}
