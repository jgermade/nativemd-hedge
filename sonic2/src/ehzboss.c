/*
 * ehzboss.c - Sonic 2's object 56: Emerald Hill's boss: a flier that lands on its car with a
 * drill (s2disasm Obj56; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 2EF18-2F936).
 */
#include "boss.h"

#define Obj56_Index             0x02EF26u
#define Obj56_FlierStates       0x02F270u
#define Obj56_LandStates        0x02F2B6u
#define Obj56_LeaveStates       0x02F39Cu
#define Obj56_PropellerStates   0x02F55Cu
#define Obj56_WheelStates       0x02F672u
#define Ani_obj56_a             0x02F936u
#define Obj56_MapUnc_2F970      0x02F970u
#define Ani_obj56_b             0x02FA44u
#define Obj56_MapUnc_2FA58      0x02FA58u
#define Ani_obj56_c             0x02FAC8u
#define Obj56_MapUnc_2FAF8      0x02FAF8u
#define Camera_Min_X_pos        W(0xEEC8)

/* o_events' bits: 0 landed, 1 the car goes, 2 it leaves, 3 the drill is off */
enum { o_time = 0x2A, o_step = 0x2C, o_events = 0x2D, o_wheels_y = 0x2E, o_x_start = 0x30, o_parent = 0x34,
       o_y_start = 0x38, o_countdown = 0x3C, o_flash_time = 0x3E };

/* ---- The parts ---- */

/* A new part at a1, its parent this one */
static bool new_part(void)
{
    call_routine(S2_AllocateObjectAfterCurrent);
    if (!f_eq()) return false;
    mv8(A[1] + o_id, 0x56);
    mv32(A[1] + o_parent, A[0]);
    return true;
}

static void part_art(uint32_t mappings, uint16_t tile)
{
    mv32(A[1] + o_mappings, mappings);
    mv16(A[1] + o_art_tile, tile);
    call_routine(Adjust2PArtPointer2);
    mv8(A[1] + o_render_flags, 4);
}

/* loc_2F098: the car's three wheels and its drill */
static void make_car(void)
{
    uint32_t a0 = A[0];
    static const struct { uint8_t priority; int16_t x; uint8_t frame, anim; } wheels[3] = {
        { 2, 0x1C, 4, 1 }, { 2, -0x0C, 4, 1 }, { 3, -0x2C, 6, 2 } };
    for (int i = 0; i < 3; i++) {
        if (!new_part()) continue;
        uint32_t a1 = A[1];
        part_art(Obj56_MapUnc_2FA58, 0x2400);
        mv8(a1 + o_width_pixels, 0x10);
        mv8(a1 + o_priority, wheels[i].priority);
        mv8(a1 + o_y_radius, 0x10);
        mv8(a1 + o_x_radius, 0x10);
        mv16(a1 + o_x_pos, 0x2AF0);
        mv32(a1 + o_y_pos, m68k_rd32(a0 + o_y_pos));
        add_m16(a1 + o_x_pos, (uint16_t)wheels[i].x);
        add_m16(a1 + o_y_pos, 0x0C);
        mv8(a1 + o_routine, 8);
        mv8(a1 + o_mapping_frame, wheels[i].frame);
        mv8(a1 + o_anim, wheels[i].anim);
        mv16(a1 + o_time, 0x0A);
        mv8(a1 + o_subtype, (uint8_t)i);
    }
    if (!new_part()) return;
    uint32_t a1 = A[1];
    part_art(Obj56_MapUnc_2FA58, 0x2400);
    mv8(a1 + o_width_pixels, 0x20);
    mv8(a1 + o_priority, 2);
    mv16(a1 + o_x_pos, 0x2AF0);
    mv32(a1 + o_y_pos, m68k_rd32(a0 + o_y_pos));
    add_m16(a1 + o_x_pos, 0xFFCA);
    add_m16(a1 + o_y_pos, 8);
    mv8(a1 + o_routine, 0x0A);
    mv8(a1 + o_mapping_frame, 1);
    mv8(a1 + o_anim, 0);
}

