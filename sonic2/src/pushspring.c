/*
 * pushspring.c - Sonic 2's springs that act on a player's touch: Oil Ocean's pushed springs
 * (object 45), its ball on a spring (46) and Metropolis' yellow walls (66) (s2disasm Obj45,
 * Obj46, Obj66; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 240F8-244D2, 24A16-24C52, 26F58-27120).
 */
#include "objops.h"

#define Obj45_Index             0x02410Au
#define Obj45_Shapes            0x024146u
#define Obj45_Strengths         0x024182u
#define Obj45_MapUnc_2451A      0x02451Au
#define Obj46_Index             0x024A24u
#define Obj46_MapUnc_24C52      0x024C52u
#define Obj66_Index             0x026F66u
#define Obj66_MapUnc_27120      0x027120u
#define Ctrl_2_Press            W(0xF607)
#define ButtonVine_Trigger      W(0xF7E0)
#define Camera_Max_Y_pos        W(0xEECE)
#define Object_Respawn_Table    W(0xFC00)

enum { o_strength = 0x30, o_pressed = 0x32, o_home = 0x34, o_pushed = 0x36,
       o_let_go = 0x30, o_spring = 0x3C, o_next_frame = 0x1F,
       p_prev_anim = 0x1D, p_flip_angle = 0x27, p_flips_remaining = 0x2C, p_flip_speed = 0x2D,
       p_move_lock = 0x2E, p_top_solid_bit = 0x3E, p_lrb_solid_bit = 0x3F };

/* The subtype's bit 0: the player tumbles, more times without bit 1 */
static void tumble(uint8_t few, uint8_t many, uint8_t speed)
{
    uint32_t a1 = A[1];
    if (!btst(M68K.d[0], 0)) return;
    mv16(a1 + o_inertia, 1);
    mv8(a1 + p_flip_angle, 1);
    mv8(a1 + o_anim, 0);
    mv8(a1 + p_flips_remaining, few);
    mv8(a1 + p_flip_speed, speed);
    if (!btst(M68K.d[0], 1)) mv8(a1 + p_flips_remaining, many);
    if (btst(m68k_rd8(a1 + o_status), 0)) {
        neg_m8(a1 + p_flip_angle);
        neg_m16(a1 + o_inertia);
    }
}

/* Its bits 2 and 3: the path the player takes */
static void path(void)
{
    uint32_t a1 = A[1];
    and_b(D(0), 0x0C);
    cmp_b(M68K.d[0], 4);
    if (f_eq()) {
        mv8(a1 + p_top_solid_bit, 0x0C);
        mv8(a1 + p_lrb_solid_bit, 0x0D);
    }
    cmp_b(M68K.d[0], 8);
    if (f_eq()) {
        mv8(a1 + p_top_solid_bit, 0x0E);
        mv8(a1 + p_lrb_solid_bit, 0x0F);
    }
}

static void spring_sound(void)
{
    move_w(D(0), 0xCC);
    call_routine(S2_PlaySound);
}

/* Thrown aside, at the speed in x_vel */
static void run_off(void)
{
    uint32_t a1 = A[1];
    mv16(a1 + p_move_lock, 0x0F);
    mv16(a1 + o_inertia, m68k_rd16(a1 + o_x_vel));
    if (!btst(m68k_rd8(a1 + o_status), 2)) mv8(a1 + o_anim, 0);
    move_b(D(0), m68k_rd8(A[0] + o_subtype));
    if (f_mi()) mv16(a1 + o_y_vel, 0);
    tumble(1, 3, 8);
    path();
}

/* ---- Object 45 ---- */

static void throw_up(uint32_t player, unsigned bit)
{
    uint32_t a0 = A[0], a1 = A[1] = player;
    moveq(D(6), (int8_t)bit);
    if (!bclr_m8(a0 + o_status, bit)) return;
    mv16(a1 + o_y_vel, m68k_rd16(a0 + o_strength));
    bset_m8(a1 + o_status, 1);
    bclr_m8(a1 + o_status, 3);
    mv8(a1 + o_anim, 0x10);
    mv8(a1 + o_routine, 2);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    if (f_mi()) mv16(a1 + o_x_vel, 0);
    tumble(0, 1, 4);
    path();
    spring_sound();
}

