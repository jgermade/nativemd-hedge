/*
 * ssplayer.c - Sonic 2's objects 09 and 10: Sonic and Tails in the special stage, around the
 * tube (s2disasm Obj09 / Obj10 and their SSPlayer routines; REV01): walking, hurt, jumping
 * and in the air; Tails by the second controller, or after Sonic's buttons of fifteen frames
 * ago; each at one of two depths, which the jumps swap.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 338EC-340A4, 347EC-34A5C).
 */
#include "objops.h"

#define Obj09_Index             0x0338FEu
#define byte_33A92              0x033A92u
#define dword_33AA2             0x033AA2u
#define byte_33D32              0x033D32u
#define byte_33E90              0x033E90u
#define Ani_obj09               0x0341E4u
#define Obj09_MapUnc_34212      0x034212u
#define Obj63_MapUnc_34492      0x034492u
#define Obj09_MapRUnc_345FA     0x0345FAu
#define Obj10_Index             0x0347FAu
#define dword_349B8             0x0349B8u
#define Ani_obj10               0x034B1Cu
#define Obj10_MapUnc_34B3E      0x034B3Eu
#define Obj88_MapUnc_34DA8      0x034DA8u
#define QueueDMATransfer        0x00144Eu
#define SSAllocateObject        0x006F8Eu
#define Ctrl_1_Logical          W(0xF602)
#define Ctrl_2_Logical          W(0xF66A)
#define Ctrl_2_Held_Logical     W(0xF66A)
#define Tails_control_counter   W(0xF702)
#define SS_Offset_X             W(0xF73E)
#define SS_Offset_Y             W(0xF740)
#define SS_Swap_Positions_Flag  W(0xF742)
#define Sonic_LastLoadedDPLC    W(0xF766)
#define Tails_LastLoadedDPLC    W(0xF7DE)
#define TailsTails_LastLoadedDPLC W(0xF7DF)
#define SS_player_anim_frame_timer W(0xDB21)
#define SS_Ctrl_Record_Buf      W(0xDB62)
#define SS_Ctrl_Record_Buf_End  W(0xDB82)
#define Two_player_flag         W(0xFE00)
#define Ring_count              W(0xFE20)
#define Ring_count_2P           W(0xFED0)
#define Player_mode             W(0xFF70)

enum { p_x = 0x2A, p_y = 0x2E, p_flip_timer = 0x32, p_flip = 0x33,
       p_z = 0x34, p_hurt = 0x36, p_slide = 0x37, p_eighth = 0x3F, o_parent = 0x38,
       o_flash = 0x23, o_prev_anim = 0x1D };

static bool is_sonic(void) { ccr_cmp(A[0], MainCharacter, 32); return f_eq(); }

/* loc_33908: the buttons' record, one frame on */
static void record_buttons(void)
{
    A[1] = SS_Ctrl_Record_Buf_End;
    moveq(D(0), 0x0E);
    do {
        uint16_t v = m68k_rd16(A[1] - 4);
        A[1] -= 2;
        mv16(A[1], v);
    } while (dbra(D(0)));
    uint16_t v = m68k_rd16(Ctrl_1_Logical);
    A[1] -= 2;
    mv16(A[1], v);
}

/* SSAnglePos: on the screen, the tube a little narrower */
static void angle_pos(void)
{
    uint32_t a0 = A[0];
    move_w(D(0), m68k_rd16(a0 + p_x));
    muls_w(D(0), 0xCC);
    asr_l(D(0), 8);
    add_w(D(0), m68k_rd16(SS_Offset_X));
    mv16(a0 + o_x_pos, lo_w(M68K.d[0]));
    move_w(D(0), m68k_rd16(a0 + p_y));
    add_w(D(0), m68k_rd16(SS_Offset_Y));
    mv16(a0 + o_y_pos, lo_w(M68K.d[0]));
}

/* SSObjectMove: the angle by the inertia's high byte, the place at the depth */
static void object_move(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0);
    moveq(D(1), 0);
    move_w(D(2), m68k_rd16(a0 + o_inertia));
    if (f_mi()) {
        neg_w(D(2));
        lsr_w(D(2), 8);
        subi_m8(a0 + o_angle, lo_b(M68K.d[2]));
    } else {
        lsr_w(D(2), 8);
        addi_m8(a0 + o_angle, lo_b(M68K.d[2]));
    }
    move_b(D(0), m68k_rd8(a0 + o_angle));
    call_routine(S2_CalcSine);
    muls_w(D(1), (int16_t)m68k_rd16(a0 + p_z));
    asr_l(D(1), 8);
    mv16(a0 + p_x, lo_w(M68K.d[1]));
    muls_w(D(0), (int16_t)m68k_rd16(a0 + p_z));
    asr_l(D(0), 8);
    mv16(a0 + p_y, lo_w(M68K.d[0]));
}

