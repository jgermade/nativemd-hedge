/*
 * grabber.c - Sonic 2's objects A7, A8, A9, AA and AB: Grabber, Chemical Plant's spider, its
 * legs, its box, its thread and an unused piece (s2disasm ObjA7-ObjAB; REV01). Going to and
 * fro until a player is under it, it comes down; a player its legs touch is held and carried
 * up until the player shakes loose (left and right, four times) or it explodes, blinking
 * faster and faster.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 38DBA-390BC, 390BC-391EC).
 */
#include "objops.h"

#define ObjA7_Index             0x038DC8u
#define ObjA7_Modes             0x038E46u
#define ObjA7_Children          0x0391E0u
#define Ani_objA7               0x039214u
#define ObjA8_Index             0x038F74u
#define word_38FDA              0x038FDAu
#define word_38FE0              0x038FE0u
#define ObjA9_Index             0x039040u
#define ObjAA_Index             0x039074u
#define ObjAB_Index             0x0390B0u
#define Object_Respawn_Table    W(0xFC00)

enum { o_timer = 0x2A, o_blink = 0x2A, o_blink_reset = 0x2B, o_down = 0x2C, o_parent = 0x2C,
       o_children = 0x2D, o_old_x_vel = 0x2E, o_grabbed = 0x30, o_shaking = 0x31, o_player = 0x32,
       o_ctrl = 0x34, o_last_dir = 0x36, o_shake_time = 0x37, o_shakes = 0x38, o_thread = 0x3A,
       o_legs = 0x3C, o_box = 0x3E, p_obj_control = 0x2A };

/* The player at a fallen from it */
static void let_go(uint32_t a)
{
    mv8(a + p_obj_control, 0);
    bset_m8(a + o_status, 1);
}

/* ObjA7_CheckExplode */
static void check_explode(void)
{
    uint32_t a0 = A[0];
    subi_m8(a0 + o_blink, 1);
    if (!f_eq()) return;
    mv8(a0 + o_blink, m68k_rd8(a0 + o_blink_reset));
    subi_m8(a0 + o_blink_reset, 1);
    if (!f_eq()) {
        bchg_m8(a0 + o_art_tile, 5);
        return;
    }
    mv8(a0 + o_id, 0x27);                           /* ObjA7_Poof */
    mv8(a0 + o_routine, 2);
    bset_m8(a0 + o_art_tile, 5);
    move_w(D(0), m68k_rd16(a0 + o_player));
    if (f_eq()) return;
    movea_w(2, lo_w(M68K.d[0]));
    let_go(A[2]);
    mv8(a0 + o_collision_flags, 0x0B);
}

/* loc_390BC: the held player's shaking */
static void shake(void)
{
    uint32_t a0 = A[0];
    movea_w(1, m68k_rd16(a0 + o_ctrl));
    move_w(D(0), m68k_rd16(A[1]));
    if (tst8(a0 + o_shaking) == 0) {
        and_b(D(0), 0x0C);
        if (f_eq()) return;
        st8(a0 + o_shaking);
        mv8(a0 + o_last_dir, lo_b(M68K.d[0]));
        return;
    }
    subi_m8(a0 + o_shake_time, 1);
    if (!f_eq()) {
        move_b(D(1), m68k_rd8(a0 + o_last_dir));
        and_b(D(0), 0x0C);
        if (f_eq()) return;
        cmp_b(M68K.d[0], M68K.d[1]);
        if (f_eq()) return;
        mv8(a0 + o_last_dir, lo_b(M68K.d[0]));
        addi_m8(a0 + o_shakes, 1);
        return;
    }
    cmp_m8(a0 + o_shakes, 4);
    if (!f_cs()) {
        mv8(a0 + o_routine_secondary, 0x0A);
        clr16(a0 + o_y_vel);
        clr8(a0 + o_collision_flags);
        movea_w(2, m68k_rd16(a0 + o_player));
        let_go(A[2]);
        mv8(A[2] + o_anim, 0);
        clr16(a0 + o_player);
    }
    mv8(a0 + o_shake_time, 0x20);
    clr8(a0 + o_shaking);
    clr8(a0 + o_shakes);
}

/* loc_38E52: to and fro */
static void patrol(void)
{
    call_routine(Obj_GetOrientationToPlayer);
    uint32_t a0 = A[0];
    add_w(D(2), 0x40);
    cmp_w(M68K.d[2], 0x80);
    if (f_cs()) {
        cmp_w(M68K.d[3], 0xFF80);
        if (f_hi()) {
            addi_m8(a0 + o_routine_secondary, 2);
            mv16(a0 + o_old_x_vel, m68k_rd16(a0 + o_x_vel));
            clr16(a0 + o_x_vel);
            mv8(a0 + o_down, 0x10);
            return;
        }
    }
    sub_m16(a0 + o_timer, 1);
    if (!f_mi()) return;
    mv16(a0 + o_timer, 0xFF);
    neg_m16(a0 + o_x_vel);
    bchg_m8(a0 + o_render_flags, 0);
    bchg_m8(a0 + o_status, 0);
}