static void init(void)
{
    uint32_t a0 = A[0];
    mv32(a0 + o_mappings, Obj56_MapUnc_2FAF8);
    mv16(a0 + o_art_tile, 0x23A0);
    ori_m8(a0 + o_render_flags, 4);
    mv8(a0 + o_subtype, 0x81);
    mv16(a0 + o_x_pos, 0x29D0);
    mv16(a0 + o_y_pos, 0x426);
    mv8(a0 + o_width_pixels, 0x20);
    mv8(a0 + o_y_radius, 0x14);
    mv8(a0 + o_priority, 4);
    mv8(a0 + o_collision_flags, 0x0F);
    mv8(a0 + o_collision_property, 8);
    addi_m8(a0 + o_routine, 2);
    mv16(a0 + o_x_start, m68k_rd16(a0 + o_x_pos));
    mv16(a0 + o_y_start, m68k_rd16(a0 + o_y_pos));
    call_routine(Adjust2PArtPointer);
    if (new_part()) {                               /* Robotnik */
        uint32_t a1 = A[1];
        mv32(a0 + o_parent, a1);
        mv32(a1 + o_mappings, Obj56_MapUnc_2FAF8);
        mv16(a1 + o_art_tile, 0x3A0);
        mv8(a1 + o_render_flags, 4);
        mv8(a1 + o_width_pixels, 0x20);
        mv8(a1 + o_priority, 4);
        mv32(a1 + o_x_pos, m68k_rd32(a0 + o_x_pos));
        mv32(a1 + o_y_pos, m68k_rd32(a0 + o_y_pos));
        mv8(a1 + o_routine, 0x0E);
        mv8(a1 + o_anim, 1);
        mv8(a1 + o_render_flags, m68k_rd8(a0 + o_render_flags));
    }
    if (new_part()) {                               /* the car */
        uint32_t a1 = A[1];
        part_art(Obj56_MapUnc_2FA58, 0x400);
        mv8(a1 + o_width_pixels, 0x30);
        mv8(a1 + o_y_radius, 0x10);
        mv8(a1 + o_priority, 3);
        mv16(a1 + o_x_pos, 0x2AF0);
        mv32(a1 + o_y_pos, m68k_rd32(a0 + o_y_pos));
        mv8(a1 + o_routine, 6);
    }
    make_car();
    sub_m16(a0 + o_y_start, 8);
    mv16(a0 + o_x_pos, 0x2AF0);
    mv16(a0 + o_y_pos, 0x2F8);
    if (!new_part()) return;                        /* the propeller */
    uint32_t a1 = A[1];
    part_art(Obj56_MapUnc_2F970, 0x256C);
    mv8(a1 + o_width_pixels, 0x40);
    mv8(a1 + o_priority, 3);
    mv32(a1 + o_x_pos, m68k_rd32(a0 + o_x_pos));
    mv32(a1 + o_y_pos, m68k_rd32(a0 + o_y_pos));
    mv16(a1 + o_time, 0x1E);
    mv8(a1 + o_routine, 4);
}

/* ---- The boss ---- */

/* loc_2F484: turns at the arena's ends */
static void turn_at_ends(void)
{
    uint32_t a0 = A[0];
    move_w(D(0), m68k_rd16(a0 + o_x_pos));
    cmp_w(M68K.d[0], 0x28A0);
    if (f_gt()) {
        cmp_w(M68K.d[0], 0x2B08);
        if (f_lt()) return;
    }
    bchg_m8(a0 + o_status, 0);
    bchg_m8(a0 + o_render_flags, 0);
    neg_m16(a0 + o_x_vel);
}

/* loc_2F4A6: the hits counted by the touch code; at the last, the status' bit 7 */
static void hits(void)
{
    uint32_t a0 = A[0];
    cmp_m8(a0 + o_routine_secondary, 6);
    if (!f_cs()) return;
    tst8(a0 + o_status);
    if (!f_mi()) {
        if (tst8(a0 + o_collision_flags) == 0) boss_flash(a0 + o_flash_time, 0x20, 0x0F);
        return;
    }
    moveq(D(0), 0x64);
    call_routine(S2_AddPoints);
    mv8(a0 + o_routine_secondary, 6);
    mv16(a0 + o_x_vel, 0);
    mv16(a0 + o_y_vel, 0xFE80);
    mv16(a0 + o_countdown, 0xB3);
    bset_m8(a0 + o_events, 3);
    A[1] = m68k_rd32(a0 + o_parent);
    mv8(A[1] + o_anim, 4);
    mv8(A[1] + o_mapping_frame, 6);
    moveq(D(0), 0x40);
    call_routine(S2_LoadPLC);
}