/* Sinking under who stands on it, to 9; then up */
static void vertical(void)
{
    uint32_t a0 = A[0];
    move_b(D(0), m68k_rd8(a0 + o_status));
    and_b(D(0), 0x18);
    if (f_eq()) {
        if (tst8(a0 + o_pressed) != 0) subi_m8(a0 + o_pressed, 1);
    } else {
        cmp_m8(a0 + o_pressed, 9);
        if (f_eq()) {
            throw_up(MainCharacter, 3);
            throw_up(Sidekick, 4);
            return;
        }
        addi_m8(a0 + o_pressed, 1);
    }
    moveq(D(3), 0);
    move_b(D(3), m68k_rd8(a0 + o_pressed));
    mv8(a0 + o_mapping_frame, lo_b(M68K.d[3]));
    add_w(D(3), M68K.d[3]);
    move_w(D(1), 0x1B);
    move_w(D(2), 0x14);
    move_w(D(4), m68k_rd16(a0 + o_x_pos));
    call_routine(S2_SolidObject45);
}

/* The player at a1 pushes it in, to 18 pixels */
static void push(void)
{
    uint32_t a0 = A[0], a1 = A[1];
    bool left = btst(m68k_rd8(a0 + o_status), 0);
    if (btst(m68k_rd8(a1 + o_status), 0) == left) return;
    tst_w(M68K.d[0]);
    if (f_eq()) {
        tst16(a1 + o_inertia);
        if (left ? f_eq() || f_mi() : !f_mi()) return;
    } else {
        move_w(D(0), m68k_rd16(a0 + o_home));
        if (left) add_w(D(0), 0x12);
        else sub_w(D(0), 0x12);
        cmp_w(M68K.d[0], m68k_rd16(a0 + o_x_pos));
        if (!f_eq()) {
            if (left) add_m16(a0 + o_x_pos, 1);
            else sub_m16(a0 + o_x_pos, 1);
            moveq(D(0), left ? 1 : -1);
            move_w(D(1), left ? 0x40 : 0xFFC0);
            add_m16(a1 + o_x_pos, lo_w(M68K.d[0]));
            mv16(a1 + o_inertia, lo_w(M68K.d[1]));
            mv16(a1 + o_x_vel, 0);
            move_w(D(0), m68k_rd16(a0 + o_home));
            sub_w(D(0), m68k_rd16(a0 + o_x_pos));
            if (f_cs()) neg_w(D(0));
            add_w(D(0), 0x0A);
            mv8(a0 + o_mapping_frame, lo_b(M68K.d[0]));
        }
    }
    mv8(a0 + o_pushed, 1);
}

/* d1: 0 with the player at the side the spring faces */
static void facing(unsigned diff)
{
    uint32_t a0 = A[0];
    move_b(D(1), m68k_rd8(a0 + o_status));
    move_w(D(diff), m68k_rd16(a0 + o_x_pos));
    sub_w(D(diff), m68k_rd16(A[1] + o_x_pos));
    if (!f_cs()) move_b(D(1), M68K.d[1] ^ 1);
    and_b(D(1), 1);
}

static void throw_aside(uint32_t player, unsigned bit)
{
    uint32_t a0 = A[0], a1 = A[1] = player;
    moveq(D(6), (int8_t)bit);
    if (!bclr_m8(a0 + o_status, bit)) return;
    move_w(D(0), m68k_rd16(a0 + o_home));
    sub_w(D(0), m68k_rd16(a0 + o_x_pos));
    if (f_cs()) neg_w(D(0));
    add_w(D(0), 0x0A);
    lsl_w(D(0), 7);
    neg_w(D(0));
    mv16(a1 + o_x_vel, lo_w(M68K.d[0]));
    sub_m16(a1 + o_x_pos, 4);
    bset_m8(a1 + o_status, 0);
    if (!btst(m68k_rd8(a0 + o_status), 0)) {
        bclr_m8(a1 + o_status, 0);
        add_m16(a1 + o_x_pos, 8);
        neg_m16(a1 + o_x_vel);
    }
    run_off();
    bclr_m8(a1 + o_status, 5);
    mv8(a1 + p_prev_anim, 1);
    spring_sound();
}