/* SSPlayerSwapPositions: a step toward the front ($80) or the back ($6E) */
static void swap_positions(void)
{
    uint32_t a0 = A[0];
    if (tst16(Player_mode) != 0) return;
    move_w(D(0), m68k_rd16(a0 + p_z));
    bool sonic = is_sonic();
    bool swapped = tst8(SS_Swap_Positions_Flag) != 0;
    if (sonic ? swapped : !swapped) {
        cmp_w(M68K.d[0], 0x80);
        if (f_eq()) return;
        add_w(D(0), 1);
    } else {
        cmp_w(M68K.d[0], 0x6E);
        if (f_eq()) return;
        sub_w(D(0), 1);
    }
    mv16(a0 + p_z, lo_w(M68K.d[0]));
    cmp_w(M68K.d[0], 0x77);
    mv8(a0 + o_priority, f_cs() ? 3 : 2);
}

/* SSPlayer_Move: the buttons at a2; without them, slowing down */
static void move(void)
{
    uint32_t a0 = A[0];
    move_w(D(2), m68k_rd16(a0 + o_inertia));
    move_b(D(0), m68k_rd8(A[2]));
    if (btst(M68K.d[0], 2)) {
        add_w(D(2), 0x60);
        cmp_w(M68K.d[2], 0x600);
        if (f_gt()) move_w(D(2), 0x600);
    } else if (btst(M68K.d[0], 3)) {
        sub_w(D(2), 0x60);
        cmp_w(M68K.d[2], 0xFA00);
        if (f_lt()) move_w(D(2), 0xFA00);
    } else {
        if (!bset_m8(a0 + o_status, 6)) mv8(a0 + p_slide, 0x1E);
        move_b(D(0), m68k_rd8(a0 + o_angle));
        if (!f_mi()) {
            sub_b(D(0), 0x38);
            cmp_b(M68K.d[0], 0x10);
        }
        move_w(D(1), M68K.d[2]);
        asr_w(D(1), 3);
        sub_w(D(2), M68K.d[1]);
        mv16(a0 + o_inertia, lo_w(M68K.d[2]));
        move_b(D(0), m68k_rd8(a0 + p_slide));
        if (!f_eq()) {
            sub_b(D(0), 1);
            mv8(a0 + p_slide, lo_b(M68K.d[0]));
        }
        return;
    }
    mv16(a0 + o_inertia, lo_w(M68K.d[2]));
    bclr_m8(a0 + o_status, 6);
    clr8(a0 + p_slide);
}

/* SSPlayer_Traction: down the slope; too slow at the top, falling off */
static void traction(void)
{
    uint32_t a0 = A[0];
    if (tst8(a0 + p_slide) == 0) {
        move_b(D(0), m68k_rd8(a0 + o_angle));
        call_routine(S2_CalcSine);
        muls_w(D(1), 0x50);
        asr_l(D(1), 8);
        add_m16(a0 + o_inertia, lo_w(M68K.d[1]));
    }
    move_b(D(0), m68k_rd8(a0 + o_angle));
    if (!f_mi()) return;
    add_b(D(0), 4);
    cmp_b(M68K.d[0], 0x88);
    if (f_cs()) return;
    move_w(D(0), m68k_rd16(a0 + o_inertia));
    if (f_mi()) neg_w(D(0));
    cmp_w(M68K.d[0], 0x100);
    if (f_cs()) mv8(a0 + o_routine, 8);
}

