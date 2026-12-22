/*
 * wfzboss.c - Sonic 2's object C5: Wing Fortress's boss: the laser's case, the walls that shut
 * the player in, the platforms with their spikes, the laser and Robotnik on his own platform
 * (s2disasm ObjC5; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 3C442-3CCD8).
 */
#include "objops.h"

#define ObjC5_Index             0x03C450u
#define ObjC5_CaseStates        0x03C488u
#define ObjC5_WallStates        0x03C772u
#define ObjC5_ReleaserStates    0x03C7FCu
#define ObjC5_PlatformStates    0x03C8EAu
#define ObjC5_HurtStates        0x03C9B8u
#define ObjC5_ShooterStates     0x03CA06u
#define ObjC5_LaserStates       0x03CA66u
#define ObjC5_LaserFrames       0x03CB26u
#define ObjC5_LaserCollision    0x03CB2Cu
#define ObjC5_RobotnikStates    0x03CB4Cu
#define ChildObjC5_Wall         0x03CC60u
#define ChildObjC5_Platform     0x03CC64u
#define ChildObjC5_Hurt         0x03CC68u
#define ChildObjC5_Shooter      0x03CC6Cu
#define ChildObjC5_Releaser     0x03CC70u
#define ChildObjC5_Laser        0x03CC74u
#define ChildObjC5_Robotnik     0x03CC78u
#define ChildObjC5_RobotnikPlatform 0x03CC7Cu
#define Ani_objC5               0x03CCB2u
#define Ani_objC5_objC6         0x03D0D8u
#define loc_3B7BC               0x03B7BCu       /* the players on it off */
#define Camera_Max_Y_pos        W(0xEEC6)
#define Camera_Max_Y_pos_target W(0xEECE)
#define Normal_palette_line2_1  W(0xFB22)

/* The status bits of the case: 2 it goes, 3 the laser shot, 4 it can be hit, 5 beaten, 6 open */
enum { o_timer = 0x2A, o_parent = 0x2C, o_which = 0x2E, o_blink = 0x2F, o_count = 0x30,
       o_left = 0x34, o_right = 0x36, o_shooter = 0x3C, o_child = 0x3E };

static bool parent_status(unsigned bit)
{
    movea_w(1, m68k_rd16(A[0] + o_parent));
    return btst(m68k_rd8(A[1] + o_status), bit);
}

static uint32_t child(uint32_t table)
{
    A[2] = table;
    call_routine(LoadChildObject);
    return A[1];
}

/* The player's side: d1 as it is, or to the left */
static void speed_to_player(uint16_t speed)
{
    call_routine(Obj_GetOrientationToPlayer);
    move_w(D(1), speed);
    tst_w(M68K.d[0]);
    if (f_eq()) neg_w(D(1));
    mv16(A[0] + o_x_vel, lo_w(M68K.d[1]));
}

/* ---- The laser's case, the boss itself ---- */

/* True past its limit on the side it goes to */
static bool past_limit(void)
{
    uint32_t a0 = A[0];
    move_w(D(0), m68k_rd16(a0 + o_x_pos));
    tst16(a0 + o_x_vel);
    if (!f_mi()) {
        cmp_w(M68K.d[0], m68k_rd16(a0 + o_right));
        return !f_cs();
    }
    cmp_w(M68K.d[0], m68k_rd16(a0 + o_left));
    return f_cs();
}

static void case_start(void)
{
    uint32_t a0 = A[0], a1;
    addi_m8(a0 + o_routine_secondary, 2);
    mv16(a0 + o_y_vel, 0x40);
    a1 = child(ChildObjC5_Wall);
    sub_m16(a1 + o_x_pos, 0x88);
    add_m16(a1 + o_y_pos, 0x60);
    a1 = child(ChildObjC5_Wall);
    add_m16(a1 + o_x_pos, 0x88);
    add_m16(a1 + o_y_pos, 0x60);
    child(ChildObjC5_Shooter);
    child(ChildObjC5_Releaser);
    child(ChildObjC5_Robotnik);
    mv16(a0 + o_timer, 0x5A);
    moveq(D(0), -7);
    call_routine(S2_PlaySound);
}

