/*
 * tileplatforms.c - Sonic 2's moving solid blocks of Metropolis, Chemical Plant and Mystic Cave:
 * the ones that go when a player steps off (object 6A), the ones on the oscillation table
 * (6B), in circles (6E) and the big cog's teeth (70) (s2disasm Obj6A, Obj6B, Obj6E, Obj70;
 * REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 27AB0-27CDC, 27D6C-2800E, 283AC-2852C, 285C0-28786).
 */
#include "objops.h"

#define Obj65_Obj6A_Obj6B_MapUnc_26EC8 0x026EC8u
#define Obj6A_Index             0x027ABEu
#define Obj6A_Path              0x027CDCu
#define Obj6A_Path_MCZ          0x027CF4u
#define Obj6A_Path_MCZ_Flipped  0x027D12u
#define Obj6A_MapUnc_27D30      0x027D30u
#define Obj6B_Index             0x027D7Au
#define Obj6B_Properties        0x027D7Eu
#define Obj6B_Types             0x027E4Eu
#define Obj6B_MapUnc_2800E      0x02800Eu
#define Obj6E_Index             0x0283BAu
#define Obj6E_Properties        0x0283C0u
#define Obj6E_MapUnc_2852C      0x02852Cu
#define Obj70_Index             0x0285CEu
#define Obj70_Sizes             0x028706u
#define Obj70_Positions         0x028726u
#define Obj70_MapUnc_28786      0x028786u
#define Camera_Max_Y_pos        W(0xEECE)
#define Oscillating_Data        W(0xFE60)

enum { ZONE_MCZ = 0x0B, ZONE_CPZ = 0x0D };
enum { o_y_home = 0x30, o_x_home = 0x32, o_path = 0x2C, o_leg_time = 0x34, o_moving = 0x36, o_leg = 0x38,
       o_leg_wait = 0x3A, o_stood = 0x3C,
       o_x_home2 = 0x34, o_side = 0x2E, o_falling = 0x38, o_tooth = 0x34, o_step = 0x36 };

/* ---- Object 6A ---- */

/* The next leg of its path: x and y speeds, frames */
static void next_leg(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_leg));
    A[1] = m68k_rd32(a0 + o_path);
    A[1] += idx(M68K.d[0]);
    mv16(a0 + o_x_vel, m68k_rd16(A[1]));
    A[1] += 2;
    mv16(a0 + o_y_vel, m68k_rd16(A[1]));
    A[1] += 2;
    mv16(a0 + o_leg_time, m68k_rd16(A[1]));
    A[1] += 2;
    mv16(a0 + o_leg_wait, 7);
    mv8(a0 + o_moving, 0);
    addi_m8(a0 + o_leg, 6);
    cmp_m8(a0 + o_leg, 0x18);
    if (!f_cs()) mv8(a0 + o_leg, 0);
}

static void init_sub(void)
{
    uint32_t a0 = A[0], a1 = A[1];
    mv8(a1 + o_id, m68k_rd8(a0 + o_id));
    mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
    mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
    mv16(a1 + o_x_home, m68k_rd16(a0 + o_x_pos));
    mv16(a1 + o_y_home, m68k_rd16(a0 + o_y_pos));
    mv8(a1 + o_status, m68k_rd8(a0 + o_status));
}

/* Mystic Cave's group of three */
static void init_group(void)
{
    uint32_t a0 = A[0];
    call_routine(S2_AllocateObjectAfterCurrent);
    if (!f_eq()) return;
    init_sub();
    uint32_t a1 = A[1];
    add_m16(a1 + o_x_pos, 0x40);
    add_m16(a1 + o_y_pos, 0x40);
    mv8(a1 + o_subtype, 6);
    if (btst(m68k_rd8(a0 + o_status), 0)) mv8(a1 + o_subtype, 0x0C);
    call_routine(S2_AllocateObjectAfterCurrent);
    if (!f_eq()) return;
    init_sub();
    a1 = A[1];
    sub_m16(a1 + o_x_pos, 0x40);
    add_m16(a1 + o_y_pos, 0x40);
    mv8(a1 + o_subtype, 0x0C);
    if (btst(m68k_rd8(a0 + o_status), 0)) mv8(a1 + o_subtype, 6);
}