/* With the car: at its wheels' mean height */
static void drive(void)
{
    uint32_t a0 = A[0];
    hits();
    turn_at_ends();
    move_w(D(0), m68k_rd16(a0 + o_wheels_y));
    lsr_w(D(0), 1);
    sub_w(D(0), 0x14);
    mv16(a0 + o_y_pos, lo_w(M68K.d[0]));
    mv16(a0 + o_wheels_y, 0);
    M68K.d[2] = m68k_rd32(a0 + o_x_pos);
    move_w(D(0), m68k_rd16(a0 + o_x_vel));
    ext_l(D(0));
    asl_l(D(0), 8);
    add_l(D(2), M68K.d[0]);
    mv32(a0 + o_x_pos, M68K.d[2]);
}

static void land_on_car(void)
{
    uint32_t t = indexed(Obj56_LandStates, A[0] + o_step);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x02F2BA:
        cmp_m16(a0 + o_y_pos, 0x41E);
        if (f_lt()) {
            add_m16(a0 + o_y_pos, 1);
            break;
        }
        addi_m8(a0 + o_step, 2);
        bset_m8(a0 + o_events, 0);
        mv16(a0 + o_time, 0x3C);
        break;
    case 0x02F2E0:
        sub_m16(a0 + o_time, 1);
        if (!f_mi()) break;
        mv16(a0 + o_x_vel, 0xFE00);
        addi_m8(a0 + o_routine_secondary, 2);
        mv8(a0 + o_collision_flags, 0x0F);
        bset_m8(a0 + o_events, 1);
        break;
    default: jump_routine(t); return;
    }
    jump_routine(S2_DisplaySprite);
}

static void explode(void)
{
    uint32_t a0 = A[0];
    sub_m16(a0 + o_countdown, 1);
    if (f_mi()) {
        clr16(a0 + o_x_vel);
        addi_m8(a0 + o_routine_secondary, 2);
        mv16(a0 + o_countdown, 0xFFDA);
        mv16(a0 + o_time, 0x0C);
        return;
    }
    abi_Boss_LoadExplosion();
    call_routine(S2_ObjectMoveAndFall);
    call_routine(S2_ObjCheckFloorDist);
    tst_w(M68K.d[1]);
    if (!f_mi()) return;
    add_m16(a0 + o_y_pos, lo_w(M68K.d[1]));
    mv16(a0 + o_y_vel, 0);
}

/* The propeller out again; up, and away. False when it deletes itself. */
static bool leave(void)
{
    uint32_t t = indexed(Obj56_LeaveStates, A[0] + o_step);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x02F3A2: {
        bclr_m8(a0 + o_events, 0);
        if (!new_part()) break;
        uint32_t a1 = A[1];
        part_art(Obj56_MapUnc_2F970, 0x256C);
        mv8(a1 + o_width_pixels, 0x20);
        mv8(a1 + o_priority, 3);
        mv32(a1 + o_x_pos, m68k_rd32(a0 + o_x_pos));
        mv32(a1 + o_y_pos, m68k_rd32(a0 + o_y_pos));
        add_m16(a1 + o_y_pos, 0x0C);
        mv8(a1 + o_status, m68k_rd8(a0 + o_status));
        mv8(a1 + o_render_flags, m68k_rd8(a0 + o_render_flags));
        mv8(a1 + o_routine, 0x0C);
        mv8(a1 + o_anim, 2);
        mv16(a1 + o_time, 0x10);
        mv16(a0 + o_time, 0x32);
        addi_m8(a0 + o_step, 2);
        call_routine(PlayLevelMusic);
        mv8(Boss_defeated_flag, 1);
        break;
    }
    case 0x02F424:
        sub_m16(a0 + o_time, 1);
        if (!f_mi()) break;
        bset_m8(a0 + o_events, 2);
        mv16(a0 + o_time, 0x60);
        addi_m8(a0 + o_step, 2);
        call_routine(LoadPLC_AnimalExplosion);
        break;
    case 0x02F442:
        sub_m16(a0 + o_time, 1);
        if (f_mi()) {
            bset_m8(a0 + o_status, 0);
            bset_m8(a0 + o_render_flags, 0);
            add_m16(a0 + o_x_pos, 6);
        } else {
            sub_m16(a0 + o_y_pos, 1);
        }
        cmp_m16(Camera_Max_X_pos, 0x2AB0);
        if (f_cs()) {
            add_m16(Camera_Max_X_pos, 2);
            break;
        }
        if (on_screen(a0)) break;
        A[1] = m68k_rd32(a0 + o_parent);            /* the original drops its return here */
        call_routine(S2_DeleteObject2);
        jump_routine(S2_DeleteObject);
        return false;
    default: call_routine(t); break;
    }
    return true;
}

