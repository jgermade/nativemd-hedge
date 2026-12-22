/*
 * tornado.c - Sonic 2's object B2: the Tornado (s2disasm ObjB2; REV01, fixBugs = 0). Init (by
 * subtype), Sky Chase's plane (moved by the player standing on it, solid, the camera's limits,
 * the end of the zone), Wing Fortress's start (flying in, shot down, falling with smoke) and
 * end (the leader waits, walks to the edge, jumps onto the plane, rides to the ship and docks:
 * the scripted speeds), the invisible grabber, and the three helper routines; the pilot's
 * frames.
 *
 * Every register and flag as the original leaves them; the tables are read from the ROM like
 * the original. The shared routines (LoadSubObject, LoadChildObject, loc_36776,
 * Obj_GetOrientationToPlayer, Obj_DeleteOffScreen, loc_3B7BC) are called by address, the rest
 * through their JmpTo stubs like the original; the move.w stack saves are kept in C locals (the
 * contract leaves the stack range out). Every address and immediate checked against the ROM's
 * bytes (nmd-disasm 3A790-3AFC8).
 */
#include "sonic2.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A    M68K.a
#define W(a) (0xFFFF0000u | (a))

#define Player_mode             W(0xFF70)
#define Debug_placement_mode    W(0xFE08)
#define Ctrl_1_Logical          W(0xF602)
#define Ctrl_1_Held_Logical     W(0xF604)
#define Camera_X_pos            W(0xEE00)
#define Camera_Y_pos            W(0xEE04)
#define Camera_Min_X_pos        W(0xEEC8)
#define Camera_Max_X_pos        W(0xEECA)
#define Control_Locked          W(0xF7CC)
#define Current_ZoneAndAct      W(0xFE10)
#define Level_Inactive_flag     W(0xFE02)
#define Update_HUD_timer        W(0xFE1E)
#define Vint_runcount_3         W(0xFE0F)
#define MainCharacter           W(0xB000)

#define ObjB2_Index             0x03A79Eu
#define ObjB2_WFZ_Start_Index   0x03A8BAu
#define ObjB2_WFZ_states        0x03A970u
#define word_3AC16              0x03AC16u
#define byte_3AC2A              0x03AC2Au
#define off_3AC78               0x03AC78u
#define off_3AD1A               0x03AD1Au
#define off_3AD38               0x03AD38u
#define off_3AD50               0x03AD50u
#define Sonic_pilot_frames      0x03AF9Cu
#define Tails_pilot_frames      0x03AFA0u
#define ChildObject_3AFB8       0x03AFB8u
#define ChildObject_3AFBC       0x03AFBCu
#define ChildObject_3AFC0       0x03AFC0u
#define Ani_objB2_a             0x03AFDCu
#define Ani_objB2_b             0x03AFECu
#define LoadSubObject           0x0365F4u
#define Obj_GetOrientationToPlayer 0x0366D6u
#define loc_36776               0x036776u
#define LoadChildObject         0x0367D0u
#define Obj_DeleteOffScreen     0x0368F8u
#define loc_3B7BC               0x03B7BCu
#define JmpTo45_DisplaySprite   0x03EA42u
#define JmpTo39_MarkObjGone     0x03EA54u
#define JmpTo12_PlaySound       0x03EA60u
#define JmpTo25_AllocateObjectAfterCurrent 0x03EA66u
#define JmpTo25_AnimateSprite   0x03EA6Cu
#define JmpTo_LoadTailsDynPLC_Part2 0x03EA8Au
#define JmpTo_LoadSonicDynPLC_Part2 0x03EA90u
#define JmpTo27_SolidObject     0x03EAB4u
#define JmpTo26_ObjectMove      0x03EAC0u