/* loc_38EB4: down and up, until the legs have a player */
static void reach(void)
{
    uint32_t a0 = A[0];
    if (tst8(a0 + o_grabbed) == 0) {
        subi_m8(a0 + o_down, 1);
        if (f_eq()) {
            mv8(a0 + o_routine_secondary, 0);
            clr16(a0 + o_y_vel);
            mv16(a0 + o_x_vel, m68k_rd16(a0 + o_old_x_vel));
            mv8(a0 + o_mapping_frame, 0);
            return;
        }
        cmp_m8(a0 + o_down, 0x20);
        if (f_eq()) neg_m16(a0 + o_y_vel);
        animate(Ani_objA7);
        return;
    }
    addi_m8(a0 + o_routine_secondary, 2);           /* ObjA7_GrabCharacter */
    movea_w(1, m68k_rd16(a0 + o_player));
    mv8(A[1] + p_obj_control, 0x81);
    clr16(A[1] + o_x_vel);
    clr16(A[1] + o_y_vel);
    mv8(A[1] + o_anim, 0x0E);
    mv8(a0 + o_mapping_frame, 1);
    tst16(a0 + o_y_vel);
    if (!f_mi()) {
        neg_m16(a0 + o_y_vel);
        move_b(D(0), m68k_rd8(a0 + o_down));
        sub_b(D(0), 0x40);
        neg_w(D(0));
        add_b(D(0), 1);
        mv8(a0 + o_down, lo_b(M68K.d[0]));
    }
    mv8(a0 + o_blink, 1);
    mv8(a0 + o_blink_reset, 0x10);
    mv8(a0 + o_shake_time, 0x20);
}

/* loc_39182: displayed, or deleted out of the load range with its d + 1 children (a2) */
static void display(void)
{
    if (tst16(Two_player_mode) != 0 || !out_of_range(A[0] + o_x_pos)) {
        jump_routine(S2_DisplaySprite);
        return;
    }
    uint32_t a0 = A[0];
    A[3] = Object_Respawn_Table;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_respawn_index));
    if (!f_eq()) bclr_m8(A[3] + 2 + idx(M68K.d[0]), 7);
    if (tst8(a0 + o_grabbed) != 0) {
        movea_w(3, m68k_rd16(a0 + o_player));
        let_go(A[3]);
    }
    moveq(D(6), 0);
    move_b(D(6), m68k_rd8(a0 + o_children));
    do {
        movea_w(1, m68k_rd16(A[2]));
        A[2] += 2;
        call_routine(S2_DeleteObject2);
    } while (dbra(D(6)));
    jump_routine(S2_DeleteObject);
}

static void spider(void)
{
    uint32_t t = indexed(ObjA7_Modes, A[0] + o_routine_secondary);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x038E52: patrol(); break;
    case 0x038E9A:
        subi_m8(a0 + o_down, 1);
        if (f_mi()) {
            addi_m8(a0 + o_routine_secondary, 2);
            mv16(a0 + o_y_vel, 0x200);
            mv8(a0 + o_down, 0x40);
        }
        break;
    case 0x038EB4: reach(); break;
    case 0x038F3E:
        check_explode();
        shake();
        subi_m8(a0 + o_down, 1);
        if (f_eq()) {
            addi_m8(a0 + o_routine_secondary, 2);
            clr16(a0 + o_y_vel);
        }
        break;
    case 0x038F58:
        check_explode();
        shake();
        break;
    case 0x038F62: check_explode(); break;
    default: call_routine(t); break;
    }
    call_routine(S2_ObjectMove);
    moveq(D(0), 0);
    moveq(D(1), 0x10);
    a0 = A[0];
    movea_w(1, m68k_rd16(a0 + o_legs));
    call_routine(Obj_AlignChildXY);
    movea_w(1, m68k_rd16(a0 + o_box));
    mv16(A[1] + o_x_pos, m68k_rd16(a0 + o_x_pos));
    movea_w(1, m68k_rd16(a0 + o_thread));
    mv16(A[1] + o_x_pos, m68k_rd16(a0 + o_x_pos));
    A[2] = a0 + o_thread;
    display();
}

void abi_ObjA7(void)
{
    uint32_t t = indexed(ObjA7_Index, A[0] + o_routine);
    switch (t) {
    case 0x038DCC:
        call_routine(LoadSubObject);
        move_w(D(0), 0xFFC0);
        if (btst(m68k_rd8(A[0] + o_render_flags), 0)) neg_w(D(0));
        mv16(A[0] + o_x_vel, lo_w(M68K.d[0]));
        mv16(A[0] + o_timer, 0xFF);
        mv8(A[0] + o_children, 2);
        A[2] = ObjA7_Children;
        call_routine(LoadChildObject);
        A[2] = ObjA7_Children + 4;
        call_routine(LoadChildObject);
        A[2] = ObjA7_Children + 8;
        call_routine(LoadChildObject);
        break;
    case 0x038E0C: spider(); break;
    default: jump_routine(t); break;
    }
}

