/*
 * leaves.c - Sonic 2's object 2C: Aquatic Ruin's leaves (s2disasm Obj2C; REV01). An invisible
 * area by its subtype: touched by a player at speed ($200 or more either way) it throws four
 * leaves, and again every 16 frames while touched; the leaves fall swinging by the sine of
 * their angle until off screen.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 26104-26350).
 */
#include "objops.h"

#define Obj2C_Index             0x026112u
#define Obj2C_CollisionFlags    0x026118u
#define Obj2C_Speeds            0x026286u
#define Obj2C_MapUnc_2631E      0x02631Eu
#define Obj31_MapUnc_20E74      0x020E74u

enum { o_since = 0x2E, o_leaf_x = 0x30, o_leaf_y = 0x34, o_swing = 0x38 };

/* Obj2C_CreateLeaves: from the player at a2 */
static void create(void)
{
    move_w(D(0), m68k_rd16(A[2] + o_x_vel));
    if (f_mi()) neg_w(D(0));
    cmp_w(M68K.d[0], 0x200);
    if (f_cs()) {
        move_w(D(0), m68k_rd16(A[2] + o_y_vel));
        if (f_mi()) neg_w(D(0));
        cmp_w(M68K.d[0], 0x200);
        if (f_cs()) {
            clr16(A[0] + o_since);
            return;
        }
    }
    A[3] = Obj2C_Speeds;
    moveq(D(6), 3);
    do {
        call_routine(S2_AllocateObject);
        if (!f_eq()) continue;
        mv8(A[1] + o_id, 0x2C);
        mv8(A[1] + o_routine, 4);
        mv16(A[1] + o_x_pos, m68k_rd16(A[2] + o_x_pos));
        mv16(A[1] + o_y_pos, m68k_rd16(A[2] + o_y_pos));
        call_routine(S2_RandomNumber);
        uint32_t a1 = A[1];
        and_w(D(0), 0x0F);
        sub_w(D(0), 8);
        add_m16(a1 + o_x_pos, lo_w(M68K.d[0]));
        swap_l(D(0));
        and_w(D(0), 0x0F);
        sub_w(D(0), 8);
        add_m16(a1 + o_y_pos, lo_w(M68K.d[0]));
        mv16(a1 + o_x_vel, m68k_rd16(A[3]));
        mv16(a1 + o_y_vel, m68k_rd16(A[3] + 2));
        A[3] += 4;
        if (btst(m68k_rd8(A[2] + o_status), 0)) neg_m16(a1 + o_x_vel);
        mv16(a1 + o_leaf_x, m68k_rd16(a1 + o_x_pos));
        mv16(a1 + o_leaf_y, m68k_rd16(a1 + o_y_pos));
        and_b(D(0), 1);
        mv8(a1 + o_mapping_frame, lo_b(M68K.d[0]));
        mv32(a1 + o_mappings, Obj2C_MapUnc_2631E);
        mv16(a1 + o_art_tile, 0xE410);
        mv8(a1 + o_render_flags, 0x84);
        mv8(a1 + o_width_pixels, 8);
        mv8(a1 + o_priority, 1);
        mv8(a1 + o_swing, 4);
        mv8(A[0] + o_angle, lo_b(M68K.d[1]));
    } while (dbra(D(6)));
    move_w(D(0), 0xE5);
    jump_routine(S2_PlaySound);
}

/* The player at p, its touch bit; the frame count kept after the first leaves */
static void touched(uint32_t p, unsigned bit)
{
    A[2] = p;
    if (!bclr_m8(A[0] + o_collision_property, bit)) return;
    create();
    if (tst16(A[0] + o_since) == 0) mv16(A[0] + o_since, m68k_rd16(Level_frame_counter));
}

static void area(void)
{
    uint32_t a0 = A[0];
    if (out_of_range(a0 + o_x_pos)) {
        jump_routine(S2_DeleteObject);
        return;
    }
    move_b(D(0), m68k_rd8(a0 + o_collision_property));
    if (f_eq()) {
        clr16(a0 + o_since);
        return;
    }
    move_w(D(0), m68k_rd16(a0 + o_since));
    bool first = f_eq();
    if (!first) {
        add_b(D(0), m68k_rd8(Level_frame_counter + 1));
        and_w(D(0), 0x0F);
        first = f_eq();
    }
    if (first) {
        touched(MainCharacter, 0);
    } else {
        add_w(D(0), 8);
        and_w(D(0), 0x0F);
        if (f_eq()) touched(Sidekick, 1);
    }
    clr8(A[0] + o_collision_property);
}

static void init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    mv8(a0 + o_collision_flags, m68k_rd8(Obj2C_CollisionFlags + idx(M68K.d[0])));
    mv32(a0 + o_mappings, Obj31_MapUnc_20E74);
    mv16(a0 + o_art_tile, 0x8680);
    mv8(a0 + o_render_flags, 0x84);
    mv8(a0 + o_width_pixels, 0x80);
    mv8(a0 + o_priority, 4);
    mv8(a0 + o_mapping_frame, m68k_rd8(a0 + o_subtype));
    area();
}

static void leaf(void)
{
    uint32_t a0 = A[0];
    move_b(D(0), m68k_rd8(a0 + o_swing));
    addi_m8(a0 + o_angle, lo_b(M68K.d[0]));
    add_b(D(0), m68k_rd8(W(0xFE0F)));
    and_w(D(0), 0x1F);
    if (f_eq()) {
        add_b(D(0), M68K.d[7]);
        and_b(D(0), 1);
        if (!f_eq()) neg_m8(a0 + o_swing);
    }
    move_by_speed(a0 + o_leaf_x, a0 + o_leaf_y, a0 + o_x_vel);
    swap_l(D(2));
    and_w(D(3), 3);
    add_w(D(3), 4);
    add_m16(a0 + o_y_vel, lo_w(M68K.d[3]));
    move_b(D(0), m68k_rd8(a0 + o_angle));
    call_routine(S2_CalcSine);
    a0 = A[0];
    asr_w(D(0), 6);
    add_w(D(0), m68k_rd16(a0 + o_leaf_x));
    mv16(a0 + o_x_pos, lo_w(M68K.d[0]));
    asr_w(D(1), 6);
    add_w(D(1), m68k_rd16(a0 + o_leaf_y));
    mv16(a0 + o_y_pos, lo_w(M68K.d[1]));
    subi_m8(a0 + o_anim_frame_duration, 1);
    if (f_mi()) {
        mv8(a0 + o_anim_frame_duration, 0x0B);
        bchg_m8(a0 + o_mapping_frame, 1);
    }
    display_on_screen();
}

void abi_Obj2C(void)
{
    uint32_t t = indexed(Obj2C_Index, A[0] + o_routine);
    switch (t) {
    case 0x02611C: init(); break;
    case 0x026152: area(); break;
    case 0x026296: leaf(); break;
    default: jump_routine(t); break;
    }
}
