/*
 * debugmode.c - Sonic 2's debug mode (s2disasm: s2.asm DebugMode, Debug_Init, Debug_Main,
 * LoadDebugObjectSprite; REV01, fixBugs = 0). It runs in place of the player's object while
 * Debug_placement_mode is set: the D-pad moves the item (its speed builds up while held),
 * A / A+C go through the zone's list, C places the item as an object, B leaves.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 41A78-41D0C).
 */
#include "objops.h"

#define Debug_Index                 0x041A86u
#define Debug_Init                  0x041A8Au
#define Debug_Main                  0x041B0Cu
#define JmpTbl_DbgObjLists          0x041D0Cu
#define MapUnc_Sonic                0x06FBE0u
#define Game_Mode                   W(0xF600)
#define Ctrl_1_Held                 W(0xF604)
#define Ctrl_1_Press                W(0xF605)
#define Camera_Y_pos                W(0xEE04)
#define Camera_BG_Y_pos             W(0xEE0C)
#define Scroll_lock                 W(0xEEBE)
#define Camera_Max_Y_pos            W(0xEEC6)
#define Camera_Min_X_pos            W(0xEEC8)
#define Camera_Max_X_pos            W(0xEECA)
#define Camera_Min_Y_pos            W(0xEECC)
#define Debug_object                W(0xFE06)
#define Debug_Accel_Timer           W(0xFE0A)
#define Debug_Speed                 W(0xFE0B)
#define Camera_Min_Y_pos_Debug_Copy W(0xFFCC)
#define Camera_Max_Y_pos_Debug_Copy W(0xFFCE)

enum { special_stage = 0x10, button_B = 4, button_C = 5, button_A = 6 };

static void move_l(uint32_t *d, uint32_t v) { *d = v; ccr_logic(v, 32); }

/* The special stage's list, or the zone's: a2 = its first entry, d6 = how many. */
static void debug_list(void)
{
    add_w(D(0), M68K.d[0]);
    A[2] = JmpTbl_DbgObjLists;
    A[2] += sext_w(m68k_rd16(A[2] + idx(M68K.d[0])));
    move_w(D(6), m68k_rd16(A[2]));
    A[2] += 2;
}

static void list_of_zone(void)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(Current_Zone));
}

/* LoadDebugObjectSprite: the item's mappings, art and frame */
static void load_sprite(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(Debug_object));
    lsl_w(D(0), 3);
    uint32_t e = A[2] + idx(M68K.d[0]);
    mv32(a0 + o_mappings, m68k_rd32(e));
    mv16(a0 + o_art_tile, m68k_rd16(e + 6));
    mv8(a0 + o_mapping_frame, m68k_rd8(e + 5));
    call_routine(Adjust2PArtPointer);
}

/* Debug_ExitDebugMode: B: the player back, standing where the item was */
static void exit_debug(void)
{
    if (!btst(m68k_rd8(Ctrl_1_Press), button_B)) return;
    moveq(D(0), 0);
    mv16(Debug_placement_mode, lo_w(M68K.d[0]));
    uint32_t a1 = A[1] = MainCharacter;
    mv32(a1 + o_mappings, MapUnc_Sonic);
    mv16(a1 + o_art_tile, 0x0780);
    if (tst16(Two_player_mode)) mv16(a1 + o_art_tile, 0x03C0);
    mv8(a1 + o_anim, 0);                                /* Debug_ResetPlayerStats */
    mv16(a1 + o_x_pos + 2, 0);
    mv16(a1 + o_y_pos + 2, 0);
    mv8(a1 + o_obj_control, 0);
    mv8(a1 + 0x39, 0);                                  /* spindash_flag */
    mv16(a1 + o_x_vel, 0);
    mv16(a1 + o_y_vel, 0);
    mv16(a1 + o_inertia, 0);
    mv8(a1 + o_status, 2);
    mv8(a1 + o_routine, 2);
    mv8(a1 + o_routine_secondary, 0);
    mv8(a1 + o_y_radius, 0x13);
    mv8(a1 + o_x_radius, 9);
    mv16(Camera_Min_Y_pos, m68k_rd16(Camera_Min_Y_pos_Debug_Copy));
    mv16(Camera_Max_Y_pos, m68k_rd16(Camera_Max_Y_pos_Debug_Copy));
    cmp_m8(Game_Mode, special_stage);
    if (!f_eq()) return;
    mv8(MainCharacter + o_anim, 2);
    bset_m8(MainCharacter + o_status, 2);
    bset_m8(MainCharacter + o_status, 1);
}

/* Debug_ControlObjects: A held and C: the item before; A: the next; C: place it; B: leave */
static void control_objects(void)
{
    uint32_t a0 = A[0];
    if (btst(m68k_rd8(Ctrl_1_Held), button_A)) {
        if (btst(m68k_rd8(Ctrl_1_Press), button_C)) {
            subi_m8(Debug_object, 1);
            if (f_cs()) addi_m8(Debug_object, lo_b(M68K.d[6]));
            load_sprite();
            return;
        }
        if (btst(m68k_rd8(Ctrl_1_Press), button_A)) {   /* Debug_CycleObjects */
            addi_m8(Debug_object, 1);
            cmp_b(M68K.d[6], m68k_rd8(Debug_object));
            if (!f_hi()) mv8(Debug_object, 0);
            load_sprite();
            return;
        }
    }
    if (!btst(m68k_rd8(Ctrl_1_Press), button_C)) { exit_debug(); return; }   /* Debug_SpawnObject */
    call_routine(S2_AllocateObject);
    if (!f_eq()) { exit_debug(); return; }
    uint32_t a1 = A[1];
    mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
    mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
    mv8(a1 + o_id, m68k_rd8(a0 + o_mappings));          /* the list has the ID in the mappings' top byte */
    mv8(a1 + o_render_flags, m68k_rd8(a0 + o_render_flags));
    mv8(a1 + o_status, m68k_rd8(a0 + o_render_flags));
    mv8(a1 + o_status, m68k_rd8(a1 + o_status) & 0x7F);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(Debug_object));
    lsl_w(D(0), 3);
    mv8(a1 + o_subtype, m68k_rd8(A[2] + 4 + idx(M68K.d[0])));
}

