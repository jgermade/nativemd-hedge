/*
 * deatheggrobot.c - Sonic 2's object C7: the last boss, Eggman's robot in Death Egg: its body,
 * which moves its ten parts by scripts, the arms it throws, the bombs, the sensor that follows
 * the player, its end and the start of the game's ending (s2disasm ObjC7; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 3D4C8-3E2E0).
 */
#include "objops.h"

#define ObjC7_Index             0x03D4D6u
#define ObjC7_BodyStates        0x03D51Au
#define ObjC7_MoveOfTurn        0x03D680u
#define ObjC7_Moves             0x03D696u
#define ObjC7_WalkStates        0x03D6B8u
#define ObjC7_FlyStates         0x03D710u
#define ObjC7_PunchStates       0x03D84Au
#define ObjC7_FallStates        0x03D8E0u
#define ObjC7_EndingStates      0x03D9ACu
#define ObjC7_ShoulderStates    0x03DA34u
#define ObjC7_ShoulderPlace     0x03DA38u
#define ObjC7_FrontLowerLegStates 0x03DA62u
#define ObjC7_FrontForearmStates 0x03DA96u
#define ObjC7_PunchSpeeds       0x03DB2Au
#define ObjC7_ArmStates         0x03DB8Cu
#define ObjC7_FrontThighStates  0x03DBB6u
#define ObjC7_HeadStates        0x03DBE8u
#define ObjC7_HeadPlace         0x03DBF2u
#define ObjC7_JetStates         0x03DC66u
#define ObjC7_JetPlace          0x03DC70u
#define ObjC7_BackLowerLegStates 0x03DCB4u
#define ObjC7_BackForearmStates 0x03DCE4u
#define ObjC7_BackThighStates   0x03DD38u
#define ObjC7_SensorStates      0x03DD5Eu
#define ObjC7_LockStates        0x03DE7Eu
#define ObjC7_BombStates        0x03DED0u
#define ObjC7_BombPlace         0x03DF00u
#define ObjC7_BreakSpeeds       0x03E0C6u
#define ObjC7_BreakOffsets      0x03E0E6u
#define ObjC7_ChildCollision    0x03E10Au
#define ObjC7_ChildOffsets      0x03E114u
#define EggmanBomb_InitSpeeds   0x03E160u
#define ObjC7_FlipOffsets       0x03E19Eu
#define ObjC7_ScriptCommands    0x03E24Cu
#define ObjC7_ChildDeltas       0x03E2E0u
#define Script_ArmUp            0x03E2F6u
#define Script_ArmDown          0x03E300u
#define Script_Land             0x03E30Au
#define Script_Crouch           0x03E3D0u
#define Script_WalkOn           0x03E40Cu
#define Script_WalkBack         0x03E42Cu
#define ChildObjC7_Shoulder     0x03E55Cu
#define ChildObjC7_FrontLowerLeg 0x03E560u
#define ChildObjC7_FrontForearm 0x03E564u
#define ChildObjC7_Arm          0x03E568u
#define ChildObjC7_FrontThigh   0x03E56Cu
#define ChildObjC7_Head         0x03E570u
#define ChildObjC7_Jet          0x03E574u
#define ChildObjC7_BackLowerLeg 0x03E578u
#define ChildObjC7_BackForearm  0x03E57Cu
#define ChildObjC7_BackThigh    0x03E580u
#define ChildObjC7_Sensor       0x03E584u
#define ChildObjC7_Lock         0x03E588u
#define ChildObjC7_EggmanBomb   0x03E58Cu
#define ObjC7_SubObjData        0x03E590u
#define Ani_objC7_a             0x03E59Au
#define Ani_objC7_b             0x03E5AAu
#define Ani_objC7_c             0x03E5EEu
#define Obj58_MapUnc_2D50A      0x02D50Au
#define Pal_FadeToWhite_UpdateColour 0x0025E0u
#define Camera_X_pos            W(0xEE00)
#define Camera_Max_X_pos        W(0xEECA)
#define Screen_Shaking_Flag     W(0xEEBD)
#define Game_Mode               W(0xF600)
#define Ctrl_1_Logical          W(0xF602)
#define PalCycle_Timer          W(0xF634)
#define Palette_fade_range      W(0xF626)
#define DEZ_Eggman              W(0xF660)
#define DEZ_Shake_Timer         W(0xF660)
#define Control_Locked          W(0xF7CC)
#define Normal_palette          W(0xFB00)
#define Normal_palette_line2_1  W(0xFB22)

/* The body keeps its parts' addresses from $2C on: shoulder, front lower leg, front forearm, arm,
 * front thigh, head ($36), jet ($38), back lower leg, back forearm, back thigh. */
enum { o_tick = 0x1F, o_turn = 0x26, o_lock_x = 0x28, o_flash = 0x2A, o_head = 0x36, o_jet = 0x38 };
/* The parts */
enum { o_beep = 0x26, o_timer = 0x2A, o_parent = 0x2C, o_start_y = 0x2E, o_past = 0x30 };

static uint32_t child(uint32_t table)
{
    A[2] = table;
    call_routine(LoadChildObject);
    return A[1];
}
static void sound(int8_t id) { moveq(D(0), id); call_routine(S2_PlaySound); }
static bool turned(uint32_t a) { return btst(m68k_rd8(a + o_render_flags), 0); }
static void ori_m16(uint32_t a, uint16_t m)
{
    uint16_t v = m68k_rd16(a) | m;
    mv16(a, v);
}
static void next_state(void) { addi_m8(A[0] + o_routine_secondary, 2); }

/* ---- What moves the parts ---- */