static void horizontal(void)
{
    uint32_t a0 = A[0];
    mv8(a0 + o_pushed, 0);
    move_w(D(1), 0x1F);
    move_w(D(2), 0x0C);
    move_w(D(3), 0x0D);
    move_w(D(4), m68k_rd16(a0 + o_x_pos));
    A[1] = MainCharacter;
    moveq(D(6), 3);
    uint32_t d1 = M68K.d[1], d2 = M68K.d[2], d3 = M68K.d[3], d4 = M68K.d[4];
    call_routine(S2_SolidObject_Always_SingleCharacter);
    cmp_w(M68K.d[4], 1);
    if (f_eq()) {
        facing(2);
        if (f_eq()) push();
    }
    M68K.d[1] = d1;
    M68K.d[2] = d2;
    M68K.d[3] = d3;
    M68K.d[4] = d4;
    A[1] = Sidekick;
    moveq(D(6), 4);
    call_routine(S2_SolidObject_Always_SingleCharacter);
    cmp_w(M68K.d[4], 1);
    if (f_eq()) {
        facing(2);
        if (f_eq()) push();
    }
    if (tst8(a0 + o_pushed) != 0) return;
    move_w(D(0), m68k_rd16(a0 + o_home));           /* let go: back, 4 pixels a frame */
    cmp_w(M68K.d[0], m68k_rd16(a0 + o_x_pos));
    if (f_eq()) return;
    bool right = !f_cs();
    subi_m8(a0 + o_mapping_frame, 4);
    if (right) add_m16(a0 + o_x_pos, 4);
    else sub_m16(a0 + o_x_pos, 4);
    cmp_w(M68K.d[0], m68k_rd16(a0 + o_x_pos));
    if (f_cs() == right) {
        mv8(a0 + o_mapping_frame, 0x0A);
        mv16(a0 + o_x_pos, m68k_rd16(a0 + o_home));
    }
    move_b(D(0), m68k_rd8(a0 + o_status));
    and_b(D(0), 0x60);
    if (f_eq()) return;
    throw_aside(MainCharacter, 5);
    throw_aside(Sidekick, 6);
}

static void init45(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv32(a0 + o_mappings, Obj45_MapUnc_2451A);
    mv16(a0 + o_art_tile, 0x43C5);
    ori_m8(a0 + o_render_flags, 4);
    mv8(a0 + o_width_pixels, 0x10);
    mv8(a0 + o_priority, 4);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    lsr_w(D(0), 3);
    and_w(D(0), 0x0E);
    move_w(D(0), m68k_rd16(Obj45_Shapes + idx(M68K.d[0])));
    uint32_t t = Obj45_Shapes + idx(M68K.d[0]);
    if (t == 0x02414A) {
        mv8(a0 + o_routine, 4);
        mv8(a0 + o_anim, 1);
        mv8(a0 + o_mapping_frame, 0x0A);
        mv16(a0 + o_art_tile, 0x43C5);
        mv8(a0 + o_width_pixels, 0x14);
        mv16(a0 + o_home, m68k_rd16(a0 + o_x_pos));
    } else if (t != 0x02416E) {
        call_routine(t);
        return;
    }
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    and_w(D(0), 2);
    mv16(a0 + o_strength, m68k_rd16(Obj45_Strengths + idx(M68K.d[0])));
    call_routine(Adjust2PArtPointer);
}

void abi_Obj45(void)
{
    uint32_t t = indexed(Obj45_Index, A[0] + o_routine);
    switch (t) {
    case 0x024110: init45(); break;
    case 0x024186: vertical(); break;
    case 0x02427A: horizontal(); break;
    default: call_routine(t); break;
    }
    jump_routine(S2_MarkObjGone);
}

/* ---- Object 46 ---- */

/* loc_24BF0: every other frame blank; else turning by its speed's high byte */
static void turn(void)
{
    uint32_t a0 = A[0];
    if (tst8(a0 + o_mapping_frame) != 0) {
        mv8(a0 + o_mapping_frame, 0);
        return;
    }
    move_b(D(0), m68k_rd8(a0 + o_inertia));
    if (!f_eq()) {
        bool back = f_mi();
        subi_m8(a0 + o_anim_frame_duration, 1);
        if (f_mi()) {
            if (!back) neg_b(D(0));
            add_b(D(0), 8);
            if (!f_cs()) moveq(D(0), 0);
            mv8(a0 + o_anim_frame_duration, lo_b(M68K.d[0]));
            move_b(D(0), m68k_rd8(a0 + o_next_frame));
            if (back) {
                sub_b(D(0), 1);
                if (f_eq()) moveq(D(0), 3);
            } else {
                add_b(D(0), 1);
                cmp_b(M68K.d[0], 4);
                if (f_eq()) moveq(D(0), 1);
            }
            mv8(a0 + o_next_frame, lo_b(M68K.d[0]));
        }
    }
    mv8(a0 + o_mapping_frame, m68k_rd8(a0 + o_next_frame));
}