/* SSPlayer_Jump: the pressed buttons at a2 */
static void jump(void)
{
    uint32_t a0 = A[0];
    move_b(D(0), m68k_rd8(A[2]));
    and_b(D(0), 0x70);
    if (f_eq()) return;
    move_w(D(2), 0x780);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_angle));
    add_b(D(0), 0x80);
    call_routine(S2_CalcSine);
    muls_w(D(1), (int16_t)lo_w(M68K.d[2]));
    asr_l(D(1), 8);
    add_m16(a0 + o_x_vel, lo_w(M68K.d[1]));
    muls_w(D(0), (int16_t)lo_w(M68K.d[2]));
    asr_l(D(0), 7);
    add_m16(a0 + o_y_vel, lo_w(M68K.d[0]));
    bset_m8(a0 + o_status, 2);
    mv8(a0 + o_routine, 4);
    mv8(a0 + o_anim, 3);
    moveq(D(0), 0);
    mv8(a0 + o_anim_frame_duration, lo_b(M68K.d[0]));
    mv8(a0 + o_anim_frame, lo_b(M68K.d[0]));
    mv8(a0 + o_collision_property, lo_b(M68K.d[0]));
    if (tst8(Two_player_flag) != 0 || tst16(Player_mode) == 0) not_m8(SS_Swap_Positions_Flag);
    move_w(D(0), 0xA0);
    call_routine(S2_PlaySound);
}

/* SSObjectMoveAndFall */
static void move_and_fall(void)
{
    uint32_t a0 = A[0];
    M68K.d[2] = m68k_rd32(a0 + p_x);
    M68K.d[3] = m68k_rd32(a0 + p_y);
    move_w(D(0), m68k_rd16(a0 + o_x_vel));
    ext_l(D(0));
    asl_l(D(0), 8);
    add_l(D(2), M68K.d[0]);
    move_w(D(0), m68k_rd16(a0 + o_y_vel));
    add_m16(a0 + o_y_vel, 0xA8);
    ext_l(D(0));
    asl_l(D(0), 8);
    add_l(D(3), M68K.d[0]);
    mv32(a0 + p_x, M68K.d[2]);
    mv32(a0 + p_y, M68K.d[3]);
}

/* SSPlayer_ChgJumpDir */
static void change_direction(void)
{
    move_b(D(0), m68k_rd8(A[2]));
    if (btst(M68K.d[0], 2)) sub_m16(A[0] + o_x_vel, 0x40);
    else if (btst(M68K.d[0], 3)) add_m16(A[0] + o_x_vel, 0x40);
}

/* a * 32 / b, from a base angle or up to it */
static void eighth(unsigned a, unsigned b, uint16_t base, bool from)
{
    lsl_l(D(a), 5);
    divu_w(D(a), lo_w(M68K.d[b]));
    if (base != 0) {
        if (from) {
            add_w(D(a), base);
        } else {
            sub_w(D(a), base);
            neg_w(D(a));
        }
    }
    mv8(A[0] + o_angle, lo_b(M68K.d[a]));
}

/* SSPlayer_JumpAngle: the angle of the place, by eighths of a turn */
static void jump_angle(void)
{
    uint32_t a0 = A[0];
    moveq(D(2), 0);
    moveq(D(3), 0);
    move_w(D(2), m68k_rd16(a0 + p_y));
    if (!f_mi()) {
        move_w(D(3), m68k_rd16(a0 + p_x));
        if (!f_mi()) {
            cmp_w(M68K.d[3], M68K.d[2]);
            if (f_cs()) {
                eighth(3, 2, 0x40, false);
                return;
            }
            if (f_eq()) {
                tst_w(M68K.d[3]);
                if (f_eq()) {
                    mv8(a0 + o_angle, 0x40);
                    return;
                }
            }
            eighth(2, 3, 0, true);
            return;
        }
        neg_w(D(3));
        cmp_w(M68K.d[3], M68K.d[2]);
        if (f_cs()) eighth(3, 2, 0x40, true);
        else eighth(2, 3, 0x80, false);
        return;
    }
    neg_w(D(2));                                    /* above the middle */
    move_w(D(3), m68k_rd16(a0 + p_x));
    if (f_mi()) {
        neg_w(D(3));
        cmp_w(M68K.d[3], M68K.d[2]);
        if (f_cs()) eighth(3, 2, 0xC0, false);
        else eighth(2, 3, 0x80, true);
        return;
    }
    cmp_w(M68K.d[3], M68K.d[2]);
    if (f_cs()) eighth(3, 2, 0xC0, true);
    else eighth(2, 3, 0x100, false);
}