/* loc_3E282: this part on its parent, by the two words at place */
static void on_parent(uint32_t place)
{
    A[1] = place;
    movea_w(2, m68k_rd16(A[0] + o_parent));
    move_w(D(0), m68k_rd16(A[2] + o_x_pos));
    move_w(D(1), m68k_rd16(A[1]));
    A[1] += 2;
    if (turned(A[2])) neg_w(D(1));
    add_w(D(0), M68K.d[1]);
    mv16(A[0] + o_x_pos, lo_w(M68K.d[0]));
    move_w(D(0), m68k_rd16(A[2] + o_y_pos));
    add_w(D(0), m68k_rd16(A[1]));
    A[1] += 2;
    mv16(A[0] + o_y_pos, lo_w(M68K.d[0]));
}

/* The next part of a list of offsets at a1, to the address register n */
static void next_part(int n)
{
    move_b(D(0), m68k_rd8(A[1]++));
    movea_w(n, m68k_rd16(A[0] + idx(M68K.d[0])));
}

static void next_delta(void)
{
    move_b(D(2), m68k_rd8(A[1]++));
    ext_w(D(2));
}

/* ObjC7_PositionChildren: the parts about the body, by ObjC7_ChildDeltas */
static void position_children(void)
{
    A[1] = ObjC7_ChildDeltas;
    moveq(D(0), 0);
    moveq(D(6), 0);
    move_b(D(6), m68k_rd8(A[1]++));
    do {
        next_part(2);
        move_w(D(1), m68k_rd16(A[0] + o_x_pos));
        next_delta();
        if (turned(A[0])) neg_w(D(2));
        add_w(D(1), M68K.d[2]);
        mv16(A[2] + o_x_pos, lo_w(M68K.d[1]));
        move_w(D(1), m68k_rd16(A[0] + o_y_pos));
        next_delta();
        add_w(D(1), M68K.d[2]);
        mv16(A[2] + o_y_pos, lo_w(M68K.d[1]));
    } while (dbra(D(6)));
}

/* loc_3E168: the parts turned as the body */
static void turn_children(void)
{
    move_b(D(0), m68k_rd8(A[0] + o_render_flags));
    and_b(D(0), 1);
    moveq(D(1), 0);
    A[1] = ObjC7_FlipOffsets;
    for (;;) {
        move_b(D(1), m68k_rd8(A[1]++));
        if (f_eq()) return;
        movea_w(2, m68k_rd16(A[0] + idx(M68K.d[1])));
        move_b(D(2), m68k_rd8(A[2] + o_render_flags));
        and_b(D(2), 0xFE);
        or_b(D(2), M68K.d[0]);
        mv8(A[2] + o_render_flags, lo_b(M68K.d[2]));
        move_b(D(2), m68k_rd8(A[2] + o_status));
        and_b(D(2), 0xFE);
        or_b(D(2), M68K.d[0]);
        mv8(A[2] + o_status, lo_b(M68K.d[2]));
    }
}

/* loc_3E23E: a script's command, d1's two top bits: a sound and on to the entry after it, the
 * pose backwards (d4), or the end (true) */
static bool script_command(void)
{
    for (;;) {
        and_b(D(0), 0x3F);
        *D(1) = set_b(M68K.d[1], (uint32_t)lo_b(M68K.d[1]) << 3 | lo_b(M68K.d[1]) >> 5);
        move_w(D(1), m68k_rd16(ObjC7_ScriptCommands - 2 + idx(M68K.d[1])));
        uint32_t t = (ObjC7_ScriptCommands + idx(M68K.d[1])) & 0xFFFFFF;
        if (t == 0x03E27E) return true;
        if (t == 0x03E27A) { moveq(D(4), 1); return false; }
        if (tst8(A[0] + o_tick) != 0) return false;
        move_b(D(1), m68k_rd8(A[0] + o_anim_frame));
        addi_b(D(1), 1);
        move_b(D(0), m68k_rd8(A[1] + idx(M68K.d[1])));
        call_routine(S2_PlaySound);
        addi_b(D(1), 1);
        mv8(A[0] + o_anim_frame, lo_b(M68K.d[1]));
        move_b(D(0), m68k_rd8(A[1] + idx(M68K.d[1])));
        move_b(D(1), M68K.d[0]);
        and_b(D(1), 0xC0);
        if (f_eq()) return false;
    }
}

/* A pose's next delta, a sixteenth of a pixel each: d1, 16.16 */
static void pose_delta(bool flips)
{
    move_b(D(1), m68k_rd8(A[2]++));
    ext_w(D(1));
    asl_w(D(1), 4);
    if (flips && turned(A[0])) neg_w(D(1));
    tst_w(M68K.d[4]);
    if (!f_eq()) neg_w(D(1));
    ext_l(D(1));
    asl_l(D(1), 8);
}

/* loc_3E1AA: a frame of the script: its poses' address, then the poses in order. Each pose has
 * its parts, its frames, and a part, dx and dy each (part 0: the body). True at the end. */
