/*
 * saucerbumper.c - Sonic 2's object D8: Casino Night's saucer bumpers (s2disasm ObjD8; REV01,
 * fixBugs = 0). Init (the way it lies by the subtype's top bits), the bumper: each player that
 * touched it, once per 4 frames, is thrown at $700 up or down, sideways, or reflected about the
 * slope of a diagonal one; it changes colour (three hits), gives points (the last bumper of a
 * group of three gives more) and shows them; and, after the last hit, its animation, then gone.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 2C6AC-2C89C).
 */
#include "objops.h"

#define CNZ_saucer_data             W(0xE700)
#define ObjD8_Index                 0x02C6BAu
#define Ani_objD8                   0x02C89Cu
#define ObjD8_MapUnc_2C8C4          0x02C8C4u
#define AddPoints2                  0x040D42u
#define JmpTo46_DeleteObject        0x02C90Cu
#define JmpTo11_AllocateObject      0x02C912u
#define JmpTo31_MarkObjGone         0x02C918u
#define JmpTo12_AnimateSprite       0x02C91Eu
#define JmpTo56_Adjust2PArtPointer  0x02C924u

enum { o_wait1 = 0x30 };                            /* and $31: Tails' */

/* The diagonal: the player's direction (CalcAngle of its speed) mirrored about d3, or straight
 * back along it when within 8 of square to it; $700 that way. */
static void reflect(void)
{
    uint32_t a0 = A[0];
    mv8(a0 + o_anim, 4);
    move_w(D(3), 0x20);
    if (!btst(m68k_rd8(a0 + o_status), 0)) move_w(D(3), 0x60);
    move_w(D(1), m68k_rd16(A[1] + o_x_vel));
    move_w(D(2), m68k_rd16(A[1] + o_y_vel));
    call_routine(S2_CalcAngle);
    sub_w(D(0), M68K.d[3]);
    move_w(D(1), M68K.d[0]);
    if (f_mi()) neg_w(D(1));
    neg_w(D(0));
    add_w(D(0), M68K.d[3]);
    cmp_b(M68K.d[1], 0x40);
    if (f_cs()) {
        cmp_b(M68K.d[1], 0x38);
        if (!f_cs()) move_w(D(0), M68K.d[3]);
    } else {
        sub_w(D(1), 0x80);
        neg_w(D(1));
        cmp_b(M68K.d[1], 0x38);
        if (!f_cs()) {
            move_w(D(0), M68K.d[3]);
            add_w(D(0), 0x80);
        }
    }
    call_routine(S2_CalcSine);
    muls_w(D(1), -0x700);
    asr_l(D(1), 8);
    mv16(A[1] + o_x_vel, lo_w(M68K.d[1]));
    muls_w(D(0), -0x700);
    asr_l(D(0), 8);
    mv16(A[1] + o_y_vel, lo_w(M68K.d[0]));
}

/* Thrown at $700 away from the bumper on one axis */
static void push(uint32_t vel, uint32_t pos)
{
    mv16(A[1] + vel, 0xF900);
    move_w(D(2), m68k_rd16(A[0] + pos));
    sub_w(D(2), m68k_rd16(A[1] + pos));
    if (f_mi()) neg_m16(A[1] + vel);
}

