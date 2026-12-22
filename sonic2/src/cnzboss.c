/*
 * cnzboss.c - Sonic 2's object 51: Casino Night's boss: side to side over the arena, with
 * claws, electricity and a ball it drops, which bursts in two (s2disasm Obj51; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 318F0-3209C).
 */
#include "boss.h"

#define Obj51_Index             0x0318FEu
#define Obj51_States            0x031A2Au
#define Obj51_Ways              0x031A44u
#define Obj51_BallStates        0x031F40u
#define Ani_obj51               0x03209Cu
#define Obj51_MapUnc_320EA      0x0320EAu
#define Layout_block            W(0x8C54)
#define CNZ_boss_end            W(0xF72C)

/* The boss; o_way: 0 to the left, 2 to the right */
enum { o_apart = 0x2C, o_balls = 0x2D, o_claw1_vel = 0x2E, o_claw2_vel = 0x30, o_claw2_y = 0x34, o_way = 0x38,
       o_claw1_y = 0x3A, o_rising = 0x3E, o_pause = 0x3F };
/* The ball */
enum { o_drop = 0x28, o_boss = 0x34 };

static void init(void)
{
    uint32_t a0 = A[0];
    mv32(a0 + o_mappings, Obj51_MapUnc_320EA);
    mv16(a0 + o_art_tile, 0x3A7);
    ori_m8(a0 + o_render_flags, 4);
    mv8(a0 + o_priority, 3);
    mv16(a0 + o_x_pos, 0x2A46);
    mv16(a0 + o_y_pos, 0x654);
    mv8(a0 + m_frame, 0);
    mv8(a0 + m_width, 0x20);
    mv8(a0 + m_height, 0x80);
    addi_m8(a0 + o_boss_subtype, 2);
    mv8(a0 + o_boss_routine, 0);
    bset_m8(a0 + o_render_flags, 6);
    mv8(a0 + m_children, 4);
    mv8(a0 + o_collision_flags, 0x0F);
    mv8(a0 + o_hits, 8);
    mv16(Boss_X_pos, m68k_rd16(a0 + o_x_pos));
    mv16(Boss_Y_pos, m68k_rd16(a0 + o_y_pos));
    static const uint8_t parts[4][3] = {
        { m_sub2_x, m_sub2_frame, 5 }, { m_sub3_x, m_sub3_frame, 1 },
        { m_sub4_x, m_sub4_frame, 6 }, { m_sub5_x, m_sub5_frame, 2 } };
    for (int i = 0; i < 4; i++) {
        mv16(a0 + parts[i][0], m68k_rd16(a0 + o_x_pos));
        mv16(a0 + parts[i][0] + 2, m68k_rd16(a0 + o_y_pos));
        mv8(a0 + parts[i][1], parts[i][2]);
    }
    mv8(a0 + o_way, 0);
    mv16(Boss_Y_vel, 0);
    mv16(Boss_X_vel, 0xFE80);
    mv8(a0 + o_balls, 0);
    mv16(Boss_Countdown, 1);
    static const uint8_t anim[10] = { 8, 0, 1, 0, 0x10, 0, 3, 0, 2, 0 };
    A[2] = Boss_AnimationArray;
    for (int i = 0; i < 10; i++) {
        mv8(A[2], anim[i]);
        A[2] += 1;
    }
}

/* ---- What each state does ---- */

/* The claws' animations from their start, the electricity's collision and animation */
static void claws(uint8_t collision, uint8_t at, uint8_t anim)
{
    mv8(Boss_CollisionRoutine, collision);
    mv8(Boss_AnimationArray + 3, at);
    mv8(Boss_AnimationArray + 9, at);
    mv8(Boss_AnimationArray, anim);
}

static void float_and_hits(void)
{
    boss_float();
    if (!boss_hits(6, 0x30, 0x0F)) return;
    boss_defeat(6);
    boss_capsule_art();
}

