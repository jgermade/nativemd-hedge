/*
 * eggprison.c - Sonic 2's object 3E: the capsule at each zone's end: its body, its button, its
 * lock and the animals' maker (s2disasm Obj3E; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 3F1E4-3F436, 3F548-3F554).
 */
#include "objops.h"

#define Obj3E_Index             0x03F1F2u
#define Obj3E_ObjLoadData       0x03F1FEu
#define Obj3E_States            0x03F2AEu
#define Ani_obj3E               0x03F428u
#define Obj3E_MapUnc_3F436      0x03F436u
#define Update_HUD_timer        W(0xFE1E)
#define Dynamic_Object_RAM_10   W(0xB400)

enum { o_time = 0x1E, o_y_home = 0x30, o_pressed = 0x32, o_wait = 0x34, o_delay = 0x36, o_parts = 0x38,
       o_lock = 0x3A, o_maker = 0x3C, o_from_boss = 0x38 };

static void init(void)
{
    uint32_t a0 = A[0];
    A[1] = a0;
    A[3] = a0 + o_parts;
    A[2] = Obj3E_ObjLoadData;
    moveq(D(1), 3);
    bool first = true;
    do {
        if (!first) {
            call_routine(S2_AllocateObject);
            if (!f_eq()) continue;
            mv16(A[3], (uint16_t)A[1]);
            A[3] += 2;
        }
        first = false;
        uint32_t a1 = A[1];
        mv8(a1 + o_id, m68k_rd8(a0 + o_id));
        mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
        mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
        mv16(a1 + o_y_home, m68k_rd16(a0 + o_y_pos));
        mv32(a1 + o_mappings, Obj3E_MapUnc_3F436);
        mv16(a1 + o_art_tile, 0x2680);
        mv8(a1 + o_render_flags, 0x84);
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(A[2]));
        A[2] += 1;
        sub_m16(a1 + o_y_pos, lo_w(M68K.d[0]));
        mv16(a1 + o_y_home, m68k_rd16(a1 + o_y_pos));
        static const uint8_t fields[4] = { o_routine, o_width_pixels, o_priority, o_mapping_frame };
        for (int i = 0; i < 4; i++) {
            mv8(a1 + fields[i], m68k_rd8(A[2]));
            A[2] += 1;
        }
    } while (dbra(D(1)));
}

/* The button pressed: an explosion, and the lock flies off */
static void unlock(void)
{
    uint32_t a0 = A[0];
    movea_w(1, m68k_rd16(a0 + o_parts));
    if (tst16(A[1] + o_pressed) == 0) return;
    movea_w(2, m68k_rd16(a0 + o_lock));
    uint32_t a2 = A[2];
    call_routine(S2_AllocateObject);
    if (f_eq()) {
        uint32_t a1 = A[1];
        mv8(a1 + o_id, 0x27);
        addi_m8(a1 + o_routine, 2);
        mv16(a1 + o_x_pos, m68k_rd16(a2 + o_x_pos));
        mv16(a1 + o_y_pos, m68k_rd16(a2 + o_y_pos));
    }
    mv16(a2 + o_y_vel, 0xFC00);
    mv16(a2 + o_x_vel, 0x800);
    addi_m8(a2 + o_routine_secondary, 2);
    mv16(a0 + o_wait, 0x1D);
    addi_m8(a0 + o_routine_secondary, 2);
}

/* Then it opens: eight animals, and the maker's turn */
static void open(void)
{
    uint32_t a0 = A[0];
    sub_m16(a0 + o_wait, 1);
    if (!f_mi()) return;
    mv8(a0 + o_anim, 1);
    moveq(D(6), 7);
    move_w(D(5), 0x9A);
    moveq(D(4), -0x1C);
    do {
        call_routine(S2_AllocateObject);
        if (!f_eq()) break;
        uint32_t a1 = A[1];
        mv8(a1 + o_id, 0x28);
        mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
        mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
        add_m16(a1 + o_x_pos, lo_w(M68K.d[4]));
        mv8(a1 + o_from_boss, 1);
        add_w(D(4), 7);
        mv16(a1 + o_delay, lo_w(M68K.d[5]));
        sub_w(D(5), 8);
    } while (dbra(D(6)));
    movea_w(2, m68k_rd16(a0 + o_maker));
    mv16(A[2] + o_time, 0xB4);
    addi_m8(A[2] + o_routine_secondary, 2);
    addi_m8(a0 + o_routine_secondary, 2);
}