static void case_x_speed(void)
{
    addi_m8(A[0] + o_routine_secondary, 2);
    speed_to_player(0x100);
    bset_m8(A[0] + o_status, 2);
    mv16(A[0] + o_timer, 0x70);
}

/* ObjC5_CaseDefeated's end: the music, the camera down, gone */
static void case_end(void)
{
    moveq(D(0), -0x71);
    call_routine(S2_PlayMusic);
    move_w(D(0), 0x720);
    mv16(Camera_Max_Y_pos_target, lo_w(M68K.d[0]));
    mv16(Camera_Max_Y_pos, lo_w(M68K.d[0]));
    call_routine(S2_DeleteObject);
}

/* False once it is gone: no hits then */
static bool laser_case(void)
{
    uint32_t t = indexed(ObjC5_CaseStates, A[0] + o_routine_secondary);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x03C4A8:
        addi_m8(a0 + o_routine_secondary, 2);
        mv8(a0 + o_collision_flags, 0);
        mv8(a0 + o_collision_property, 8);
        move_w(D(0), 0x442);
        mv16(Camera_Max_Y_pos_target, lo_w(M68K.d[0]));
        mv16(Camera_Max_Y_pos, lo_w(M68K.d[0]));
        move_w(D(0), m68k_rd16(a0 + o_x_pos));
        sub_w(D(0), 0x60);
        mv16(a0 + o_left, lo_w(M68K.d[0]));
        add_w(D(0), 0xC0);
        mv16(a0 + o_right, lo_w(M68K.d[0]));
        break;
    case 0x03C4DC:                              /* the player near */
        call_routine(Obj_GetOrientationToPlayer);
        add_w(D(2), 0x20);
        cmp_w(M68K.d[2], 0x40);
        if (f_cs()) case_start();
        break;
    case 0x03C552:
        sub_m16(a0 + o_timer, 1);
        if (!f_mi()) break;
        addi_m8(a0 + o_routine_secondary, 2);
        mv16(a0 + o_timer, 0x60);
        moveq(D(0), -0x6D);
        call_routine(S2_PlayMusic);
        break;
    case 0x03C570:                              /* down */
        sub_m16(a0 + o_timer, 1);
        if (!f_eq()) { call_routine(S2_ObjectMove); break; }
        addi_m8(a0 + o_routine_secondary, 2);
        clr16(a0 + o_y_vel);
        break;
    case 0x03C58A: case_x_speed(); break;
    case 0x03C5B0:                              /* from side to side */
        sub_m16(a0 + o_timer, 1);
        if (f_mi()) {
            addi_m8(a0 + o_routine_secondary, 2);
            clr8(a0 + o_anim);
            break;
        }
        if (past_limit()) neg_m16(a0 + o_x_vel);
        call_routine(S2_ObjectMove);
        break;
    case 0x03C5E8: animate(Ani_objC5); break;   /* it opens, it shuts */
    case 0x03C5F6:
        addi_m8(a0 + o_routine_secondary, 2);
        mv16(a0 + o_timer, 0x0E);
        movea_w(1, m68k_rd16(a0 + o_shooter));
        mv8(A[1] + o_routine_secondary, 4);
        break;
    case 0x03C60E:                              /* the shooter comes down */
        sub_m16(a0 + o_timer, 1);
        if (!f_eq()) {
            movea_w(1, m68k_rd16(a0 + o_shooter));
            add_m16(A[1] + o_y_pos, 1);
            break;
        }
        addi_m8(a0 + o_routine_secondary, 2);
        mv16(a0 + o_timer, 0x40);
        bset_m8(a0 + o_status, 4);
        bset_m8(a0 + o_status, 6);
        mv8(a0 + o_collision_flags, 6);
        break;
    case 0x03C640:
        sub_m16(a0 + o_timer, 1);
        if (!f_mi()) break;
        addi_m8(a0 + o_routine_secondary, 2);
        child(ChildObjC5_Laser);
        break;
    case 0x03C65C:                              /* the laser out: after the player */
        movea_w(1, m68k_rd16(a0 + o_child));
        if (!btst(m68k_rd8(A[1] + o_status), 2)) break;
        addi_m8(a0 + o_routine_secondary, 2);
        mv16(a0 + o_timer, 0x80);
        speed_to_player(0x80);
        break;
    case 0x03C68C:
        sub_m16(a0 + o_timer, 1);
        if (!f_mi()) {
            if (past_limit()) clr16(a0 + o_x_vel);
            call_routine(S2_ObjectMove);
            break;
        }
        addi_m8(a0 + o_routine_secondary, 2);
        mv16(a0 + o_timer, 0x0E);
        bclr_m8(a0 + o_status, 3);
        bclr_m8(a0 + o_status, 4);
        bclr_m8(a0 + o_status, 6);
        clr8(a0 + o_collision_flags);
        movea_w(1, m68k_rd16(a0 + o_child));
        call_routine(S2_DeleteObject2);
        break;
    case 0x03C6E4:                              /* the shooter goes up */
        sub_m16(a0 + o_timer, 1);
        if (!f_eq()) {
            movea_w(1, m68k_rd16(a0 + o_shooter));
            sub_m16(A[1] + o_y_pos, 1);
            break;
        }
        addi_m8(a0 + o_routine_secondary, 2);
        mv8(a0 + o_anim, 1);
        break;
    case 0x03C704:                              /* again; shown twice */
        mv8(a0 + o_routine_secondary, 8);
        case_x_speed();
        call_routine(S2_DisplaySprite);
        break;
    case 0x03C712:                              /* beaten */
        clr8(a0 + o_collision_flags);
        st8(a0 + o_collision_property);
        bclr_m8(a0 + o_status, 6);
        sub_m16(a0 + o_count, 1);
        if (f_mi()) { case_end(); return false; }
        call_routine(S2_Boss_LoadExplosion);
        break;
    default: call_routine(t); return true;
    }
    call_routine(S2_DisplaySprite);
    return true;
}