/* loc_31E76: the parts at its place; once defeated, the claws fall one after the other */
static void place_parts(void)
{
    uint32_t a0 = A[0];
    move_w(D(0), m68k_rd16(a0 + o_x_pos));
    move_w(D(1), m68k_rd16(a0 + o_y_pos));
    mv16(a0 + m_sub3_x, lo_w(M68K.d[0]));
    mv16(a0 + m_sub3_y, lo_w(M68K.d[1]));
    mv16(a0 + m_sub4_x, lo_w(M68K.d[0]));
    mv16(a0 + m_sub4_y, lo_w(M68K.d[1]));
    if (tst8(a0 + o_apart) == 0) {
        mv16(a0 + m_sub5_x, lo_w(M68K.d[0]));
        mv16(a0 + m_sub5_y, lo_w(M68K.d[1]));
        mv16(a0 + m_sub2_x, lo_w(M68K.d[0]));
        mv16(a0 + m_sub2_y, lo_w(M68K.d[1]));
        mv16(a0 + o_claw1_y, lo_w(M68K.d[1]));
        mv16(a0 + o_claw2_y, lo_w(M68K.d[1]));
        return;
    }
    cmp_m16(Boss_Countdown, 0x78);
    if (f_gt()) return;
    sub_m16(a0 + m_sub5_x, 1);
    boss_part_falls(a0 + o_claw1_y, a0 + o_claw1_vel, a0 + m_sub5_y, 0x6F0);
    cmp_m16(Boss_Countdown, 0x3C);
    if (f_gt()) return;
    add_m16(a0 + m_sub2_x, 1);
    boss_part_falls(a0 + o_claw2_y, a0 + o_claw2_vel, a0 + m_sub2_y, 0x6F0);
}

/* loc_31C92: its face when hit, or laughing at a player hurt */
static void face(void)
{
    cmp_m8(A[0] + o_flash, 0x2F);
    if (f_eq()) {
        A[1] = Boss_AnimationArray;
        andi_m8(A[1] + 6, 0xF0);
        ori_m8(A[1] + 6, 6);
        return;
    }
    cmp_m8(MainCharacter + o_routine, 4);
    if (!f_eq()) {
        cmp_m8(Sidekick + o_routine, 4);
        if (!f_eq()) return;
    }
    A[1] = Boss_AnimationArray;
    move_b(D(0), m68k_rd8(A[1] + 6));
    and_b(D(0), 0x0F);
    cmp_b(M68K.d[0], 6);
    if (f_eq()) return;
    andi_m8(A[1] + 6, 0xF0);
    ori_m8(A[1] + 6, 5);
}

static void show(void)
{
    float_and_hits();
    place_parts();
    face();
    animate_boss(Ani_obj51);
    jump_routine(S2_DisplaySprite);
}

/* ---- Its states ---- */

/* At an end of its way, back to the other */
static void turn(uint16_t x, uint16_t speed, uint8_t way)
{
    uint32_t a0 = A[0];
    mv16(Boss_X_pos, x);
    mv16(Boss_Y_vel, 0);
    mv16(Boss_X_vel, speed);
    mv8(a0 + o_way, way);
    if (way != 0) bset_m8(a0 + o_render_flags, 0);
    else bclr_m8(a0 + o_render_flags, 0);
    mv8(a0 + o_balls, 0);
}

/* Over a player: on the floor a ball, 3 for each way; near it, down with the claws. Else
 * every 64 frames the electricity at its top or bottom. */