enum { o_id = 0x00, o_art_tile = 0x02, o_x_pos = 0x08, o_y_pos = 0x0C, o_x_vel = 0x10,
       o_y_vel = 0x12, o_inertia = 0x14, o_y_radius = 0x16, o_mapping_frame = 0x1A,
       o_anim = 0x1C, o_anim_frame_duration = 0x1E, o_collision_flags = 0x20,
       o_collision_property = 0x21, o_status = 0x22, o_routine = 0x24,
       o_routine_secondary = 0x25, o_subtype = 0x28, o_obj_control = 0x2A, o_timer2 = 0x2A,
       o_parent = 0x2C, o_flag2E = 0x2E, o_flag2F = 0x2F, o_flag30 = 0x30, o_vcount = 0x31,
       o_timer = 0x32, o_index = 0x34, o_pilot = 0x36, o_pilot_timer = 0x37, o_offset = 0x38,
       o_child = 0x3A };

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static void mv8(uint32_t a, uint8_t v)   { m68k_wr8(a, v);  ccr_logic(v, 8); }
static void mv16(uint32_t a, uint16_t v) { m68k_wr16(a, v); ccr_logic(v, 16); }
static void mv32(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static uint8_t tst8(uint32_t a)  { uint8_t v = m68k_rd8(a);   ccr_logic(v, 8);  return v; }
static uint16_t tst16(uint32_t a) { uint16_t v = m68k_rd16(a); ccr_logic(v, 16); return v; }
static void clr8(uint32_t a)  { (void)m68k_rd8(a);  m68k_wr8(a, 0);  ccr_logic(0, 8); }
static void clr16(uint32_t a) { (void)m68k_rd16(a); m68k_wr16(a, 0); ccr_logic(0, 16); }
/* st (ea): no flags */
static void st8(uint32_t a) { m68k_wr8(a, 0xFF); }
static bool cmpi16(uint32_t a, uint16_t v) { ccr_cmp(m68k_rd16(a), v, 16); return flag(M68K_SR_Z); }
static bool bcs(void) { return flag(M68K_SR_C); }
/* movea.w (ea),An */
static uint32_t movea_w(uint32_t a) { return (uint32_t)(int32_t)(int16_t)m68k_rd16(a); }
/* the offset table jump: d0 = the byte at a, d1 = the table's word, the target */
static uint32_t dispatch(uint32_t table, uint32_t index_at)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(index_at));
    move_w(D(1), m68k_rd16(table + (uint32_t)(int16_t)lo_w(M68K.d[0])));
    return (table + (uint32_t)(int16_t)lo_w(M68K.d[1])) & 0xFFFFFFu;
}

/* ObjB2_Waiting_animation: the leader's waiting pose */
static void waiting_animation(void)
{
    A[1] = MainCharacter;
    mv32(A[1] + o_mapping_frame, 0x01000505);
    mv16(A[1] + o_anim_frame_duration, 0x100);
}

/* ObjB2_Deactivate_level */
static void deactivate_level(void)
{
    mv16(Level_Inactive_flag, 1);
    clr8(W(0xFE30));
    clr8(W(0xFEE0));
}

/* the plane's solid body: d1-d3, d4 = the x saved before moving */
static void solid(uint16_t x)
{
    move_w(D(1), 0x1B);
    move_w(D(2), 8);
    move_w(D(3), 9);
    move_w(D(4), x);
    call_routine(JmpTo27_SolidObject);
}

/* ObjB2_Align_plane */
static void align_plane(void)
{
    uint16_t x = m68k_rd16(A[0] + o_x_pos);
    call_routine(JmpTo26_ObjectMove);
    call_routine(loc_36776);
    solid(x);
}

/* ObjB2_Vertical_limit */
static void vertical_limit(void)
{
    uint32_t a0 = A[0];
    move_w(D(0), m68k_rd16(Camera_Y_pos));
    move_w(D(1), m68k_rd16(a0 + o_y_pos));
    move_w(D(2), m68k_rd16(a0 + o_y_vel));
    if (flag(M68K_SR_Z)) return;
    if (flag(M68K_SR_N)) {
        add_w(D(0), 0x34);
        cmp_w(M68K.d[1], M68K.d[0]);
        if (!bcs()) return;
    } else {
        add_w(D(0), 0xA8);
        cmp_w(M68K.d[1], M68K.d[0]);
        if (bcs()) return;
    }
    clr16(a0 + o_y_vel);
}