static bool move_parts(uint32_t script)
{
    uint32_t a0 = A[0];
    A[2] = m68k_rd32(script);
    A[1] = script + 4;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_anim_frame));
    move_b(D(0), m68k_rd8(A[1] + idx(M68K.d[0])));
    move_b(D(1), M68K.d[0]);
    moveq(D(4), 0);
    and_w(D(1), 0xC0);
    if (!f_eq() && script_command()) {
        clr8(a0 + o_anim_frame);
        moveq(D(1), 1);
        return true;
    }
    add_w(D(0), M68K.d[0]);
    A[2] += idx(m68k_rd16(A[2] + idx(M68K.d[0])));
    move_b(D(0), m68k_rd8(A[2]++));
    move_b(D(3), m68k_rd8(A[2]++));
    move_b(D(2), m68k_rd8(a0 + o_tick));
    addi_b(D(2), 1);
    cmp_b(M68K.d[2], M68K.d[3]);
    if (!f_cs()) {
        addi_m8(a0 + o_anim_frame, 1);
        moveq(D(2), 0);
    }
    mv8(a0 + o_tick, lo_b(M68K.d[2]));
    moveq(D(5), 0);
    do {
        move_b(D(5), m68k_rd8(A[2]++));
        movea_w(3, m68k_rd16(a0 + idx(M68K.d[5])));
        tst_w(M68K.d[5]);
        if (f_eq()) A[3] = a0;
        M68K.d[2] = m68k_rd32(A[3] + o_x_pos);
        pose_delta(true);
        add_l(D(2), M68K.d[1]);
        mv32(A[3] + o_x_pos, M68K.d[2]);
        M68K.d[3] = m68k_rd32(A[3] + o_y_pos);
        pose_delta(false);
        add_l(D(3), M68K.d[1]);
        mv32(A[3] + o_y_pos, M68K.d[3]);
    } while (dbra(D(0)));
    moveq(D(1), 0);
    return false;
}

/* ---- The hits, the end ---- */

/* ObjC7_InitCollision */
static void children_collide(void)
{
    A[1] = ObjC7_ChildOffsets;
    A[2] = ObjC7_ChildCollision;
    moveq(D(0), 0);
    moveq(D(6), 9);
    do {
        next_part(3);
        uint8_t c = m68k_rd8(A[2]++);
        mv8(A[3] + o_collision_flags, c);
    } while (dbra(D(6)));
}

/* ObjC7_RemoveCollision */
static void children_harmless(void)
{
    A[1] = ObjC7_ChildOffsets;
    moveq(D(0), 0);
    moveq(D(6), 9);
    do {
        next_part(3);
        clr8(A[3] + o_collision_flags);
    } while (dbra(D(6)));
}

/* ObjC7_Break: eight parts fly off */
static void break_up(void)
{
    A[1] = ObjC7_BreakOffsets;
    A[2] = ObjC7_BreakSpeeds;
    moveq(D(0), 0);
    moveq(D(6), 7);
    do {
        next_part(3);
        mv8(A[3] + o_routine, 0x1E);
        clr8(A[3] + o_routine_secondary);
        mv16(A[3] + o_timer, 0x80);
        uint16_t x = next_word();
        mv16(A[3] + o_x_vel, x);
        uint16_t y = next_word();
        mv16(A[3] + o_y_vel, y);
    } while (dbra(D(6)));
}

static void beaten(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0x64);
    call_routine(S2_AddPoints);
    clr8(a0 + o_anim_frame_duration);
    mv8(a0 + o_routine_secondary, 0x0E);
    bset_m8(a0 + o_status, 7);
    clr8(a0 + o_anim);
    clr8(a0 + o_collision_flags);
    clr16(a0 + o_x_vel);
    clr16(a0 + o_y_vel);
    children_harmless();
    break_up();
    movea_w(1, m68k_rd16(a0 + o_jet));
    call_routine(S2_DeleteObject2);
}

/* ObjC7_CheckHit: true once beaten: the body's state is left */
static bool check_hit(void)
{
    uint32_t a0 = A[0];
    if (tst8(a0 + o_collision_property) == 0) { beaten(); return true; }
    if (tst8(a0 + o_flash) == 0) {
        if (tst8(a0 + o_collision_flags) != 0) {        /* the head hit, not the body */
            movea_w(1, m68k_rd16(a0 + o_head));
            if (tst8(A[1] + o_collision_flags) != 0) return false;
            clr8(a0 + o_collision_flags);
            subi_m8(a0 + o_collision_property, 1);
            if (f_eq()) { beaten(); return true; }
        }
        mv8(a0 + o_flash, 0x3C);
        move_w(D(0), 0xAC);
        call_routine(S2_PlaySound);
    }
    A[1] = Normal_palette_line2_1;
    moveq(D(0), 0);
    if (tst16(A[1]) == 0) move_w(D(0), 0xEEE);
    mv16(A[1], lo_w(M68K.d[0]));
    subi_m8(a0 + o_flash, 1);
    if (!f_eq()) return false;
    clr16(Normal_palette_line2_1);
    mv8(a0 + o_collision_flags, 0x16);
    movea_w(1, m68k_rd16(a0 + o_head));
    mv8(A[1] + o_collision_flags, 0x2A);
    return false;
}

/* loc_3DFBA: an explosion near, at random */
static void explosion_near(void)
{
    call_routine(S2_AllocateObject);
    if (!f_eq()) return;
    uint32_t a0 = A[0], a1 = A[1];
    mv8(a1 + o_id, 0x58);
    mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
    mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
    call_routine(S2_RandomNumber);
    move_w(D(1), M68K.d[0]);
    moveq(D(1), 0);
    move_b(D(1), M68K.d[0]);
    lsr_b(D(1), 2);
    sub_w(D(1), 0x30);
    add_m16(a1 + o_x_pos, lo_w(M68K.d[1]));
    lsr_w(D(0), 8);
    lsr_b(D(0), 2);
    sub_w(D(0), 0x30);
    add_m16(a1 + o_y_pos, lo_w(M68K.d[0]));
}

/* ---- The body ---- */

static void make_parts(void)
{
    static const uint32_t parts[] = { ChildObjC7_Shoulder, ChildObjC7_FrontForearm, ChildObjC7_FrontLowerLeg,
        ChildObjC7_Arm, ChildObjC7_FrontThigh, ChildObjC7_Head, ChildObjC7_Jet, ChildObjC7_BackLowerLeg,
        ChildObjC7_BackForearm, ChildObjC7_BackThigh };
    next_state();
    mv8(A[0] + o_mapping_frame, 3);
    mv8(A[0] + o_priority, 5);
    for (unsigned i = 0; i < sizeof parts / sizeof *parts; i++) child(parts[i]);
    position_children();
}