static void patrol(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_way));
    move_w(D(0), m68k_rd16(Obj51_Ways + idx(M68K.d[0])));
    uint32_t t = Obj51_Ways + idx(M68K.d[0]);
    switch (t) {
    case 0x031A48:
        cmp_m16(Boss_X_pos, 0x28C0);
        if (!f_gt()) turn(0x28C0, 0x180, 2);
        break;
    case 0x031A78:
        cmp_m16(Boss_X_pos, 0x29C0);
        if (!f_lt()) turn(0x29C0, 0xFE80, 0);
        break;
    default: jump_routine(t); return;
    }
    abi_Boss_MoveObject();
    if (tst8(a0 + o_pause) != 0) {
        subi_m8(a0 + o_pause, 1);
    } else {
        move_w(D(0), m68k_rd16(MainCharacter + o_x_pos));
        sub_w(D(0), m68k_rd16(a0 + o_x_pos));
        add_w(D(0), 0x10);
        cmp_w(M68K.d[0], 0x20);
        if (f_cs()) {
            cmp_m16(MainCharacter + o_y_pos, 0x6B0);
            if (!f_cs()) {
                cmp_m8(a0 + o_balls, 3);
                if (f_cs()) {
                    addi_m8(a0 + o_balls, 1);
                    addi_m8(a0 + o_boss_routine, 2);
                    mv8(Boss_AnimationArray, 8);
                    mv8(Boss_AnimationArray + 3, 0);
                    mv8(Boss_AnimationArray + 9, 0);
                    mv8(Boss_CollisionRoutine, 0);
                    call_routine(S2_AllocateObject);
                    if (f_eq()) {
                        mv8(A[1] + o_id, 0x51);
                        mv8(A[1] + o_boss_subtype, 4);
                        mv32(A[1] + o_boss, a0);
                    }
                    mv16(Boss_Countdown, 0x50);
                    show();
                    return;
                }
            } else {
                cmp_m16(MainCharacter + o_y_pos, 0x67C);
                if (!f_cs()) {
                    mv8(a0 + m_frame, 0x0F);
                    claws(2, 0x20, 9);
                    addi_m8(a0 + o_boss_routine, 4);
                    mv16(Boss_X_vel, 0);
                    mv16(Boss_Y_vel, 0x180);
                    mv8(a0 + o_rising, 0);
                    show();
                    return;
                }
            }
        }
    }
    add_m16(Boss_Countdown, 1);
    move_w(D(0), m68k_rd16(Boss_Countdown));
    and_w(D(0), 0x3F);
    if (f_eq()) {
        if (btst(m68k_rd8(Boss_Countdown + 1), 6)) {
            mv8(a0 + m_frame, 0x0F);
            claws(2, 0x20, 9);
        } else {
            mv8(a0 + m_frame, 0x0C);
            claws(1, 0, 4);
        }
    }
    show();
}

/* Still while the ball drops, then the claws open */
static void drop_ball(void)
{
    uint32_t a0 = A[0];
    mv8(Boss_CollisionRoutine, 0);
    sub_m16(Boss_Countdown, 1);
    if (f_eq()) {
        mv8(Boss_AnimationArray + 3, 0x20);
        mv8(Boss_AnimationArray + 9, 0x20);
    } else {
        cmp_m16(Boss_Countdown, 0xFFEC);
        if (!f_gt()) {
            mv8(Boss_AnimationArray + 3, 0);
            mv8(Boss_AnimationArray + 9, 0);
            mv8(a0 + o_boss_routine, 0);
            mv16(Boss_Countdown, 0xFFFF);
            mv8(a0 + o_pause, 0x40);
        }
    }
    show();
}

/* Down onto the player, and up again */
static void dive(void)
{
    uint32_t a0 = A[0];
    abi_Boss_MoveObject();
    if (tst8(a0 + o_rising) == 0) {
        cmp_m16(a0 + o_y_pos, 0x680);
        if (!f_cs()) {
            mv16(Boss_X_vel, 0);
            mv16(Boss_Y_vel, 0xFE80);
            mv8(a0 + o_rising, 0xFF);
            claws(1, 0, 4);
        }
    } else {
        cmp_m16(a0 + o_y_pos, 0x654);
        if (f_cs()) {
            mv8(a0 + o_boss_routine, 0);
            mv16(Boss_Y_vel, 0);
            mv16(Boss_X_vel, 0xFE80);
            if (btst(m68k_rd8(a0 + o_render_flags), 0)) {
                mv16(Boss_X_vel, 0x180);
                mv8(a0 + m_frame, 0x0C);
            }
        }
    }
    show();
}