/* the y speed's climb: -$20 a frame down to -$100 */
static void accelerate_up(void)
{
    uint32_t a0 = A[0];
    move_w(D(0), m68k_rd16(a0 + o_y_vel));
    cmp_w(M68K.d[0], 0xFF00);
    if (!(flag(M68K_SR_Z) || (flag(M68K_SR_N) != flag(M68K_SR_V)))) add_w(D(0), 0xFFE0);
    mv16(a0 + o_y_vel, lo_w(M68K.d[0]));
}

/* ObjB2_Move_vert */
static void move_vert(void)
{
    uint32_t a0 = A[0];
    if (tst8(a0 + o_flag2F) == 0) {
        if (tst8(a0 + o_flag2E) == 0) return;
        st8(a0 + o_flag2F);
        clr8(a0 + o_flag30);
        mv16(a0 + o_y_vel, 0x200);
        mv8(a0 + o_vcount, 0x14);
    }
    subi_m8(a0 + o_vcount, 1);
    if (!flag(M68K_SR_N)) { accelerate_up(); return; }
    clr8(a0 + o_flag2F);
    clr16(a0 + o_y_vel);
}

/* ObjB2_Move_vert2 */
static void move_vert2(void)
{
    uint32_t a0 = A[0];
    if (tst8(a0 + o_flag30) == 0) {
        if (tst8(a0 + o_flag2E) == 0) return;
        st8(a0 + o_flag30);
        clr8(a0 + o_flag2F);
        mv16(a0 + o_y_vel, 0x200);
        mv8(a0 + o_vcount, 0x2B);
    }
    subi_m8(a0 + o_vcount, 1);
    if (flag(M68K_SR_N)) {
        clr8(a0 + o_flag30);
        clr16(a0 + o_y_vel);
        return;
    }
    accelerate_up();
    vertical_limit();
    call_routine(JmpTo26_ObjectMove);
}

/* ObjB2_Move_below_player */
static void move_below_player(void)
{
    uint32_t a0 = A[0];
    if (tst8(a0 + o_flag2E) != 0) {
        call_routine(Obj_GetOrientationToPlayer);
        mv16(a0 + o_offset, lo_w(M68K.d[2]));
    }
    move_w(D(0), 1);
    move_w(D(3), m68k_rd16(a0 + o_offset));
    if (!flag(M68K_SR_Z)) {
        if (!flag(M68K_SR_N)) neg_w(D(0));
        add_w(D(3), M68K.d[0]);
        mv16(a0 + o_offset, lo_w(M68K.d[3]));
    }
    move_w(D(1), m68k_rd16(A[1] + o_x_pos));
    add_w(D(1), M68K.d[3]);
    mv16(a0 + o_x_pos, lo_w(M68K.d[1]));
    jump_routine(loc_36776);
}

/* ObjB2_Move_with_player */
static void move_with_player(void)
{
    A[1] = MainCharacter;
    if (!btst(m68k_rd8(A[1] + o_status), 3)) { move_below_player(); return; }
    move_vert();
    vertical_limit();
    call_routine(JmpTo26_ObjectMove);
    jump_routine(loc_36776);
}

/* the player's side: d3 = +-$10 by d0; false when the player is within $10 (d2) */
static bool beside(void)
{
    call_routine(Obj_GetOrientationToPlayer);
    moveq(D(3), 0x10);
    add_w(D(2), M68K.d[3]);
    cmp_w(M68K.d[2], 0x20);
    return !bcs();
}

/* ObjB2_Move_obbey_player */
static void move_obbey_player(void)
{
    uint32_t a0 = A[0];
    A[1] = MainCharacter;
    if (!btst(m68k_rd8(A[1] + o_status), 3)) { move_vert2(); return; }
    if (tst8(a0 + o_flag2F) == 0) {
        clr16(a0 + o_y_vel);
        move_w(D(2), m68k_rd16(Ctrl_1_Held_Logical));
        move_w(D(3), 0x80);
        and_w(D(2), 0x300);
        if (!flag(M68K_SR_Z)) {
            and_w(D(2), 0x200);
            if (flag(M68K_SR_Z)) neg_w(D(3));
            mv16(a0 + o_y_vel, lo_w(M68K.d[3]));
            vertical_limit();
            call_routine(JmpTo26_ObjectMove);
        }
    }
    if (!beside()) return;
    uint32_t a1 = A[1];
    move_w(D(2), m68k_rd16(a1 + o_inertia));
    if (flag(M68K_SR_N)) neg_w(D(2));
    cmp_w(M68K.d[2], 0x900);
    if (!bcs()) return;
    tst_w(M68K.d[0]);
    if (!flag(M68K_SR_Z)) neg_w(D(3));
    move_w(D(1), m68k_rd16(a1 + o_x_pos));
    add_w(D(1), M68K.d[3]);
    mv16(a0 + o_x_pos, lo_w(M68K.d[1]));
}