static void handle_hits(void)
{
    uint32_t a0 = A[0];
    if (tst8(a0 + o_collision_property) == 0) {
        moveq(D(0), 0x64);
        call_routine(S2_AddPoints);
        clr8(a0 + o_collision_flags);
        mv16(a0 + o_count, 0xEF);
        mv8(a0 + o_routine_secondary, 0x1E);
        bset_m8(a0 + o_status, 5);
        bclr_m8(a0 + o_status, 6);
        return;
    }
    if (tst8(a0 + o_collision_flags) != 0) return;
    if (tst8(a0 + o_count) == 0) {
        if (!btst(m68k_rd8(a0 + o_status), 6)) return;
        mv8(a0 + o_count, 0x20);
        move_w(D(0), 0xAC);
        call_routine(S2_PlaySound);
    }
    A[1] = Normal_palette_line2_1;
    moveq(D(0), 0);
    if (tst16(A[1]) == 0) move_w(D(0), 0xEEE);
    mv16(A[1], lo_w(M68K.d[0]));
    subi_m8(a0 + o_count, 1);
    if (!f_eq()) return;
    if (btst(m68k_rd8(a0 + o_status), 4)) mv8(a0 + o_collision_flags, 6);
}

/* ---- The walls ---- */

static void wall_display(void)
{
    bclr_m8(A[0] + o_blink, 0);
    call_routine(S2_DisplaySprite);
}

static void wall_fades(void)
{
    uint32_t a0 = A[0];
    subi_m8(a0 + o_anim_frame_duration, 1);
    if (!f_mi()) return;
    move_b(D(0), m68k_rd8(a0 + o_anim_frame_duration));
    move_b(D(1), m68k_rd8(a0 + o_anim_frame));
    addi_b(D(0), 2);
    if (!f_mi()) { wall_display(); return; }
    mv8(a0 + o_anim_frame_duration, lo_b(M68K.d[1]));
    subi_m8(a0 + o_count, 1);
    if (!f_mi()) { wall_display(); return; }
    mv8(a0 + o_count, 0x10);
    addi_b(D(1), 1);
    cmp_b(M68K.d[1], 5);
    if (!f_cs()) { call_routine(S2_DeleteObject); return; }
    mv8(a0 + o_anim_frame, lo_b(M68K.d[1]));
    mv8(a0 + o_anim_frame_duration, lo_b(M68K.d[1]));
    wall_display();
}

