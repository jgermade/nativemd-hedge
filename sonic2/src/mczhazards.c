/*
 * mczhazards.c - Sonic 2's Mystic Cave: rings of solid balls (object 73, unused), the spiked
 * ball on a chain and the brick (75), the spikes that slide out of a wall (76) and the
 * drawbridge of a button (77) (s2disasm Obj73, Obj75, Obj76, Obj77; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 289D4-28B9C, 28BC8-28D8A, 28DF8-28F3A, 28F88-29050).
 */
#include "objops.h"

#define Obj73_Index             0x0289E2u
#define Obj73_MapUnc_28B9C      0x028B9Cu
#define Obj75_Index             0x028BE8u
#define Obj75_MapUnc_28D8A      0x028D8Au
#define Obj76_Index             0x028E06u
#define Obj76_InitData          0x028E0Au
#define Obj76_States            0x028ECAu
#define Obj76_MapUnc_28F3A      0x028F3Au
#define Obj77_Index             0x028F96u
#define Ani_obj77               0x029050u
#define Obj77_MapUnc_29064      0x029064u
#define ButtonVine_Trigger      W(0xF7E0)
#define Touch_ChkHurt2          0x015A90u

enum { m_x = 8, m_x_vel = 0x0B, m_y = 0x0C, m_width = 0x0E, m_children = 0x0F, m_sub2 = 0x10, m_height = 0x14,
       o_balls = 0x29, o_was_x = 0x36, o_y_center = 0x38, o_x_center = 0x3A, o_radius = 0x3C, o_ball_speed = 0x3E,
       o_turn = 0x26, o_x_home = 0x30, o_y_home = 0x32, o_turn_speed = 0x34, o_chain = 0x3C,
       o_y_home2 = 0x30, o_x_home2 = 0x34, o_time = 0x36, o_opened = 0x34 };

/* ---- Object 73 ---- */

/* d5: the slot of the object at a, to the list at a2 */
static void add_slot(uint32_t a)
{
    move_w(D(5), a);
    sub_w(D(5), 0xB000);
    lsr_w(D(5), 6);
    and_w(D(5), 0x7F);
    mv8(A[2], lo_b(M68K.d[5]));
    A[2] += 1;
}

/* dn: the start angle, from the status' flips; the turning speed from the subtype's high digit */
static void start_angle(void)
{
    uint32_t a0 = A[0];
    move_b(D(0), m68k_rd8(a0 + o_status));
    ror_b(D(0), 2);
    and_b(D(0), 0xC0);
    mv8(a0 + o_turn, lo_b(M68K.d[0]));
}

static void init73(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv32(a0 + o_mappings, Obj73_MapUnc_28B9C);
    mv16(a0 + o_art_tile, 0x26BC);
    call_routine(Adjust2PArtPointer);
    mv8(a0 + o_render_flags, 4);
    mv8(a0 + o_priority, 4);
    mv8(a0 + o_width_pixels, 8);
    mv16(a0 + o_x_center, m68k_rd16(a0 + o_x_pos));
    mv16(a0 + o_y_center, m68k_rd16(a0 + o_y_pos));
    mv8(a0 + o_collision_flags, 0);
    bset_m8(a0 + o_status, 7);
    move_b(D(1), m68k_rd8(a0 + o_subtype));
    and_b(D(1), 0xF0);
    ext_w(D(1));
    asl_w(D(1), 3);
    mv16(a0 + o_ball_speed, lo_w(M68K.d[1]));
    start_angle();
    A[2] = a0 + o_balls;
    move_b(D(1), m68k_rd8(a0 + o_subtype));
    and_w(D(1), 7);
    mv8(A[2], 0);
    A[2] += 1;
    move_w(D(3), M68K.d[1]);
    lsl_w(D(3), 4);
    mv8(a0 + o_radius, lo_b(M68K.d[3]));
    sub_w(D(1), 1);
    bool more = !f_cs();
    if (more && btst(m68k_rd8(a0 + o_subtype), 3)) {
        sub_w(D(1), 1);
        more = !f_cs();
    }
    if (more) do {
        call_routine(S2_AllocateObject);
        if (!f_eq()) break;
        uint32_t a1 = A[1];
        addi_m8(a0 + o_balls, 1);
        add_slot(a1);
        mv8(a1 + o_routine, 4);
        mv8(a1 + o_id, m68k_rd8(a0 + o_id));
        mv32(a1 + o_mappings, m68k_rd32(a0 + o_mappings));
        mv16(a1 + o_art_tile, m68k_rd16(a0 + o_art_tile));
        mv8(a1 + o_render_flags, m68k_rd8(a0 + o_render_flags));
        mv8(a1 + o_priority, m68k_rd8(a0 + o_priority));
        mv8(a1 + o_width_pixels, m68k_rd8(a0 + o_width_pixels));
        mv8(a1 + o_collision_flags, m68k_rd8(a0 + o_collision_flags));
        mv8(a1 + o_status, m68k_rd8(a0 + o_status));
        sub_b(D(3), 0x10);
        mv8(a1 + o_radius, lo_b(M68K.d[3]));
    } while (dbra(D(1)));
    add_slot(a0);
}