/* ObjB2_Horizontal_limit */
static void horizontal_limit(void)
{
    if (!beside()) return;
    tst_w(M68K.d[0]);
    if (!flag(M68K_SR_Z)) neg_w(D(3));
    move_w(D(1), m68k_rd16(A[0] + o_x_pos));
    sub_w(D(1), M68K.d[3]);
    mv16(A[1] + o_x_pos, lo_w(M68K.d[1]));
}

void abi_ObjB2_Animate_Pilot(void)                      /* (the endings call it too) */
{
    uint32_t a0 = A[0];
    subi_m8(a0 + o_pilot_timer, 1);
    if (!flag(M68K_SR_N)) return;
    mv8(a0 + o_pilot_timer, 8);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_pilot));
    moveq(D(1), 0x18);
    if (cmpi16(Player_mode, 2)) moveq(D(1), 4);
    addi_b(D(0), 1);
    cmp_w(M68K.d[0], M68K.d[1]);
    if (!bcs()) moveq(D(0), 0);
    mv8(a0 + o_pilot, lo_b(M68K.d[0]));
    if (cmpi16(Player_mode, 2)) {
        move_b(D(0), m68k_rd8(Sonic_pilot_frames + (uint32_t)(int16_t)lo_w(M68K.d[0])));
        call_routine(JmpTo_LoadSonicDynPLC_Part2);
    } else {
        move_b(D(0), m68k_rd8(Tails_pilot_frames + (uint32_t)(int16_t)lo_w(M68K.d[0])));
        call_routine(JmpTo_LoadTailsDynPLC_Part2);
    }
}

/* ObjB2_Main_WFZ_Start_load_smoke */
static void load_smoke(void)
{
    call_routine(JmpTo25_AllocateObjectAfterCurrent);
    if (!flag(M68K_SR_Z)) return;
    uint32_t a0 = A[0], a1 = A[1];
    mv8(a1 + o_id, 0xC4);
    mv8(a1 + o_subtype, 0x90);
    mv16(a1 + o_parent, lo_w(a0));
    mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
    mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
}

/* LoadChildObject with the child data at a2, then the child's position */
static void child(uint32_t data, uint16_t x, uint16_t y)
{
    A[2] = data;
    call_routine(LoadChildObject);
    mv16(A[1] + o_x_pos, x);
    mv16(A[1] + o_y_pos, y);
}

/* ObjB2_Main_SCZ */
static void main_scz(void)
{
    uint32_t a0 = A[0];
    abi_ObjB2_Animate_Pilot();
    if (tst16(Debug_placement_mode) == 0) {
        A[1] = MainCharacter;
        move_w(D(0), m68k_rd16(A[1] + o_art_tile));
        and_w(D(0), 0x8000);
        move_w(D(1), m68k_rd16(a0 + o_art_tile));
        and_w(D(1), 0x7FFF);
        move_w(D(1), M68K.d[1] | M68K.d[0]);
        mv16(a0 + o_art_tile, lo_w(M68K.d[1]));
        uint16_t x = m68k_rd16(a0 + o_x_pos);
        move_with_player();
        mv8(a0 + o_flag2E, m68k_rd8(a0 + o_status));
        solid(x);
        move_obbey_player();
        move_b(D(0), m68k_rd8(a0 + o_flag2E));
        move_b(D(1), m68k_rd8(a0 + o_status));
        and_b(D(0), 8);
        and_b(D(1), 8);
        move_b(D(1), lo_b(M68K.d[1]) ^ lo_b(M68K.d[0]));
        mv8(a0 + o_flag2E, lo_b(M68K.d[1]));
        A[1] = MainCharacter;
        move_w(D(1), m68k_rd16(A[1] + o_x_pos));
        move_w(D(0), m68k_rd16(Camera_X_pos));
        mv16(Camera_Min_X_pos, lo_w(M68K.d[0]));
        move_w(D(2), M68K.d[0]);
        add_w(D(2), 0x11);
        cmp_w(M68K.d[1], M68K.d[2]);
        if (bcs() || flag(M68K_SR_Z)) {
            add_w(D(1), 1);
            mv16(A[1] + o_x_pos, lo_w(M68K.d[1]));
        }
        cmp_w(M68K.d[0], 0x1400);
        if (bcs()) {
            sub_w(D(0), 0x40);
        } else {
            cmp_w(M68K.d[1], 0x1568);
            if (!bcs()) {
                deactivate_level();
                mv16(Current_ZoneAndAct, 0x600);
                goto animate;
            }
            st8(Control_Locked);
            mv16(Ctrl_1_Logical, 0x808);
        }
        mv16(Camera_Max_X_pos, lo_w(M68K.d[0]));
    }
animate:
    A[1] = Ani_objB2_a;
    call_routine(JmpTo25_AnimateSprite);
    jump_routine(JmpTo45_DisplaySprite);
}