static void wall(void)
{
    uint32_t t = indexed(ObjC5_WallStates, A[0] + o_routine_secondary);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x03C778:
        addi_m8(a0 + o_routine_secondary, 2);
        mv8(a0 + o_mapping_frame, 0x0C);
        call_routine(S2_DisplaySprite);
        break;
    case 0x03C786:
        if (parent_status(5)) {
            addi_m8(a0 + o_routine_secondary, 2);
            mv8(a0 + o_count, 4);
        } else if (bchg_m8(a0 + o_blink, 0)) {
            break;
        }
        call_routine(S2_DisplaySprite);
        break;
    case 0x03C7AE: wall_fades(); break;
    default: call_routine(t); break;
    }
    a0 = A[0];
    if (tst8(a0) == 0) return;
    uint16_t x = m68k_rd16(a0 + o_x_pos);
    move_w(D(1), 0x13);
    move_w(D(2), 0x40);
    move_w(D(3), 0x80);
    move_w(D(4), x);
    jump_routine(S2_SolidObject);
}

/* ---- The platforms and what lets them out ---- */

static void release(void)
{
    uint32_t a0 = A[0];
    mv16(a0 + o_timer, 0x80);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_which));
    addi_b(D(0), 1);
    cmp_b(M68K.d[0], 3);
    if (!f_cs()) moveq(D(0), 0);
    mv8(a0 + o_which, lo_b(M68K.d[0]));
    if (tst8(a0 + o_count + idx(M68K.d[0])) != 0) return;
    st8(a0 + o_count + idx(M68K.d[0]));
    child(ChildObjC5_Platform);
    uint8_t which = m68k_rd8(a0 + o_which);
    mv8(A[1] + o_which, which);
}

static void releaser(void)
{
    uint32_t t = indexed(ObjC5_ReleaserStates, A[0] + o_routine_secondary);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x03C806:
        addi_m8(a0 + o_routine_secondary, 2);
        mv8(a0 + o_mapping_frame, 5);
        add_m16(a0 + o_y_pos, 8);
        break;
    case 0x03C818:
        if (!parent_status(2)) break;
        addi_m8(a0 + o_routine_secondary, 2);
        mv16(a0 + o_timer, 0x40);
        mv16(a0 + o_y_vel, 0x40);
        break;
    case 0x03C83C:
        sub_m16(a0 + o_timer, 1);
        if (!f_eq()) { call_routine(S2_ObjectMove); break; }
        addi_m8(a0 + o_routine_secondary, 2);
        clr16(a0 + o_y_vel);
        mv16(a0 + o_timer, 0x10);
        break;
    case 0x03C85C:
        if (parent_status(5)) {
            addi_m8(a0 + o_routine_secondary, 2);
            bset_m8(a0 + o_status, 5);
            break;
        }
        sub_m16(a0 + o_timer, 1);
        if (f_eq()) release();
        break;
    case 0x03C8B4:
        movea_w(1, m68k_rd16(a0 + o_parent));
        cmp_m8(A[1], 0xC5);
        if (!f_eq()) { jump_routine(S2_DeleteObject); return; }
        call_routine(S2_Boss_LoadExplosion);
        break;
    default: jump_routine(t); return;
    }
    jump_routine(S2_DisplaySprite);
}

static void platform_solid(void)
{
    uint16_t x = m68k_rd16(A[0] + o_x_pos);
    call_routine(S2_ObjectMove);
    move_w(D(1), 0x10);
    move_w(D(2), 8);
    move_w(D(3), 8);
    move_w(D(4), x);
    call_routine(S2_PlatformObject);
}

/* The case beaten: an explosion in its place, the spikes gone, and the state is left */
static bool platform_explodes(void)
{
    if (!parent_status(5)) return false;
    call_routine(loc_3B7BC);
    uint32_t a0 = A[0];
    mv8(a0 + o_id, 0x58);
    clr8(a0 + o_routine);
    movea_w(1, m68k_rd16(a0 + o_shooter));
    call_routine(S2_DeleteObject2);
    return true;
}

