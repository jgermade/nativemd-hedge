/*
 * plunger.c - Sonic 2's object 85: Casino Night's plungers, up and diagonal: held down with a
 * button, they shoot the players on them (s2disasm Obj85; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 2AB84-2B07E).
 */
#include "objops.h"

#define Obj85_Index             0x02ABCEu
#define Obj85_MapUnc_2B07E      0x02B07Eu
#define Obj85_MapUnc_2B0EC      0x02B0ECu
#define Ctrl_1_Held             W(0xF602)
#define Ctrl_2_Held             W(0xF606)

enum { m_frame = 0x0B, m_width = 0x0E, m_children = 0x0F, m_sub2_x = 0x10, m_sub2_frame = 0x15,
       o_x_home = 0x2E, o_wait = 0x32, o_flash = 0x33, o_y_home = 0x34, o_on = 0x36, o_pulled = 0x38,
       o_pressed = 0x3A };

/* The player at a1, whose bit in the status is d6, gets on: still and rolling */
static void sits(bool diagonal)
{
    uint32_t a0 = A[0], a1 = A[1];
    mv8(a1 + o_obj_control, 0x81);
    mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
    if (diagonal) {
        add_m16(a1 + o_x_pos, 0x13);
        mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
        sub_m16(a1 + o_y_pos, 0x13);
    }
    mv16(a1 + o_x_vel, 0);
    mv16(a1 + o_y_vel, 0);
    mv16(a1 + o_inertia, 0);
    bset_m8(a1 + o_status, 2);
    mv8(a1 + o_y_radius, 0x0E);
    mv8(a1 + o_x_radius, 7);
    mv8(a1 + o_anim, 2);
    addi_m8(A[2], 1);
}

static void get_on(bool diagonal)
{
    uint32_t a0 = A[0], a1 = A[1];
    if (tst16(Debug_placement_mode) != 0) return;
    tst16(a1 + o_y_vel);
    if (f_mi()) return;
    call_routine(S2_SolidObject_Always_SingleCharacter);
    if (!btst(m68k_rd8(a0 + o_status), M68K.d[6] & 7)) {
        if (!diagonal) return;
        move_b(D(0), M68K.d[6]);                    /* or touches its side */
        add_b(D(0), 2);
        if (!btst(m68k_rd8(a0 + o_status), M68K.d[0] & 7)) return;
        bset_m8(a0 + o_status, M68K.d[6] & 7);
    }
    sits(diagonal);
}

/* A button held: down a pixel every 4 frames, flashing faster and faster */
static void pull(uint16_t depth)
{
    uint32_t a0 = A[0];
    and_w(D(5), 0x7000);
    if (f_eq() || tst8(a0 + o_pressed) != 0) return;
    mv8(a0 + o_pressed, 1);
    subi_m8(a0 + o_wait, 1);
    if (f_mi()) {
        mv8(a0 + o_wait, 3);
        cmp_m16(a0 + o_pulled, depth);
        if (!f_eq()) add_m16(a0 + o_pulled, 1);
    }
    subi_m8(a0 + o_flash, 1);
    if (f_mi()) {
        move_w(D(0), m68k_rd16(a0 + o_pulled));
        sub_w(D(0), depth);
        neg_w(D(0));
        lsr_w(D(0), 1);
        mv8(a0 + o_flash, lo_b(M68K.d[0]));
        bchg_m8(a0 + m_frame, 2);
    } else {
        mv8(a0 + m_frame, 1);
    }
}

