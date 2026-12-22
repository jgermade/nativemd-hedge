/*
 * sol.c - Sonic 2's object 95: Sol, Hill Top's fireball thrower (s2disasm Obj95; REV01), with
 * four fireballs turning around it; one kind throws them when a player is near.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 370FE-372E6).
 */
#include "objops.h"

#define Obj95_Index             0x03710Cu
#define Ani_obj95_a             0x0372D2u
#define Ani_obj95_b             0x0372E0u
#define Obj95_MapUnc_372E6      0x0372E6u

enum { o_turn = 0x36, o_balls = 0x37, o_parent = 0x3C };

static void init(void)
{
    uint32_t a0 = A[0];
    mv32(a0 + o_mappings, Obj95_MapUnc_372E6);
    mv16(a0 + o_art_tile, 0);
    call_routine(Adjust2PArtPointer);
    ori_m8(a0 + o_render_flags, 4);
    mv8(a0 + o_priority, 4);
    mv8(a0 + o_collision_flags, 0x0B);
    mv8(a0 + o_width_pixels, 0x0C);
    mv16(a0 + o_x_vel, 0xFFC0);
    moveq(D(2), 0);
    A[2] = a0 + o_balls;
    A[3] = A[2];
    A[2] += 1;
    moveq(D(1), 3);
    do {
        call_routine(S2_AllocateObjectAfterCurrent);
        if (!f_eq()) break;
        uint32_t a1 = A[1];
        addi_m8(A[3], 1);
        move_w(D(5), a1);
        sub_w(D(5), 0xB000);
        lsr_w(D(5), 6);
        and_w(D(5), 0x7F);
        mv8(A[2], lo_b(M68K.d[5]));
        A[2] += 1;
        mv8(a1 + o_id, m68k_rd8(a0 + o_id));
        mv8(a1 + o_routine, 6);
        mv32(a1 + o_mappings, m68k_rd32(a0 + o_mappings));
        mv16(a1 + o_art_tile, m68k_rd16(a0 + o_art_tile));
        ori_m8(a1 + o_render_flags, 4);
        mv8(a1 + o_priority, 4);
        mv8(a1 + o_width_pixels, 8);
        mv8(a1 + o_mapping_frame, 3);
        mv8(a1 + o_collision_flags, 0x98);
        mv8(a1 + o_angle, lo_b(M68K.d[2]));
        add_b(D(2), 0x40);
        mv32(a1 + o_parent, a0);
    } while (dbra(D(1)));
    moveq(D(0), 1);
    if (btst(m68k_rd8(a0 + o_status), 0)) neg_w(D(0));
    mv8(a0 + o_turn, lo_b(M68K.d[0]));
    mv8(a0 + o_routine, m68k_rd8(a0 + o_subtype));
    addi_m8(a0 + o_routine, 2);
    mv16(a0 + o_x_vel, 0xFFC0);
    if (btst(m68k_rd8(a0 + o_status), 0)) neg_m16(a0 + o_x_vel);
}

/* The distance to Sonic along an axis, under n */
static bool near(unsigned field, uint16_t n)
{
    move_w(D(0), m68k_rd16(MainCharacter + field));
    sub_w(D(0), m68k_rd16(A[0] + field));
    if (f_cs()) neg_w(D(0));
    cmp_w(M68K.d[0], n);
    return f_cs();
}

static void move(uint32_t scripts)
{
    call_routine(S2_ObjectMove);
    animate(scripts);
    andi_m8(A[0] + o_mapping_frame, 3);
    jump_routine(S2_MarkObjGone);
}

static void fireball(void)
{
    uint32_t a0 = A[0];
    animate(Ani_obj95_b);
    A[1] = m68k_rd32(a0 + o_parent);
    uint32_t a1 = A[1];
    cmp_m8(a1 + o_id, 0x95);
    if (!f_eq()) {
        jump_routine(S2_DeleteObject);
        return;
    }
    cmp_m8(a1 + o_mapping_frame, 2);
    if (f_eq()) {
        cmp_m8(a0 + o_angle, 0x40);
        if (f_eq()) {                               /* thrown */
            addi_m8(a0 + o_routine, 2);
            mv8(a0 + o_anim, 0);
            subi_m8(a1 + o_balls, 1);
            if (f_eq()) addi_m8(a1 + o_routine, 2);
            mv16(a0 + o_x_vel, 0xFE00);
            if (btst(m68k_rd8(a1 + o_status), 0)) neg_m16(a0 + o_x_vel);
            jump_routine(S2_DisplaySprite);
            return;
        }
    }
    move_b(D(0), m68k_rd8(a0 + o_angle));           /* Obj95_FireballOrbit */
    call_routine(S2_CalcSine);
    asr_w(D(1), 4);
    add_w(D(1), m68k_rd16(a1 + o_x_pos));
    mv16(a0 + o_x_pos, lo_w(M68K.d[1]));
    asr_w(D(0), 4);
    add_w(D(0), m68k_rd16(a1 + o_y_pos));
    mv16(a0 + o_y_pos, lo_w(M68K.d[0]));
    move_b(D(0), m68k_rd8(a1 + o_turn));
    addi_m8(a0 + o_angle, lo_b(M68K.d[0]));
    jump_routine(S2_DisplaySprite);
}

void abi_Obj95(void)
{
    uint32_t t = indexed(Obj95_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x037116: init(); break;
    case 0x0371DC:
        if (near(o_x_pos, 0xA0) && near(o_y_pos, 0x50) && tst16(Debug_placement_mode) == 0)
            mv8(a0 + o_anim, 1);
        move(Ani_obj95_a);
        break;
    case 0x037224: move(Ani_obj95_b); break;
    case 0x03723C: fireball(); break;
    case 0x0372B8:
        call_routine(S2_ObjectMove);
        if (!on_screen(a0)) {
            jump_routine(S2_DeleteObject);
            break;
        }
        animate(Ani_obj95_b);
        jump_routine(S2_DisplaySprite);
        break;
    default: jump_routine(t); break;
    }
}
