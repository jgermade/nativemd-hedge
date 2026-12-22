/*
 * breakplating.c - Sonic 2's objects C1 and C2: Wing Fortress' plating a player hangs from
 * until it breaks, and the rivet that opens the ship when burst (s2disasm ObjC1 / ObjC2;
 * REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 3C0AC-3C276, 3C328-3C3B8).
 */
#include "objops.h"

#define ObjC1_Index             0x03C0BAu
#define Ani_objC1               0x03C1D6u
#define ObjC1_BreakTimes        0x03C1E0u
#define ObjC1_Positions         0x03C1E4u
#define ObjC2_Index             0x03C336u
#define Ctrl_1_Held             W(0xF604)
#define Ctrl_1_Press_Logical    W(0xF603)
#define WindTunnel_holding_flag W(0xF7C9)
#define Camera_Min_X_pos        W(0xEEC8)
#define Screen_redraw_flag      W(0xF72C)
#define Level_Layout            W(0x8000)

enum { o_time = 0x30, o_holding = 0x32, o_break_time = 0x3F, o_old_anim = 0x30 };

/* loc_3C1F4: the four pieces, this object the first */
static void make_pieces(void)
{
    uint32_t a0 = A[0];
    move_w(D(2), m68k_rd16(a0 + o_x_pos));
    move_w(D(3), m68k_rd16(a0 + o_y_pos));
    move_b(D(4), m68k_rd8(a0 + o_priority));
    sub_b(D(4), 1);
    moveq(D(1), 3);
    A[1] = a0;
    do {
        uint32_t a1 = A[1];
        mv8(a1 + o_routine, 4);
        mv8(a1 + o_id, m68k_rd8(a0 + o_id));
        mv32(a1 + o_mappings, m68k_rd32(a0 + o_mappings));
        mv16(a1 + o_art_tile, m68k_rd16(a0 + o_art_tile));
        mv8(a1 + o_render_flags, 0x84);
        mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
        mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
        move_w(D(0), m68k_rd16(A[4]));
        add_w(D(0), M68K.d[2]);
        mv16(a1 + o_x_pos, lo_w(M68K.d[0]));
        move_w(D(0), m68k_rd16(A[4] + 2));
        A[4] += 4;
        add_w(D(0), M68K.d[3]);
        mv16(a1 + o_y_pos, lo_w(M68K.d[0]));
        mv8(a1 + o_priority, lo_b(M68K.d[4]));
        mv8(a1 + o_width_pixels, 0x10);
        mv8(a1 + o_mapping_frame, 1);
        mv16(a1 + o_x_vel, 0xFC00);
        mv16(a1 + o_y_vel, 0);
        mv8(a1 + o_break_time, m68k_rd8(A[2]));
        A[2] += 1;
        if (!dbra(D(1))) break;
        call_routine(S2_AllocateObjectAfterCurrent);
    } while (f_eq());
    move_w(D(0), 0xCB);
    call_routine(S2_PlaySound);
}

static void fall_off(void)
{
    uint32_t a0 = A[0];
    if (tst8(a0 + o_break_time) != 0) {
        subi_m8(a0 + o_break_time, 1);
    } else {
        call_routine(S2_ObjectMove);
        add_m16(a0 + o_y_vel, 8);
        animate(Ani_objC1);
    }
    display_on_screen();
}

/* Sonic hanging from it, up and down: true when it breaks or he lets go */
static bool hang(void)
{
    uint32_t a0 = A[0];
    if (tst16(a0 + o_time) != 0) {
        sub_m16(a0 + o_time, 1);
        if (f_eq()) return true;
    }
    A[1] = MainCharacter;
    uint32_t a1 = A[1];
    move_w(D(0), m68k_rd16(a0 + o_y_pos));
    sub_w(D(0), 0x18);
    if (btst(m68k_rd8(Ctrl_1_Held), 0)) {
        sub_m16(a1 + o_y_pos, 1);
        cmp_w(M68K.d[0], m68k_rd16(a1 + o_y_pos));
        if (!f_cs()) mv16(a1 + o_y_pos, lo_w(M68K.d[0]));
    }
    add_w(D(0), 0x30);
    if (btst(m68k_rd8(Ctrl_1_Held), 1)) {
        add_m16(a1 + o_y_pos, 1);
        cmp_w(M68K.d[0], m68k_rd16(a1 + o_y_pos));
        if (f_cs()) mv16(a1 + o_y_pos, lo_w(M68K.d[0]));
    }
    move_b(D(0), m68k_rd8(Ctrl_1_Press_Logical));
    and_w(D(0), 0x70);
    return !f_eq();
}