/* Let go: thrown by how far down it was */
static void shoot(bool diagonal)
{
    uint32_t a0 = A[0], a1 = A[1];
    mv8(A[2], 0);
    if (!bclr_m8(a0 + o_status, M68K.d[6] & 7)) {
        if (!diagonal) get_on(false);
        return;
    }
    move_w(D(0), m68k_rd16(a0 + o_pulled));
    add_w(D(0), diagonal ? 4 : 0x10);
    lsl_w(D(0), 7);
    if (diagonal) mv16(a1 + o_x_vel, lo_w(M68K.d[0]));
    neg_w(D(0));
    mv16(a1 + o_y_vel, lo_w(M68K.d[0]));
    if (!diagonal) mv16(a1 + o_x_vel, 0);
    mv16(a1 + o_inertia, 0x800);
    bset_m8(a1 + o_status, 1);
    bclr_m8(a1 + o_status, 3);
    if (diagonal) {
        tst8(a0 + o_subtype);
        if (f_mi()) {                               /* up a slope, running */
            neg_w(D(0));
            mv16(a1 + o_inertia, lo_w(M68K.d[0]));
            bclr_m8(a1 + o_status, 0);
            bclr_m8(a1 + o_status, 1);
            mv8(a1 + o_angle, 0xE0);
        }
    }
    mv8(a1 + o_routine, 2);
    mv8(a1 + o_obj_control, 0);
    move_w(D(0), 0xE2);
    call_routine(S2_PlaySound);
}

/* The player at a1, its state at a2: 0 off, 1 on, 2 shot; its buttons in d5 */
static void player(bool diagonal)
{
    uint32_t a0 = A[0], a1 = A[1];
    move_b(D(0), m68k_rd8(A[2]));
    if (f_eq()) {
        get_on(diagonal);
        return;
    }
    cmp_m8(a1 + o_routine, 4);
    if (!f_cs()) return;
    sub_b(D(0), 1);
    if (!f_eq()) {
        shoot(diagonal);
        return;
    }
    if (!on_screen(a1)) {
        bclr_m8(a0 + o_status, M68K.d[6] & 7);
        bset_m8(a1 + o_status, 1);
        bclr_m8(a1 + o_status, 3);
        mv8(a1 + o_routine, 2);
        mv8(a1 + o_obj_control, 0);
        mv8(A[2], 0);
        return;
    }
    pull(diagonal ? 0x1C : 0x20);
    if (diagonal) {
        move_w(D(0), m68k_rd16(a0 + o_x_pos));
        add_w(D(0), 0x13);
        mv16(a1 + o_x_pos, lo_w(M68K.d[0]));
    }
    move_w(D(0), m68k_rd16(a0 + o_y_pos));
    sub_w(D(0), diagonal ? 0x13 : 0x2E);
    mv16(a1 + o_y_pos, lo_w(M68K.d[0]));
}

static void plunger(bool diagonal)
{
    uint32_t a0 = A[0];
    mv8(a0 + o_pressed, 0);
    if (diagonal) {
        move_w(D(1), m68k_rd16(a0 + o_pulled));
        lsr_w(D(1), 1);
        move_w(D(0), m68k_rd16(a0 + o_x_home));
        sub_w(D(0), M68K.d[1]);
        mv16(a0 + o_x_pos, lo_w(M68K.d[0]));
        move_w(D(0), m68k_rd16(a0 + o_y_home));
        add_w(D(0), M68K.d[1]);
    } else {
        move_w(D(0), m68k_rd16(a0 + o_y_home));
        add_w(D(0), m68k_rd16(a0 + o_pulled));
    }
    mv16(a0 + o_y_pos, lo_w(M68K.d[0]));
    mv8(a0 + m_sub2_frame, 2);
    cmp_m16(a0 + o_pulled, 0x10);
    if (!f_cs()) mv8(a0 + m_sub2_frame, 3);
    move_w(D(1), 0x23);
    move_w(D(2), diagonal ? 8 : 0x20);
    move_w(D(3), diagonal ? 5 : 0x1D);
    move_w(D(4), m68k_rd16(a0 + o_x_pos));
    A[2] = a0 + o_on;
    A[1] = MainCharacter;
    move_w(D(5), m68k_rd16(Ctrl_1_Held));
    moveq(D(6), 3);
    uint32_t d1 = M68K.d[1], d2 = M68K.d[2], d3 = M68K.d[3], d4 = M68K.d[4];
    player(diagonal);
    M68K.d[1] = d1;
    M68K.d[2] = d2;
    M68K.d[3] = d3;
    M68K.d[4] = d4;
    A[1] = Sidekick;
    A[2] += 1;
    move_w(D(5), m68k_rd16(Ctrl_2_Held));
    moveq(D(6), 4);
    player(diagonal);
    if (tst16(a0 + o_on) == 0) {                    /* nobody: back up */
        mv8(a0 + m_frame, 1);
        sub_m16(a0 + o_pulled, 4);
        if (f_cs()) clr16(a0 + o_pulled);
        return;
    }
    if (tst16(a0 + o_pulled) == 0) return;
    moveq(D(0), 0);
    cmp_m8(a0 + o_on, 1);
    if (f_eq()) move_w(D(0), M68K.d[0] | m68k_rd16(Ctrl_1_Held));
    cmp_m8(a0 + o_on + 1, 1);
    if (f_eq()) move_w(D(0), M68K.d[0] | m68k_rd16(Ctrl_2_Held));
    and_w(D(0), 0x7000);
    if (f_eq()) mv16(a0 + o_on, 0x202);             /* no button: shoot */
}

