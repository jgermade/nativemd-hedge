/*
 * crawlton.c - Sonic 2's object 9E: Crawlton, Mystic Cave's snake (s2disasm Obj9E; REV01).
 * The head: Init (with its body), waiting for a player within $80 pixels each way, aiming,
 * darting out and back. The body, a second object of seven pieces, each moving with the head
 * while its time has not come to stop.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 37E16-37FE8).
 */
#include "objops.h"

#define Obj9E_Index             0x037E24u

enum { o_next = 0x39, o_timer = 0x3A, o_mode = 0x3B, o_parent = 0x3E, m_width = 0x0E,
       m_children = 0x0F, m_sub2 = 0x10, m_height = 0x14 };

static void init(void)
{
    call_routine(LoadSubObject);
    mv8(A[0] + o_y_radius, 0x80);
    addi_m8(A[0] + o_mode, 2);
    call_routine(S2_AllocateObject);
    if (!f_eq()) return;
    uint32_t a0 = A[0], a1 = A[1];
    mv8(a1 + o_id, 0x9E);
    mv8(a1 + o_render_flags, m68k_rd8(a0 + o_render_flags));
    bset_m8(a1 + o_render_flags, 6);
    mv32(a1 + o_mappings, m68k_rd32(a0 + o_mappings));
    mv16(a1 + o_art_tile, m68k_rd16(a0 + o_art_tile));
    mv8(a1 + o_mode, 0x0A);
    mv8(a1 + 0x0B, 0);
    mv8(a1 + m_width, 0x80);
    mv8(a1 + m_children, 7);
    mv16(a1 + o_parent, lo_w(a0));
    move_w(D(2), m68k_rd16(a0 + o_x_pos));
    mv16(a1 + o_x_pos, lo_w(M68K.d[2]));
    move_w(D(3), m68k_rd16(a0 + o_y_pos));
    mv16(a1 + o_y_pos, lo_w(M68K.d[3]));
    mv8(a1 + m_height, 0x80);
    bset_m8(a1 + o_render_flags, 4);
    A[2] = a1 + m_sub2;
    moveq(D(6), 6);
    do {
        mv16(A[2], lo_w(M68K.d[2]));
        mv16(A[2] + 2, lo_w(M68K.d[3]));
        mv16(A[2] + 4, 2);
        A[2] += 6;
        add_w(D(1), 0x10);
    } while (dbra(D(6)));
}

/* 1/32 of the distance, a pixel at least, as the speed */
static void toward(uint32_t *d, uint32_t speed)
{
    neg_w(d);
    lsl_w(d, 3);
    and_w(d, 0xFF00);
    mv16(speed, lo_w(*d));
}

static void look(void)
{
    call_routine(Obj_GetOrientationToPlayer);
    move_w(D(4), M68K.d[2]);
    move_w(D(5), M68K.d[3]);
    add_w(D(2), 0x80);
    cmp_w(M68K.d[2], 0x100);
    if (!f_cs()) return;
    add_w(D(3), 0x80);
    cmp_w(M68K.d[3], 0x100);
    if (!f_cs()) return;
    uint32_t a0 = A[0];
    addi_m8(a0 + o_mode, 2);
    mv8(a0 + o_timer, 0x10);
    bclr_m8(a0 + o_render_flags, 0);
    tst_w(M68K.d[0]);
    if (!f_eq()) bset_m8(a0 + o_render_flags, 0);
    toward(D(4), a0 + o_x_vel);
    toward(D(5), a0 + o_y_vel);
}

static void body(void)
{
    movea_w(1, m68k_rd16(A[0] + o_parent));
    uint32_t a0 = A[0], a1 = A[1];
    cmp_m8(a1 + o_id, 0x9E);
    if (!f_eq()) {
        jump_routine(S2_DeleteObject);
        return;
    }
    bclr_m8(a0 + o_render_flags, 0);
    if (btst(m68k_rd8(a1 + o_render_flags), 0)) bset_m8(a0 + o_render_flags, 0);
    mv8(a0 + m_height, 0x80);
    mv16(a0 + o_x_pos, m68k_rd16(a1 + o_x_pos));
    mv16(a0 + o_y_pos, m68k_rd16(a1 + o_y_pos));
    cmp_m8(a1 + o_mode, 6);
    if (f_eq()) {
        move_w(D(2), m68k_rd16(a1 + o_x_vel));
        asr_w(D(2), 8);
        move_w(D(3), m68k_rd16(a1 + o_y_vel));
        asr_w(D(3), 8);
        A[2] = a0 + m_sub2;
        move_b(D(0), m68k_rd8(a1 + o_timer));
        moveq(D(1), 0x18);
        moveq(D(6), 6);
        do {
            move_w(D(4), m68k_rd16(A[2]));
            move_w(D(5), m68k_rd16(A[2] + 2));
            cmp_b(M68K.d[0], M68K.d[1]);
            if (f_cs()) {
                add_w(D(4), M68K.d[2]);
                add_w(D(5), M68K.d[3]);
            }
            mv16(A[2], lo_w(M68K.d[4]));
            mv16(A[2] + 2, lo_w(M68K.d[5]));
            A[2] += 4;
            sub_b(D(1), 4);
            if (f_cs()) break;
            A[2] += 2;
        } while (dbra(D(6)));
    }
    move_w(D(0), 0x280);
    jump_routine(S2_DisplaySprite3);
}

void abi_Obj9E(void)
{
    uint32_t t = indexed(Obj9E_Index, A[0] + o_mode);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x037E30: init(); return;
    case 0x037E42: look(); break;
    case 0x037E98:
        subi_m8(a0 + o_timer, 1);
        if (f_mi()) {
            addi_m8(a0 + o_mode, 2);
            mv8(a0 + o_next, 8);
            mv8(a0 + o_timer, 0x1C);
        }
        break;
    case 0x037EB6:
        subi_m8(a0 + o_timer, 1);
        if (!f_eq()) {
            call_routine(S2_ObjectMove);
        } else {
            mv8(a0 + o_mode, m68k_rd8(a0 + o_next));
            mv8(a0 + o_timer, 0x20);
        }
        break;
    case 0x037ED4:
        subi_m8(a0 + o_timer, 1);
        if (f_eq()) {
            mv8(a0 + o_mode, 6);
            mv8(a0 + o_next, 2);
            mv8(a0 + o_timer, 0x1C);
            neg_m16(a0 + o_x_vel);
            neg_m16(a0 + o_y_vel);
        }
        break;
    case 0x037EFC: body(); return;
    default: jump_routine(t); return;
    }
    jump_routine(S2_MarkObjGone);
}