/* CreateEggmanBombs: two */
static void throw_bombs(void)
{
    A[3] = EggmanBomb_InitSpeeds;
    moveq(D(6), 1);
    do {
        child(ChildObjC7_EggmanBomb);
        move_w(D(0), m68k_rd16(A[3]));
        A[3] += 2;
        if (turned(A[0])) neg_w(D(0));
        mv16(A[1] + o_x_vel, lo_w(M68K.d[0]));
        uint16_t y = m68k_rd16(A[3]);
        A[3] += 2;
        mv16(A[1] + o_y_vel, y);
    } while (dbra(D(6)));
}

/* A state's step within a move; loc_3D6C0, a wait before the next */
static void next_step(void) { addi_m8(A[0] + o_anim + 1, 2); }
static void step_wait(void)
{
    subi_m8(A[0] + o_anim_frame_duration, 1);
    if (f_mi()) next_step();
}

/* The player in front of it: d0 is 0 */
static bool player_in_front(void)
{
    call_routine(Obj_GetOrientationToPlayer);
    if (turned(A[0])) sub_w(D(0), 2);
    tst_w(M68K.d[0]);
    return f_eq();
}

/* loc_3D6AA: a walk on and back */
static void walk(void)
{
    uint32_t t = indexed(ObjC7_WalkStates, A[0] + o_anim + 1);
    switch (t) {
    case 0x03D6C0: step_wait(); break;
    case 0x03D6CE:
        if (!move_parts(Script_WalkOn)) break;
        next_step();
        mv8(A[0] + o_anim_frame_duration, 0x40);
        break;
    case 0x03D6E8:
        if (!move_parts(Script_WalkBack)) break;
        subi_m8(A[0] + o_routine_secondary, 2);
        mv8(A[0] + o_anim_frame_duration, 0x40);
        break;
    default: jump_routine(t); break;
    }
}

/* loc_3D702: it flies off, the sensor follows the player, and it comes down where that locks */
static void fly(void)
{
    uint32_t t = indexed(ObjC7_FlyStates, A[0] + o_anim + 1);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x03D6C0: step_wait(); break;
    case 0x03D720:
        if (!move_parts(Script_Crouch)) break;
        next_step();
        mv8(a0 + o_anim_frame_duration, 0x80);
        clr16(a0 + o_x_vel);
        mv16(a0 + o_y_vel, 0xFE00);
        break;
    case 0x03D744:
        subi_m8(a0 + o_anim_frame_duration, 1);
        if (!f_mi()) {
            move_b(D(0), m68k_rd8(Vint_runcount_low));
            and_b(D(0), 0x1F);
            if (f_eq()) {
                moveq(D(0), -0x24);
                call_routine(S2_PlaySoundLocal);
            }
            call_routine(S2_ObjectMove);
            position_children();
            break;
        }
        next_step();
        clr16(a0 + o_y_vel);
        child(ChildObjC7_Sensor);               /* its address over the speed */
        clr16(a0 + o_x_vel);
        clr16(a0 + o_lock_x);
        break;
    case 0x03D784:
        move_w(D(0), m68k_rd16(a0 + o_lock_x));
        if (f_eq()) break;
        next_step();
        mv16(a0 + o_x_pos, lo_w(M68K.d[0]));
        bclr_m8(a0 + o_render_flags, 0);
        cmp_w(M68K.d[0], 0x780);
        if (f_cs()) bset_m8(a0 + o_render_flags, 0);
        turn_children();
        mv16(a0 + o_y_vel, 0x800);
        mv8(a0 + o_anim_frame_duration, 0x20);
        break;
    case 0x03D7B8:
        subi_m8(a0 + o_anim_frame_duration, 1);
        if (!f_mi()) {
            call_routine(S2_ObjectMove);
            position_children();
            break;
        }
        next_step();
        clr16(a0 + o_y_vel);
        mv8(Screen_Shaking_Flag, 1);
        mv16(DEZ_Shake_Timer, 0x40);
        movea_w(1, m68k_rd16(a0 + o_jet));
        mv8(A[1] + o_routine_secondary, 6);
        sound(-0x47);
        break;
    case 0x03D7F0:
        if (!move_parts(Script_Land)) break;
        position_children();
        if (player_in_front()) { subi_m8(a0 + o_routine_secondary, 2); break; }
        next_step();
        mv8(a0 + o_anim_frame_duration, 0x60);
        throw_bombs();
        break;
    case 0x03D82E:
        subi_m8(a0 + o_anim_frame_duration, 1);
        if (f_mi()) subi_m8(a0 + o_routine_secondary, 2);
        break;
    default: jump_routine(t); break;
    }
}

/* loc_3D83C: the arm up, then its two fists at the player, or bombs if behind */
static void punch(void)
{
    uint32_t t = indexed(ObjC7_PunchStates, A[0] + o_anim + 1);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x03D6C0: step_wait(); break;
    case 0x03D856:
        bset_m8(a0 + o_status, 6);
        if (!move_parts(Script_ArmUp)) break;
        if (player_in_front()) {
            next_step();
            mv8(a0 + o_anim_frame_duration, 0x40);
            bset_m8(a0 + o_status, 4);
            break;
        }
        mv8(a0 + o_anim + 1, 8);
        mv8(a0 + o_anim_frame_duration, 0x20);
        throw_bombs();
        break;
    case 0x03D89E:
        subi_m8(a0 + o_anim_frame_duration, 1);
        if (!f_mi()) break;
        next_step();
        bset_m8(a0 + o_status, 5);
        mv8(a0 + o_anim_frame_duration, 0x40);
        break;
    case 0x03D8B8:
        if (!move_parts(Script_ArmDown)) break;
        subi_m8(a0 + o_routine_secondary, 2);
        bclr_m8(a0 + o_status, 6);
        break;
    default: jump_routine(t); break;
    }
}

