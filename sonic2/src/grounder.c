/*
 * grounder.c - Sonic 2's objects 8D, 8F and 90: Grounder, Aquatic Ruin's digging badnik, the
 * wall it hides behind and the rocks it throws out (s2disasm Obj8D / Obj8F / Obj90; REV01).
 * Grounder: Init (on the floor; hidden in its wall, four pieces, or, as object 8E, in the
 * open), waiting for a player $60 pixels away, breaking out (five rocks), walking toward the
 * player, stopping at an edge or a wall and turning. The wall and the rocks: thrown by their
 * place, falling off screen.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 36A76-36CF0).
 */
#include "objops.h"

#define Obj8D_Index             0x036A84u
#define Obj8D_Directions        0x036B30u
#define Obj8F_Index             0x036B96u
#define Obj8F_Directions        0x036BCCu
#define Obj90_Index             0x036BE2u
#define Obj90_Frames            0x036C0Cu
#define Obj90_Directions        0x036C12u
#define byte_36CBC              0x036CBCu
#define Ani_obj8D_b             0x036CE2u
#define Ani_obj8D_a             0x036CEAu

enum { o_timer = 0x2A, o_out = 0x2B, o_parent = 0x2C, o_piece = 0x2E };

/* loc_36C2C: the five rocks */
static void throw_rocks(void)
{
    moveq(D(1), 0);
    moveq(D(6), 4);
    do {
        call_routine(S2_AllocateObject);
        if (!f_eq()) return;
        mv8(A[1] + o_id, 0x90);
        mv8(A[1] + o_subtype, 6);
        mv16(A[1] + o_parent, lo_w(A[0]));
        mv16(A[1] + o_piece, lo_w(M68K.d[1]));
        mv16(A[1] + o_x_pos, m68k_rd16(A[0] + o_x_pos));
        mv16(A[1] + o_y_pos, m68k_rd16(A[0] + o_y_pos));
        add_w(D(1), 2);
    } while (dbra(D(6)));
}

/* A long position at a0 + o, d1's byte from table t added to its pixels, to a1 */
static void offset_pos(uint32_t o, uint32_t t)
{
    M68K.d[0] = m68k_rd32(A[0] + o);
    swap_l(D(0));
    moveq(D(2), 0);
    move_b(D(2), m68k_rd8(t + idx(M68K.d[1])));
    ext_w(D(2));
    add_w(D(0), M68K.d[2]);
    swap_l(D(0));
    mv32(A[1] + o, M68K.d[0]);
}

/* loc_36C64: the wall's four pieces */
static void build_wall(void)
{
    moveq(D(1), 0);
    moveq(D(6), 3);
    do {
        call_routine(S2_AllocateObject);
        if (!f_eq()) return;
        mv8(A[1] + o_id, 0x8F);
        mv8(A[1] + o_subtype, 4);
        mv16(A[1] + o_parent, lo_w(A[0]));
        mv16(A[1] + o_piece, lo_w(M68K.d[1]));
        offset_pos(o_x_pos, byte_36CBC);
        offset_pos(o_y_pos, byte_36CBC + 1);
        add_w(D(1), 2);
    } while (dbra(D(6)));
}

static void init(void)
{
    call_routine(LoadSubObject);
    uint32_t a0 = A[0];
    if (bclr_m8(a0 + o_render_flags, 1)) {
        bclr_m8(a0 + o_status, 1);
        uint16_t tile = m68k_rd16(a0 + o_art_tile) & 0x7FFF;
        mv16(a0 + o_art_tile, tile);
    }
    mv8(a0 + o_y_radius, 0x14);
    mv8(a0 + o_x_radius, 0x10);
    call_routine(S2_ObjCheckFloorDist);
    a0 = A[0];
    tst_w(M68K.d[1]);
    if (f_mi()) {
        add_m16(a0 + o_y_pos, lo_w(M68K.d[1]));
        mv16(a0 + o_y_vel, 0);
    }
    move_b(D(0), m68k_rd8(a0 + o_id));
    sub_b(D(0), 0x8D);
    if (f_eq()) build_wall();
    else mv8(a0 + o_routine, 6);
}