static void flier(void)
{
    uint32_t t = indexed(Obj56_FlierStates, A[0] + o_routine_secondary);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x02F27C:                                  /* down from the right */
        mv8(a0 + o_collision_flags, 0);
        cmp_m16(a0 + o_x_pos, 0x29D0);
        if (f_gt()) {
            sub_m16(a0 + o_x_pos, 1);
            add_m16(a0 + o_y_pos, 1);
        } else {
            mv16(a0 + o_x_pos, 0x29D0);
            addi_m8(a0 + o_routine_secondary, 2);
        }
        break;
    case 0x02F2A8: land_on_car(); return;
    case 0x02F304: drive(); break;
    case 0x02F336: explode(); break;
    case 0x02F374:
        sub_m16(a0 + o_time, 1);
        if (f_mi()) {
            addi_m8(a0 + o_routine_secondary, 2);
            mv8(a0 + o_step, 0);
        }
        break;
    case 0x02F38A:
        if (!leave()) return;
        break;
    default: jump_routine(t); return;
    }
    jump_routine(S2_DisplaySprite);
}

/* ---- The propeller ---- */

static void propeller(void)
{
    uint32_t t = indexed(Obj56_PropellerStates, A[0] + o_routine_secondary);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x02F560: {
        A[1] = m68k_rd32(a0 + o_parent);
        uint32_t a1 = A[1];
        cmp_m8(a1, 0x56);
        if (!f_eq()) {
            jump_routine(S2_DeleteObject);
            return;
        }
        if (btst(m68k_rd8(a1 + o_events), 0)) {     /* folds */
            mv8(a0 + o_anim, 1);
            mv16(a0 + o_time, 0x18);
            addi_m8(a0 + o_routine_secondary, 2);
            move_b(D(0), 0xF8);
            call_routine(S2_PlaySound);
        } else {
            move_b(D(0), m68k_rd8(Vint_runcount_low));
            and_b(D(0), 0x1F);
            if (f_eq()) {
                move_b(D(0), 0xDE);
                call_routine(S2_PlaySound);
            }
        }
        a1 = A[1];
        mv16(a0 + o_x_pos, m68k_rd16(a1 + o_x_pos));
        mv16(a0 + o_y_pos, m68k_rd16(a1 + o_y_pos));
        mv8(a0 + o_status, m68k_rd8(a1 + o_status));
        mv8(a0 + o_render_flags, m68k_rd8(a1 + o_render_flags));
        animate(Ani_obj56_a);
        break;
    }
    case 0x02F5C6:
        sub_m16(a0 + o_time, 1);
        if (!f_mi()) {
            animate(Ani_obj56_a);
            break;
        }
        cmp_m16(a0 + o_time, 0xFFF0);
        if (!f_gt()) {
            jump_routine(S2_DeleteObject);
            return;
        }
        mv8(a0 + o_priority, 4);
        add_m16(a0 + o_y_pos, 1);
        break;
    default: jump_routine(t); return;
    }
    jump_routine(S2_DisplaySprite);
}

/* ---- The car, its wheels and its drill ---- */

/* A pixel to the left until `x`; true there */
static bool come_in(uint16_t x)
{
    uint32_t a0 = A[0];
    cmp_m16(a0 + o_x_pos, x);
    if (f_gt()) {
        sub_m16(a0 + o_x_pos, 1);
        return false;
    }
    mv16(a0 + o_x_pos, x);
    addi_m8(a0 + o_routine_secondary, 2);
    return true;
}