/* loc_3D8D2: beaten: it falls, bounces, burns, and the player runs off */
static void fall(void)
{
    uint32_t t = indexed(ObjC7_FallStates, A[0] + o_anim);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x03D8E6:
        call_routine(S2_Boss_LoadExplosion);
        call_routine(S2_ObjectMoveAndFall);
        move_w(D(0), m68k_rd16(a0 + o_y_pos));
        cmp_w(M68K.d[0], 0x15C);
        if (f_cs()) break;
        mv16(a0 + o_y_pos, 0x15C);
        move_w(D(0), m68k_rd16(a0 + o_y_vel));
        if (!f_mi()) {
            lsr_w(D(0), 2);
            cmp_w(M68K.d[0], 0x100);
            if (!f_cs()) {
                neg_w(D(0));
                mv16(a0 + o_y_vel, lo_w(M68K.d[0]));
                break;
            }
        }
        addi_m8(a0 + o_anim, 2);
        mv8(a0 + o_anim_frame_duration, 0x40);
        break;
    case 0x03D922:
        subi_m8(a0 + o_anim_frame_duration, 1);
        if (!f_mi()) { call_routine(S2_Boss_LoadExplosion); break; }
        addi_m8(a0 + o_anim, 2);
        st8(Control_Locked);
        mv16(Camera_Max_X_pos, 0x1000);
        break;
    case 0x03D93C:                              /* right held */
        mv16(Ctrl_1_Logical, 0x808);
        cmp_m16(Camera_X_pos, 0x840);
        if (f_cs()) break;
        mv8(a0 + o_routine, 0x20);
        clr8(a0 + o_routine_secondary);
        mv16(a0 + o_timer, 0x20);
        mv8(Screen_Shaking_Flag, 1);
        mv16(DEZ_Shake_Timer, 0x1000);
        movea_w(1, m68k_rd16(a0 + o_head));
        call_routine(S2_DeleteObject2);
        break;
    default: jump_routine(t); break;
    }
}

static void body_state(void)
{
    uint32_t t = indexed(ObjC7_BodyStates, A[0] + o_routine_secondary);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x03D52A: make_parts(); break;
    case 0x03D5A8:                              /* the head has Eggman */
        if (!btst(m68k_rd8(a0 + o_status), 2)) break;
        next_state();
        mv8(a0 + o_anim_frame_duration, 0x3C);
        sound(-7);
        break;
    case 0x03D5C2:
        subi_m8(a0 + o_anim_frame_duration, 1);
        if (!f_mi()) break;
        next_state();
        mv8(a0 + o_anim_frame_duration, 0x79);
        mv16(a0 + o_y_vel, 0xFF00);
        movea_w(1, m68k_rd16(a0 + o_jet));
        mv8(A[1] + o_routine_secondary, 4);
        moveq(D(0), -0x6C);
        call_routine(S2_PlayMusic);
        break;
    case 0x03D5EA:                              /* up from the floor */
        subi_m8(a0 + o_anim_frame_duration, 1);
        if (!f_eq()) {
            sound(-0x49);
            call_routine(S2_ObjectMove);
            position_children();
            break;
        }
        next_state();
        clr16(a0 + o_y_vel);
        mv8(a0 + o_anim_frame_duration, 0x1F);
        mv8(a0 + o_collision_flags, 0x16);
        mv8(a0 + o_collision_property, 0x0C);
        children_collide();
        movea_w(1, m68k_rd16(a0 + o_jet));
        mv8(A[1] + o_routine_secondary, 6);
        break;
    case 0x03D62E:
        if (check_hit()) break;
        subi_m8(a0 + o_anim_frame_duration, 1);
        if (f_mi()) next_state();
        break;
    case 0x03D640:                              /* the next move: walk, fly, walk, punch */
        if (check_hit()) break;
        next_state();
        mv8(a0 + o_anim_frame_duration, 0x20);
        move_b(D(0), m68k_rd8(a0 + o_turn));
        addi_b(D(0), 1);
        mv8(a0 + o_turn, lo_b(M68K.d[0]));
        and_w(D(0), 3);
        move_b(D(0), m68k_rd8(ObjC7_MoveOfTurn + idx(M68K.d[0])));
        mv8(a0 + o_anim, lo_b(M68K.d[0]));
        clr8(a0 + o_anim + 1);
        cmp_b(M68K.d[0], 2);
        if (!f_eq()) break;
        movea_w(1, m68k_rd16(a0 + o_jet));
        mv8(A[1] + o_routine_secondary, 4);
        mv8(A[1] + o_anim, 2);
        break;
    case 0x03D684:
        if (check_hit()) break;
        t = indexed(ObjC7_Moves, a0 + o_anim);
        switch (t) {
        case 0x03D6AA: walk(); break;
        case 0x03D702: fly(); break;
        case 0x03D83C: punch(); break;
        default: jump_routine(t); break;
        }
        break;
    case 0x03D8D2: fall(); break;
    default: call_routine(t); break;
    }
}

/* ObjC7_SetupEnding: explosions behind the leader as he runs, then the screen to white and the
 * ending */