static void platform(void)
{
    uint32_t t = indexed(ObjC5_PlatformStates, A[0] + o_routine_secondary);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x03C8F0:
        addi_m8(a0 + o_routine_secondary, 2);
        mv8(a0 + o_anim, 3);
        mv8(a0 + o_mapping_frame, 7);
        mv16(a0 + o_y_vel, 0x100);
        mv16(a0 + o_timer, 0x60);
        child(ChildObjC5_Hurt);
        break;
    case 0x03C916:                              /* down */
        if (platform_explodes()) break;
        sub_m16(a0 + o_timer, 1);
        if (f_eq()) {
            addi_m8(a0 + o_routine_secondary, 2);
            mv16(a0 + o_timer, 0x60);
            mv16(a0 + o_x_vel, 0xFF00);
            mv16(a0 + o_left, m68k_rd16(a0 + o_y_pos));
        }
        platform_solid();
        break;
    case 0x03C93E:                              /* left and right, up and down about its height */
        if (platform_explodes()) break;
        sub_m16(a0 + o_timer, 1);
        if (f_eq()) {
            mv16(a0 + o_timer, 0xC0);
            neg_m16(a0 + o_x_vel);
        }
        moveq(D(0), 4);
        move_w(D(1), m68k_rd16(a0 + o_y_pos));
        cmp_w(M68K.d[1], m68k_rd16(a0 + o_left));
        if (!f_cs()) neg_w(D(0));
        add_m16(a0 + o_y_vel, lo_w(M68K.d[0]));
        platform_solid();
        break;
    default: call_routine(t); break;
    }
    animate(Ani_objC5);
    if (tst8(A[0]) != 0) jump_routine(S2_DisplaySprite);
}

static void platform_hurt(void)
{
    uint32_t t = indexed(ObjC5_HurtStates, A[0] + o_routine_secondary);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x03C9BC:
        addi_m8(a0 + o_routine_secondary, 2);
        mv8(a0 + o_collision_flags, 0x98);
        break;
    case 0x03C9C8:
        if (parent_status(5)) { jump_routine(S2_DeleteObject); break; }
        mv16(a0 + o_x_pos, m68k_rd16(A[1] + o_x_pos));
        move_w(D(0), m68k_rd16(A[1] + o_y_pos));
        add_w(D(0), 0x0C);
        mv16(a0 + o_y_pos, lo_w(M68K.d[0]));
        break;
    default: jump_routine(t); break;
    }
}

/* ---- The laser ---- */

static void shooter(void)
{
    if (parent_status(5)) { jump_routine(S2_DeleteObject); return; }
    uint32_t t = indexed(ObjC5_ShooterStates, A[0] + o_routine_secondary);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x03CA0C:
        addi_m8(a0 + o_routine_secondary, 2);
        mv8(a0 + o_mapping_frame, 4);
        break;
    case 0x03CA1A:
        movea_w(1, m68k_rd16(a0 + o_parent));
        mv16(a0 + o_x_pos, m68k_rd16(A[1] + o_x_pos));
        mv16(a0 + o_y_pos, m68k_rd16(A[1] + o_y_pos));
        break;
    case 0x03CA2E:
        movea_w(1, m68k_rd16(a0 + o_parent));
        mv16(a0 + o_x_pos, m68k_rd16(A[1] + o_x_pos));
        break;
    default: jump_routine(t); return;
    }
    jump_routine(S2_DisplaySprite);
}

/* Shown one frame of $C, then of $B... */
static void laser_flashes(void)
{
    uint32_t a0 = A[0];
    bset_m8(a0 + o_blink, 0);
    subi_m8(a0 + o_anim_frame_duration, 1);
    if (!f_mi()) return;
    move_b(D(0), m68k_rd8(a0 + o_anim_frame_duration));
    addi_b(D(0), 2);
    if (f_mi()) {
        move_b(D(0), m68k_rd8(a0 + o_anim_frame));
        sub_b(D(0), 1);
        if (f_eq()) {
            addi_m8(a0 + o_routine_secondary, 2);
            mv16(a0 + o_timer, 0x40);
            return;
        }
        mv8(a0 + o_anim_frame, lo_b(M68K.d[0]));
        mv8(a0 + o_anim_frame_duration, lo_b(M68K.d[0]));
    }
    bclr_m8(a0 + o_blink, 0);
}