void abi_Obj8D(void)
{
    uint32_t t = indexed(Obj8D_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x036A90: init(); return;
    case 0x036ADC:                                  /* behind its wall */
        call_routine(Obj_GetOrientationToPlayer);
        tst_w(M68K.d[2]);
        if (f_mi()) neg_w(D(2));
        cmp_w(M68K.d[2], 0x60);
        if (!f_hi()) {
            addi_m8(A[0] + o_routine, 2);
            m68k_wr8(A[0] + o_out, 0xFF);           /* st */
            throw_rocks();
        }
        break;
    case 0x036B00: animate(Ani_obj8D_a); break;
    case 0x036B0E:
        addi_m8(a0 + o_routine, 2);
        call_routine(Obj_GetOrientationToPlayer);
        mv16(A[0] + o_x_vel, m68k_rd16(Obj8D_Directions + idx(M68K.d[0])));
        bclr_m8(A[0] + o_status, 0);
        tst_w(M68K.d[0]);
        if (!f_eq()) bset_m8(A[0] + o_status, 0);
        break;
    case 0x036B34: {                                /* walking */
        call_routine(S2_ObjectMove);
        call_routine(S2_ObjCheckFloorDist);
        cmp_w(M68K.d[1], 0xFFFF);
        bool edge = f_lt();
        if (!edge) {
            cmp_w(M68K.d[1], 0x0C);
            edge = !f_lt();
        }
        if (edge) {
            addi_m8(A[0] + o_routine, 2);
            mv8(A[0] + o_timer, 0x3B);
        } else {
            add_m16(A[0] + o_y_pos, lo_w(M68K.d[1]));
            animate(Ani_obj8D_b);
        }
        break;
    }
    case 0x036B6A:
        subi_m8(a0 + o_timer, 1);
        if (f_mi()) {
            mv8(a0 + o_routine, 8);
            neg_m16(a0 + o_x_vel);
            bchg_m8(a0 + o_status, 0);
        }
        break;
    default: jump_routine(t); return;
    }
    jump_routine(S2_MarkObjGone);
}

/* Obj8F_Move / Obj90_Move */
static void fall(void)
{
    if (!on_screen(A[0])) {
        jump_routine(S2_DeleteObject);
        return;
    }
    call_routine(S2_ObjectMoveAndFall);
    jump_routine(S2_MarkObjGone);
}

/* The speeds (in pixels) of piece d0 */
static void throw_piece(uint32_t t)
{
    mv8(A[0] + o_x_vel, m68k_rd8(t + idx(M68K.d[0])));
    mv8(A[0] + o_y_vel, m68k_rd8(t + 1 + idx(M68K.d[0])));
}

void abi_Obj8F(void)
{
    uint32_t t = indexed(Obj8F_Index, A[0] + o_routine);
    switch (t) {
    case 0x036B9C:
        call_routine(LoadSubObject);
        clr16(A[0] + o_art_tile);
        break;
    case 0x036BA6:
        movea_w(1, m68k_rd16(A[0] + o_parent));
        if (tst8(A[1] + o_out) != 0) {
            addi_m8(A[0] + o_routine, 2);
            move_w(D(0), m68k_rd16(A[0] + o_piece));
            throw_piece(Obj8F_Directions);
        }
        jump_routine(S2_MarkObjGone);
        break;
    case 0x036C1C: fall(); break;
    default: jump_routine(t); break;
    }
}

void abi_Obj90(void)
{
    uint32_t t = indexed(Obj90_Index, A[0] + o_routine);
    switch (t) {
    case 0x036BE6:
        call_routine(LoadSubObject);
        mv16(A[0] + o_art_tile, 0x4509);
        move_w(D(0), m68k_rd16(A[0] + o_piece));
        throw_piece(Obj90_Directions);
        lsr_w(D(0), 1);
        mv8(A[0] + o_mapping_frame, m68k_rd8(Obj90_Frames + idx(M68K.d[0])));
        jump_routine(S2_MarkObjGone);
        break;
    case 0x036C1C: fall(); break;
    default: jump_routine(t); break;
    }
}
