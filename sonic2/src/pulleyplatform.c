/*
 * pulleyplatform.c - Sonic 2's object 6C: Metropolis' small platforms on pulleys, along a closed path,
 * and the ones that place a group of them (s2disasm Obj6C; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 28034-28372).
 */
#include "objops.h"

#define Obj6C_Index             0x02805Cu
#define Obj6C_Paths             0x028252u
#define Obj6C_Groups            0x0282D6u
#define Obj6C_MapUnc_28372      0x028372u

enum { o_x_home = 0x30, o_y_home = 0x32, o_x_goal = 0x34, o_y_goal = 0x36, o_corner = 0x38, o_corners = 0x39,
       o_corner_step = 0x3A, o_path = 0x3C };

/* loc_281DA: the speeds to the next corner, one pixel a frame on the longer side */
static void aim(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0);
    move_w(D(2), 0xFF00);
    move_w(D(0), m68k_rd16(a0 + o_x_pos));
    sub_w(D(0), m68k_rd16(a0 + o_x_goal));
    if (f_cs()) {
        neg_w(D(0));
        neg_w(D(2));
    }
    moveq(D(1), 0);
    move_w(D(3), 0xFF00);
    move_w(D(1), m68k_rd16(a0 + o_y_pos));
    sub_w(D(1), m68k_rd16(a0 + o_y_goal));
    if (f_cs()) {
        neg_w(D(1));
        neg_w(D(3));
    }
    cmp_w(M68K.d[1], M68K.d[0]);
    if (!f_cs()) {
        move_w(D(0), m68k_rd16(a0 + o_x_pos));
        sub_w(D(0), m68k_rd16(a0 + o_x_goal));
        if (!f_eq()) {
            ext_l(D(0));
            asl_l(D(0), 8);
            divs_w(D(0), lo_w(M68K.d[1]));
            neg_w(D(0));
        }
        mv16(a0 + o_x_vel, lo_w(M68K.d[0]));
        mv16(a0 + o_y_vel, lo_w(M68K.d[3]));
        swap_l(D(0));
        mv16(a0 + o_x_pos + 2, lo_w(M68K.d[0]));
        clr16(a0 + o_y_pos + 2);
        return;
    }
    move_w(D(1), m68k_rd16(a0 + o_y_pos));
    sub_w(D(1), m68k_rd16(a0 + o_y_goal));
    if (!f_eq()) {
        ext_l(D(1));
        asl_l(D(1), 8);
        divs_w(D(1), lo_w(M68K.d[0]));
        neg_w(D(1));
    }
    mv16(a0 + o_y_vel, lo_w(M68K.d[1]));
    mv16(a0 + o_x_vel, lo_w(M68K.d[2]));
    swap_l(D(1));
    mv16(a0 + o_y_pos + 2, lo_w(M68K.d[1]));
    clr16(a0 + o_x_pos + 2);
}

/* The next corner, round the path either way */
static void next_corner(void)
{
    uint32_t a0 = A[0];
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a0 + o_corner));
    add_b(D(1), m68k_rd8(a0 + o_corner_step));
    cmp_b(M68K.d[1], m68k_rd8(a0 + o_corners));
    if (!f_cs()) {
        move_b(D(0), M68K.d[1]);
        moveq(D(1), 0);
        tst_b(M68K.d[0]);
        if (f_mi()) {
            move_b(D(1), m68k_rd8(a0 + o_corners));
            sub_b(D(1), 4);
        }
    }
    mv8(a0 + o_corner, lo_b(M68K.d[1]));
}

/* The corner at d1 of the path `path` */
static void goal(uint32_t path)
{
    uint32_t a0 = A[0];
    move_w(D(0), m68k_rd16(path + idx(M68K.d[1])));
    add_w(D(0), m68k_rd16(a0 + o_x_home));
    mv16(a0 + o_x_goal, lo_w(M68K.d[0]));
    move_w(D(0), m68k_rd16(path + 2 + idx(M68K.d[1])));
    add_w(D(0), m68k_rd16(a0 + o_y_home));
    mv16(a0 + o_y_goal, lo_w(M68K.d[0]));
    aim();
}