static void setup_ending(void)
{
    move_b(D(0), m68k_rd8(Vint_runcount_low));
    and_b(D(0), 0x1F);
    if (f_eq()) {
        sound(-0x1F);
        sub_m16(A[0] + o_timer, 1);
    }
    uint32_t a0 = A[0];
    A[1] = MainCharacter;
    move_w(D(0), m68k_rd16(A[1] + o_x_pos));
    sub_w(D(0), m68k_rd16(a0 + o_timer));
    mv16(a0 + o_x_pos, lo_w(M68K.d[0]));
    mv16(a0 + o_y_pos, m68k_rd16(A[1] + o_y_pos));
    explosion_near();
    uint32_t t = indexed(ObjC7_EndingStates, a0 + o_routine_secondary);
    switch (t) {
    case 0x03D9B0:
        A[1] = MainCharacter;
        cmp_m16(A[1] + o_x_pos, 0xEC0);
        if (f_cs()) break;
        next_state();
        mv16(Palette_fade_range, 0x3F);
        mv8(a0 + o_anim_frame_duration, 0x16);
        mv16(PalCycle_Timer, 0x7FFF);
        break;
    case 0x03D9D6:
        subi_m8(a0 + o_anim_frame_duration, 1);
        if (!f_eq()) {
            A[1] = A[0];
            A[0] = Normal_palette;
            moveq(D(0), 0x3F);
            do call_routine(Pal_FadeToWhite_UpdateColour); while (dbra(D(0)));
            A[0] = A[1];
            break;
        }
        M68K.d[0] = 0x0EEE0EEE;
        A[1] = Normal_palette;
        moveq(D(6), 0x1F);
        do {
            mv32(A[1], M68K.d[0]);
            A[1] += 4;
        } while (dbra(D(6)));
        sound(-7);
        mv8(Game_Mode, 0x20);
        jump_routine(S2_DeleteObject);
        break;
    default: jump_routine(t); break;
    }
}

/* ---- The parts ---- */

/* What a part ends with: displayed if it is still there */
static void display_part(void)
{
    if (tst8(A[0]) != 0) jump_routine(S2_DisplaySprite);
}

/* A part with nothing to do but get its frame, and a priority if behind: the body moves it */
static void plain_part(uint32_t states, uint8_t frame, bool behind)
{
    uint32_t t = indexed(states, A[0] + o_routine_secondary);
    switch (t) {
    case 0x03DA3C: case 0x03DA66: case 0x03DB90: case 0x03DBBA: case 0x03DCB8: case 0x03DD3C:
        next_state();
        mv8(A[0] + o_mapping_frame, frame);
        if (behind) mv8(A[0] + o_priority, 5);
        break;
    case 0x03DA48: case 0x03DA72: case 0x03DB9C: case 0x03DBC6: case 0x03DCCA: case 0x03DD4E: break;
    default: call_routine(t); break;
    }
}

/* The body's sign to this fist (a bit of its status): back a little first */
static void fist_waits(unsigned bit)
{
    uint32_t a0 = A[0];
    movea_w(1, m68k_rd16(a0 + o_parent));
    if (!bclr_m8(A[1] + o_status, bit)) return;
    next_state();
    mv16(a0 + o_timer, 0x10);
    mv16(a0 + o_start_y, m68k_rd16(a0 + o_y_pos));
}

/* loc_3DACC: back, then at the player: faster up or down the nearer in height */
static void fist_back(void)
{
    uint32_t a0 = A[0];
    sub_m16(a0 + o_timer, 1);
    if (!f_mi()) {
        add_m16(a0 + o_y_vel, 0x20);
        call_routine(S2_ObjectMove);
        return;
    }
    next_state();
    mv16(a0 + o_timer, 0x20);
    call_routine(Obj_GetOrientationToPlayer);
    tst_w(M68K.d[2]);
    if (f_mi()) neg_w(D(2));
    cmp_w(M68K.d[2], 0x100);
    if (!f_cs()) move_w(D(2), 0xFF);
    and_w(D(2), 0xC0);
    lsr_w(D(2), 5);
    move_w(D(2), m68k_rd16(ObjC7_PunchSpeeds + idx(M68K.d[2])));
    tst_w(M68K.d[1]);
    if (f_eq()) neg_w(D(2));
    mv16(a0 + o_y_vel, lo_w(M68K.d[2]));
    move_w(D(2), 0x800);
    movea_w(1, m68k_rd16(a0 + o_parent));
    if (!turned(a0)) neg_w(D(2));
    mv16(a0 + o_x_vel, lo_w(M68K.d[2]));
    sound(-0x44);
}

/* loc_3DB32, loc_3DB5A: out, and home */
static void fist_out(void)
{
    uint32_t a0 = A[0];
    sub_m16(a0 + o_timer, 1);
    if (!f_mi()) { call_routine(S2_ObjectMove); return; }
    next_state();
    neg_m16(a0 + o_x_vel);
    mv16(a0 + o_timer, 0x20);
    move_w(D(0), m68k_rd16(a0 + o_start_y));
    sub_w(D(0), m68k_rd16(a0 + o_y_pos));
    asl_w(D(0), 3);
    mv16(a0 + o_y_vel, lo_w(M68K.d[0]));
}
static void fist_home(void)
{
    uint32_t a0 = A[0];
    sub_m16(a0 + o_timer, 1);
    if (!f_mi()) { call_routine(S2_ObjectMove); return; }
    mv8(a0 + o_routine_secondary, 2);
    clr16(a0 + o_x_vel);
    clr16(a0 + o_y_vel);
}

static void forearm(uint32_t states)
{
    uint32_t t = indexed(states, A[0] + o_routine_secondary);
    switch (t) {
    case 0x03DAA0: case 0x03DCEE:
        next_state();
        mv8(A[0] + o_mapping_frame, 6);
        if (t == 0x03DCEE) mv8(A[0] + o_priority, 5);
        break;
    case 0x03DAAC: fist_waits(4); break;
    case 0x03DD00: fist_waits(5); break;
    case 0x03DACC: fist_back(); break;
    case 0x03DB32: fist_out(); break;
    case 0x03DB5A: fist_home(); break;
    default: call_routine(t); break;
    }
}