/* loc_33D02: the angle of the player at a1 to the object at a0 (the shadow's) */
void abi_loc_33D02(void)
{
    uint32_t a1 = A[1];
    moveq(D(6), 0);
    moveq(D(0), 0);
    move_w(D(0), m68k_rd16(a1 + p_x));
    if (f_mi()) {
        M68K.d[6] = set_b(M68K.d[6], 0xFF);         /* st */
        neg_w(D(0));
    }
    lsl_l(D(0), 7);
    divu_w(D(0), m68k_rd16(a1 + p_z));
    move_b(D(0), m68k_rd8(byte_33D32 + idx(M68K.d[0])));
    move_b(D(6), M68K.d[6]);
    if (f_eq()) {
        sub_b(D(0), 0x80);
        neg_b(D(0));
    }
    tst16(a1 + p_y);
    if (f_mi()) neg_b(D(0));
    mv8(A[0] + o_angle, lo_b(M68K.d[0]));
}

/* SSPlayer_DoLevelCollision: on the tube again */
static void level_collision(void)
{
    uint32_t a0 = A[0];
    move_w(D(0), m68k_rd16(a0 + p_y));
    if (!f_gt()) return;
    muls_w(D(0), (int16_t)lo_w(M68K.d[0]));
    move_w(D(1), m68k_rd16(a0 + p_x));
    muls_w(D(1), (int16_t)lo_w(M68K.d[1]));
    add_w(D(0), M68K.d[1]);
    move_w(D(1), m68k_rd16(a0 + p_z));
    mulu_w(D(1), lo_w(M68K.d[1]));
    ccr_cmp(M68K.d[0], M68K.d[1], 32);
    if (f_cs()) return;
    mv8(a0 + o_routine, 2);
    bclr_m8(a0 + o_status, 2);
    moveq(D(0), 0);
    mv16(a0 + o_x_vel, lo_w(M68K.d[0]));
    mv16(a0 + o_y_vel, lo_w(M68K.d[0]));
    mv16(a0 + o_inertia, lo_w(M68K.d[0]));
    mv8(a0 + p_slide, lo_b(M68K.d[0]));
    bset_m8(a0 + o_status, 6);
    object_move();
    angle_pos();
}

/* SSPlayer_Collision: hit by a bomb */
static void collision(void)
{
    uint32_t a0 = A[0];
    if (tst8(a0 + o_collision_property) == 0) return;
    clr8(a0 + o_collision_property);
    if (tst8(a0 + o_flash) != 0) return;
    clr8(a0 + o_inertia);
    uint16_t rings;
    if (is_sonic()) {
        st8(SS_Swap_Positions_Flag);
        rings = tst16(Ring_count);
    } else {
        clr8(SS_Swap_Positions_Flag);
        rings = tst16(Ring_count_2P);
    }
    if (rings != 0) {
        move_w(D(0), 0xC6);
        call_routine(S2_PlaySound);
    }
    mv8(a0 + o_routine_secondary, 2);
    clr8(a0 + p_hurt);
}

/* SSHurt_Animation: a whole turn; then its rings (object 5B) */
static void hurt_animation(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + p_hurt));
    add_b(D(0), 8);
    mv8(a0 + p_hurt, lo_b(M68K.d[0]));
    if (f_eq()) {
        mv8(a0 + o_routine_secondary, 0);
        mv8(a0 + o_flash, 0x1E);
    }
    add_b(D(0), m68k_rd8(a0 + o_angle));
    andi_m8(a0 + o_render_flags, 0xFC);
    sub_b(D(0), 0x10);
    lsr_b(D(0), 5);
    add_w(D(0), M68K.d[0]);
    mv8(a0 + o_mapping_frame, m68k_rd8(byte_33A92 + idx(M68K.d[0])));
    move_b(D(0), m68k_rd8(byte_33A92 + 1 + idx(M68K.d[0])));
    ori_m8(a0 + o_render_flags, lo_b(M68K.d[0]));
    move_b(D(0), m68k_rd8(a0 + p_hurt));
    sub_b(D(0), 8);
    if (!f_eq()) return;
    mv8(a0 + o_collision_property, lo_b(M68K.d[0]));
    if (tst16(is_sonic() ? Ring_count : Ring_count_2P) == 0) return;
    call_routine(SSAllocateObject);
    if (!f_eq()) return;
    mv32(A[1] + o_parent, a0);
    mv8(A[1] + o_id, 0x5B);
}