static void explode(void)
{
    uint32_t a0 = A[0];
    st8(a0 + o_apart);
    sub_m16(Boss_Countdown, 1);
    if (!f_mi()) {
        mv8(Boss_CollisionRoutine, 0);
        mv8(a0 + m_frame, 0);
        mv8(a0 + m_sub4_frame, 0x0B);
        abi_Boss_LoadExplosion();
    } else {
        bset_m8(a0 + o_render_flags, 0);
        clr16(Boss_X_vel);
        clr16(Boss_Y_vel);
        addi_m8(a0 + o_boss_routine, 2);
        A[1] = Boss_AnimationArray;
        andi_m8(A[1] + 6, 0xF0);
        ori_m8(A[1] + 6, 3);
        mv8(A[1], 8);
        mv8(Layout_block, 0xDD);                    /* the arena opens */
        mv8(CNZ_boss_end, 1);
        mv16(Boss_Countdown, 0xFFEE);
    }
    boss_place();
    place_parts();
    jump_routine(S2_DisplaySprite);
}

static void recover(void)
{
    add_m16(Boss_Countdown, 1);
    if (f_eq()) {
        clr16(Boss_Y_vel);
    } else if (f_mi()) {
        add_m16(Boss_Y_vel, 0x18);
    } else {
        cmp_m16(Boss_Countdown, 0x18);
        if (f_cs()) {
            sub_m16(Boss_Y_vel, 8);
        } else if (f_eq()) {
            clr16(Boss_Y_vel);
            boss_music_back();
        } else {
            cmp_m16(Boss_Countdown, 0x20);
            if (!f_cs()) addi_m8(A[0] + o_boss_routine, 2);
        }
    }
    abi_Boss_MoveObject();
    float_and_hits();
    boss_place();
    place_parts();
    jump_routine(S2_DisplaySprite);
}

static void escape(void)
{
    mv16(Boss_X_vel, 0x400);
    mv16(Boss_Y_vel, 0xFFC0);
    cmp_m16(Camera_Max_X_pos, 0x2B20);
    if (!f_eq()) {
        add_m16(Camera_Max_X_pos, 2);
    } else if (!on_screen(A[0])) {
        jump_routine(S2_DeleteObject);
        return;
    }
    abi_Boss_MoveObject();
    float_and_hits();
    boss_place();
    place_parts();
    animate_boss(Ani_obj51);
    jump_routine(S2_DisplaySprite);
}

static void boss(void)
{
    if (tst8(Boss_CollisionRoutine) != 0) {         /* the electricity's sound */
        move_b(D(0), m68k_rd8(Vint_runcount_low));
        and_b(D(0), 0x1F);
        if (f_eq()) {
            move_b(D(0), 0xD0);
            call_routine(S2_PlaySound);
        }
    }
    uint32_t t = indexed(Obj51_States, A[0] + o_boss_routine);
    switch (t) {
    case 0x031A36: patrol(); break;
    case 0x031BA8: drop_ball(); break;
    case 0x031C22: dive(); break;
    case 0x031D5C: explode(); break;
    case 0x031DCC: recover(); break;
    case 0x031E2A: escape(); break;
    default: jump_routine(t); break;
    }
}

/* ---- The ball ---- */

/* loc_31FF8: as ObjectMoveAndFall, but from the words of its place */
static void move_ball(void)
{
    uint32_t a0 = A[0];
    moveq(D(2), 0);
    move_w(D(2), m68k_rd16(a0 + o_x_pos));
    swap_l(D(2));
    moveq(D(3), 0);
    move_w(D(3), m68k_rd16(a0 + o_y_pos));
    swap_l(D(3));
    move_w(D(0), m68k_rd16(a0 + o_x_vel));
    ext_l(D(0));
    asl_l(D(0), 8);
    add_l(D(2), M68K.d[0]);
    move_w(D(0), m68k_rd16(a0 + o_y_vel));
    ext_l(D(0));
    asl_l(D(0), 8);
    add_l(D(3), M68K.d[0]);
    add_m16(a0 + o_y_vel, 0x38);
    swap_l(D(2));
    mv16(a0 + o_x_pos, lo_w(M68K.d[2]));
    swap_l(D(3));
    mv16(a0 + o_y_pos, lo_w(M68K.d[3]));
}