/* The head: Eggman jumps in, and its eye shines */
static void head(void)
{
    uint32_t t = indexed(ObjC7_HeadStates, A[0] + o_routine_secondary);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x03DBF6:
        next_state();
        mv8(a0 + o_mapping_frame, 0x15);
        break;
    case 0x03DC02:
        movea_w(1, m68k_rd16(DEZ_Eggman));
        if (!btst(m68k_rd8(A[1] + o_status), 3)) break;
        next_state();
        mv16(a0 + o_timer, 0x40);
        break;
    case 0x03DC1C:
        animate(Ani_objC7_a);
        call_routine(S2_DisplaySprite);
        break;
    case 0x03DC2A:
        sub_m16(a0 + o_timer, 1);
        if (f_mi()) {
            next_state();
            movea_w(1, m68k_rd16(a0 + o_parent));
            bset_m8(A[1] + o_status, 2);
        }
        call_routine(S2_DisplaySprite);
        break;
    case 0x03DC46:
        mv8(a0 + o_collision_property, 0xFF);
        call_routine(S2_DisplaySprite);
        break;
    default: call_routine(t); break;
    }
    on_parent(ObjC7_HeadPlace);
    display_part();
}

static void jet(void)
{
    uint32_t t = indexed(ObjC7_JetStates, A[0] + o_routine_secondary);
    switch (t) {
    case 0x03DC74:
        next_state();
        mv8(A[0] + o_mapping_frame, 0x0C);
        break;
    case 0x03DC80: case 0x03DC86: case 0x03DC94:
        if (t == 0x03DC80) mv8(A[0] + o_anim, 3);
        if (t == 0x03DC94) mv8(A[0] + o_anim, 1);
        animate(Ani_objC7_b);
        call_routine(S2_DisplaySprite);
        break;
    default: call_routine(t); break;
    }
    on_parent(ObjC7_JetPlace);
}

/* ---- The sensor: where the player was four frames ago ---- */

/* The oldest speed out of the four kept from $30 on, the others up, the leader's in; at the
 * leader itself on the axis he is still on */
static void sensor_follows(void)
{
    uint32_t a0 = A[0];
    A[1] = a0 + 0x40;
    A[2] = A[1];
    A[1] -= 2;
    mv16(a0 + o_y_vel, m68k_rd16(A[1]));
    A[1] -= 2;
    mv16(a0 + o_x_vel, m68k_rd16(A[1]));
    moveq(D(6), 2);
    do {
        A[1] -= 4;
        uint32_t v = m68k_rd32(A[1]);
        A[2] -= 4;
        m68k_wr32_predec(A[2], v);
        ccr_logic(v, 32);
    } while (dbra(D(6)));
    A[2] = MainCharacter;
    move_w(D(0), m68k_rd16(A[2] + o_x_vel));
    if (f_eq()) mv16(a0 + o_x_pos, m68k_rd16(A[2] + o_x_pos));
    mv16(A[1], lo_w(M68K.d[0]));
    A[1] += 2;
    move_w(D(0), m68k_rd16(A[2] + o_y_vel));
    if (f_eq()) mv16(a0 + o_y_pos, m68k_rd16(A[2] + o_y_pos));
    mv16(A[1], lo_w(M68K.d[0]));
    A[1] += 2;
    call_routine(S2_ObjectMove);
    animate(Ani_objC7_c);
}

/* At the leader */
static void at_leader(void)
{
    A[1] = MainCharacter;
    mv16(A[0] + o_x_pos, m68k_rd16(A[1] + o_x_pos));
    mv16(A[0] + o_y_pos, m68k_rd16(A[1] + o_y_pos));
}

static void sensor(void)
{
    uint32_t t = indexed(ObjC7_SensorStates, A[0] + o_routine_secondary);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x03DD64:
        next_state();
        mv8(a0 + o_mapping_frame, 0x10);
        ori_m16(a0 + o_art_tile, 0x8000);
        mv8(a0 + o_priority, 1);
        mv16(a0 + o_timer, 0xA0);
        at_leader();
        mv16(a0 + o_past, m68k_rd16(A[1] + o_x_vel));
        mv16(a0 + o_past + 2, m68k_rd16(A[1] + o_y_vel));
        mv16(a0 + o_beep, 0x18);
        break;
    case 0x03DDA6:                              /* it beeps faster and faster */
        sub_m16(a0 + o_timer, 1);
        if (!f_mi()) {
            sensor_follows();
            subi_m8(a0 + o_beep, 1);
            if (f_mi()) {
                subi_m8(a0 + o_beep + 1, 1);
                mv8(a0 + o_beep, m68k_rd8(a0 + o_beep + 1));
                sound(-0x58);
            }
            break;
        }
        next_state();
        mv16(a0 + o_timer, 0x40);
        mv8(a0 + o_beep, 4);
        at_leader();
        child(ChildObjC7_Lock);                 /* its address over the speed */
        clr16(a0 + o_x_vel);
        break;
    case 0x03DE3C:                              /* locked: the body comes down here */
        sub_m16(a0 + o_timer, 1);
        if (f_mi()) {
            movea_w(1, m68k_rd16(a0 + o_parent));
            mv16(A[1] + o_lock_x, m68k_rd16(a0 + o_x_pos));
            jump_routine(S2_DeleteObject);
            return;
        }
        animate(Ani_objC7_c);
        subi_m8(a0 + o_beep, 1);
        if (f_mi()) {
            mv8(a0 + o_beep, 4);
            sound(-0x58);
        }
        break;
    default: jump_routine(t); return;
    }
    jump_routine(S2_DisplaySprite);
}