/* Debug_Move: a step in d4's directions, up and down within the level's limits */
static void move_item(void)
{
    uint32_t a0 = A[0];
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(Debug_Speed));
    add_w(D(1), 1);
    swap_l(D(1));
    asr_l(D(1), 4);
    move_l(D(2), m68k_rd32(a0 + o_y_pos));
    move_l(D(3), m68k_rd32(a0 + o_x_pos));
    if (btst(M68K.d[4], 0)) {                           /* up */
        sub_l(D(2), M68K.d[1]);
        moveq(D(0), 0);
        move_w(D(0), m68k_rd16(Camera_Min_Y_pos));
        swap_l(D(0));
        ccr_cmp(M68K.d[2], M68K.d[0], 32);
        if (f_lt()) move_l(D(2), M68K.d[0]);
    }
    if (btst(M68K.d[4], 1)) {                           /* down */
        add_l(D(2), M68K.d[1]);
        moveq(D(0), 0);
        move_w(D(0), m68k_rd16(Camera_Max_Y_pos));
        add_w(D(0), 0xDF);
        swap_l(D(0));
        ccr_cmp(M68K.d[2], M68K.d[0], 32);
        if (!f_lt()) move_l(D(2), M68K.d[0]);
    }
    if (btst(M68K.d[4], 2)) {                           /* left */
        sub_l(D(3), M68K.d[1]);
        if (f_cs()) moveq(D(3), 0);
    }
    if (btst(M68K.d[4], 3)) add_l(D(3), M68K.d[1]);     /* right: no limit */
    mv32(a0 + o_y_pos, M68K.d[2]);
    mv32(a0 + o_x_pos, M68K.d[3]);
}

/* Debug_Control: a direction pressed moves at once; held, every frame the timer allows */
static void control(void)
{
    moveq(D(4), 0);
    move_w(D(1), 1);
    move_b(D(4), m68k_rd8(Ctrl_1_Press));
    and_w(D(4), 0x0F);
    if (f_eq()) {
        move_b(D(0), m68k_rd8(Ctrl_1_Held));
        and_w(D(0), 0x0F);
        if (f_eq()) {                                   /* none held */
            mv8(Debug_Accel_Timer, 12);
            mv8(Debug_Speed, 15);
            control_objects();
            return;
        }
        subi_m8(Debug_Accel_Timer, 1);                  /* Debug_ContinueMoving */
        if (!f_eq()) { move_item(); control_objects(); return; }   /* d4 = 0: it stays */
        mv8(Debug_Accel_Timer, 1);
        addi_m8(Debug_Speed, 1);
        if (f_eq()) mv8(Debug_Speed, 0xFF);
    }
    move_b(D(4), m68k_rd8(Ctrl_1_Held));                /* Debug_Move */
    move_item();
    control_objects();
}

static void debug_main(void)
{
    moveq(D(0), 6);
    cmp_m8(Game_Mode, special_stage);
    if (!f_eq()) list_of_zone();
    debug_list();
    control();
    jump_routine(S2_DisplaySprite);
}

static void debug_init(void)
{
    uint32_t a0 = A[0];
    addi_m8(Debug_placement_mode, 2);
    mv16(Camera_Min_Y_pos_Debug_Copy, m68k_rd16(Camera_Min_Y_pos));
    mv16(Camera_Max_Y_pos_Debug_Copy, m68k_rd16(Camera_Max_Y_pos));
    cmp_m8(Current_Zone, 0x10);                         /* Sky Chase: its camera let free */
    if (f_eq()) {
        mv16(Camera_Min_X_pos, 0);
        mv16(Camera_Max_X_pos, 0x3FFF);
    }
    andi_m16(MainCharacter + o_y_pos, 0x7FF);
    andi_m16(Camera_Y_pos, 0x7FF);
    andi_m16(Camera_BG_Y_pos, 0x7FF);
    clr8(Scroll_lock);
    mv8(a0 + o_mapping_frame, 0);
    mv8(a0 + o_anim, 0);
    cmp_m8(Game_Mode, special_stage);
    if (f_eq()) moveq(D(0), 6);
    else list_of_zone();
    debug_list();
    cmp_b(M68K.d[6], m68k_rd8(Debug_object));
    if (!f_hi()) mv8(Debug_object, 0);
    load_sprite();
    mv8(Debug_Accel_Timer, 12);
    mv8(Debug_Speed, 1);
    debug_main();
}

void abi_DebugMode(void)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(Debug_placement_mode));
    move_w(D(1), m68k_rd16(Debug_Index + idx(M68K.d[0])));
    uint32_t t = (Debug_Index + idx(M68K.d[1])) & 0xFFFFFFu;
    if (t == Debug_Init) debug_init();
    else if (t == Debug_Main) debug_main();
    else jump_routine(t);
}