static void init6A(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv32(a0 + o_mappings, Obj65_Obj6A_Obj6B_MapUnc_26EC8);
    mv16(a0 + o_art_tile, 0x6000);
    ori_m8(a0 + o_render_flags, 4);
    mv8(a0 + o_priority, 4);
    mv8(a0 + o_width_pixels, 0x20);
    mv8(a0 + o_y_radius, 0x0C);
    mv32(a0 + o_path, Obj6A_Path);
    mv8(a0 + o_mapping_frame, 1);
    cmp_m8(Current_Zone, ZONE_MCZ);
    bool home = !f_eq();
    if (!home) {
        addi_m8(a0 + o_routine, 2);
        mv32(a0 + o_mappings, Obj6A_MapUnc_27D30);
        mv16(a0 + o_art_tile, 0x63D4);
        mv8(a0 + o_width_pixels, 0x20);
        mv8(a0 + o_y_radius, 0x20);
        mv32(a0 + o_path, Obj6A_Path_MCZ);
        if (btst(m68k_rd8(a0 + o_status), 0)) mv32(a0 + o_path, Obj6A_Path_MCZ_Flipped);
        mv8(a0 + o_mapping_frame, 0);
        cmp_m8(a0 + o_subtype, 0x18);
        home = f_eq();
        if (home) init_group();
    }
    if (home) {
        mv16(a0 + o_x_home, m68k_rd16(a0 + o_x_pos));
        mv16(a0 + o_y_home, m68k_rd16(a0 + o_y_pos));
    }
    call_routine(Adjust2PArtPointer);
    mv8(a0 + o_leg, m68k_rd8(a0 + o_subtype));
    next_leg();
}

/* Whoever stood on it is gone: it moves */
static void watch(unsigned bit)
{
    uint32_t a0 = A[0];
    if (btst(M68K.d[0], bit)) {
        mv8(a0 + o_stood, lo_b(M68K.d[0]));
    } else if (btst(M68K.d[1], bit)) {
        mv8(a0 + o_moving, 1);
        mv8(a0 + o_stood, 0);
    }
}

void abi_Obj6A(void)
{
    uint32_t t = indexed(Obj6A_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    if (t == 0x027AC4) {
        init6A();
        return;
    }
    if (t != 0x027BDE && t != 0x027C66) {
        jump_routine(t);
        return;
    }
    uint16_t x = m68k_rd16(a0 + o_x_pos);
    if (t == 0x027BDE && tst16(a0 + o_moving) == 0) {
        move_b(D(1), m68k_rd8(a0 + o_stood));
        move_b(D(0), m68k_rd8(a0 + o_status));
        bool gone = !btst(M68K.d[0], 3) && btst(M68K.d[1], 3);
        watch(3);
        if (!gone) watch(4);
    } else {
        call_routine(S2_ObjectMove);
        sub_m16(a0 + o_leg_time, 1);
        if (f_eq()) next_leg();
    }
    move_w(D(4), x);
    if (on_screen(a0)) solid_from(x);
    move_w(D(0), m68k_rd16(a0 + o_x_home));
    jump_routine(S2_MarkObjGone2);
}

/* ---- Object 6B ---- */

/* d1: the width of the movement; from the byte `osc` of the oscillation table */
static void oscillate(uint16_t width, uint32_t osc, uint32_t home, uint32_t pos)
{
    uint32_t a0 = A[0];
    move_w(D(1), width);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(Oscillating_Data + osc));
    if (btst(m68k_rd8(a0 + o_status), 0)) {
        neg_w(D(0));
        add_w(D(0), M68K.d[1]);
    }
    move_w(D(1), m68k_rd16(a0 + home));
    sub_w(D(1), M68K.d[0]);
    mv16(a0 + pos, lo_w(M68K.d[1]));
}