/* ObjB2_Main_WFZ_Start_main */
static void wfz_start_main(void)
{
    uint32_t a0 = A[0];
    sub_m16(a0 + o_timer, 1);
    if (flag(M68K_SR_N)) {
        addi_m8(a0 + o_routine_secondary, 2);
        mv16(a0 + o_timer2, 0x60);
        mv16(a0 + o_timer, 1);
        mv16(a0 + o_x_vel, 0x100);
        mv16(a0 + o_y_vel, 0x100);
        return;
    }
    align_plane();
    horizontal_limit();
}

/* loc_3A930: shot down and falling */
static void wfz_fall(void)
{
    uint32_t a0 = A[0];
    align_plane();
    sub_m16(a0 + o_timer, 1);
    if (!flag(M68K_SR_Z)) return;
    mv16(a0 + o_timer, 0x0E);
    load_smoke();
}

/* ObjB2_Main_WFZ_Start_shot_down */
static void wfz_shot_down(void)
{
    uint32_t a0 = A[0];
    move_b(D(0), m68k_rd8(Vint_runcount_3));
    and_b(D(0), 0x1F);
    if (flag(M68K_SR_Z)) {
        moveq(D(0), -0x15);
        call_routine(JmpTo12_PlaySound);
    }
    sub_m16(a0 + o_timer2, 1);
    if (flag(M68K_SR_N)) {
        addi_m8(a0 + o_routine_secondary, 2);
        call_routine(loc_3B7BC);
        return;
    }
    wfz_fall();
}

/* ObjB2_Main_WFZ_Start */
static void main_wfz_start(void)
{
    uint32_t a0 = A[0];
    abi_ObjB2_Animate_Pilot();
    uint32_t t = dispatch(ObjB2_WFZ_Start_Index, a0 + o_routine_secondary);
    switch (t) {
    case 0x03A8C2:
        addi_m8(a0 + o_routine_secondary, 2);
        mv16(a0 + o_timer, 0xC0);
        mv16(a0 + o_x_vel, 0x100);
        break;
    case 0x03A8D4: wfz_start_main(); break;
    case 0x03A91A: wfz_shot_down(); break;
    case 0x03A94E: call_routine(JmpTo26_ObjectMove); wfz_fall(); break;
    default: call_routine(t); break;
    }
    A[1] = Ani_objB2_a;
    call_routine(JmpTo25_AnimateSprite);
    jump_routine(Obj_DeleteOffScreen);
}

