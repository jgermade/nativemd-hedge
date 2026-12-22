/*
 * drawbridge.c - Sonic 2's object 81: Mystic Cave's drawbridge (s2disasm Obj81; REV01,
 * fixBugs = 0). Init (upright, above or below its pivot by the flip; a second object of eight
 * logs, displayed only), the bridge up until its button (ButtonVine_Trigger) is pressed, then
 * turning ($100 a frame) with its logs placed along the angle until it lies flat, and solid
 * all along: a tall narrow box upright, a wide flat one otherwise. Deleted with its logs out
 * of range (not with two players).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 2A000-2A24E). The original keeps d4 / d5 on the stack
 * in the logs' loop; C locals here.
 */
#include "objops.h"

#define ButtonVine_Trigger              W(0xF7E0)
#define Obj81_Index                     0x02A020u
#define Obj81_MapUnc_2A24E              0x02A24Eu
#define JmpTo2_DisplaySprite3           0x02A260u
#define JmpTo26_DisplaySprite           0x02A266u
#define JmpTo41_DeleteObject            0x02A26Cu
#define JmpTo3_DeleteObject2            0x02A272u
#define JmpTo18_AllocateObjectAfterCurrent 0x02A278u
#define JmpTo45_Adjust2PArtPointer      0x02A27Eu
#define JmpTo9_CalcSine                 0x02A284u
#define JmpTo22_SolidObject             0x02A28Au

enum { o_base_x = 0x30, o_base_y = 0x32, o_turn = 0x34, o_moving = 0x36, o_logs = 0x3C,
       /* the multi-sprite object */
       m_width = 0x0E, m_children = 0x0F, m_height = 0x14, m_sub2 = 0x10, m_sub6_x = 0x28,
       m_sub6_y = 0x2A };

/* loc_2A1EA: the logs along the angle */
static void place_logs(void)
{
    uint32_t a0 = A[0];
    if (tst8(a0 + o_moving) == 0) return;
    moveq(D(0), 0);
    moveq(D(1), 0);
    move_b(D(0), m68k_rd8(a0 + o_angle));
    call_routine(JmpTo9_CalcSine);
    a0 = A[0];
    move_w(D(2), m68k_rd16(a0 + o_base_y));
    move_w(D(3), m68k_rd16(a0 + o_base_x));
    moveq(D(6), 0);
    A[1] = m68k_rd32(a0 + o_logs);
    move_b(D(6), m68k_rd8(A[1] + m_children));
    sub_w(D(6), 1);
    if (f_cs()) return;
    swap_l(D(0));
    swap_l(D(1));
    asr_l(D(0), 4);
    asr_l(D(1), 4);
    M68K.d[4] = M68K.d[0];
    M68K.d[5] = M68K.d[1];
    A[2] = A[1] + m_sub2;
    do {
        uint32_t d4 = M68K.d[4], d5 = M68K.d[5];
        swap_l(D(4));
        swap_l(D(5));
        add_w(D(4), M68K.d[2]);
        add_w(D(5), M68K.d[3]);
        m68k_wr16(A[2], lo_w(M68K.d[5]));
        m68k_wr16(A[2] + 2, lo_w(M68K.d[4]));
        M68K.d[4] = d4;
        M68K.d[5] = d5;
        add_l(D(4), M68K.d[0]);
        add_l(D(5), M68K.d[1]);
        A[2] += 6;
        M68K.d[6] = set_w(M68K.d[6], M68K.d[6] - 1);
    } while (lo_w(M68K.d[6]) != 0xFFFF);
    mv16(A[1] + o_x_pos, m68k_rd16(A[1] + m_sub6_x));
    mv16(A[1] + o_y_pos, m68k_rd16(A[1] + m_sub6_y));
}

/* loc_2A18A: solid, displayed or deleted */
static void solid(void)
{
    uint32_t a0 = A[0];
    move_w(D(1), 0x13);
    move_w(D(2), 0x40);
    move_w(D(3), 0x41);
    move_b(D(0), m68k_rd8(a0 + o_angle));
    bool upright = false;
    if (!f_eq()) {
        cmp_b(M68K.d[0], 0x40);
        upright = f_eq();
        if (!upright) {
            cmp_b(M68K.d[0], 0xC0);
            upright = !f_cs();
        }
    }
    if (!upright) {
        move_w(D(1), 0x4B);
        move_w(D(2), 8);
        move_w(D(3), 9);
    }
    move_w(D(4), m68k_rd16(a0 + o_x_pos));
    call_routine(JmpTo22_SolidObject);
    a0 = A[0];
    if (tst16(Two_player_mode) != 0 || !out_of_range(a0 + o_base_x)) {
        jump_routine(JmpTo26_DisplaySprite);
        return;
    }
    A[1] = m68k_rd32(a0 + o_logs);
    call_routine(JmpTo3_DeleteObject2);
    jump_routine(JmpTo41_DeleteObject);
}