/* SSPlayer_SetAnimation: by the eighth of the tube it is at */
static void set_animation(void)
{
    uint32_t a0 = A[0];
    if (btst(m68k_rd8(a0 + o_status), 2)) {
        mv8(a0 + o_anim, 3);
        andi_m8(a0 + o_status, 0xFC);
        return;
    }
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_angle));
    sub_b(D(0), 0x10);
    lsr_b(D(0), 5);
    move_b(D(1), M68K.d[0]);
    add_w(D(0), M68K.d[0]);
    move_b(D(2), m68k_rd8(byte_33E90 + idx(M68K.d[0])));
    cmp_b(M68K.d[2], m68k_rd8(a0 + o_anim));
    if (f_eq()) {
        cmp_b(M68K.d[1], m68k_rd8(a0 + p_eighth));
        if (f_eq()) return;
    }
    mv8(a0 + p_eighth, lo_b(M68K.d[1]));
    mv8(a0 + o_anim, lo_b(M68K.d[2]));
    move_b(D(0), m68k_rd8(byte_33E90 + 1 + idx(M68K.d[0])));
    andi_m8(a0 + o_status, 0xFC);
    ori_m8(a0 + o_status, lo_b(M68K.d[0]));
    cmp_b(M68K.d[1], 1);
    if (!f_eq()) cmp_b(M68K.d[1], 5);
    if (f_eq()) mv16(a0 + p_flip_timer, 0x400);
}

/* SSPlayer_Animate: at the track's speed, flipped to and fro when upright */
static void animate_player(uint32_t scripts)
{
    A[1] = scripts;
    uint32_t a0 = A[0];
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_anim));
    cmp_b(M68K.d[0], m68k_rd8(a0 + o_prev_anim));
    if (!f_eq()) {
        mv8(a0 + o_anim_frame, 0);
        mv8(a0 + o_prev_anim, lo_b(M68K.d[0]));
        mv8(a0 + o_anim_frame_duration, 0);
    }
    subi_m8(a0 + o_anim_frame_duration, 1);
    if (!f_mi()) return;
    add_w(D(0), M68K.d[0]);
    A[1] += sext_w(m68k_rd16(A[1] + idx(M68K.d[0])));
    move_b(D(0), m68k_rd8(SS_player_anim_frame_timer));
    lsr_b(D(0), 1);
    mv8(a0 + o_anim_frame_duration, lo_b(M68K.d[0]));
    cmp_m8(a0 + o_anim, 0);
    if (f_eq()) {
        subi_m8(a0 + p_flip, 1);
        if (!f_gt()) {
            bchg_m8(a0 + o_status, 0);
            bchg_m8(a0 + o_render_flags, 0);
            mv8(a0 + p_flip, m68k_rd8(a0 + p_flip_timer));
        }
    }
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a0 + o_anim_frame));
    move_b(D(0), m68k_rd8(A[1] + 1 + idx(M68K.d[1])));
    if (f_mi()) {
        mv8(a0 + o_anim_frame, 0);
        move_b(D(0), m68k_rd8(A[1] + 1));
    }
    and_b(D(0), 0x7F);
    mv8(a0 + o_mapping_frame, lo_b(M68K.d[0]));
    move_b(D(1), m68k_rd8(a0 + o_status));
    and_b(D(1), 3);
    andi_m8(a0 + o_render_flags, 0xFC);
    ori_m8(a0 + o_render_flags, lo_b(M68K.d[1]));
    addi_m8(a0 + o_anim_frame, 1);
}

/* LoadSSPlayerDynPLC: the frame's tiles to VRAM d4, from the banks at a3 by the frame */
static void load_tiles(void)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[0] + o_mapping_frame));
    cmp_b(M68K.d[0], m68k_rd8(A[4]));
    if (f_eq()) return;
    mv8(A[4], lo_b(M68K.d[0]));
    moveq(D(6), 0);
    cmp_b(M68K.d[0], 4);
    if (!f_lt()) {
        add_w(D(6), 4);
        cmp_b(M68K.d[0], 0x0C);
        if (!f_lt()) {
            add_w(D(6), 4);
            cmp_b(M68K.d[0], 0x10);
            if (!f_lt()) add_b(D(6), 4);
        }
    }
    M68K.d[6] = m68k_rd32(A[3] + idx(M68K.d[6]));
    add_w(D(0), M68K.d[1]);
    add_w(D(0), M68K.d[0]);
    A[2] = Obj09_MapRUnc_345FA;
    A[2] += sext_w(m68k_rd16(A[2] + idx(M68K.d[0])));
    move_w(D(5), next_word());
    sub_w(D(5), 1);
    if (f_mi()) return;
    do {
        moveq(D(1), 0);
        move_w(D(1), next_word());
        move_w(D(3), M68K.d[1]);
        lsr_w(D(3), 8);
        and_w(D(3), 0xF0);
        add_w(D(3), 0x10);
        and_w(D(1), 0x0FFF);
        lsl_w(D(1), 1);
        add_l(D(1), M68K.d[6]);
        move_w(D(2), M68K.d[4]);
        add_w(D(4), M68K.d[3]);
        add_w(D(4), M68K.d[3]);
        call_routine(QueueDMATransfer);
    } while (dbra(D(5)));
}