/* On a square's sides, one after another */
static void square(uint16_t radius, uint32_t osc, bool half)
{
    uint32_t a0 = A[0];
    move_w(D(1), radius);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(Oscillating_Data + osc));
    if (half) lsr_w(D(0), 1);
    move_w(D(3), m68k_rd16(Oscillating_Data + osc + 2));
    if (f_eq()) {
        addi_m8(a0 + o_side, 1);
        andi_m8(a0 + o_side, 3);
    }
    move_b(D(2), m68k_rd8(a0 + o_side));
    and_b(D(2), 3);
    if (f_eq()) {
        sub_w(D(0), M68K.d[1]);
        add_w(D(0), m68k_rd16(a0 + o_x_home2));
        mv16(a0 + o_x_pos, lo_w(M68K.d[0]));
        neg_w(D(1));
        add_w(D(1), m68k_rd16(a0 + o_y_home));
        mv16(a0 + o_y_pos, lo_w(M68K.d[1]));
        return;
    }
    sub_b(D(2), 1);
    if (f_eq()) {
        sub_w(D(1), 1);
        sub_w(D(0), M68K.d[1]);
        neg_w(D(0));
        add_w(D(0), m68k_rd16(a0 + o_y_home));
        mv16(a0 + o_y_pos, lo_w(M68K.d[0]));
        add_w(D(1), 1);
        add_w(D(1), m68k_rd16(a0 + o_x_home2));
        mv16(a0 + o_x_pos, lo_w(M68K.d[1]));
        return;
    }
    sub_b(D(2), 1);
    if (f_eq()) {
        sub_w(D(1), 1);
        sub_w(D(0), M68K.d[1]);
        neg_w(D(0));
        add_w(D(0), m68k_rd16(a0 + o_x_home2));
        mv16(a0 + o_x_pos, lo_w(M68K.d[0]));
        add_w(D(1), 1);
        add_w(D(1), m68k_rd16(a0 + o_y_home));
        mv16(a0 + o_y_pos, lo_w(M68K.d[1]));
        return;
    }
    sub_w(D(0), M68K.d[1]);
    add_w(D(0), m68k_rd16(a0 + o_y_home));
    mv16(a0 + o_y_pos, lo_w(M68K.d[0]));
    neg_w(D(1));
    add_w(D(1), m68k_rd16(a0 + o_x_home2));
    mv16(a0 + o_x_pos, lo_w(M68K.d[1]));
}

/* Stood on: the next type, which falls */
static void sinking(void)
{
    uint32_t a0 = A[0];
    move_b(D(0), m68k_rd8(Oscillating_Data));
    lsr_w(D(0), 1);
    add_w(D(0), m68k_rd16(a0 + o_y_home));
    mv16(a0 + o_y_pos, lo_w(M68K.d[0]));
    move_b(D(1), m68k_rd8(a0 + o_status));
    and_b(D(1), 0x18);
    if (!f_eq()) addi_m8(a0 + o_subtype, 1);
}

static void sink(void)
{
    uint32_t a0 = A[0];
    M68K.d[3] = m68k_rd32(a0 + o_y_pos);
    move_w(D(0), m68k_rd16(a0 + o_y_vel));
    ext_l(D(0));
    asl_l(D(0), 8);
    add_l(D(3), M68K.d[0]);
    mv32(a0 + o_y_pos, M68K.d[3]);
    add_m16(a0 + o_y_vel, 8);
    move_w(D(0), m68k_rd16(Camera_Max_Y_pos));
    add_w(D(0), 0xE0);
    cmp_w(M68K.d[0], m68k_rd16(a0 + o_y_pos));
    if (f_cs()) mv8(a0 + o_subtype, 0);
}