/* Obj81_BridgeUp */
static void bridge_up(void)
{
    uint32_t a0 = A[0];
    A[2] = ButtonVine_Trigger;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    if (btst(m68k_rd8(A[2] + idx(M68K.d[0])), 0) && tst8(a0 + o_moving) == 0) {
        mv8(a0 + o_moving, 1);
        move_w(D(0), 0xE7);
        call_routine(S2_PlaySound2);
        a0 = A[0];
        cmp_m8(a0 + o_status, 0x81);
        if (f_eq()) {
            mv16(a0 + o_x_pos, m68k_rd16(a0 + o_base_x));
            sub_m16(a0 + o_x_pos, 0x48);
        }
    }
    if (tst8(a0 + o_moving) != 0) {
        move_w(D(1), 0x48);
        bool flat = tst8(a0 + o_angle) == 0;
        if (!flat) {
            cmp_m8(a0 + o_angle, 0x80);
            flat = f_eq();
            if (flat) neg_w(D(1));
        }
        if (flat) {                                 /* loc_2A154: down */
            mv16(a0 + o_y_pos, m68k_rd16(a0 + o_base_y));
            mv16(a0 + o_x_pos, m68k_rd16(a0 + o_base_x));
            add_m16(a0 + o_x_pos, lo_w(M68K.d[1]));
            mv8(a0 + o_width_pixels, 0x40);
            mv8(a0 + o_moving, 0);
            move_w(D(0), 0xE9);
            call_routine(S2_PlaySound);
            addi_m8(A[0] + o_routine, 2);
        } else {
            move_w(D(0), m68k_rd16(a0 + o_turn));
            add_m16(a0 + o_angle, lo_w(M68K.d[0]));
        }
    }
    place_logs();
    solid();
}

static void init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv32(a0 + o_mappings, Obj81_MapUnc_2A24E);
    mv16(a0 + o_art_tile, 0x643C);
    call_routine(JmpTo45_Adjust2PArtPointer);
    a0 = A[0];
    mv8(a0 + o_render_flags, 4);
    mv8(a0 + o_priority, 5);
    mv8(a0 + o_width_pixels, 8);
    ori_m8(a0 + o_status, 0x80);
    mv16(a0 + o_base_x, m68k_rd16(a0 + o_x_pos));
    mv16(a0 + o_base_y, m68k_rd16(a0 + o_y_pos));
    sub_m16(a0 + o_y_pos, 0x48);
    mv8(a0 + o_angle, 0xC0);
    moveq(D(4), -0x10);
    if (btst(m68k_rd8(a0 + o_status), 1)) {
        add_m16(a0 + o_y_pos, 0x90);
        mv8(a0 + o_angle, 0x40);
        neg_w(D(4));
    }
    move_w(D(1), 0x100);
    if (btst(m68k_rd8(a0 + o_status), 0)) neg_w(D(1));
    mv16(a0 + o_turn, lo_w(M68K.d[1]));
    call_routine(JmpTo18_AllocateObjectAfterCurrent);
    if (f_eq()) {
        a0 = A[0];
        uint32_t a1 = A[1];
        mv8(a1 + o_id, m68k_rd8(a0 + o_id));
        mv32(a1 + o_mappings, m68k_rd32(a0 + o_mappings));
        mv16(a1 + o_art_tile, m68k_rd16(a0 + o_art_tile));
        mv8(a1 + o_render_flags, 4);
        bset_m8(a1 + o_render_flags, 6);
        mv8(a1 + m_width, 0x40);
        move_w(D(2), m68k_rd16(a0 + o_base_x));
        move_w(D(3), m68k_rd16(a0 + o_base_y));
        moveq(D(1), 8);
        mv8(a1 + m_children, 8);
        sub_w(D(1), 1);
        A[2] = a1 + m_sub2;
        do {
            add_w(D(3), M68K.d[4]);
            m68k_wr16(A[2], lo_w(M68K.d[2]));
            m68k_wr16(A[2] + 2, lo_w(M68K.d[3]));
            m68k_wr16(A[2] + 4, 1);
            A[2] += 6;
            M68K.d[1] = set_w(M68K.d[1], M68K.d[1] - 1);
        } while (lo_w(M68K.d[1]) != 0xFFFF);
        mv16(a1 + o_x_pos, m68k_rd16(a1 + m_sub6_x));
        mv16(a1 + o_y_pos, m68k_rd16(a1 + m_sub6_y));
        mv32(a0 + o_logs, a1);
        mv8(a1 + m_height, 0x40);
        bset_m8(a1 + o_render_flags, 4);
    }
    bridge_up();
}

void abi_Obj81(void)
{
    if (btst(m68k_rd8(A[0] + o_render_flags), 6)) {     /* the logs */
        move_w(D(0), 0x280);
        jump_routine(JmpTo2_DisplaySprite3);
        return;
    }
    uint32_t t = indexed(Obj81_Index, A[0] + o_routine);
    switch (t) {
    case 0x02A026: init(); break;
    case 0x02A0FE: bridge_up(); break;
    case 0x02A18A: solid(); break;
    default: jump_routine(t); break;
    }
}