/* a1: the object of the slot at a2, by dn */
static void from_slot(unsigned n)
{
    moveq(D(n), 0);
    move_b(D(n), m68k_rd8(A[2]));
    A[2] += 1;
    lsl_w(D(n), 6);
    add_l(D(n), 0xFFFFB000);
    A[1] = M68K.d[n];
}

static void ball_solid(uint16_t x)
{
    move_w(D(1), 8);
    move_w(D(2), 8);
    move_w(D(3), M68K.d[2]);
    add_w(D(3), 1);
    move_w(D(4), x);
    call_routine(S2_SolidObject);
}

static void balls(void)
{
    uint32_t a0 = A[0];
    uint16_t x = m68k_rd16(a0 + o_x_pos);
    move_w(D(0), m68k_rd16(a0 + o_ball_speed));
    add_m16(a0 + o_turn, lo_w(M68K.d[0]));
    move_b(D(0), m68k_rd8(a0 + o_turn));
    call_routine(S2_CalcSine);
    move_w(D(2), m68k_rd16(a0 + o_y_center));
    move_w(D(3), m68k_rd16(a0 + o_x_center));
    A[2] = a0 + o_balls;
    moveq(D(6), 0);
    move_b(D(6), m68k_rd8(A[2]));
    A[2] += 1;
    do {
        from_slot(4);
        uint32_t a1 = A[1];
        moveq(D(4), 0);
        move_b(D(4), m68k_rd8(a1 + o_radius));
        M68K.d[5] = M68K.d[4];
        muls_w(D(4), (int16_t)lo_w(M68K.d[0]));
        asr_l(D(4), 8);
        muls_w(D(5), (int16_t)lo_w(M68K.d[1]));
        asr_l(D(5), 8);
        add_w(D(4), M68K.d[2]);
        add_w(D(5), M68K.d[3]);
        mv16(a1 + o_y_pos, lo_w(M68K.d[4]));
        mv16(a1 + o_x_pos, lo_w(M68K.d[5]));
    } while (dbra(D(6)));
    ball_solid(x);
    if (!out_of_range(a0 + o_x_center)) {
        jump_routine(S2_DisplaySprite);
        return;
    }
    moveq(D(2), 0);
    A[2] = a0 + o_balls;
    move_b(D(2), m68k_rd8(A[2]));
    A[2] += 1;
    do {
        from_slot(0);
        call_routine(S2_DeleteObject2);
    } while (dbra(D(2)));
}

void abi_Obj73(void)
{
    uint32_t t = indexed(Obj73_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x0289E8: init73(); /* fall through */
    case 0x028AD6: balls(); break;
    case 0x028B7E:
        ball_solid(m68k_rd16(a0 + o_was_x));
        mv16(a0 + o_was_x, m68k_rd16(a0 + o_x_pos));
        jump_routine(S2_DisplaySprite);
        break;
    default: jump_routine(t); break;
    }
}