/* Stood on: down, faster to 2A8 and then slower, to a stop */
static void descend(void)
{
    uint32_t a0 = A[0];
    if (tst8(a0 + o_falling) == 0) {
        move_b(D(0), m68k_rd8(a0 + o_status));
        and_b(D(0), 0x18);
        if (f_eq()) return;
        mv8(a0 + o_falling, 8);
    }
    call_routine(S2_ObjectMove);
    andi_m16(a0 + o_y_pos, 0x7FF);
    cmp_m16(a0 + o_y_vel, 0x2A8);
    if (f_eq()) neg_m8(a0 + o_falling);
    move_b(D(1), m68k_rd8(a0 + o_falling));
    ext_w(D(1));
    add_m16(a0 + o_y_vel, lo_w(M68K.d[1]));
    if (f_eq()) clr8(a0 + o_subtype);
}

static void init6B(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv32(a0 + o_mappings, Obj65_Obj6A_Obj6B_MapUnc_26EC8);
    mv16(a0 + o_art_tile, 0x6000);
    cmp_m8(Current_Zone, ZONE_CPZ);
    if (f_eq()) {
        mv32(a0 + o_mappings, Obj6B_MapUnc_2800E);
        mv16(a0 + o_art_tile, 0x6418);
    }
    call_routine(Adjust2PArtPointer);
    mv8(a0 + o_render_flags, 4);
    mv8(a0 + o_priority, 3);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    lsr_w(D(0), 2);
    and_w(D(0), 0x1C);
    A[2] = Obj6B_Properties + idx(M68K.d[0]);
    mv8(a0 + o_width_pixels, m68k_rd8(A[2]));
    A[2] += 1;
    mv8(a0 + o_y_radius, m68k_rd8(A[2]));
    A[2] += 1;
    mv8(a0 + o_mapping_frame, m68k_rd8(A[2]));
    A[2] += 1;
    mv16(a0 + o_x_home2, m68k_rd16(a0 + o_x_pos));
    mv16(a0 + o_y_home, m68k_rd16(a0 + o_y_pos));
    mv8(a0 + o_side, m68k_rd8(a0 + o_status));
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    and_w(D(0), 0x0F);
    sub_w(D(0), 8);
    if (f_cs()) return;
    lsl_w(D(0), 2);
    A[2] = Oscillating_Data + 0x2A;
    A[2] += idx(M68K.d[0]);
    tst16(A[2]);
    if (f_mi()) bchg_m8(a0 + o_side, 0);
}

void abi_Obj6B(void)
{
    uint32_t t = indexed(Obj6B_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x027D86: init6B(); /* fall through */
    case 0x027E0E: {
        uint16_t x = m68k_rd16(a0 + o_x_pos);
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + o_subtype));
        and_w(D(0), 0x0F);
        add_w(D(0), M68K.d[0]);
        move_w(D(1), m68k_rd16(Obj6B_Types + idx(M68K.d[0])));
        uint32_t type = Obj6B_Types + idx(M68K.d[1]);
        switch (type) {
        case 0x027E66: break;
        case 0x027E68: oscillate(0x40, 8, o_x_home2, o_x_pos); break;
        case 0x027E74: oscillate(0x80, 0x1C, o_x_home2, o_x_pos); break;
        case 0x027E96: oscillate(0x40, 8, o_y_home, o_y_pos); break;
        case 0x027EA2: oscillate(0x80, 0x1C, o_y_home, o_y_pos); break;
        case 0x027EC4: sinking(); break;
        case 0x027EE2: sink(); break;
        case 0x027F10: descend(); break;
        case 0x027F4E: square(0x10, 0x28, true); break;
        case 0x027F60: square(0x30, 0x2C, false); break;
        case 0x027F70: square(0x50, 0x30, false); break;
        case 0x027F80: square(0x70, 0x34, false); break;
        default: call_routine(type); break;
        }
        move_w(D(4), x);
        if (on_screen(a0)) solid_from(x);
        move_w(D(0), m68k_rd16(a0 + o_x_home2));
        jump_routine(S2_MarkObjGone2);
        break;
    }
    default: jump_routine(t); break;
    }
}

/* ---- Object 6E ---- */

