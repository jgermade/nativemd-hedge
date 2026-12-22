/*
 * rexon.c - Sonic 2's objects 94 and 97: Rexon, Hill Top's snake of the lava, its body to and
 * fro until a player is near, and its head and neck of five pieces, rising and swinging, each
 * placed by the one before (s2disasm Obj94 / Obj97; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 37322-3766E, 376A8).
 */
#include "objops.h"

#define Obj94_Index             0x037330u
#define Obj97_Index             0x0373DEu
#define byte_3744E              0x03744Eu
#define byte_374BE              0x0374BEu
#define word_37528              0x037528u
#define off_37652               0x037652u
#define byte_376A8              0x0376A8u
#define Camera_Max_Y_pos        W(0xEECE)

enum { o_timer = 0x2A, o_neck_angle = 0x2B, o_parent = 0x2C, o_heads = 0x2C, o_piece = 0x2E,
       o_next = 0x30, o_head = 0x32, o_swing = 0x38, o_ticks = 0x39 };

static void solid(uint16_t h2, uint16_t x)
{
    move_w(D(1), 0x1B);
    move_w(D(2), 8);
    move_w(D(3), h2);
    move_w(D(4), x);
    call_routine(S2_SolidObject);
}

/* Obj94_CreateHead, from the player's side in d0 */
static void create_head(void)
{
    uint32_t a0 = A[0];
    mv8(a0 + o_routine, 6);
    bclr_m8(a0 + o_render_flags, 0);
    tst_w(M68K.d[0]);
    if (!f_eq()) bset_m8(a0 + o_render_flags, 0);
    call_routine(Obj_MoveStop);
    A[2] = a0 + o_heads;
    moveq(D(1), 0);
    moveq(D(6), 4);
    do {
        call_routine(S2_AllocateObject);
        if (!f_eq()) return;
        uint32_t a1 = A[1];
        mv8(a1 + o_id, 0x97);
        mv8(a1 + o_render_flags, m68k_rd8(a0 + o_render_flags));
        mv8(a1 + o_subtype, m68k_rd8(a0 + o_subtype));
        mv16(a1 + o_parent, lo_w(a0));
        mv16(A[2], lo_w(a1));
        A[2] += 2;
        mv16(a1 + o_piece, lo_w(M68K.d[1]));
        mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
        mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
        add_w(D(1), 2);
    } while (dbra(D(6)));
}

static void look_for_player(void)
{
    call_routine(Obj_GetOrientationToPlayer);
    add_w(D(2), 0x60);
    cmp_w(M68K.d[2], 0x100);
    if (f_cs()) create_head();
}

void abi_Obj94(void)
{
    uint32_t t = indexed(Obj94_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x037338:
        call_routine(LoadSubObject);
        mv8(a0 + o_mapping_frame, 2);
        mv16(a0 + o_x_vel, 0xFFE0);
        mv8(a0 + o_timer, 0x80);
        return;
    case 0x037350: {
        look_for_player();
        uint16_t x = m68k_rd16(a0 + o_x_pos);
        subi_m8(a0 + o_timer, 1);
        if (f_mi()) {
            mv8(a0 + o_timer, 0x80);
            neg_m16(a0 + o_x_vel);
            bchg_m8(a0 + o_render_flags, 0);
        }
        call_routine(S2_ObjectMove);
        solid(0x11, x);
        break;
    }
    case 0x03739C:
        look_for_player();
        /* fall through */
    case 0x0373CA:
        solid(8, m68k_rd16(a0 + o_x_pos));
        break;
    default: jump_routine(t); return;
    }
    jump_routine(S2_MarkObjGone);
}

/* Obj97_CheckHeadIsAlive: falling when the head is gone */
static void check_head(void)
{
    uint32_t a0 = A[0];
    movea_w(1, m68k_rd16(a0 + o_head));
    cmp_m8(A[1], 0x97);
    if (f_eq()) return;
    mv8(a0 + o_routine, 8);
    move_w(D(0), m68k_rd16(a0 + o_piece));
    mv16(a0 + o_x_vel, m68k_rd16(word_37528 + idx(M68K.d[0])));
}

/* Obj97_FireProjectile */
static void fire(void)
{
    uint32_t a0 = A[0];
    mv8(a0 + o_timer, 0x7F);
    call_routine(S2_AllocateObjectAfterCurrent);
    if (!f_eq()) return;
    uint32_t a1 = A[1];
    mv8(a1 + o_id, 0x98);
    mv8(a1 + o_mapping_frame, 3);
    mv8(a1 + o_subtype, 0x10);
    mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
    mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
    A[2] = S2_ObjectMove;
    mv32(a1 + o_timer, A[2]);
    moveq(D(0), 1);
    moveq(D(1), 0x10);
    if (!btst(m68k_rd8(a0 + o_render_flags), 0)) {
        neg_w(D(0));
        neg_w(D(1));
    }
    mv8(a1 + o_x_vel, lo_b(M68K.d[0]));
    add_m16(a1 + o_x_pos, lo_w(M68K.d[1]));
    add_m16(a1 + o_y_pos, 4);
    mv8(a1 + o_y_vel + 1, 0x80);
}

/* loc_3758A: the angle to and fro between $18 and $28 */
static void swing(void)
{
    uint32_t a0 = A[0];
    move_b(D(0), m68k_rd8(a0 + o_neck_angle));
    move_b(D(1), m68k_rd8(a0 + o_swing));
    add_b(D(0), M68K.d[1]);
    mv8(a0 + o_neck_angle, lo_b(M68K.d[0]));
    sub_b(D(0), 0x18);
    if (!f_eq() && !f_cs()) {
        cmp_b(M68K.d[0], 0x10);
        if (f_cs()) return;
    }
    neg_m8(a0 + o_swing);
}