/* The one child sprite, `below` pixels under it */
static void child(uint16_t below)
{
    uint32_t a0 = A[0];
    move_w(D(2), m68k_rd16(a0 + o_x_pos));
    move_w(D(3), m68k_rd16(a0 + o_y_pos));
    add_w(D(3), below);
    mv8(a0 + m_children, 1);
    A[2] = a0 + m_sub2_x;
    mv16(A[2], lo_w(M68K.d[2]));
    A[2] += 2;
    mv16(A[2], lo_w(M68K.d[3]));
    A[2] += 2;
    mv16(A[2], 2);
    A[2] += 2;
}

static void init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv32(a0 + o_mappings, Obj85_MapUnc_2B07E);
    mv16(a0 + o_art_tile, 0x422);
    if (tst8(a0 + o_subtype) != 0) {
        mv32(a0 + o_mappings, Obj85_MapUnc_2B0EC);
        mv16(a0 + o_art_tile, 0x402);
    }
    call_routine(Adjust2PArtPointer);
    mv8(a0 + o_render_flags, 4);
    bset_m8(a0 + o_render_flags, 6);
    mv8(a0 + m_frame, 1);
    if (tst8(a0 + o_subtype) != 0) {
        addi_m8(a0 + o_routine, 2);
        mv8(a0 + m_width, 0x20);
        mv8(a0 + o_width_pixels, 0x18);
        mv16(a0 + o_x_home, m68k_rd16(a0 + o_x_pos));
        mv16(a0 + o_y_home, m68k_rd16(a0 + o_y_pos));
        child(0);
        plunger(true);
        return;
    }
    mv8(a0 + m_width, 0x18);
    mv8(a0 + o_width_pixels, 0x18);
    mv16(a0 + o_y_home, m68k_rd16(a0 + o_y_pos));
    child(0x20);
    plunger(false);
}

void abi_Obj85(void)
{
    uint32_t t = indexed(Obj85_Index, A[0] + o_routine);
    switch (t) {
    case 0x02ABD4: init(); break;
    case 0x02AC84: plunger(false); break;
    case 0x02AE56: plunger(true); break;
    default: call_routine(t); break;
    }
    move_w(D(0), 0x200);
    if (tst16(Two_player_mode) == 0) {
        move_w(D(1), m68k_rd16(A[0] + o_x_pos));
        and_w(D(1), 0xFF80);
        sub_w(D(1), m68k_rd16(Camera_X_pos_coarse));
        cmp_w(M68K.d[1], 0x280);
        if (f_hi()) {
            clear_respawn();
            jump_routine(S2_DeleteObject);
            return;
        }
    }
    jump_routine(S2_DisplaySprite3);
}