static void lock(void)
{
    uint32_t t = indexed(ObjC7_LockStates, A[0] + o_routine_secondary);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x03DE82:
        next_state();
        mv8(a0 + o_mapping_frame, 0x14);
        mv8(a0 + o_priority, 1);
        ori_m16(a0 + o_art_tile, 0x8000);
        mv16(a0 + o_timer, 4);
        break;
    case 0x03DEA2:
        movea_w(1, m68k_rd16(a0 + o_parent));
        if (tst8(A[1]) == 0) { jump_routine(S2_DeleteObject); return; }
        sub_m16(a0 + o_timer, 1);
        if (f_eq()) {
            mv16(a0 + o_timer, 4);
            bchg_m8(a0 + o_art_tile, 5);
        }
        break;
    default: jump_routine(t); return;
    }
    jump_routine(S2_DisplaySprite);
}

/* ---- The bombs, and what is left of the parts ---- */

static bool body_beaten(void)
{
    movea_w(1, m68k_rd16(A[0] + o_parent));
    return btst(m68k_rd8(A[1] + o_status), 7);
}

/* loc_3DF4C: an explosion */
static void bomb_explodes(void)
{
    uint32_t a0 = A[0];
    mv8(a0 + o_routine_secondary, 6);
    mv32(a0 + o_mappings, Obj58_MapUnc_2D50A);
    mv16(a0 + o_art_tile, 0x580);
    mv8(a0 + o_priority, 1);
    mv8(a0 + o_anim_frame_duration, 7);
    mv8(a0 + o_mapping_frame, 0);
    move_w(D(0), 0xC4);
    call_routine(S2_PlaySound);
}

static void bomb(void)
{
    uint32_t t = indexed(ObjC7_BombStates, A[0] + o_routine_secondary);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x03DED8:
        next_state();
        mv8(a0 + o_mapping_frame, 0x0E);
        mv8(a0 + o_collision_flags, 0x89);
        mv8(a0 + o_priority, 5);
        mv8(a0 + o_width_pixels, 0x0C);
        on_parent(ObjC7_BombPlace);
        break;
    case 0x03DF04:
        if (body_beaten()) { bomb_explodes(); break; }
        call_routine(S2_ObjectMoveAndFall);
        move_w(D(0), m68k_rd16(a0 + o_y_pos));
        cmp_w(M68K.d[0], 0x170);
        if (f_cs()) break;
        next_state();
        mv16(a0 + o_y_pos, 0x170);
        mv16(a0 + o_timer, 0x40);
        break;
    case 0x03DF36:
        if (body_beaten()) { bomb_explodes(); break; }
        sub_m16(a0 + o_timer, 1);
        if (f_mi()) bomb_explodes();
        break;
    case 0x03DF80:
        subi_m8(a0 + o_anim_frame_duration, 1);
        if (!f_mi()) break;
        mv8(a0 + o_anim_frame_duration, 7);
        addi_m8(a0 + o_mapping_frame, 1);
        cmp_m8(a0 + o_mapping_frame, 5);
        if (f_cs()) break;
        clr8(a0 + o_collision_flags);
        cmp_m8(a0 + o_mapping_frame, 7);
        if (f_eq()) { jump_routine(S2_DeleteObject); return; }
        break;
    default: jump_routine(t); return;
    }
    jump_routine(S2_DisplaySprite);
}

static void falling_piece(void)
{
    sub_m16(A[0] + o_timer, 1);
    if (f_mi()) { jump_routine(S2_DeleteObject); return; }
    call_routine(S2_ObjectMoveAndFall);
    jump_routine(S2_DisplaySprite);
}

void abi_ObjC7(void)
{
    uint32_t t = indexed(ObjC7_Index, A[0] + o_routine);
    switch (t) {
    case 0x03D4F8:
        A[1] = ObjC7_SubObjData;
        call_routine(LoadSubObject_Part3);
        mv8(A[0] + o_routine, m68k_rd8(A[0] + o_subtype));
        break;
    case 0x03D508: body_state(); jump_routine(S2_DisplaySprite); break;
    case 0x03D970: setup_ending(); break;
    case 0x03DA14:
        plain_part(ObjC7_ShoulderStates, 4, false);
        on_parent(ObjC7_ShoulderPlace);
        display_part();
        break;
    case 0x03DA4A: plain_part(ObjC7_FrontLowerLegStates, 0x0B, false); display_part(); break;
    case 0x03DA74:                              /* the front fist, not shown while it punches */
        forearm(ObjC7_FrontForearmStates);
        if (tst8(A[0]) == 0) break;
        if (!btst(m68k_rd8(A[0] + o_status), 6)) jump_routine(S2_DisplaySprite);
        break;
    case 0x03DB74: plain_part(ObjC7_ArmStates, 5, false); display_part(); break;
    case 0x03DB9E: plain_part(ObjC7_FrontThighStates, 0x0A, false); display_part(); break;
    case 0x03DBC8: head(); break;
    case 0x03DC50: jet(); break;
    case 0x03DC9C: plain_part(ObjC7_BackLowerLegStates, 0x0B, true); display_part(); break;
    case 0x03DCCC: forearm(ObjC7_BackForearmStates); display_part(); break;
    case 0x03DD20: plain_part(ObjC7_BackThighStates, 0x0A, true); display_part(); break;
    case 0x03DD50: sensor(); break;
    case 0x03DE70: lock(); break;
    case 0x03DEC2: bomb(); break;
    case 0x03DFAA: falling_piece(); break;
    default: jump_routine(t); break;
    }
}