/* Until its button is pressed (or Tails' player's A) */
static void inactive(void)
{
    uint32_t a0 = A[0];
    bool go = btst(m68k_rd8(Ctrl_2_Press), 6);
    if (!go) {
        A[2] = ButtonVine_Trigger;
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + o_subtype));
        lsr_w(D(0), 4);
        go = tst8(A[2] + idx(M68K.d[0])) != 0;
    }
    if (go) {
        addi_m8(a0 + o_routine, 2);
        bset_m8(a0 + o_status, 1);
        mv16(a0 + o_y_vel, 0xFD00);
        mv16(a0 + o_inertia, 0x100);
        A[1] = m68k_rd32(a0 + o_spring);
        mv8(A[1] + o_let_go, 1);
        if (btst(m68k_rd8(a0 + o_status), 0)) neg_m16(a0 + o_inertia);
    }
    turn();
    jump_routine(S2_MarkObjGone);
}

static void init46(void)
{
    uint32_t a0 = A[0];
    A[2] = Object_Respawn_Table;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_respawn_index));
    if (!f_eq()) {
        bclr_m8(A[2] + 2 + idx(M68K.d[0]), 7);
        if (bset_m8(A[2] + 2 + idx(M68K.d[0]), 0)) {
            jump_routine(S2_DeleteObject);
            return;
        }
    }
    addi_m8(a0 + o_routine, 2);
    mv8(a0 + o_y_radius, 0x0F);
    mv8(a0 + o_x_radius, 0x0F);
    mv32(a0 + o_mappings, Obj46_MapUnc_24C52);
    mv16(a0 + o_art_tile, 0x6354);
    call_routine(Adjust2PArtPointer);
    mv8(a0 + o_render_flags, 4);
    mv8(a0 + o_priority, 3);
    mv16(a0 + 0x34, m68k_rd16(a0 + o_x_pos));
    mv16(a0 + 0x36, m68k_rd16(a0 + o_y_pos));
    mv8(a0 + o_width_pixels, 0x10);
    mv8(a0 + o_mapping_frame, 0);
    mv16(a0 + o_inertia, 0);
    mv8(a0 + o_next_frame, 1);
    call_routine(S2_AllocateObject);
    if (f_eq()) {                                   /* the spring under it */
        uint32_t a1 = A[1];
        mv8(a1 + o_id, 0x46);
        addi_m8(a1 + o_routine, 6);
        mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
        mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
        add_m16(a1 + o_y_pos, 0x12);
        mv32(a1 + o_mappings, Obj45_MapUnc_2451A);
        mv16(a1 + o_art_tile, 0x43C5);
        ori_m8(a1 + o_render_flags, 4);
        mv8(a1 + o_width_pixels, 0x10);
        mv8(a1 + o_priority, 4);
        mv8(a1 + o_mapping_frame, 9);
        mv32(a1 + o_spring, a0);
    }
    mv32(a0 + o_spring, A[1]);
    inactive();
}

static void rolling(void)
{
    uint32_t a0 = A[0];
    uint16_t x = m68k_rd16(a0 + o_x_pos);
    call_routine(S2_ObjectMove);
    if (btst(m68k_rd8(a0 + o_status), 1)) {
        add_m16(a0 + o_y_vel, 0x18);
        if (!f_mi()) {
            move_w(D(0), m68k_rd16(Camera_Max_Y_pos));
            add_w(D(0), 0xE0);
            cmp_w(M68K.d[0], m68k_rd16(a0 + o_y_pos));
            if (f_cs()) {
                move_w(D(4), x);
                clear_respawn();
                jump_routine(S2_DeleteObject);
                return;
            }
            call_routine(S2_ObjCheckFloorDist);
            tst_w(M68K.d[1]);
            if (f_mi()) {
                add_m16(a0 + o_y_pos, lo_w(M68K.d[1]));
                clr16(a0 + o_y_vel);
                bclr_m8(a0 + o_status, 1);
                mv16(a0 + o_x_vel, 0x100);
                if (btst(m68k_rd8(a0 + o_status), 0)) neg_m16(a0 + o_x_vel);
            }
        }
    } else {
        call_routine(S2_ObjCheckFloorDist);
        cmp_w(M68K.d[1], 8);
        if (f_lt()) add_m16(a0 + o_y_pos, lo_w(M68K.d[1]));
        else bset_m8(a0 + o_status, 1);
    }
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a0 + o_width_pixels));
    add_w(D(1), 0x0B);
    move_w(D(2), 0x10);
    move_w(D(3), 0x11);
    move_w(D(4), x);
    call_routine(S2_SolidObject);
    turn();
    jump_routine(S2_MarkObjGone);
}