/* ObjB2_Wait_Leader_position */
static void wait_leader_position(void)
{
    uint32_t a0 = A[0];
    A[1] = MainCharacter;
    if (cmpi16(A[1] + o_y_pos, 0x5EC), bcs()) return;
    clr16(Ctrl_1_Logical);
    add_m16(a0 + o_flag2E, 1);
    if (cmpi16(a0 + o_flag2E, 0x40), bcs()) return;
    addi_m8(a0 + o_routine_secondary, 2);
    mv16(a0 + o_x_pos, 0x2E58);
    mv16(a0 + o_y_pos, 0x066C);
    A[1] = MainCharacter;
    waiting_animation();
    child(ChildObject_3AFBC, 0x3118, 0x03F0);
    child(ChildObject_3AFB8, 0x3070, 0x03B0);
    child(ChildObject_3AFB8, 0x3070, 0x0430);
    A[2] = ChildObject_3AFC0;
    call_routine(LoadChildObject);
    clr16(A[1] + o_x_pos);
    clr16(A[1] + o_y_pos);
}

/* ObjB2_Move_Leader_edge */
static void move_leader_edge(void)
{
    uint32_t a0 = A[0];
    A[1] = MainCharacter;
    uint32_t a1 = A[1];
    if (cmpi16(a1 + o_x_pos, 0x2E30), bcs()) { mv16(Ctrl_1_Logical, 0x808); return; }
    addi_m8(a0 + o_routine_secondary, 2);
    clr16(Ctrl_1_Logical);
    clr16(a1 + o_x_vel);
    clr16(a1 + o_y_vel);
    clr16(a1 + o_inertia);
    mv16(W(0xF760), 0x600);
    mv16(W(0xF762), 0x0C);
    mv16(W(0xF764), 0x80);
    waiting_animation();
}

/* ObjB2_Wait_for_plane */
static void wait_for_plane(void)
{
    uint32_t a0 = A[0];
    if (cmpi16(W(0xEEE2), 0x380), bcs()) {
        clr16(Ctrl_1_Logical);
    } else {
        addi_m8(a0 + o_routine_secondary, 2);
        mv16(a0 + o_x_vel, 0x100);
        mv16(a0 + o_y_vel, 0xFF00);
        clr16(a0 + o_timer2);
    }
    waiting_animation();
}

/* ObjB2_Prepare_to_jump */
static void prepare_to_jump(void)
{
    uint32_t a0 = A[0];
    waiting_animation();
    add_m16(a0 + o_timer2, 1);
    if (cmpi16(a0 + o_timer2, 0x30)) {
        addi_m8(a0 + o_routine_secondary, 2);
        mv16(Ctrl_1_Logical, 0x4040);
        mv16(a0 + o_flag2E, 0x38);
        if (tst8(W(0xFE19)) != 0) mv16(a0 + o_flag2E, 0x28);
    }
    align_plane();
    jump_routine(JmpTo45_DisplaySprite);
}

/* ObjB2_Jump_to_plane */
static void jump_to_plane(void)
{
    uint32_t a0 = A[0];
    clr16(Ctrl_1_Logical);
    add_m16(a0 + o_timer2, 1);
    sub_m16(a0 + o_flag2E, 1);
    if (!flag(M68K_SR_N)) mv16(Ctrl_1_Logical, 0x4848);
    align_plane();
    if (btst(m68k_rd8(a0 + o_status), 3)) {
        addi_m8(a0 + o_routine_secondary, 2);
        mv16(a0 + o_flag2E, 0x20);
        mv32(W(0x80D2), 0x501F0025);
        mv32(W(0x81D2), 0x25001F50);
        mv32(W(0x8BD6), 0x501F0025);
        mv32(W(0x8CD6), 0x25001F50);
        A[1] = W(0x8CDA);
    }
    jump_routine(JmpTo45_DisplaySprite);
}

/* ObjB2_Landed_on_plane */
static void landed_on_plane(void)
{
    uint32_t a0 = A[0];
    add_m16(a0 + o_timer2, 1);
    if (cmpi16(a0 + o_timer2, 0x100), !bcs()) {
        addi_m8(a0 + o_routine_secondary, 2);
        A[1] = movea_w(a0 + o_child);
        mv8(A[1] + o_routine_secondary, 2);
    }
    clr16(Ctrl_1_Logical);
    A[1] = MainCharacter;
    uint32_t a1 = A[1];
    mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
    clr16(a1 + o_x_vel);
    clr16(a1 + o_y_vel);
    clr16(a1 + o_inertia);
    bclr_m8(a1 + o_status, 1);
    bclr_m8(a1 + o_status, 2);
    mv32(a1 + o_mapping_frame, 0x01000505);
    mv16(a1 + o_anim_frame_duration, 0x100);
    mv8(a1 + o_y_radius, 0x13);
    if (cmpi16(Player_mode, 2)) mv8(a1 + o_y_radius, 0x0F);
    align_plane();
    jump_routine(JmpTo45_DisplaySprite);
}