/* loc_2C74E: the player at a1 */
static void bounce(void)
{
    uint32_t a0 = A[0];
    move_b(D(0), m68k_rd8(a0 + o_mapping_frame));
    sub_b(D(0), 3);
    bool flat = f_eq();
    if (f_cs()) {
        add_b(D(0), 3);
        flat = f_eq();
    }
    if (flat) {
        mv8(a0 + o_anim, 3);
        push(o_y_vel, o_y_pos);
    } else {
        sub_b(D(0), 1);
        if (f_eq()) {
            reflect();
        } else {
            mv8(a0 + o_anim, 5);
            push(o_x_vel, o_x_pos);
        }
    }
    a0 = A[0];                                      /* loc_2C806 */
    bset_m8(A[1] + o_status, 1);
    bclr_m8(A[1] + o_status, 4);
    bclr_m8(A[1] + o_status, 5);
    clr8(A[1] + o_jumping);
    move_w(D(0), 0xD8);
    call_routine(S2_PlaySound);
    movea_w(3, lo_w(A[1]));
    moveq(D(3), 4);
    moveq(D(0), 1);
    sub_m16(a0 + o_art_tile, 0x2000);
    if (f_cs()) {                                   /* the last hit */
        add_m16(a0 + o_art_tile, 0x2000);
        mv8(a0 + o_routine, 4);
        A[1] = CNZ_saucer_data;
        move_b(D(1), m68k_rd8(a0 + o_subtype));
        and_w(D(1), 0x3F);
        A[1] += idx(M68K.d[1]);
        addi_m8(A[1], 1);
        cmp_m8(A[1], 3);
        if (!f_cs()) {
            moveq(D(3), 2);
            moveq(D(0), 50);
        }
    }
    call_routine(AddPoints2);
    call_routine(JmpTo11_AllocateObject);
    if (f_eq()) {                                   /* the points shown */
        a0 = A[0];
        mv8(A[1] + o_id, 0x29);
        mv16(A[1] + o_x_pos, m68k_rd16(a0 + o_x_pos));
        mv16(A[1] + o_y_pos, m68k_rd16(a0 + o_y_pos));
        mv8(A[1] + o_mapping_frame, lo_b(M68K.d[3]));
    }
    mv8(A[4], 4);
}

/* A player's wait at a4, or its touch (the bit) */
static void player(uint32_t a1, unsigned bit)
{
    if (tst8(A[4]) != 0) { subi_m8(A[4], 1); return; }
    A[1] = a1;
    if (bclr_m8(A[0] + o_collision_property, bit)) bounce();
}

/* loc_2C6FC */
static void bumper(void)
{
    uint32_t a0 = A[0];
    move_b(D(0), m68k_rd8(a0 + o_collision_property));
    if (!f_eq() || tst16(a0 + o_wait1) != 0) {
        A[4] = a0 + o_wait1;
        player(MainCharacter, 0);
        A[4] += 1;
        player(Sidekick, 1);
        clr8(A[0] + o_collision_property);
    }
    A[1] = Ani_objD8;
    call_routine(JmpTo12_AnimateSprite);
    jump_routine(JmpTo31_MarkObjGone);
}

static void init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv32(a0 + o_mappings, ObjD8_MapUnc_2C8C4);
    mv16(a0 + o_art_tile, 0x43E6);
    call_routine(JmpTo56_Adjust2PArtPointer);
    a0 = A[0];
    mv8(a0 + o_render_flags, 4);
    mv8(a0 + o_width_pixels, 0x10);
    mv8(a0 + o_priority, 1);
    mv8(a0 + o_collision_flags, 0xD7);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    uint8_t v = lo_b(M68K.d[0]);                    /* rol.b #2 (its flags: the andi's next) */
    M68K.d[0] = set_b(M68K.d[0], (uint8_t)((v << 2) | (v >> 6)));
    and_b(D(0), 3);
    mv8(a0 + o_anim, lo_b(M68K.d[0]));
    bumper();
}

void abi_ObjD8(void)
{
    uint32_t t = indexed(ObjD8_Index, A[0] + o_routine);
    switch (t) {
    case 0x02C6C0: init(); break;
    case 0x02C6FC: bumper(); break;
    case 0x02C884:                                  /* the last animation */
        A[1] = Ani_objD8;
        call_routine(JmpTo12_AnimateSprite);
        cmp_m8(A[0] + o_anim, 3);
        jump_routine(f_cs() ? JmpTo46_DeleteObject : JmpTo31_MarkObjGone);
        break;
    default: jump_routine(t); break;
    }
}