static void grab(void)
{
    uint32_t a0 = A[0];
    if (tst8(a0 + o_collision_property) == 0) return;
    A[1] = MainCharacter;
    uint32_t a1 = A[1];
    move_w(D(0), m68k_rd16(a0 + o_x_pos));
    sub_w(D(0), 0x14);
    cmp_w(M68K.d[0], m68k_rd16(a1 + o_x_pos));
    if (!f_cs()) return;
    clr8(a0 + o_collision_property);
    cmp_m8(a1 + o_routine, 4);
    if (!f_cs()) return;
    clr16(a1 + o_x_vel);
    clr16(a1 + o_y_vel);
    move_w(D(0), m68k_rd16(a0 + o_x_pos));
    sub_w(D(0), 0x14);
    mv16(a1 + o_x_pos, lo_w(M68K.d[0]));
    bset_m8(a1 + o_status, 0);
    mv8(a1 + o_anim, 0x11);
    mv8(MainCharacter + o_obj_control, 1);
    mv8(WindTunnel_holding_flag, 1);
    mv8(a0 + o_holding, 1);
}

static void plating(void)
{
    uint32_t a0 = A[0];
    if (tst8(a0 + o_holding) == 0) {
        grab();
    } else if (hang()) {                            /* ObjC1_Release */
        clr8(a0 + o_collision_flags);
        clr8(MainCharacter + o_obj_control);
        clr8(WindTunnel_holding_flag);
        clr8(a0 + o_holding);
        A[4] = ObjC1_Positions;
        A[2] = ObjC1_BreakTimes;
        make_pieces();
        fall_off();
        return;
    }
    jump_routine(S2_MarkObjGone);
}

void abi_ObjC1(void)
{
    uint32_t t = indexed(ObjC1_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x03C0C0:
        move_w(D(0), 0x88);
        call_routine(LoadSubObject_Part2);
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + o_subtype));
        mulu_w(D(0), 0x3C);
        mv16(a0 + o_time, lo_w(M68K.d[0]));
        plating();
        break;
    case 0x03C0D6: plating(); break;
    case 0x03C1AA: fall_off(); break;
    default: jump_routine(t); break;
    }
}

void abi_ObjC2(void)
{
    uint32_t t = indexed(ObjC2_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x03C33A: jump_routine(LoadSubObject); return;
    case 0x03C33E: break;
    default: jump_routine(t); return;
    }
    mv8(a0 + o_old_anim, m68k_rd8(MainCharacter + o_anim));
    uint16_t x = m68k_rd16(a0 + o_x_pos);
    move_w(D(1), 0x1B);
    move_w(D(2), 8);
    move_w(D(3), 9);
    move_w(D(4), x);
    call_routine(S2_SolidObject);
    if (btst(m68k_rd8(a0 + o_status), 3)) {
        cmp_m8(a0 + o_old_anim, 2);
        if (f_eq()) {                               /* ObjC2_Bust: and the ship's layout */
            mv16(Camera_Min_X_pos, 0x2880);
            bclr_m8(a0 + o_status, 3);
            mv8(a0 + o_id, 0x27);
            mv8(a0 + o_routine, 2);
            bset_m8(MainCharacter + o_status, 1);
            bclr_m8(MainCharacter + o_status, 3);
            A[1] = Level_Layout + 0x850;
            mv32(A[1], 0x8A707172);
            mv16(A[1] + 4, 0x7374);
            A[1] = Level_Layout + 0x950;
            mv32(A[1], 0x6E787978);
            mv16(A[1] + 4, 0x787A);
            A[1] += 6;
            mv8(Screen_redraw_flag, 1);
        }
    }
    jump_routine(S2_MarkObjGone);
}