/* ObjB2_Dock_on_DEZ */
static void dock_on_dez(void)
{
    uint32_t a0 = A[0];
    if (cmpi16(a0 + o_timer2, 0x9C0), !bcs()) {
        mv16(Current_ZoneAndAct, 0xE00);
        deactivate_level();
        return;
    }
    move_w(D(0), m68k_rd16(a0 + o_timer2));
    add_w(D(0), 1);
    mv16(a0 + o_timer2, lo_w(M68K.d[0]));
    move_w(D(1), m68k_rd16(a0 + o_index));
    move_w(D(2), m68k_rd16(word_3AC16 + (uint32_t)(int16_t)lo_w(M68K.d[1])));
    cmp_w(M68K.d[0], M68K.d[2]);
    if (!bcs()) {
        add_w(D(1), 2);
        mv16(a0 + o_index, lo_w(M68K.d[1]));
        uint32_t a1 = byte_3AC2A + (uint32_t)(int16_t)lo_w(M68K.d[1]);
        mv8(a0 + o_x_vel, m68k_rd8(a1++));
        mv8(a0 + o_y_vel, m68k_rd8(a1++));
        A[1] = a1;
    }
    align_plane();
    jump_routine(JmpTo45_DisplaySprite);
}

/* loc_3AB8A: at $460 the ship's three children, then docking */
static void ship(void)
{
    uint32_t a0 = A[0];
    if (cmpi16(a0 + o_timer2, 0x460), !bcs()) {
        mv8(W(0xEEDF), 6);
        addi_m8(a0 + o_routine_secondary, 2);
        child(ChildObject_3AFB8, 0x3090, 0x03D0);
        child(ChildObject_3AFB8, 0x30C0, 0x03F0);
        child(ChildObject_3AFB8, 0x3090, 0x0410);
    }
    dock_on_dez();
}

/* ObjB2_Jump_to_ship */
static void jump_to_ship(void)
{
    if (cmpi16(A[0] + o_timer2, 0x447), bcs()) mv16(Ctrl_1_Logical, 0x4040);
    ship();
}

/* ObjB2_Approaching_ship */
static void approaching_ship(void)
{
    uint32_t a0 = A[0];
    clr16(Ctrl_1_Logical);
    waiting_animation();
    if (cmpi16(a0 + o_timer2, 0x437), bcs()) { ship(); return; }
    addi_m8(a0 + o_routine_secondary, 2);
    jump_to_ship();
}

/* ObjB2_Main_WFZ_End */
static void main_wfz_end(void)
{
    abi_ObjB2_Animate_Pilot();
    uint32_t t = dispatch(ObjB2_WFZ_states, A[0] + o_routine_secondary);
    switch (t) {
    case 0x03A982: wait_leader_position(); break;
    case 0x03AA0E: move_leader_edge(); break;
    case 0x03AA4C: wait_for_plane(); break;
    case 0x03AA74: prepare_to_jump(); break;
    case 0x03AAA8: jump_to_plane(); break;
    case 0x03AAFE: landed_on_plane(); break;
    case 0x03AB68: approaching_ship(); break;
    case 0x03AB7C: jump_to_ship(); break;
    case 0x03ABDE: dock_on_dez(); break;
    default: call_routine(t); break;
    }
    A[1] = Ani_objB2_a;
    jump_routine(JmpTo25_AnimateSprite);
}

/* loc_3ACF2: the leader held below the grabber */
static void hold_leader(void)
{
    A[1] = MainCharacter;
    uint32_t a1 = A[1];
    clr16(a1 + o_x_vel);
    clr16(a1 + o_y_vel);
    move_w(D(0), m68k_rd16(A[0] + o_x_pos));
    sub_w(D(0), 0x10);
    mv16(a1 + o_x_pos, lo_w(M68K.d[0]));
}