static void main_routine(void)
{
    uint32_t a0 = A[0];
    uint16_t x = m68k_rd16(a0 + o_x_pos);
    move_w(D(0), m68k_rd16(a0 + o_x_pos));
    cmp_w(M68K.d[0], m68k_rd16(a0 + o_x_goal));
    if (f_eq()) {
        move_w(D(0), m68k_rd16(a0 + o_y_pos));
        cmp_w(M68K.d[0], m68k_rd16(a0 + o_y_goal));
        if (f_eq()) {
            next_corner();
            A[1] = m68k_rd32(a0 + o_path);
            goal(A[1]);
        }
    }
    call_routine(S2_ObjectMove);
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a0 + o_width_pixels));
    moveq(D(3), 8);
    move_w(D(4), x);
    call_routine(S2_PlatformObject);
}

/* Subtypes 80 on: a group of platforms, itself the first */
static void init_group(void)
{
    uint32_t a0 = A[0];
    and_w(D(0), 0x7F);
    add_w(D(0), M68K.d[0]);
    A[2] = Obj6C_Groups;
    A[2] += sext_w(m68k_rd16(A[2] + idx(M68K.d[0])));
    move_w(D(1), next_word());
    A[1] = a0;
    move_w(D(2), m68k_rd16(a0 + o_x_pos));
    move_w(D(3), m68k_rd16(a0 + o_y_pos));
    for (bool made = true;;) {
        if (made) {
            uint32_t a1 = A[1];
            mv8(a1 + o_id, 0x6C);
            move_w(D(0), next_word());
            add_w(D(0), M68K.d[2]);
            mv16(a1 + o_x_pos, lo_w(M68K.d[0]));
            move_w(D(0), next_word());
            add_w(D(0), M68K.d[3]);
            mv16(a1 + o_y_pos, lo_w(M68K.d[0]));
            mv16(a1 + o_x_home, lo_w(M68K.d[2]));
            mv16(a1 + o_y_home, lo_w(M68K.d[3]));
            move_w(D(0), next_word());
            mv8(a1 + o_subtype, lo_b(M68K.d[0]));
            mv8(a1 + o_status, m68k_rd8(a0 + o_status));
        }
        if (!dbra(D(1))) break;
        call_routine(S2_AllocateObject);
        made = f_eq();
    }
}

static void init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv32(a0 + o_mappings, Obj6C_MapUnc_28372);
    mv16(a0 + o_art_tile, 0x63F9);
    ori_m8(a0 + o_render_flags, 4);
    mv8(a0 + o_width_pixels, 0x10);
    mv8(a0 + o_priority, 4);
    call_routine(Adjust2PArtPointer);
    mv8(a0 + o_mapping_frame, 0);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    move_w(D(1), M68K.d[0]);
    lsr_w(D(0), 3);
    and_w(D(0), 0x1E);
    A[2] = Obj6C_Paths;
    A[2] += sext_w(m68k_rd16(A[2] + idx(M68K.d[0])));
    mv16(a0 + o_corner, next_word());
    mv32(a0 + o_path, A[2]);
    and_w(D(1), 0x0F);
    lsl_w(D(1), 2);
    mv8(a0 + o_corner, lo_b(M68K.d[1]));
    mv8(a0 + o_corner_step, 4);
    if (btst(m68k_rd8(a0 + o_status), 0)) {
        neg_m8(a0 + o_corner_step);
        next_corner();
    }
    goal(A[2]);
}

void abi_Obj6C(void)
{
    uint32_t t = indexed(Obj6C_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x028060:
        move_b(D(0), m68k_rd8(a0 + o_subtype));
        if (f_mi()) {
            init_group();
            return;
        }
        init();
        /* fall through */
    case 0x028168: main_routine(); break;
    default: call_routine(t); break;
    }
    if (out_of_range(A[0] + o_x_home)) jump_routine(S2_DeleteObject);
    else jump_routine(S2_DisplaySprite);
}