/* On a circle of the oscillation table, by the subtype's bits 0 and 1 */
static void circle(bool half)
{
    uint32_t a0 = A[0];
    for (unsigned n = 1; n <= 2; n++) {
        move_b(D(n), m68k_rd8(Oscillating_Data + 0x1C + 4 * n));
        if (half) lsr_b(D(n), 1);
        sub_b(D(n), half ? 0x1C : 0x38);
        ext_w(D(n));
    }
    if (btst(m68k_rd8(a0 + o_subtype), 0)) {
        neg_w(D(1));
        neg_w(D(2));
    }
    if (btst(m68k_rd8(a0 + o_subtype), 1)) {
        neg_w(D(1));
        uint32_t d1 = M68K.d[1];
        M68K.d[1] = M68K.d[2];
        M68K.d[2] = d1;
    }
    add_w(D(1), m68k_rd16(a0 + o_x_home2));
    mv16(a0 + o_x_pos, lo_w(M68K.d[1]));
    add_w(D(2), m68k_rd16(a0 + o_y_home));
    mv16(a0 + o_y_pos, lo_w(M68K.d[2]));
}

static void circling(bool wheel)
{
    uint32_t a0 = A[0];
    if (wheel) {
        circle(true);
    } else {
        uint16_t x = m68k_rd16(a0 + o_x_pos);
        circle(false);
        solid_from(x);
    }
    if (out_of_range(a0 + o_x_home2)) {
        clear_respawn();
        jump_routine(S2_DeleteObject);
    } else {
        jump_routine(S2_DisplaySprite);
    }
}

void abi_Obj6E(void)
{
    uint32_t t = indexed(Obj6E_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x0283C8:
        addi_m8(a0 + o_routine, 2);
        mv32(a0 + o_mappings, Obj6E_MapUnc_2852C);
        mv16(a0 + o_art_tile, 0x6000);
        call_routine(Adjust2PArtPointer);
        ori_m8(a0 + o_render_flags, 4);
        mv8(a0 + o_priority, 4);
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + o_subtype));
        lsr_w(D(0), 3);
        and_w(D(0), 0x0E);
        A[3] = Obj6E_Properties + idx(M68K.d[0]);
        mv8(a0 + o_width_pixels, m68k_rd8(A[3]));
        A[3] += 1;
        mv8(a0 + o_y_radius, m68k_rd8(A[3]));
        A[3] += 1;
        lsr_w(D(0), 1);
        mv8(a0 + o_mapping_frame, lo_b(M68K.d[0]));
        mv16(a0 + o_x_home2, m68k_rd16(a0 + o_x_pos));
        mv16(a0 + o_y_home, m68k_rd16(a0 + o_y_pos));
        cmp_b(M68K.d[0], 3);
        if (f_eq()) {
            addi_m8(a0 + o_routine, 2);
            mv16(a0 + o_art_tile, 0x63F0);
            call_routine(Adjust2PArtPointer);
            mv8(a0 + o_priority, 5);
            circling(true);
            break;
        }
        /* fall through */
    case 0x028432: circling(false); break;
    case 0x0284BC: circling(true); break;
    default: jump_routine(t); break;
    }
}

/* ---- Object 70 ---- */