static void body(void)
{
    uint32_t a0 = A[0];
    uint32_t t = indexed(Obj3E_States, a0 + o_routine_secondary);
    switch (t) {
    case 0x03F2B4: unlock(); break;
    case 0x03F2FC: open(); break;
    case 0x03F352: break;
    default: call_routine(t); break;
    }
    move_w(D(1), 0x2B);
    move_w(D(2), 0x18);
    move_w(D(3), 0x18);
    move_w(D(4), m68k_rd16(a0 + o_x_pos));
    call_routine(S2_SolidObject);
    animate(Ani_obj3E);
    jump_routine(S2_MarkObjGone);
}

static void button(void)
{
    uint32_t a0 = A[0];
    move_w(D(1), 0x1B);
    move_w(D(2), 8);
    move_w(D(3), 8);
    move_w(D(4), m68k_rd16(a0 + o_x_pos));
    call_routine(S2_SolidObject);
    mv16(a0 + o_y_pos, m68k_rd16(a0 + o_y_home));
    move_b(D(0), m68k_rd8(a0 + o_status));
    and_b(D(0), 0x18);
    if (!f_eq()) {
        add_m16(a0 + o_y_pos, 8);
        clr8(Update_HUD_timer);
        mv16(a0 + o_pressed, 1);
    }
    jump_routine(S2_MarkObjGone);
}

/* An animal every 8 frames */
static void make_animals(void)
{
    uint32_t a0 = A[0];
    if (tst8(a0 + o_routine_secondary) == 0) return;
    move_b(D(0), m68k_rd8(Vint_runcount_low));
    and_b(D(0), 7);
    if (f_eq()) {
        call_routine(S2_AllocateObject);
        if (f_eq()) {
            uint32_t a1 = A[1];
            mv8(a1 + o_id, 0x28);
            mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
            mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
            call_routine(S2_RandomNumber);
            and_w(D(0), 0x1F);
            sub_w(D(0), 6);
            tst_w(M68K.d[1]);
            if (f_mi()) neg_w(D(0));
            add_m16(a1 + o_x_pos, lo_w(M68K.d[0]));
            mv8(a1 + o_from_boss, 1);
            mv16(a1 + o_delay, 0x0C);
        }
    }
    sub_m16(a0 + o_time, 1);
    if (!f_eq()) return;
    addi_m8(a0 + o_routine, 2);
    mv16(a0 + o_time, 0xB4);
}

/* With no animal left, the act's end */
static void wait_animals(void)
{
    moveq(D(0), 0x6F);
    moveq(D(1), 0x28);
    A[1] = Dynamic_Object_RAM_10;
    do {
        cmp_b(M68K.d[1], m68k_rd8(A[1]));
        if (f_eq()) return;
        A[1] += 0x40;
    } while (dbra(D(0)));
    call_routine(S2_Load_EndOfAct);
    jump_routine(S2_DeleteObject);
}

void abi_Obj3E(void)
{
    uint32_t t = indexed(Obj3E_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x03F212: init(); break;
    case 0x03F278: body(); break;
    case 0x03F354: button(); break;
    case 0x03F38E:                                  /* the lock */
        if (tst8(a0 + o_routine_secondary) != 0) {
            if (!on_screen(a0)) {
                jump_routine(S2_DeleteObject);
                break;
            }
            call_routine(S2_ObjectMoveAndFall);
        }
        jump_routine(S2_MarkObjGone);
        break;
    case 0x03F3A8: make_animals(); break;
    case 0x03F406: wait_animals(); break;
    default: jump_routine(t); break;
    }
}