static void car(void)
{
    uint32_t a0 = A[0];
    if (tst8(a0 + o_routine_secondary) == 0) {
        cmp_m16(Camera_Min_X_pos, 0x28F0);
        if (!f_cs()) come_in(0x29D0);
        jump_routine(S2_DisplaySprite);
        return;
    }
    A[1] = m68k_rd32(a0 + o_parent);
    uint32_t a1 = A[1];
    if (btst(m68k_rd8(a1 + o_events), 1) && !btst(m68k_rd8(a1 + o_events), 2)) {
        mv16(a0 + o_x_pos, m68k_rd16(a1 + o_x_pos));
        mv16(a0 + o_y_pos, m68k_rd16(a1 + o_y_pos));
        add_m16(a0 + o_y_pos, 8);
        mv8(a0 + o_status, m68k_rd8(a1 + o_status));
        if (!f_mi()) mv8(a0 + o_render_flags, m68k_rd8(a1 + o_render_flags));
    }
    jump_routine(S2_DisplaySprite);
}

/* On the floor? The distance added */
static bool on_floor(void)
{
    call_routine(S2_ObjCheckFloorDist);
    tst_w(M68K.d[1]);
    return f_mi();
}

/* The two front wheels' heights carry the boss */
static void add_height(void)
{
    uint32_t a0 = A[0];
    cmp_m8(a0 + o_priority, 2);
    if (!f_eq()) return;
    move_w(D(0), m68k_rd16(a0 + o_y_pos));
    A[1] = m68k_rd32(a0 + o_parent);
    add_m16(A[1] + o_wheels_y, lo_w(M68K.d[0]));
}

static void wheel(void)
{
    uint32_t t = indexed(Obj56_WheelStates, A[0] + o_routine_secondary);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x02F67C: {
        cmp_m16(Camera_Min_X_pos, 0x28F0);
        if (f_cs()) break;
        mv16(a0 + o_y_vel, 0x100);
        cmp_m8(a0 + o_subtype, 1);
        come_in(f_gt() ? 0x29A4 : f_eq() ? 0x29C4 : 0x29EC);
        call_routine(S2_ObjectMoveAndFall);
        if (on_floor()) add_m16(a0 + o_y_pos, lo_w(M68K.d[1]));
        if (tst8(a0 + o_routine_secondary) != 0) mv16(a0 + o_x_vel, 0xFE00);
        animate(Ani_obj56_b);
        break;
    }
    case 0x02F714:
        A[1] = m68k_rd32(a0 + o_parent);
        cmp_m8(A[1], 0x56);
        if (!f_eq()) {
            jump_routine(S2_DeleteObject);
            return;
        }
        if (!btst(m68k_rd8(A[1] + o_events), 1)) break;
        addi_m8(a0 + o_routine_secondary, 2);
        add_height();
        break;
    case 0x02F746:
        A[1] = m68k_rd32(a0 + o_parent);
        cmp_m8(A[1], 0x56);
        if (!f_eq()) {
            jump_routine(S2_DeleteObject);
            return;
        }
        mv8(a0 + o_status, m68k_rd8(A[1] + o_status));
        mv8(a0 + o_render_flags, m68k_rd8(A[1] + o_render_flags));
        tst8(a0 + o_status);
        if (f_mi()) addi_m8(a0 + o_routine_secondary, 2);
        turn_at_ends();
        call_routine(S2_ObjectMoveAndFall);
        if (on_floor()) add_m16(a0 + o_y_pos, lo_w(M68K.d[1]));
        mv16(a0 + o_y_vel, 0x100);
        add_height();
        animate(Ani_obj56_b);
        break;
    case 0x02F7A6:                                  /* the boss is beaten: they roll off */
        sub_m16(a0 + o_time, 1);
        if (!f_mi()) break;
        addi_m8(a0 + o_routine_secondary, 2);
        mv16(a0 + o_time, 0x0A);
        mv16(a0 + o_y_vel, 0xFD00);
        cmp_m8(a0 + o_priority, 2);
        if (!f_eq()) neg_m16(a0 + o_x_vel);
        break;
    case 0x02F7D2:
        sub_m16(a0 + o_time, 1);
        if (!f_mi()) break;
        call_routine(S2_ObjectMoveAndFall);
        if (on_floor()) {
            mv16(a0 + o_y_vel, 0xFE00);
            add_m16(a0 + o_y_pos, lo_w(M68K.d[1]));
        }
        jump_routine(S2_MarkObjGone);
        return;
    default: jump_routine(t); return;
    }
    jump_routine(S2_DisplaySprite);
}