/* LoadSSSonicDynPLC / LoadSSTailsDynPLC: shown, but every other frame after being hurt */
static void show(bool tails)
{
    uint32_t a0 = A[0];
    move_b(D(0), m68k_rd8(a0 + o_flash));
    if (!f_eq()) {
        sub_b(D(0), 1);
        mv8(a0 + o_flash, lo_b(M68K.d[0]));
        and_b(D(0), 1);
        if (!f_eq()) return;
    }
    call_routine(S2_DisplaySprite);
    A[3] = tails ? dword_349B8 : dword_33AA2;
    A[4] = tails ? Tails_LastLoadedDPLC : Sonic_LastLoadedDPLC;
    move_w(D(4), tails ? 0x6000 : 0x5CA0);
    moveq(D(1), tails ? 0x12 : 0);
    load_tiles();
}

/* The shadow at a, 18 pixels under */
static void make_shadow(uint32_t a)
{
    uint32_t a0 = A[0];
    A[1] = a;
    mv8(a + o_id, 0x63);
    mv16(a + o_x_pos, m68k_rd16(a0 + o_x_pos));
    mv16(a + o_y_pos, m68k_rd16(a0 + o_y_pos));
    add_m16(a + o_y_pos, 0x18);
    mv32(a + o_mappings, Obj63_MapUnc_34492);
    mv16(a + o_art_tile, 0x623C);
    mv8(a + o_render_flags, 4);
    mv8(a + o_priority, 4);
    mv32(a + o_parent, a0);
}

static void init_place(void)
{
    uint32_t a0 = A[0];
    add_w(D(0), m68k_rd16(SS_Offset_X));
    mv16(a0 + o_x_pos, lo_w(M68K.d[0]));
    add_w(D(1), m68k_rd16(SS_Offset_Y));
    mv16(a0 + o_y_pos, lo_w(M68K.d[1]));
    mv8(a0 + o_y_radius, 0x0E);
    mv8(a0 + o_x_radius, 7);
}

static void init_sonic(void)
{
    uint32_t a0 = A[0];
    mv8(a0 + o_routine, 2);
    moveq(D(0), 0);
    mv32(a0 + p_x, M68K.d[0]);
    move_w(D(1), 0x80);
    mv16(a0 + p_y, lo_w(M68K.d[1]));
    mv16(a0 + p_y + 2, lo_w(M68K.d[0]));
    init_place();
    mv32(a0 + o_mappings, Obj09_MapUnc_34212);
    mv16(a0 + o_art_tile, 0x22E5);
    mv8(a0 + o_render_flags, 4);
    mv8(a0 + o_priority, 3);
    mv16(a0 + p_z, 0x6E);
    clr8(SS_Swap_Positions_Flag);
    mv16(a0 + p_flip_timer, 0x400);
    mv8(a0 + o_angle, 0x40);
    mv8(Sonic_LastLoadedDPLC, 1);
    clr8(a0 + p_slide);
    bclr_m8(a0 + o_status, 6);
    clr8(a0 + o_collision_property);
    clr8(a0 + o_flash);
    make_shadow(W(0xB140));
    show(false);
}

