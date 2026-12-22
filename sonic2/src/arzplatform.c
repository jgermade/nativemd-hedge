/*
 * arzplatform.c - Sonic 2's object 82: Aquatic Ruin's blocks and pillars: they fall, rise, float
 * on the water, and sink a little under a player (s2disasm Obj82; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 2A290-2A476).
 */
#include "objops.h"

#define Obj82_Index             0x02A29Eu
#define Obj82_Properties        0x02A2A2u
#define Obj82_Types             0x02A358u
#define Obj82_MapUnc_2A476      0x02A476u
#define Water_Level_1           W(0xF646)

enum { o_y_home = 0x30, o_x_home = 0x34, o_wait = 0x36, o_dips = 0x38, o_dip = 0x3E, o_sides = 0x3F };

static void next_type(void)
{
    addi_m8(A[0] + o_subtype, 1);
    clr8(A[0] + o_dips);
}

/* Stood on: falls, or rises, after 30 frames */
static void wait(void)
{
    uint32_t a0 = A[0];
    if (tst16(a0 + o_wait) != 0) {
        sub_m16(a0 + o_wait, 1);
        if (f_eq()) next_type();
        return;
    }
    move_b(D(0), m68k_rd8(a0 + o_status));
    and_b(D(0), 0x18);
    if (!f_eq()) mv16(a0 + o_wait, 0x1E);
}

static void fall(void)
{
    uint32_t a0 = A[0];
    call_routine(S2_ObjectMove);
    add_m16(a0 + o_y_vel, 8);
    call_routine(S2_ObjCheckFloorDist);
    tst_w(M68K.d[1]);
    if (!f_mi()) return;
    add_w(D(1), 1);
    add_m16(a0 + o_y_pos, lo_w(M68K.d[1]));
    clr16(a0 + o_y_vel);
    clr8(a0 + o_subtype);
}

static void rise(void)
{
    uint32_t a0 = A[0];
    call_routine(S2_ObjectMove);
    sub_m16(a0 + o_y_vel, 8);
    call_routine(S2_ObjCheckCeilingDist);
    tst_w(M68K.d[1]);
    if (!f_mi()) return;
    sub_m16(a0 + o_y_pos, lo_w(M68K.d[1]));
    clr16(a0 + o_y_vel);
    clr8(a0 + o_subtype);
}

/* To the water's level, 2 pixels a frame */
static void follow_water(void)
{
    uint32_t a0 = A[0];
    move_w(D(0), m68k_rd16(Water_Level_1));
    sub_w(D(0), m68k_rd16(a0 + o_y_pos));
    if (f_eq()) return;
    if (f_cs()) {
        cmp_w(M68K.d[0], 0xFFFE);
        if (f_lt()) moveq(D(0), -2);
        add_m16(a0 + o_y_pos, lo_w(M68K.d[0]));
        call_routine(S2_ObjCheckCeilingDist);
        tst_w(M68K.d[1]);
        if (f_mi()) sub_m16(a0 + o_y_pos, lo_w(M68K.d[1]));
        return;
    }
    cmp_w(M68K.d[0], 2);
    if (f_gt()) moveq(D(0), 2);
    add_m16(a0 + o_y_pos, lo_w(M68K.d[0]));
    call_routine(S2_ObjCheckFloorDist);
    tst_w(M68K.d[1]);
    if (!f_mi()) return;
    add_w(D(1), 1);
    add_m16(a0 + o_y_pos, lo_w(M68K.d[1]));
}

/* loc_2A432: down to 4 pixels under a player, on a sine */
static void dip(void)
{
    uint32_t a0 = A[0];
    if (tst8(a0 + o_dips) == 0) return;
    move_b(D(0), m68k_rd8(a0 + o_status));
    and_b(D(0), 0x18);
    if (f_eq()) {
        if (tst8(a0 + o_dip) == 0) return;
        subi_m8(a0 + o_dip, 4);
    } else {
        cmp_m8(a0 + o_dip, 0x40);
        if (f_eq()) return;
        addi_m8(a0 + o_dip, 4);
    }
    move_b(D(0), m68k_rd8(a0 + o_dip));
    call_routine(S2_CalcSine);
    move_w(D(1), 0x400);
    muls_w(D(0), (int16_t)lo_w(M68K.d[1]));
    swap_l(D(0));
    add_w(D(0), m68k_rd16(a0 + o_y_home));
    mv16(a0 + o_y_pos, lo_w(M68K.d[0]));
}

static void init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv32(a0 + o_mappings, Obj82_MapUnc_2A476);
    mv16(a0 + o_art_tile, 0);
    call_routine(Adjust2PArtPointer);
    mv8(a0 + o_render_flags, 4);
    mv8(a0 + o_priority, 3);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    lsr_w(D(0), 3);
    and_w(D(0), 0x0E);
    A[2] = Obj82_Properties + idx(M68K.d[0]);
    mv8(a0 + o_width_pixels, m68k_rd8(A[2]));
    A[2] += 1;
    mv8(a0 + o_y_radius, m68k_rd8(A[2]));
    lsr_w(D(0), 1);
    mv8(a0 + o_mapping_frame, lo_b(M68K.d[0]));
    mv16(a0 + o_x_home, m68k_rd16(a0 + o_x_pos));
    mv16(a0 + o_y_home, m68k_rd16(a0 + o_y_pos));
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    and_b(D(0), 0x0F);
    if (!f_eq()) {
        cmp_b(M68K.d[0], 7);
        if (!f_eq()) mv8(a0 + o_dips, 1);
    }
    andi_m8(a0 + o_subtype, 0x0F);
}

void abi_Obj82(void)
{
    uint32_t t = indexed(Obj82_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x02A2AA: init(); /* fall through */
    case 0x02A312: {
        uint16_t x = m68k_rd16(a0 + o_x_pos);
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + o_subtype));
        add_w(D(0), M68K.d[0]);
        move_w(D(1), m68k_rd16(Obj82_Types + idx(M68K.d[0])));
        uint32_t type = Obj82_Types + idx(M68K.d[1]);
        switch (type) {
        case 0x02A368: break;
        case 0x02A36A: wait(); break;
        case 0x02A392: fall(); break;
        case 0x02A3B6: rise(); break;
        case 0x02A3D8:                              /* pushed */
            move_b(D(0), m68k_rd8(a0 + o_sides));
            and_b(D(0), 3);
            if (!f_eq()) next_type();
            break;
        case 0x02A3EC: follow_water(); break;
        default: call_routine(type); break;
        }
        move_w(D(4), x);
        if (on_screen(a0)) {
            solid_from(x);
            swap_l(D(6));
            mv8(a0 + o_sides, lo_b(M68K.d[6]));
            dip();
        }
        move_w(D(0), m68k_rd16(a0 + o_x_home));
        jump_routine(S2_MarkObjGone2);
        break;
    }
    default: jump_routine(t); break;
    }
}