/* ---- Object 75 ---- */

/* The mace; false for the brick (subtype xF) */
static bool init75(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv32(a0 + o_mappings, Obj75_MapUnc_28D8A);
    mv16(a0 + o_art_tile, 0x2000);
    call_routine(Adjust2PArtPointer);
    mv8(a0 + o_render_flags, 4);
    mv8(a0 + o_priority, 5);
    mv8(a0 + o_width_pixels, 0x10);
    mv16(a0 + o_x_home, m68k_rd16(a0 + o_x_pos));
    mv16(a0 + o_y_home, m68k_rd16(a0 + o_y_pos));
    move_b(D(1), m68k_rd8(a0 + o_subtype));
    move_b(D(0), M68K.d[1]);
    and_w(D(1), 0x0F);
    and_b(D(0), 0xF0);
    ext_w(D(0));
    asl_w(D(0), 3);
    mv16(a0 + o_turn_speed, lo_w(M68K.d[0]));
    start_angle();
    cmp_b(M68K.d[1], 0x0F);
    if (f_eq()) {
        addi_m8(a0 + o_routine, 2);
        mv8(a0 + o_priority, 4);
        mv8(a0 + o_mapping_frame, 2);
        return false;
    }
    mv8(a0 + o_collision_flags, 0x9A);
    call_routine(S2_AllocateObjectAfterCurrent);
    if (!f_eq()) return true;
    uint32_t a1 = A[1];                             /* the chain, one object of several sprites */
    mv8(a1 + o_id, m68k_rd8(a0 + o_id));
    mv32(a1 + o_mappings, m68k_rd32(a0 + o_mappings));
    mv16(a1 + o_art_tile, m68k_rd16(a0 + o_art_tile));
    mv8(a1 + o_render_flags, 4);
    bset_m8(a1 + o_render_flags, 6);
    mv8(a1 + m_width, 0x40);
    move_w(D(2), m68k_rd16(a0 + o_x_pos));
    move_w(D(3), m68k_rd16(a0 + o_y_pos));
    mv8(a1 + m_children, lo_b(M68K.d[1]));
    sub_w(D(1), 1);
    A[2] = a1 + m_sub2;
    do {
        mv16(A[2], lo_w(M68K.d[2]));
        mv16(A[2] + 2, lo_w(M68K.d[3]));
        mv16(A[2] + 4, 1);
        A[2] += 6;
    } while (dbra(D(1)));
    mv16(a1 + m_x, lo_w(M68K.d[2]));
    mv16(a1 + m_y, lo_w(M68K.d[3]));
    mv8(a1 + m_x_vel, 0);
    mv32(a0 + o_chain, a1);
    mv8(a1 + m_height, 0x40);
    bset_m8(a1 + o_render_flags, 4);
    return true;
}

static void mace(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0);
    moveq(D(1), 0);
    move_w(D(0), m68k_rd16(a0 + o_turn_speed));
    add_m16(a0 + o_turn, lo_w(M68K.d[0]));
    move_b(D(0), m68k_rd8(a0 + o_turn));
    call_routine(S2_CalcSine);
    move_w(D(2), m68k_rd16(a0 + o_y_home));
    move_w(D(3), m68k_rd16(a0 + o_x_home));
    moveq(D(6), 0);
    uint32_t a1 = A[1] = m68k_rd32(a0 + o_chain);
    move_b(D(6), m68k_rd8(a1 + m_children));
    sub_w(D(6), 1);
    if (!f_cs()) {
        swap_l(D(0));
        swap_l(D(1));
        asr_l(D(0), 4);
        asr_l(D(1), 4);
        moveq(D(4), 0);
        moveq(D(5), 0);
        A[2] = a1 + m_sub2;
        do {
            uint32_t y = M68K.d[4], x = M68K.d[5];
            swap_l(D(4));
            swap_l(D(5));
            add_w(D(4), M68K.d[2]);
            add_w(D(5), M68K.d[3]);
            mv16(A[2], lo_w(M68K.d[5]));
            mv16(A[2] + 2, lo_w(M68K.d[4]));
            M68K.d[4] = y;
            M68K.d[5] = x;
            add_l(D(4), M68K.d[0]);
            add_l(D(5), M68K.d[1]);
            A[2] += 6;
        } while (dbra(D(6)));
        swap_l(D(4));
        swap_l(D(5));
        add_w(D(4), M68K.d[2]);
        add_w(D(5), M68K.d[3]);
        mv16(a0 + o_x_pos, lo_w(M68K.d[5]));
        mv16(a0 + o_y_pos, lo_w(M68K.d[4]));
        mv16(a1 + m_x, m68k_rd16(a1 + 0x28));
        mv16(a1 + m_y, m68k_rd16(a1 + 0x2A));
    }
    if (tst16(Two_player_mode) == 0 && out_of_range(a0 + o_x_home)) {
        A[1] = m68k_rd32(a0 + o_chain);
        call_routine(S2_DeleteObject2);
        jump_routine(S2_DeleteObject);
        return;
    }
    jump_routine(S2_DisplaySprite);
}