/* loc_3AC84: waits for the leader to touch it, then grabs it */
static void grabber_wait(void)
{
    uint32_t a0 = A[0];
    if (tst8(a0 + o_collision_property) == 0) return;
    addi_m8(a0 + o_routine_secondary, 2);
    clr8(a0 + o_collision_flags);
    mv16(W(0xEED8), 0x78);
    A[1] = movea_w(a0 + o_parent);
    bset_m8(A[1] + o_status, 6);
    hold_leader();
    uint32_t a1 = A[1];
    if (cmpi16(Player_mode, 2)) sub_m16(a1 + o_y_pos, 0x10);
    bset_m8(a1 + o_status, 0);
    bclr_m8(a1 + o_status, 1);
    bclr_m8(a1 + o_status, 2);
    mv8(a1 + o_anim, 0x11);
    mv8(W(0xB02A), 1);
    mv8(W(0xF7C9), 1);
    clr16(Ctrl_1_Logical);
}

/* ObjB2_Invisible_grabber */
static void invisible_grabber(void)
{
    uint32_t t = dispatch(off_3AC78, A[0] + o_routine_secondary);
    switch (t) {
    case 0x03AC7E: mv8(A[0] + o_collision_flags, 0xC7); grabber_wait(); break;
    case 0x03AC84: grabber_wait(); break;
    case 0x03ACF2: hold_leader(); break;
    default: jump_routine(t); break;
    }
}

/* loc_3AD6E: follow the parent */
static void follow_parent(void)
{
    uint32_t a0 = A[0];
    A[1] = movea_w(a0 + o_parent);
    move_w(D(0), m68k_rd16(A[1] + o_x_pos));
    sub_w(D(0), 0x0C);
    mv16(a0 + o_x_pos, lo_w(M68K.d[0]));
    move_w(D(0), m68k_rd16(A[1] + o_y_pos));
    add_w(D(0), 0x28);
    mv16(a0 + o_y_pos, lo_w(M68K.d[0]));
}

static void routine_a(void)
{
    uint32_t t = dispatch(off_3AD1A, A[0] + o_routine_secondary);
    if (t != 0x03AD1C) { jump_routine(t); return; }
    if (bchg_m8(A[0] + o_status, 2)) return;
    jump_routine(JmpTo45_DisplaySprite);
}

static void routine_c(void)
{
    uint32_t t = dispatch(off_3AD38, A[0] + o_routine_secondary);
    if (t != 0x03AD3A) { jump_routine(t); return; }
    call_routine(JmpTo26_ObjectMove);
    jump_routine(JmpTo39_MarkObjGone);
}

static void routine_e(void)
{
    uint32_t t = dispatch(off_3AD50, A[0] + o_routine_secondary);
    if (t == 0x03AD54) {
        follow_parent();
    } else if (t == 0x03AD5C) {
        follow_parent();
        A[1] = Ani_objB2_b;
        call_routine(JmpTo25_AnimateSprite);
    } else {
        jump_routine(t);
        return;
    }
    jump_routine(JmpTo45_DisplaySprite);
}

/* ObjB2_Init */
static void init(void)
{
    uint32_t a0 = A[0];
    call_routine(LoadSubObject);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    sub_b(D(0), 0x4E);
    mv8(a0 + o_routine, lo_b(M68K.d[0]));
    if (cmpi16(Player_mode, 2)) {
        cmp_b(M68K.d[0], 8);
        if (bcs()) {
            mv8(a0 + o_mapping_frame, 4);
            mv8(a0 + o_anim, 1);
        }
    }
    jump_routine(JmpTo45_DisplaySprite);
}

void abi_ObjB2(void)
{
    uint32_t t = dispatch(ObjB2_Index, A[0] + o_routine);
    switch (t) {
    case 0x03A7AE: init(); break;
    case 0x03A7DE: main_scz(); break;
    case 0x03A89A: main_wfz_start(); break;
    case 0x03A954: main_wfz_end(); break;
    case 0x03AC6A: invisible_grabber(); break;
    case 0x03AD0C: routine_a(); break;
    case 0x03AD2A: routine_c(); break;
    case 0x03AD42: routine_e(); break;
    default: jump_routine(t); break;
    }
}
