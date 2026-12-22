/*
 * roundbumper.c - Sonic 2's object 44: Casino Night's round bumper (s2disasm Obj44; REV01).
 * Init, then each player touching it (the bits TouchResponse leaves in the collision
 * property) thrown away from its middle at $700, the angle turned a little by the frame
 * count, with 10 points for the first ten hits.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 1F730-1F84C).
 */
#include "objops.h"

#define Obj44_Index             0x01F73Eu
#define Ani_obj44               0x01F84Cu
#define Obj44_MapUnc_1F85A      0x01F85Au
#define JmpTo2_MarkObjGone      0x01F894u
#define JmpTo3_AnimateSprite    0x01F89Au
#define JmpTo5_Adjust2PArtPointer 0x01F8A0u
#define AddPoints2              0x040D42u
#define Object_Respawn_Table    W(0xFC00)

/* Obj44_BumpCharacter: the player at a1 */
static void bump(void)
{
    uint32_t a0 = A[0], a1 = A[1];
    move_w(D(1), m68k_rd16(a0 + o_x_pos));
    move_w(D(2), m68k_rd16(a0 + o_y_pos));
    sub_w(D(1), m68k_rd16(a1 + o_x_pos));
    sub_w(D(2), m68k_rd16(a1 + o_y_pos));
    call_routine(S2_CalcAngle);
    move_b(D(1), m68k_rd8(Level_frame_counter));
    and_w(D(1), 3);
    add_w(D(0), M68K.d[1]);
    call_routine(S2_CalcSine);
    a1 = A[1];
    muls_w(D(1), -0x700);
    asr_l(D(1), 8);
    mv16(a1 + o_x_vel, lo_w(M68K.d[1]));
    muls_w(D(0), -0x700);
    asr_l(D(0), 8);
    mv16(a1 + o_y_vel, lo_w(M68K.d[0]));
    bset_m8(a1 + o_status, 1);
    bclr_m8(a1 + o_status, 4);
    bclr_m8(a1 + o_status, 5);
    clr8(a1 + o_jumping);
    mv8(A[0] + o_anim, 1);
    move_w(D(0), 0xB4);
    call_routine(S2_PlaySound);
    A[2] = Object_Respawn_Table;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[0] + o_respawn_index));
    if (!f_eq()) {
        uint32_t hits = A[2] + 2 + idx(M68K.d[0]);
        cmp_m8(hits, 0x8A);
        if (!f_cs()) return;
        addi_m8(hits, 1);
    }
    moveq(D(0), 1);
    movea_w(3, lo_w(A[1]));
    call_routine(AddPoints2);
    call_routine(S2_AllocateObject);
    if (!f_eq()) return;
    a0 = A[0];
    a1 = A[1];
    mv8(a1 + o_id, 0x29);
    mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
    mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
    mv8(a1 + o_mapping_frame, 4);
}

static void bumper(void)
{
    move_b(D(0), m68k_rd8(A[0] + o_collision_property));
    if (!f_eq()) {
        A[1] = MainCharacter;
        if (bclr_m8(A[0] + o_collision_property, 0)) bump();
        A[1] = Sidekick;
        if (bclr_m8(A[0] + o_collision_property, 1)) bump();
        clr8(A[0] + o_collision_property);
    }
    A[1] = Ani_obj44;
    call_routine(JmpTo3_AnimateSprite);
    jump_routine(JmpTo2_MarkObjGone);
}

static void init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv32(a0 + o_mappings, Obj44_MapUnc_1F85A);
    mv16(a0 + o_art_tile, 0x439A);
    call_routine(JmpTo5_Adjust2PArtPointer);
    a0 = A[0];
    mv8(a0 + o_render_flags, 4);
    mv8(a0 + o_width_pixels, 0x10);
    mv8(a0 + o_priority, 1);
    mv8(a0 + o_collision_flags, 0xD7);
    bumper();
}

void abi_Obj44(void)
{
    uint32_t t = indexed(Obj44_Index, A[0] + o_routine);
    switch (t) {
    case 0x01F742: init(); break;
    case 0x01F770: bumper(); break;
    default: jump_routine(t); break;
    }
}