void abi_Obj75(void)
{
    uint32_t a0 = A[0];
    if (btst(m68k_rd8(a0 + o_render_flags), 6)) {   /* the chain */
        move_w(D(0), 0x280);
        jump_routine(S2_DisplaySprite3);
        return;
    }
    uint32_t t = indexed(Obj75_Index, a0 + o_routine);
    switch (t) {
    case 0x028BEE:
        if (!init75()) return;
        /* fall through */
    case 0x028CCA: mace(); break;
    case 0x028D6C:                                  /* the brick */
        moveq(D(1), 0);
        move_b(D(1), m68k_rd8(a0 + o_width_pixels));
        add_w(D(1), 0x0B);
        move_w(D(2), 0x10);
        move_w(D(3), 0x11);
        move_w(D(4), m68k_rd16(a0 + o_x_pos));
        call_routine(S2_SolidObject);
        jump_routine(S2_MarkObjGone);
        break;
    default: jump_routine(t); break;
    }
}

/* ---- Object 76 ---- */

/* A player on the ground before it: it slides out */
static void look_for(uint32_t player)
{
    uint32_t a0 = A[0], a1 = A[1] = player;
    if (btst(m68k_rd8(a1 + o_status), 1)) return;
    move_w(D(0), m68k_rd16(a1 + o_x_pos));
    sub_w(D(0), m68k_rd16(a0 + o_x_pos));
    add_w(D(0), 0xC0);
    if (btst(m68k_rd8(a0 + o_status), 0)) sub_w(D(0), 0x100);
    cmp_w(M68K.d[0], 0x80);
    if (!f_cs()) return;
    move_w(D(0), m68k_rd16(a1 + o_y_pos));
    sub_w(D(0), m68k_rd16(a0 + o_y_pos));
    add_w(D(0), 0x10);
    cmp_w(M68K.d[0], 0x20);
    if (!f_cs()) return;
    mv8(a0 + o_subtype, 2);
    mv16(a0 + o_time, 0x80);
}

static void slide_out(void)
{
    uint32_t a0 = A[0];
    if (tst16(a0 + o_time) == 0) return;
    sub_m16(a0 + o_time, 1);
    moveq(D(0), -1);
    if (btst(m68k_rd8(a0 + o_status), 0)) neg_w(D(0));
    add_m16(a0 + o_x_pos, lo_w(M68K.d[0]));
}

static void spikes(void)
{
    uint32_t a0 = A[0];
    uint16_t x = m68k_rd16(a0 + o_x_pos);
    uint32_t t = indexed(Obj76_States, a0 + o_subtype);
    switch (t) {
    case 0x028ECE:
        look_for(MainCharacter);
        look_for(Sidekick);
        break;
    case 0x028F1E: slide_out(); break;
    default: call_routine(t); break;
    }
    move_w(D(4), x);
    if (on_screen(a0)) {
        solid_from(x);
        swap_l(D(6));
        and_w(D(6), 3);
        if (!f_eq()) {                              /* at its sides: hurt */
            move_b(D(0), M68K.d[6]);
            and_b(D(0), 1);
            if (!f_eq()) {
                A[1] = MainCharacter;
                call_routine(Touch_ChkHurt2);
                bclr_m8(a0 + o_status, 5);
            }
            and_b(D(6), 2);
            if (!f_eq()) {
                A[1] = Sidekick;
                call_routine(Touch_ChkHurt2);
                bclr_m8(a0 + o_status, 6);
            }
        }
    }
    move_w(D(0), m68k_rd16(a0 + o_x_home2));
    jump_routine(S2_MarkObjGone2);
}