static void laser_shoots(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_which));
    addi_b(D(0), 1);
    cmp_b(M68K.d[0], 5);
    if (f_cs()) {
        add_m16(a0 + o_y_pos, 0x10);
        mv8(a0 + o_which, lo_b(M68K.d[0]));
        mv8(a0 + o_mapping_frame, m68k_rd8(ObjC5_LaserFrames + idx(M68K.d[0])));
        mv8(a0 + o_collision_flags, m68k_rd8(ObjC5_LaserCollision + idx(M68K.d[0])));
        return;
    }
    addi_m8(a0 + o_routine_secondary, 2);
    mv16(a0 + o_timer, 0x80);
    bset_m8(a0 + o_status, 2);
    movea_w(1, m68k_rd16(a0 + o_parent));
    bset_m8(A[1] + o_status, 3);
}

static void laser(void)
{
    if (parent_status(5)) { jump_routine(S2_DeleteObject); return; }
    uint32_t t = indexed(ObjC5_LaserStates, A[0] + o_routine_secondary);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x03CA70:
        addi_m8(a0 + o_routine_secondary, 2);
        mv8(a0 + o_mapping_frame, 0x0D);
        mv8(a0 + o_priority, 4);
        mv8(a0 + o_collision_flags, 0);
        add_m16(a0 + o_y_pos, 0x10);
        mv8(a0 + o_anim_frame, 0x0C);
        sub_m16(a0 + o_y_pos, 3);
        break;
    case 0x03CA98: laser_flashes(); break;
    case 0x03CAD0:
        sub_m16(a0 + o_timer, 1);
        if (!f_mi()) break;
        addi_m8(a0 + o_routine_secondary, 2);
        add_m16(a0 + o_y_pos, 0x10);
        break;
    case 0x03CAE4: laser_shoots(); break;
    case 0x03CB32:
        movea_w(1, m68k_rd16(a0 + o_parent));
        mv16(a0 + o_x_pos, m68k_rd16(A[1] + o_x_pos));
        break;
    default: call_routine(t); break;
    }
    if (!bchg_m8(A[0] + o_blink, 0)) jump_routine(S2_DisplaySprite);
}

/* ---- Robotnik ---- */

static void robotnik(void)
{
    uint32_t t = indexed(ObjC5_RobotnikStates, A[0] + o_routine_secondary);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x03CB52:
        addi_m8(a0 + o_routine_secondary, 2);
        mv8(a0 + o_mapping_frame, 0);
        mv8(a0 + o_anim, 1);
        mv16(a0 + o_x_pos, 0x2C60);
        mv16(a0 + o_y_pos, 0x4E6);
        child(ChildObjC5_RobotnikPlatform);
        break;
    case 0x03CB7C:
        if (parent_status(5)) {
            addi_m8(a0 + o_routine_secondary, 2);
            mv16(a0 + o_timer, 0xC0);
            break;
        }
        animate(Ani_objC5_objC6);
        break;
    case 0x03CBA4:
        sub_m16(a0 + o_timer, 1);
        if (f_mi()) {
            movea_w(1, m68k_rd16(a0 + o_child));
            call_routine(S2_DeleteObject2);
            jump_routine(S2_DeleteObject);
            return;
        }
        add_m16(a0 + o_y_pos, 1);
        break;
    default: jump_routine(t); return;
    }
    jump_routine(S2_DisplaySprite);
}

static void robotnik_platform(void)
{
    movea_w(1, m68k_rd16(A[0] + o_parent));
    move_w(D(0), m68k_rd16(A[1] + o_y_pos));
    add_w(D(0), 0x26);
    mv16(A[0] + o_y_pos, lo_w(M68K.d[0]));
    jump_routine(S2_DisplaySprite);
}

void abi_ObjC5(void)
{
    uint32_t t = indexed(ObjC5_Index, A[0] + o_routine);
    switch (t) {
    case 0x03C464:
        call_routine(LoadSubObject);
        move_b(D(0), m68k_rd8(A[0] + o_subtype));
        sub_b(D(0), 0x90);
        mv8(A[0] + o_routine, lo_b(M68K.d[0]));
        break;
    case 0x03C476: if (laser_case()) handle_hits(); break;
    case 0x03C748: wall(); break;
    case 0x03C7EE: releaser(); break;
    case 0x03C8C8: platform(); break;
    case 0x03C9AA: platform_hurt(); break;
    case 0x03C9EA: shooter(); break;
    case 0x03CA3C: laser(); break;
    case 0x03CB3E: robotnik(); break;
    case 0x03CBBE: robotnik_platform(); break;
    default: jump_routine(t); break;
    }
}