/* loc_2F8AA: with one hit left, the drill shoots at a player in front */
static void aim_drill(void)
{
    uint32_t a0 = A[0], a1 = A[1];
    cmp_m8(a1 + o_collision_property, 1);
    if (!f_eq()) return;
    move_w(D(0), m68k_rd16(a0 + o_x_pos));
    sub_w(D(0), m68k_rd16(MainCharacter + o_x_pos));
    bool right = f_mi();
    if (btst(m68k_rd8(a1 + o_status), 0) != right) return;
    bset_m8(a1 + o_events, 3);
}

static void drill(void)
{
    uint32_t a0 = A[0];
    if (tst8(a0 + o_routine_secondary) == 0) {
        cmp_m16(Camera_Min_X_pos, 0x28F0);
        if (!f_cs()) come_in(0x299A);
        jump_routine(S2_DisplaySprite);
        return;
    }
    A[1] = m68k_rd32(a0 + o_parent);
    uint32_t a1 = A[1];
    cmp_m8(a1, 0x56);
    if (!f_eq()) {
        jump_routine(S2_DeleteObject);
        return;
    }
    if (btst(m68k_rd8(a1 + o_events), 3)) {
        move_w(D(0), 0xFFFD);
        if (btst(m68k_rd8(a0 + o_status), 0)) neg_w(D(0));
        add_m16(a0 + o_x_pos, lo_w(M68K.d[0]));
        animate(Ani_obj56_b);
        jump_routine(S2_DisplaySprite);
        return;
    }
    aim_drill();
    if (btst(m68k_rd8(a1 + o_events), 1)) {
        mv8(a0 + o_collision_flags, 0x8B);
        mv16(a0 + o_x_pos, m68k_rd16(a1 + o_x_pos));
        mv16(a0 + o_y_pos, m68k_rd16(a1 + o_y_pos));
        mv8(a0 + o_status, m68k_rd8(a1 + o_status));
        mv8(a0 + o_render_flags, m68k_rd8(a1 + o_render_flags));
        add_m16(a0 + o_y_pos, 0x10);
        move_w(D(0), 0xFFCA);
        if (btst(m68k_rd8(a0 + o_status), 0)) neg_w(D(0));
        add_m16(a0 + o_x_pos, lo_w(M68K.d[0]));
        animate(Ani_obj56_b);
    }
    jump_routine(S2_DisplaySprite);
}

/* ---- Robotnik ---- */

static void robotnik(void)
{
    uint32_t a0 = A[0];
    A[1] = m68k_rd32(a0 + o_parent);
    uint32_t a1 = A[1];
    mv32(a0 + o_x_pos, m68k_rd32(a1 + o_x_pos));
    mv32(a0 + o_y_pos, m68k_rd32(a1 + o_y_pos));
    mv8(a0 + o_status, m68k_rd8(a1 + o_status));
    mv8(a0 + o_render_flags, m68k_rd8(a1 + o_render_flags));
    move_b(D(0), m68k_rd8(a1 + o_flash_time));
    cmp_b(M68K.d[0], 0x1F);
    if (f_eq()) mv8(a0 + o_anim, 2);
    cmp_m8(MainCharacter + o_routine, 4);
    if (!f_eq()) cmp_m8(Sidekick + o_routine, 4);
    if (f_eq()) {
        cmp_m8(a0 + o_anim, 2);
        if (!f_eq()) mv8(a0 + o_anim, 3);
    }
    animate(Ani_obj56_c);
    jump_routine(S2_DisplaySprite);
}

void abi_Obj56(void)
{
    uint32_t t = indexed(Obj56_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x02EF36: init(); break;
    case 0x02F262: flier(); break;
    case 0x02F54E: propeller(); break;
    case 0x02F5F6: car(); break;
    case 0x02F664: wheel(); break;
    case 0x02F7F4: drill(); break;
    case 0x02F52A:                                  /* the propeller coming out */
        sub_m16(a0 + o_y_pos, 1);
        sub_m16(a0 + o_time, 1);
        if (f_mi()) {
            mv8(a0 + o_routine, 4);
            animate(Ani_obj56_a);
        }
        jump_routine(S2_DisplaySprite);
        break;
    case 0x02F8DA: robotnik(); break;
    default: jump_routine(t); break;
    }
}