void abi_Obj76(void)
{
    uint32_t t = indexed(Obj76_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x028E0E:
        addi_m8(a0 + o_routine, 2);
        mv32(a0 + o_mappings, Obj76_MapUnc_28F3A);
        mv16(a0 + o_art_tile, 0);
        call_routine(Adjust2PArtPointer);
        ori_m8(a0 + o_render_flags, 4);
        mv8(a0 + o_priority, 4);
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + o_subtype));
        lsr_w(D(0), 2);
        and_w(D(0), 0x1C);
        A[2] = Obj76_InitData + idx(M68K.d[0]);
        mv8(a0 + o_width_pixels, m68k_rd8(A[2]));
        A[2] += 1;
        mv8(a0 + o_y_radius, m68k_rd8(A[2]));
        A[2] += 1;
        mv8(a0 + o_mapping_frame, m68k_rd8(A[2]));
        A[2] += 1;
        mv16(a0 + o_x_home2, m68k_rd16(a0 + o_x_pos));
        mv16(a0 + o_y_home2, m68k_rd16(a0 + o_y_pos));
        andi_m16(a0 + o_subtype, 0x0F);
        /* fall through */
    case 0x028E5E: spikes(); break;
    default: jump_routine(t); break;
    }
}

/* ---- Object 77 ---- */

static void bridge(void)
{
    uint32_t a0 = A[0];
    if (tst8(a0 + o_opened) == 0) {
        A[2] = ButtonVine_Trigger;
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + o_subtype));
        if (btst(m68k_rd8(A[2] + idx(M68K.d[0])), 0)) {
            mv8(a0 + o_opened, 1);
            bchg_m8(a0 + o_anim, 0);
            if (on_screen(a0)) {
                move_w(D(0), 0xBB);
                call_routine(S2_PlaySound);
            }
        }
    }
    animate(Ani_obj77);
    if (tst8(a0 + o_mapping_frame) == 0) {          /* closed */
        move_w(D(1), 0x4B);
        move_w(D(2), 8);
        move_w(D(3), M68K.d[2]);
        add_w(D(3), 1);
        move_w(D(4), m68k_rd16(a0 + o_x_pos));
        call_routine(S2_SolidObject);
    } else {                                        /* who was on it falls */
        move_b(D(0), m68k_rd8(a0 + o_status));
        and_b(D(0), 0x18);
        if (!f_eq()) {
            move_b(D(1), M68K.d[0]);
            and_b(D(0), 8);
            if (!f_eq()) {
                A[1] = MainCharacter;
                bclr_m8(A[1] + o_status, 3);
            }
            and_b(D(1), 0x10);
            if (!f_eq()) {
                A[1] = Sidekick;
                bclr_m8(A[1] + o_status, 3);
            }
            andi_m8(a0 + o_status, 0xE7);
        }
    }
    jump_routine(S2_MarkObjGone);
}

void abi_Obj77(void)
{
    uint32_t t = indexed(Obj77_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x028F9A:
        addi_m8(a0 + o_routine, 2);
        mv32(a0 + o_mappings, Obj77_MapUnc_29064);
        mv16(a0 + o_art_tile, 0x643C);
        call_routine(Adjust2PArtPointer);
        ori_m8(a0 + o_render_flags, 4);
        mv8(a0 + o_width_pixels, 0x80);
        /* fall through */
    case 0x028FBC: bridge(); break;
    default: jump_routine(t); break;
    }
}