/* loc_32030: two halves, one each way */
static void burst(void)
{
    uint32_t a0 = A[0];
    move_b(D(0), 0xC4);
    call_routine(S2_PlaySound);
    mv16(a0 + o_art_tile, 0x3A7);
    mv8(a0 + o_anim, 7);
    mv16(a0 + o_y_vel, 0xFD00);
    mv16(a0 + o_x_vel, 0xFF00);
    mv8(a0 + o_boss_subtype, 4);
    mv8(a0 + o_routine_secondary, 6);
    mv8(a0 + o_collision_flags, 0x98);
    call_routine(S2_AllocateObjectAfterCurrent);
    if (!f_eq()) return;
    boss_copy(a0);
    neg_m16(A[1] + o_x_vel);
}

static void ball(void)
{
    uint32_t a0 = A[0];
    A[1] = m68k_rd32(a0 + o_boss);
    cmp_m8(A[1] + o_boss_routine, 6);
    if (!f_cs()) {
        jump_routine(S2_DeleteObject);
        return;
    }
    uint32_t t = indexed(Obj51_BallStates, a0 + o_routine_secondary);
    switch (t) {
    case 0x031F48:
        mv32(a0 + o_mappings, Obj51_MapUnc_320EA);
        mv16(a0 + o_art_tile, 0x3A7);
        ori_m8(a0 + o_render_flags, 4);
        mv8(a0 + o_priority, 7);
        addi_m8(a0 + o_routine_secondary, 2);
        A[1] = m68k_rd32(a0 + o_boss);
        mv16(a0 + o_x_pos, m68k_rd16(A[1] + o_x_pos));
        mv16(a0 + o_y_pos, m68k_rd16(A[1] + o_y_pos));
        add_m16(a0 + o_y_pos, 0x30);
        mv8(a0 + o_y_radius, 8);
        mv8(a0 + o_x_radius, 8);
        mv8(a0 + o_mapping_frame, 0x12);
        mv8(a0 + o_collision_flags, 0x98);
        return;
    case 0x031F96:                                  /* out of the boss, 46 pixels */
        A[1] = m68k_rd32(a0 + o_boss);
        mv16(a0 + o_x_pos, m68k_rd16(A[1] + o_x_pos));
        mv16(a0 + o_y_pos, m68k_rd16(A[1] + o_y_pos));
        move_w(D(0), m68k_rd16(a0 + o_drop));
        add_m16(a0 + o_y_pos, lo_w(M68K.d[0]));
        add_w(D(0), 1);
        cmp_w(M68K.d[0], 0x2E);
        if (!f_lt()) move_w(D(0), 0x2E);
        mv16(a0 + o_drop, lo_w(M68K.d[0]));
        if (tst16(Boss_Countdown) == 0) {
            addi_m8(a0 + o_routine_secondary, 2);
            mv16(a0 + o_x_vel, 0);
            mv16(a0 + o_y_vel, 0);
        }
        break;
    case 0x031FDC:
        move_ball();
        call_routine(S2_ObjCheckFloorDist);
        tst_w(M68K.d[1]);
        if (f_mi()) {
            add_m16(a0 + o_y_pos, lo_w(M68K.d[1]));
            burst();
        }
        break;
    case 0x032080:
        move_ball();
        animate(Ani_obj51);
        cmp_m16(a0 + o_y_pos, 0x705);
        if (!f_cs()) {
            jump_routine(S2_DeleteObject);
            return;
        }
        break;
    default: jump_routine(t); return;
    }
    jump_routine(S2_DisplaySprite);
}

void abi_Obj51(void)
{
    uint32_t t = indexed(Obj51_Index, A[0] + o_boss_subtype);
    switch (t) {
    case 0x031904: init(); break;
    case 0x031A04: boss(); break;
    case 0x031F24: ball(); break;
    default: jump_routine(t); break;
    }
}