static void init70(void)
{
    uint32_t a0 = A[0];
    moveq(D(1), 7);
    moveq(D(4), 0);
    A[2] = Obj70_Positions;
    A[1] = a0;
    move_w(D(2), m68k_rd16(a0 + o_x_pos));
    move_w(D(3), m68k_rd16(a0 + o_y_pos));
    bset_m8(a0 + o_status, 7);
    for (bool made = true;;) {
        if (made) {
            uint32_t a1 = A[1];
            mv8(a1 + o_id, m68k_rd8(a0 + o_id));
            addi_m8(a1 + o_routine, 2);
            mv32(a1 + o_mappings, Obj70_MapUnc_28786);
            mv16(a1 + o_art_tile, 0x6378);
            call_routine(Adjust2PArtPointer2);
            mv8(a1 + o_render_flags, 4);
            mv8(a1 + o_priority, 4);
            mv8(a1 + o_width_pixels, 0x10);
            mv16(a1 + o_x_home, lo_w(M68K.d[2]));
            mv16(a1 + o_y_home, lo_w(M68K.d[3]));
            move_b(D(0), m68k_rd8(A[2]));
            A[2] += 1;
            ext_w(D(0));
            add_w(D(0), M68K.d[2]);
            mv16(a1 + o_x_pos, lo_w(M68K.d[0]));
            move_b(D(0), m68k_rd8(A[2]));
            A[2] += 1;
            ext_w(D(0));
            add_w(D(0), M68K.d[3]);
            mv16(a1 + o_y_pos, lo_w(M68K.d[0]));
            mv8(a1 + o_mapping_frame, m68k_rd8(A[2]));
            A[2] += 1;
            mv16(a1 + o_tooth, lo_w(M68K.d[4]));
            add_w(D(4), 3);
            mv8(a1 + o_status, m68k_rd8(a0 + o_status));
        }
        if (!dbra(D(1))) break;
        call_routine(S2_AllocateObjectAfterCurrent);
        made = f_eq();
    }
}

/* Every 16 frames, the next of the 32 places */
static void turn(void)
{
    uint32_t a0 = A[0];
    move_w(D(1), m68k_rd16(a0 + o_step));
    if (btst(m68k_rd8(a0 + o_status), 0)) {
        sub_w(D(1), 0x18);
        if (f_cs()) {
            moveq(D(1), 0x48);
            sub_m16(a0 + o_tooth, 3);
            if (f_cs()) mv16(a0 + o_tooth, 0x15);
        }
    } else {
        add_w(D(1), 0x18);
        cmp_w(M68K.d[1], 0x60);
        if (!f_cs()) {
            moveq(D(1), 0);
            add_m16(a0 + o_tooth, 3);
            cmp_m16(a0 + o_tooth, 0x18);
            if (!f_cs()) mv16(a0 + o_tooth, 0);
        }
    }
    mv16(a0 + o_step, lo_w(M68K.d[1]));
    add_w(D(1), m68k_rd16(a0 + o_tooth));
    A[1] = Obj70_Positions + idx(M68K.d[1]);
    move_b(D(0), m68k_rd8(A[1]));
    A[1] += 1;
    ext_w(D(0));
    add_w(D(0), m68k_rd16(a0 + o_x_home));
    mv16(a0 + o_x_pos, lo_w(M68K.d[0]));
    move_b(D(0), m68k_rd8(A[1]));
    A[1] += 1;
    ext_w(D(0));
    add_w(D(0), m68k_rd16(a0 + o_y_home));
    mv16(a0 + o_y_pos, lo_w(M68K.d[0]));
    mv8(a0 + o_mapping_frame, m68k_rd8(A[1]));
    A[1] += 1;
}

void abi_Obj70(void)
{
    uint32_t t = indexed(Obj70_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x0285D2: init70(); /* fall through */
    case 0x028652: {
        uint16_t x = m68k_rd16(a0 + o_x_pos);
        move_b(D(0), m68k_rd8(Level_frame_counter + 1));
        move_b(D(1), M68K.d[0]);
        and_w(D(0), 0x0F);
        if (f_eq()) turn();
        move_b(D(0), m68k_rd8(a0 + o_mapping_frame));
        add_w(D(0), M68K.d[0]);
        and_w(D(0), 0x1E);
        moveq(D(1), 0);
        moveq(D(2), 0);
        move_b(D(1), m68k_rd8(Obj70_Sizes + idx(M68K.d[0])));
        move_b(D(2), m68k_rd8(Obj70_Sizes + 1 + idx(M68K.d[0])));
        move_w(D(3), M68K.d[2]);
        move_w(D(4), x);
        call_routine(S2_SolidObject);
        if (out_of_range(a0 + o_x_home)) jump_routine(S2_DeleteObject);
        else jump_routine(S2_DisplaySprite);
        break;
    }
    default: jump_routine(t); break;
    }
}