static void init_tails(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    moveq(D(0), 0);
    mv16(a0 + p_x, lo_w(M68K.d[0]));
    move_w(D(1), 0x80);
    mv16(a0 + p_y, lo_w(M68K.d[1]));
    init_place();
    mv32(a0 + o_mappings, Obj10_MapUnc_34B3E);
    mv16(a0 + o_art_tile, 0x4300);
    mv8(a0 + o_render_flags, 4);
    mv8(a0 + o_priority, 2);
    mv16(a0 + p_z, 0x80);
    if (tst16(Player_mode) != 0) {
        mv8(a0 + o_priority, 3);
        mv16(a0 + p_z, 0x6E);
    }
    mv16(a0 + p_flip_timer, 0x400);
    mv8(a0 + o_angle, 0x40);
    mv8(Tails_LastLoadedDPLC, 1);
    clr8(a0 + o_collision_property);
    clr8(a0 + o_flash);
    show(true);
    make_shadow(W(0xB180));
    uint32_t a1 = A[1] = W(0xB1C0);                 /* and its tails */
    mv8(a1 + o_id, 0x88);
    mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
    mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
    mv32(a1 + o_mappings, Obj88_MapUnc_34DA8);
    mv16(a1 + o_art_tile, 0x4316);
    mv8(a1 + o_render_flags, 4);
    mv8(a1 + o_priority, m68k_rd8(a0 + o_priority));
    subi_m8(a1 + o_priority, 1);
    mv32(a1 + o_parent, a0);
    mv8(TailsTails_LastLoadedDPLC, 1);
    clr8(a1 + o_flash);
    A[0] = m68k_rd32(a1 + o_parent);
}

static void hurt(void)
{
    hurt_animation();
    swap_positions();
    object_move();
    angle_pos();
}

void abi_Obj09(void)
{
    record_buttons();
    uint32_t t = indexed(Obj09_Index, A[0] + o_routine);
    switch (t) {
    case 0x03391C: init_sonic(); return;
    case 0x0339D6:
        if (tst8(A[0] + o_routine_secondary) != 0) {
            hurt();
            break;
        }
        A[2] = Ctrl_1_Logical;
        move();
        traction();
        swap_positions();
        object_move();
        angle_pos();
        A[2] = Ctrl_1_Logical + 1;
        jump();
        set_animation();
        animate_player(Ani_obj09);
        collision();
        break;
    case 0x033BAE: case 0x033BD8:
        A[2] = Ctrl_1_Logical;
        change_direction();
        move_and_fall();
        jump_angle();
        level_collision();
        swap_positions();
        angle_pos();
        if (t == 0x033BD8) set_animation();
        animate_player(Ani_obj09);
        break;
    default: jump_routine(t); return;
    }
    show(false);
}

/* SSTailsCPU_Control: Sonic's buttons of fifteen frames ago, unless the second controller
 * was used in the last three seconds */
static void tails_control(void)
{
    if (tst8(Two_player_flag) != 0) return;
    if (tst16(Player_mode) != 0) return;
    move_b(D(0), m68k_rd8(Ctrl_2_Held_Logical));
    and_b(D(0), 0x7F);
    if (!f_eq()) {
        moveq(D(0), 0);
        moveq(D(1), 3);
        A[1] = SS_Ctrl_Record_Buf;
        do {
            mv32(A[1], M68K.d[0]);
            mv32(A[1], M68K.d[0]);
        } while (dbra(D(1)));
        mv16(Tails_control_counter, 0xB4);
        return;
    }
    if (tst16(Tails_control_counter) != 0) {
        sub_m16(Tails_control_counter, 1);
        return;
    }
    A[1] = SS_Ctrl_Record_Buf_End - 2;
    mv16(Ctrl_2_Logical, m68k_rd16(A[1]));
}

/* Tails' buttons: the first controller's when alone */
static void tails_buttons(unsigned n)
{
    A[2] = Ctrl_2_Logical + n;
    if (tst16(Player_mode) != 0) A[2] = Ctrl_1_Logical + n;
}

void abi_Obj10(void)
{
    uint32_t t = indexed(Obj10_Index, A[0] + o_routine);
    switch (t) {
    case 0x034804: init_tails(); return;
    case 0x034908:
        if (tst8(A[0] + o_routine_secondary) != 0) {
            hurt();
            break;
        }
        tails_control();
        tails_buttons(0);
        move();
        traction();
        moveq(D(0), 1);
        swap_positions();
        object_move();
        angle_pos();
        tails_buttons(1);
        jump();
        set_animation();
        animate_player(Ani_obj10);
        collision();
        break;
    case 0x0349F2:
        tails_buttons(0);
        change_direction();
        move_and_fall();
        level_collision();
        swap_positions();
        angle_pos();
        jump_angle();
        animate_player(Ani_obj10);
        break;
    case 0x034A24:
        tails_buttons(0);
        change_direction();
        move_and_fall();
        jump_angle();
        level_collision();
        swap_positions();
        angle_pos();
        set_animation();
        animate_player(Ani_obj10);
        break;
    default: jump_routine(t); return;
    }
    show(true);
}