void abi_Obj46(void)
{
    uint32_t t = indexed(Obj46_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x024A2C: init46(); break;
    case 0x024AEA: inactive(); break;
    case 0x024B38: rolling(); break;
    case 0x024BDC:
        if (tst8(a0 + o_let_go) != 0) {
            subi_m8(a0 + o_mapping_frame, 1);
            if (f_eq()) clr8(a0 + o_let_go);
        }
        jump_routine(S2_MarkObjGone);
        break;
    default: jump_routine(t); break;
    }
}

/* ---- Object 66 ---- */

/* A player in the air touches the wall's face */
static void touch(void)
{
    uint32_t a0 = A[0], a1 = A[1];
    cmp_b(M68K.d[4], 1);
    if (!f_eq() || !btst(m68k_rd8(a1 + o_status), 1)) return;
    facing(0);
    if (!f_eq()) return;
    cmp_m8(a1 + o_routine, 4);
    if (!f_cs()) return;
    mv16(a1 + o_x_vel, m68k_rd16(a0 + o_strength));
    mv16(a1 + o_x_vel, 0xF800);
    mv16(a1 + o_y_vel, 0xF800);
    bset_m8(a1 + o_status, 0);
    if (!btst(m68k_rd8(a0 + o_status), 0)) {
        bclr_m8(a1 + o_status, 0);
        neg_m16(a1 + o_x_vel);
    }
    run_off();
    bclr_m8(a0 + o_status, 5);
    bclr_m8(a0 + o_status, 6);
    bclr_m8(a1 + o_status, 5);
    spring_sound();
}

void abi_Obj66(void)
{
    uint32_t t = indexed(Obj66_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x026F6A:
        addi_m8(a0 + o_routine, 2);
        mv32(a0 + o_mappings, Obj66_MapUnc_27120);
        mv16(a0 + o_art_tile, 0x8680);
        call_routine(Adjust2PArtPointer);
        ori_m8(a0 + o_render_flags, 4);
        mv8(a0 + o_width_pixels, 8);
        mv8(a0 + o_priority, 4);
        mv8(a0 + o_y_radius, 0x40);
        move_b(D(0), m68k_rd8(a0 + o_subtype));
        lsr_b(D(0), 4);
        and_b(D(0), 7);
        mv8(a0 + o_mapping_frame, lo_b(M68K.d[0]));
        if (!f_eq()) mv8(a0 + o_y_radius, 0x80);
        /* fall through */
    case 0x026FAE: {
        move_w(D(1), 0x13);
        moveq(D(2), 0);
        move_b(D(2), m68k_rd8(a0 + o_y_radius));
        move_w(D(3), M68K.d[2]);
        add_w(D(3), 1);
        move_w(D(4), m68k_rd16(a0 + o_x_pos));
        A[1] = MainCharacter;
        moveq(D(6), 3);
        uint32_t d1 = M68K.d[1], d2 = M68K.d[2], d3 = M68K.d[3], d4 = M68K.d[4];
        call_routine(S2_SolidObject_Always_SingleCharacter);
        touch();
        M68K.d[1] = d1;
        M68K.d[2] = d2;
        M68K.d[3] = d3;
        M68K.d[4] = d4;
        A[1] = Sidekick;
        moveq(D(6), 4);
        call_routine(S2_SolidObject_Always_SingleCharacter);
        touch();
        if (out_of_range(a0 + o_x_pos)) jump_routine(S2_DeleteObject);
        break;
    }
    default: jump_routine(t); break;
    }
}