/* Obj97_Oscillate: the next piece's place, $F pixels away at the angle */
static void place_next(void)
{
    uint32_t a0 = A[0];
    move_w(D(0), m68k_rd16(a0 + o_next));
    if (f_eq()) return;
    movea_w(1, lo_w(M68K.d[0]));
    A[2] = byte_376A8;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_neck_angle));
    and_b(D(0), 0x7F);
    move_w(D(1), M68K.d[0]);
    and_w(D(0), 0x1F);
    add_w(D(0), M68K.d[0]);
    move_b(D(2), m68k_rd8(A[2] + idx(M68K.d[0])));
    ext_w(D(2));
    move_b(D(3), m68k_rd8(A[2] + 1 + idx(M68K.d[0])));
    ext_w(D(3));
    lsr_w(D(1), 4);
    and_w(D(1), 6);
    unsigned quarter = lo_w(M68K.d[1]) >> 1;
    move_w(D(1), m68k_rd16(off_37652 + idx(M68K.d[1])));
    if (quarter & 1) {
        uint32_t d2 = M68K.d[2];
        M68K.d[2] = M68K.d[3];
        M68K.d[3] = d2;
    }
    if (quarter >= 2) neg_w(D(2));
    if (quarter == 1 || quarter == 2) neg_w(D(3));
    move_w(D(4), m68k_rd16(a0 + o_x_pos));
    add_w(D(4), M68K.d[2]);
    mv16(A[1] + o_x_pos, lo_w(M68K.d[4]));
    move_b(D(5), m68k_rd8(a0 + o_y_pos + 1));
    add_b(D(5), M68K.d[3]);
    mv8(A[1] + o_y_pos + 1, lo_b(M68K.d[5]));
}

static void init_head(void)
{
    uint32_t a0 = A[0];
    call_routine(LoadSubObject);
    mv8(a0 + o_width_pixels, 8);
    moveq(D(0), 0x28);
    if (!btst(m68k_rd8(a0 + o_render_flags), 0)) moveq(D(0), -0x18);
    add_m16(a0 + o_x_pos, lo_w(M68K.d[0]));
    add_m16(a0 + o_y_pos, 0x10);
    mv8(a0 + o_swing, 1);
    movea_w(1, m68k_rd16(a0 + o_parent));
    A[1] += o_heads + 2;
    mv8(a0 + o_collision_flags, 0x0B);
    moveq(D(0), 0);
    move_w(D(0), m68k_rd16(a0 + o_piece));
    cmp_w(M68K.d[0], 8);
    if (!f_eq()) {
        mv8(a0 + o_mapping_frame, 1);
        mv8(a0 + o_collision_flags, 0x8B);
        mv16(a0 + o_next, m68k_rd16(A[1] + idx(M68K.d[0])));
    }
    mv16(a0 + o_head, m68k_rd16(A[1] + 6));
    lsr_w(D(0), 1);
    mv8(a0 + o_timer, m68k_rd8(byte_3744E + idx(M68K.d[0])));
    mv8(a0 + o_ticks, lo_b(M68K.d[0]));
}

void abi_Obj97(void)
{
    uint32_t t = indexed(Obj97_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x0373E8: init_head(); return;
    case 0x037454:
        check_head();
        subi_m8(a0 + o_timer, 1);
        if (f_mi()) {                               /* Obj97_StartRaise */
            addi_m8(a0 + o_routine, 2);
            mv16(a0 + o_x_vel, 0xFEE0);
            mv16(a0 + o_y_vel, 0xFE00);
            move_w(D(0), m68k_rd16(a0 + o_piece));
            sub_w(D(0), 8);
            neg_w(D(0));
            lsr_w(D(0), 1);
            mv8(a0 + o_timer, m68k_rd8(byte_3744E + idx(M68K.d[0])));
        }
        break;
    case 0x037488:
        check_head();
        moveq(D(0), 0x10);
        add_m16(a0 + o_x_vel, lo_w(M68K.d[0]));
        subi_m8(a0 + o_timer, 1);
        if (!f_mi()) {
            call_routine(S2_ObjectMove);
            break;
        }
        addi_m8(a0 + o_routine, 2);                 /* Obj97_StartNormalState */
        call_routine(Obj_MoveStop);
        mv8(a0 + o_timer, 0x20);
        move_w(D(0), m68k_rd16(a0 + o_piece));
        lsr_w(D(0), 1);
        mv8(a0 + o_neck_angle, m68k_rd8(byte_374BE + idx(M68K.d[0])));
        break;
    case 0x0374C2:
        check_head();
        cmp_m16(a0 + o_piece, 8);
        if (f_eq()) {
            subi_m8(a0 + o_timer, 1);
            if (f_mi()) fire();
        }
        move_b(D(0), m68k_rd8(a0 + o_ticks));
        add_b(D(0), 1);
        mv8(a0 + o_ticks, lo_b(M68K.d[0]));
        and_b(D(0), 3);
        if (f_eq()) {
            swing();
            place_next();
        }
        break;
    case 0x0374F4:
        move_w(D(0), m68k_rd16(Camera_Max_Y_pos));
        add_w(D(0), 0xE0);
        cmp_w(M68K.d[0], m68k_rd16(a0 + o_y_pos));
        if (f_cs()) {
            jump_routine(S2_DeleteObject);
            return;
        }
        call_routine(S2_ObjectMoveAndFall);
        break;
    default: jump_routine(t); return;
    }
    jump_routine(S2_MarkObjGone);
}