/* The parent to a1: false when it is no Grabber any more */
static bool parent(void)
{
    movea_w(1, m68k_rd16(A[0] + o_parent));
    cmp_m8(A[1] + o_id, 0xA7);
    return f_eq();
}

/* loc_38F88: a player touching the legs (collision_property) held */
static void legs(void)
{
    if (!parent()) {
        jump_routine(S2_DeleteObject);
        return;
    }
    call_routine(InheritParentXYFlip);
    uint32_t a0 = A[0];
    movea_w(1, m68k_rd16(a0 + o_parent));
    move_b(D(0), m68k_rd8(A[1] + o_mapping_frame));
    add_b(D(0), 3);
    mv8(a0 + o_mapping_frame, lo_b(M68K.d[0]));
    move_b(D(0), m68k_rd8(a0 + o_collision_property));
    if (!f_eq()) {
        clr8(a0 + o_collision_property);
        cmp_m8(A[1] + o_routine_secondary, 4);
        if (f_eq()) {
            and_b(D(0), 3);
            if (!f_eq()) {
                clr8(a0 + o_collision_flags);
                addi_m8(a0 + o_routine, 2);
                add_w(D(0), M68K.d[0]);
                st8(A[1] + o_grabbed);
                mv16(A[1] + o_player, m68k_rd16(word_38FDA + idx(M68K.d[0])));
                mv16(A[1] + o_ctrl, m68k_rd16(word_38FE0 + idx(M68K.d[0])));
            }
        }
    }
    jump_routine(S2_DisplaySprite);
}

/* loc_38FE8: the player with them */
static void hold(void)
{
    uint32_t a0 = A[0];
    movea_w(1, m68k_rd16(a0 + o_parent));
    move_w(D(0), m68k_rd16(A[1] + o_player));
    if (f_eq()) {
        addi_m8(a0 + o_routine, 2);
        jump_routine(S2_DisplaySprite);
        return;
    }
    movea_w(2, lo_w(M68K.d[0]));
    cmp_m8(A[1] + o_id, 0xA7);
    if (f_eq()) {
        mv16(A[2] + o_x_pos, m68k_rd16(a0 + o_x_pos));
        mv16(A[2] + o_y_pos, m68k_rd16(a0 + o_y_pos));
        jump_routine(S2_DisplaySprite);
        return;
    }
    let_go(A[2]);
    jump_routine(S2_DeleteObject);
}

void abi_ObjA8(void)
{
    uint32_t t = indexed(ObjA8_Index, A[0] + o_routine);
    switch (t) {
    case 0x038F7C:
        call_routine(LoadSubObject);
        mv8(A[0] + o_mapping_frame, 3);
        break;
    case 0x038F88: legs(); break;
    case 0x038FE8: hold(); break;
    case 0x039022: jump_routine(parent() ? S2_DisplaySprite : S2_DeleteObject); break;
    default: jump_routine(t); break;
    }
}

void abi_ObjA9(void)
{
    uint32_t t = indexed(ObjA9_Index, A[0] + o_routine);
    switch (t) {
    case 0x039044:
        call_routine(LoadSubObject);
        mv8(A[0] + o_mapping_frame, 2);
        sub_m16(A[0] + o_y_pos, 0x0C);
        break;
    case 0x039056: jump_routine(parent() ? S2_DisplaySprite : S2_DeleteObject); break;
    default: jump_routine(t); break;
    }
}

void abi_ObjAA(void)
{
    uint32_t t = indexed(ObjAA_Index, A[0] + o_routine);
    switch (t) {
    case 0x039078:
        call_routine(LoadSubObject);
        sub_m16(A[0] + o_y_pos, 8);
        break;
    case 0x039082:
        if (!parent()) {
            jump_routine(S2_DeleteObject);
            break;
        }
        move_w(D(0), m68k_rd16(A[1] + o_y_pos));    /* as long as Grabber is down */
        sub_w(D(0), m68k_rd16(A[0] + o_y_pos));
        if (!f_mi()) {
            lsr_w(D(0), 4);
            mv8(A[0] + o_mapping_frame, lo_b(M68K.d[0]));
        }
        jump_routine(S2_DisplaySprite);
        break;
    default: jump_routine(t); break;
    }
}

void abi_ObjAB(void)
{
    uint32_t t = indexed(ObjAB_Index, A[0] + o_routine);
    switch (t) {
    case 0x0390B4: jump_routine(LoadSubObject); break;
    case 0x0390B8: jump_routine(S2_MarkObjGone); break;
    default: jump_routine(t); break;
    }
}
