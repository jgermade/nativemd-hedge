/*
 * players.c - Sonic 2's player objects (s2disasm Obj01 Sonic, Obj02 Tails; REV01,
 * fixBugs = 0): the objects' own code around the movement (Sonic's in sonic.c): the routine
 * tables, Init, the frame (Obj01_Control / Obj02_Control), the power-ups running out
 * (Sonic_Display / Tails_Display), the position records and the water; Tails' CPU
 * (TailsCPU_Control: following Sonic's recorded input, flying back, the panic spindash).
 *
 * The movement is sonic.c's, the animations and DPLCs anim.c's, TouchResponse touch.c's,
 * DebugMode debugmode.c's.
 * Every address and immediate checked against the ROM's bytes (nmd-disasm 19F50-1A26E,
 * 1B8A4-1C00A).
 */
#include "sonic2.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A    M68K.a
#define W(a) (0xFFFF0000u | (a))

#define Debug_placement_mode    W(0xFE08)
#define Debug_mode_flag         W(0xFFFA)
#define Ctrl_1_Logical          W(0xF602)
#define Ctrl_1                  W(0xF604)
#define Ctrl_1_Press            W(0xF605)
#define Control_Locked          W(0xF7CC)
#define Camera_Min_Y_pos        W(0xEECC)
#define Primary_Angle           W(0xF768)
#define Secondary_Angle         W(0xF76A)
#define WindTunnel_flag         W(0xF7C7)
#define Sonic_Pos_Record_Index  W(0xEED2)
#define Sonic_Pos_Record_Buf    W(0xE500)
#define Sonic_Stat_Record_Buf   W(0xE400)
#define Water_flag              W(0xF730)
#define Water_Level_1           W(0xF646)
#define Super_Sonic_flag        W(0xFE19)
#define Current_Boss_ID         W(0xF7AA)
#define Level_Music             W(0xFF90)
#define Last_star_pole_hit      W(0xFE30)
#define Saved_x_pos             W(0xFE32)
#define Saved_y_pos             W(0xFE34)
#define Saved_art_tile          W(0xFE3C)
#define Saved_Solid_bits        W(0xFE3E)
#define Tails_Pos_Record_Index  W(0xEED6)
#define Tails_Pos_Record_Buf    W(0xE600)

#define Obj01_Index             0x019F6Au
#define Obj01_Modes             0x01A0BEu
#define MapUnc_Sonic            0x06FBE0u
#define DebugMode               0x041A78u
#define Adjust2PArtPointer      0x016D6Eu
#define Sonic_Super             0x01ABA6u
#define Sonic_Animate           0x01B350u
#define TouchResponse           0x03F554u
#define LoadSonicDynPLC         0x01B848u
#define ResumeMusic             0x01D81Eu

enum { o_render_flags = 0x01, o_art_tile = 0x02, o_mappings = 0x04, o_x = 0x08, o_y = 0x0C,
       o_x_vel = 0x10, o_y_vel = 0x12, o_y_radius = 0x16, o_x_radius = 0x17, o_priority = 0x18,
       o_width = 0x19, o_anim = 0x1C, o_prev_anim = 0x1D, o_status = 0x22, o_routine = 0x24,
       o_subtype = 0x28, o_air_left = 0x28, o_obj_control = 0x2A, o_status2 = 0x2B,
       o_flips_remaining = 0x2C, o_flip_speed = 0x2D, o_invulnerable = 0x30, o_invincibility = 0x32,
       o_speedshoes = 0x34, o_next_tilt = 0x36, o_tilt = 0x37, o_obj0a_character = 0x3C,
       o_top_solid = 0x3E, o_lrb_solid = 0x3F };
enum { ST_UNDERWATER = 6, ST2_INVINCIBLE = 1, ST2_SPEED_SHOES = 2, BUTTON_B = 4 };

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static bool bge(void) { return flag(M68K_SR_N) == flag(M68K_SR_V); }
static bool bgt(void) { return !flag(M68K_SR_Z) && bge(); }
static bool dbf(int n)
{
    uint16_t c = (uint16_t)(M68K.d[n] - 1);
    M68K.d[n] = set_w(M68K.d[n], c);
    return c != 0xFFFF;
}
static void wr8_flags(uint32_t a, uint32_t v)  { m68k_wr8(a, (uint8_t)v); ccr_logic(v & 0xFF, 8); }
static void wr16_flags(uint32_t a, uint32_t v) { m68k_wr16(a, (uint16_t)v); ccr_logic(v & 0xFFFF, 16); }
static void wr32_flags(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static uint8_t tst_m8(uint32_t a)   { uint8_t v = m68k_rd8(a); ccr_logic(v, 8); return v; }
static uint16_t tst_m16(uint32_t a) { uint16_t v = m68k_rd16(a); ccr_logic(v, 16); return v; }
static bool btst_m8(uint32_t a, unsigned bit) { return btst(m68k_rd8(a), bit); }
static void clr_m8(uint32_t a) { (void)m68k_rd8(a); m68k_wr8(a, 0); ccr_logic(0, 8); }
/* subq.w #1,(a): true when the word reaches 0 (Z) */
static bool subq1_m16(uint32_t a) { sub_m16(a, 1); return flag(M68K_SR_Z); }
/* asl.w (a) (one bit): C = X = the bit out, V when the sign changes */
static void asl_m16(uint32_t a)
{
    uint16_t v = m68k_rd16(a), r = (uint16_t)(v << 1);
    ccr_logic(r, 16);
    ccr_set(M68K_SR_C, v & 0x8000);
    ccr_set(M68K_SR_X, v & 0x8000);
    ccr_set(M68K_SR_V, (v ^ r) & 0x8000);
    m68k_wr16(a, r);
}

/* What differs between Sonic's and Tails' copies of the same code. */
typedef struct {
    uint32_t speeds;        /* top speed, acceleration, deceleration (3 words) */
    bool super;             /* Super Sonic's speeds too */
    uint32_t bubbles;       /* the breathing bubbles' object */
    uint32_t dust;          /* the dust / splash object */
} player;
static const player SONIC = { 0xFFFFF760u, true,  0xFFFFD080u, 0xFFFFD100u };
static const player TAILS = { 0xFFFFFEC0u, false, 0xFFFFD0C0u, 0xFFFFD140u };

static void speeds(const player *p, uint16_t top, uint16_t acc, uint16_t dec)
{
    wr16_flags(p->speeds, top);
    wr16_flags(p->speeds + 2, acc);
    wr16_flags(p->speeds + 4, dec);
}
static void speeds_on_land(const player *p)
{
    speeds(p, 0x600, 0x0C, 0x80);
    if (p->super && tst_m8(Super_Sonic_flag)) speeds(p, 0xA00, 0x30, 0x100);
}

/* ---- The position records: x, y at the index (Sonic: also the buttons and status) ------------- */

static void record_pos(uint32_t index, uint32_t buf)
{
    uint32_t a0 = A[0];
    move_w(D(0), m68k_rd16(index));
    A[1] = buf + sext_w(lo_w(M68K.d[0]));
    wr16_flags(A[1], m68k_rd16(a0 + o_x)); A[1] += 2;
    wr16_flags(A[1], m68k_rd16(a0 + o_y)); A[1] += 2;
    addi_m8(index + 1, 4);                                         /* a byte: wraps $FC -> 0 */
}
void abi_Sonic_RecordPos(void)
{
    record_pos(Sonic_Pos_Record_Index, Sonic_Pos_Record_Buf);
    A[1] = Sonic_Stat_Record_Buf + sext_w(lo_w(M68K.d[0]));
    wr16_flags(A[1], m68k_rd16(Ctrl_1_Logical)); A[1] += 2;
    wr16_flags(A[1], m68k_rd16(A[0] + o_status)); A[1] += 2;   /* status and the byte after */
}
void abi_Tails_RecordPos(void) { record_pos(Tails_Pos_Record_Index, Tails_Pos_Record_Buf); }

/* ---- Blinking while invulnerable, invincibility and speed shoes running out ------------------ */

static void display(const player *p)
{
    uint32_t a0 = A[0];
    move_w(D(0), m68k_rd16(a0 + o_invulnerable));
    bool show = true;
    if (lo_w(M68K.d[0]) != 0) {
        sub_m16(a0 + o_invulnerable, 1);
        lsr_w(D(0), 3);
        show = flag(M68K_SR_C);                                    /* bcc.s: hidden this frame */
    }
    if (show) call_routine(S2_DisplaySprite);
    if (btst_m8(a0 + o_status2, ST2_INVINCIBLE) && tst_m16(a0 + o_invincibility) &&
        subq1_m16(a0 + o_invincibility)) {
        bool keep_music = tst_m8(Current_Boss_ID) != 0;
        if (!keep_music) {
            cmp_b(m68k_rd8(a0 + o_air_left), 12);
            keep_music = flag(M68K_SR_C);                          /* drowning countdown on */
        }
        if (!keep_music) {
            move_w(D(0), m68k_rd16(Level_Music));
            call_routine(S2_PlayMusic);
        }
        bclr_m8(a0 + o_status2, ST2_INVINCIBLE);
    }
    if (!btst_m8(a0 + o_status2, ST2_SPEED_SHOES) || !tst_m16(a0 + o_speedshoes) ||
        !subq1_m16(a0 + o_speedshoes)) return;
    speeds_on_land(p);
    bclr_m8(a0 + o_status2, ST2_SPEED_SHOES);
    move_w(D(0), 0xFC);                                            /* MusID_SlowDown */
    jump_routine(S2_PlayMusic);
}
void abi_Sonic_Display(void) { display(&SONIC); }
void abi_Tails_Display(void) { display(&TAILS); }

/* ---- The water: going in (bubbles, slower, splash) and out (faster, splash) ----------------- */

static void splash(void)
{
    move_w(D(0), 0xAA);                                            /* SndID_Splash */
    jump_routine(S2_PlaySound);
}

static void water(const player *p)
{
    uint32_t a0 = A[0];
    if (!tst_m8(Water_flag)) return;
    move_w(D(0), m68k_rd16(Water_Level_1));
    cmp_w(M68K.d[0], m68k_rd16(a0 + o_y));
    if (!bge()) {                                                  /* below the water line */
        if (bset_m8(a0 + o_status, ST_UNDERWATER)) return;
        A[1] = a0;
        call_routine(ResumeMusic);
        wr8_flags(p->bubbles + 0x00, 0x0A);                        /* ObjID_SmallBubbles */
        wr8_flags(p->bubbles + o_subtype, 0x81);
        wr32_flags(p->bubbles + o_obj0a_character, a0);
        speeds(p, 0x300, 0x06, 0x40);
        if (p->super && tst_m8(Super_Sonic_flag)) speeds(p, 0x500, 0x18, 0x80);
        asr_m16(a0 + o_x_vel);
        asr_m16(a0 + o_y_vel);
        asr_m16(a0 + o_y_vel);
        if (flag(M68K_SR_Z)) return;
        wr16_flags(p->dust + o_anim, 0x0100);
        splash();
        return;
    }
    if (!bclr_m8(a0 + o_status, ST_UNDERWATER)) return;
    A[1] = a0;
    call_routine(ResumeMusic);
    speeds_on_land(p);
    cmp_b(m68k_rd8(a0 + o_routine), 4);
    if (!flag(M68K_SR_Z)) asl_m16(a0 + o_y_vel);                   /* not when hurt */
    if (!tst_m16(a0 + o_y_vel)) return;
    wr16_flags(p->dust + o_anim, 0x0100);
    A[1] = a0;
    call_routine(ResumeMusic);
    uint16_t yv = m68k_rd16(a0 + o_y_vel);
    cmp_w(yv, 0xF000);
    if (!bgt()) wr16_flags(a0 + o_y_vel, 0xF000);                  /* at most -$1000 upwards */
    splash();
}
void abi_Sonic_Water(void) { water(&SONIC); }
void abi_Tails_Water(void) { water(&TAILS); }

/* The rest of a frame after the movement, the same for both but for the routines called. */
static void frame_end(uint32_t modes, void (*disp)(void), void (*after_disp)(void),
                      uint32_t animate, uint32_t dplc)
{
    uint32_t a0 = A[0];
    if (!btst_m8(a0 + o_obj_control, 0)) {                         /* the movement modes */
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + o_status));
        and_w(D(0), 6);
        move_w(D(1), m68k_rd16(modes + lo_w(M68K.d[0])));
        call_routine(modes + sext_w(lo_w(M68K.d[1])));
    }
    cmp_w(m68k_rd16(Camera_Min_Y_pos), 0xFF00);
    if (flag(M68K_SR_Z)) {                                         /* vertical wrapping */
        uint16_t y = m68k_rd16(a0 + o_y) & 0x7FF;
        wr16_flags(a0 + o_y, y);
    }
    disp();
    after_disp();
    wr8_flags(a0 + o_next_tilt, m68k_rd8(Primary_Angle));
    wr8_flags(a0 + o_tilt, m68k_rd8(Secondary_Angle));
    if (tst_m8(WindTunnel_flag) && !tst_m8(a0 + o_anim))
        wr8_flags(a0 + o_anim, m68k_rd8(a0 + o_prev_anim));
    call_routine(animate);
    if (!(tst_m8(a0 + o_obj_control) & 0x80)) call_routine(TouchResponse);
    jump_routine(dplc);
}

/* ---- Obj01_Control: a frame of Sonic ----------------------------------------------------------- */

static void sonic_after_display(void)
{
    call_routine(Sonic_Super);
    abi_Sonic_RecordPos();
    abi_Sonic_Water();
}

void abi_Obj01_Control(void)
{
    if (tst_m16(Debug_mode_flag) && btst_m8(Ctrl_1_Press, BUTTON_B)) {
        wr16_flags(Debug_placement_mode, 1);                       /* Sonic becomes the debug item */
        clr_m8(Control_Locked);
        return;
    }
    if (!tst_m8(Control_Locked)) wr16_flags(Ctrl_1_Logical, m68k_rd16(Ctrl_1));
    frame_end(Obj01_Modes, abi_Sonic_Display, sonic_after_display, Sonic_Animate, LoadSonicDynPLC);
}

/* ---- Obj01_Init: the object's fields, the speeds, the checkpoint's data, the record --------- */

void abi_Obj01_Init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    wr8_flags(a0 + o_y_radius, 0x13);
    wr8_flags(a0 + o_x_radius, 0x09);
    wr32_flags(a0 + o_mappings, MapUnc_Sonic);
    wr8_flags(a0 + o_priority, 2);
    wr8_flags(a0 + o_width, 0x18);
    wr8_flags(a0 + o_render_flags, 4);
    speeds(&SONIC, 0x600, 0x0C, 0x80);
    if (!tst_m8(Last_star_pole_hit)) {                             /* not from a checkpoint */
        wr16_flags(a0 + o_art_tile, 0x780);
        call_routine(Adjust2PArtPointer);
        wr8_flags(a0 + o_top_solid, 0x0C);
        wr8_flags(a0 + o_lrb_solid, 0x0D);
        wr16_flags(Saved_x_pos, m68k_rd16(a0 + o_x));
        wr16_flags(Saved_y_pos, m68k_rd16(a0 + o_y));
        wr16_flags(Saved_art_tile, m68k_rd16(a0 + o_art_tile));
        wr16_flags(Saved_Solid_bits, m68k_rd16(a0 + o_top_solid));
    }
    wr8_flags(a0 + o_flips_remaining, 0);
    wr8_flags(a0 + o_flip_speed, 4);
    wr8_flags(Super_Sonic_flag, 0);
    wr8_flags(a0 + o_air_left, 30);
    sub_m16(a0 + o_x, 0x20);
    add_m16(a0 + o_y, 4);
    wr16_flags(Sonic_Pos_Record_Index, 0);
    move_w(D(2), 0x3F);
    do {                                                           /* the record: Sonic here, no input */
        abi_Sonic_RecordPos();
        A[1] -= 4;
        wr32_flags(A[1], 0);
    } while (dbf(2));
    add_m16(a0 + o_x, 0x20);
    sub_m16(a0 + o_y, 4);
    abi_Obj01_Control();
}

/* ---- Obj01: debug placement, else the routine ----------------------------------------------- */

void abi_Obj01(void)
{
    if (tst_m16(Debug_placement_mode)) { jump_routine(DebugMode); return; }
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[0] + o_routine));
    move_w(D(1), m68k_rd16(Obj01_Index + lo_w(M68K.d[0])));
    jump_routine(Obj01_Index + sext_w(lo_w(M68K.d[1])));
}

/* ==== Tails (Obj02) ============================================================================ */

#define Player_mode             W(0xFF70)
#define Two_player_mode         W(0xFFD8)
#define Camera_Min_X_pos        W(0xEEC8)
#define Camera_Max_X_pos        W(0xEECA)
#define Camera_Max_Y_pos        W(0xEECE)
#define Tails_Min_X_pos         W(0xEEF8)
#define Tails_Max_X_pos         W(0xEEFA)
#define Tails_Max_Y_pos         W(0xEEFE)
#define Ctrl_2_Logical          W(0xF66A)
#define Ctrl_2                  W(0xF606)
#define Control_Locked_P2       W(0xF7CF)
#define Level_frame_counter     W(0xFE04)
#define Tails_control_counter   W(0xF702)
#define Tails_respawn_counter   W(0xF704)
#define Tails_CPU_routine       W(0xF708)
#define Tails_CPU_target_x      W(0xF70A)
#define Tails_CPU_target_y      W(0xF70C)
#define Tails_interact_ID       W(0xF70E)
#define Tails_CPU_jumping       W(0xF70F)
#define Saved_x_pos_2P          W(0xFEE2)
#define Saved_y_pos_2P          W(0xFEE4)
#define Saved_art_tile_2P       W(0xFEEC)
#define Saved_Solid_bits_2P     W(0xFEEE)
#define MainCharacter           W(0xB000)
#define Tails_Tails             W(0xD000)

#define Obj02_Index             0x01B8CCu
#define Obj02_Modes             0x01BA4Eu
#define TailsCPU_States         0x01BAF4u
#define MapUnc_Tails            0x0739E2u
#define Tails_Animate           0x01CDC4u
#define LoadTailsDynPLC         0x01D1ACu
#define Tails_spindash_release  0x0212C4u   /* loc_212C4 */

enum { o_inertia = 0x14, o_interact = 0x3D, o_move_lock = 0x2E, o_spindash_flag = 0x39,
       o_spindash_counter = 0x3A, o_parent = 0x3E };
enum { ST_ON_OBJECT = 3, ST_PUSHING = 5 };

static bool bcs(void) { return flag(M68K_SR_C); }
static void ori_m16(uint32_t a, uint16_t m) { uint16_t v = m68k_rd16(a) | m; m68k_wr16(a, v); ccr_logic(v, 16); }
static void andi_m16(uint32_t a, uint16_t m) { uint16_t v = m68k_rd16(a) & m; m68k_wr16(a, v); ccr_logic(v, 16); }
static void or_w(uint32_t *d, uint16_t m) { move_w(d, lo_w(*d) | m); }
static void neg_b(uint32_t *d) { ccr_sub(0, lo_b(*d), 8); *d = set_b(*d, (uint8_t)(0u - lo_b(*d))); }
static void cmpi_m16(uint32_t a, uint16_t v) { cmp_w(m68k_rd16(a), v); }

/* ---- Tails' CPU ---------------------------------------------------------------------------------- */

/* Sonic's record 17 entries back (d: the index register; the address register gets the buffer) */
static void back_index(int d, int idx)
{
    move_w(D(d), 0x10);
    lsl_b(D(d), 2);
    add_b(D(d), 4);
    move_w(D(idx), m68k_rd16(Sonic_Pos_Record_Index));
    sub_b(D(idx), M68K.d[d]);
}
static uint32_t at(uint32_t base, int idx) { return base + sext_w(lo_w(M68K.d[idx])); }

static void cpu_despawn(void)
{
    uint32_t a0 = A[0];
    wr16_flags(Tails_control_counter, 0);
    wr16_flags(Tails_respawn_counter, 0);
    wr16_flags(Tails_CPU_routine, 2);                              /* => TailsCPU_Spawning */
    wr8_flags(a0 + o_obj_control, 0x81);
    wr8_flags(a0 + o_status, 2);
    wr16_flags(a0 + o_x, 0x4000);
    wr16_flags(a0 + o_y, 0);
    wr8_flags(a0 + o_anim, 0x20);                                  /* AniIDTailsAni_Fly */
}

/* the object Tails stands on (interact) */
static void interact_obj(void)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[0] + o_interact));
    lsl_w(D(0), 6);
    add_l(D(0), 0xFFFFB000u);
    A[3] = M68K.d[0];
}

/* TailsCPU_CheckDespawn: off screen for $12C frames, or what he stood on changed: despawn */
static void cpu_check_despawn(void)
{
    uint32_t a0 = A[0];
    if (!(tst_m8(a0 + o_render_flags) & 0x80)) {
        if (btst_m8(a0 + o_status, ST_ON_OBJECT)) {
            interact_obj();
            move_b(D(0), m68k_rd8(Tails_interact_ID));
            cmp_b(M68K.d[0], m68k_rd8(A[3]));
            if (!flag(M68K_SR_Z)) { cpu_despawn(); return; }
        }
        add_m16(Tails_respawn_counter, 1);
        cmpi_m16(Tails_respawn_counter, 0x12C);
        if (!bcs()) { cpu_despawn(); return; }
    } else wr16_flags(Tails_respawn_counter, 0);
    interact_obj();
    wr8_flags(Tails_interact_ID, m68k_rd8(A[3]));
}

static void cpu_init(void)
{
    uint32_t a0 = A[0];
    wr16_flags(Tails_CPU_routine, 6);                              /* => TailsCPU_Normal */
    wr8_flags(a0 + o_obj_control, 0);
    wr8_flags(a0 + o_anim, 0);                                     /* AniIDSonAni_Walk */
    wr16_flags(a0 + o_x_vel, 0);
    wr16_flags(a0 + o_y_vel, 0);
    wr16_flags(a0 + o_inertia, 0);
    wr8_flags(a0 + o_status, 0);
    wr16_flags(Tails_respawn_counter, 0);
}

/* TailsCPU_Spawning: on A / B / C / start, or every 64 frames when Sonic is settled on the ground */
static void cpu_spawning(void)
{
    uint32_t a0 = A[0], a1 = A[1];
    move_b(D(0), m68k_rd8(Ctrl_2_Logical));
    and_b(D(0), 0xF0);
    if (flag(M68K_SR_Z)) {
        move_w(D(0), m68k_rd16(Level_frame_counter));
        and_w(D(0), 0x3F);
        if (!flag(M68K_SR_Z)) return;
        if (tst_m8(a1 + o_obj_control)) return;
        move_b(D(0), m68k_rd8(a1 + o_status));
        and_b(D(0), 0xD2);
        if (!flag(M68K_SR_Z)) return;
    }
    wr16_flags(Tails_CPU_routine, 4);                              /* => TailsCPU_Flying */
    move_w(D(0), m68k_rd16(a1 + o_x));
    wr16_flags(a0 + o_x, M68K.d[0]);
    wr16_flags(Tails_CPU_target_x, M68K.d[0]);
    move_w(D(0), m68k_rd16(a1 + o_y));
    wr16_flags(Tails_CPU_target_y, M68K.d[0]);
    sub_w(D(0), 0xC0);
    wr16_flags(a0 + o_y, M68K.d[0]);
    ori_m16(a0 + o_art_tile, 0x8000);
    wr8_flags(a0 + o_spindash_flag, 0);
    wr16_flags(a0 + o_spindash_counter, 0);
}

/* TailsCPU_Flying: towards Sonic's position 17 frames back (above the water), then normal */
static void cpu_flying(void)
{
    uint32_t a0 = A[0], a1 = A[1];
    if (!(tst_m8(a0 + o_render_flags) & 0x80)) {
        add_m16(Tails_respawn_counter, 1);
        cmpi_m16(Tails_respawn_counter, 0x12C);
        if (!bcs()) {                                              /* off screen too long: spawning */
            wr16_flags(Tails_respawn_counter, 0);
            wr16_flags(Tails_CPU_routine, 2);
            wr8_flags(a0 + o_obj_control, 0x81);
            wr8_flags(a0 + o_status, 2);
            wr16_flags(a0 + o_x, 0);
            wr16_flags(a0 + o_y, 0);
            wr8_flags(a0 + o_anim, 0x20);
            return;
        }
    } else wr16_flags(Tails_respawn_counter, 0);
    A[2] = Sonic_Pos_Record_Buf;
    back_index(2, 3);
    wr16_flags(Tails_CPU_target_x, m68k_rd16(at(A[2], 3)));
    wr16_flags(Tails_CPU_target_y, m68k_rd16(at(A[2], 3) + 2));
    if (tst_m8(Water_flag)) {
        move_w(D(0), m68k_rd16(Water_Level_1));
        sub_w(D(0), 0x10);
        cmp_w(M68K.d[0], m68k_rd16(Tails_CPU_target_y));
        if (!bge()) wr16_flags(Tails_CPU_target_y, M68K.d[0]);
    }
    move_w(D(0), m68k_rd16(a0 + o_x));
    sub_w(D(0), m68k_rd16(Tails_CPU_target_x));
    if (!flag(M68K_SR_Z)) {                                        /* the x step */
        move_w(D(2), M68K.d[0]);
        if (flag(M68K_SR_N)) neg_w(D(2));
        lsr_w(D(2), 4);
        cmp_w(M68K.d[2], 0x0C);
        if (!bcs()) moveq(D(2), 0x0C);
        move_b(D(1), m68k_rd8(a1 + o_x_vel));
        if (flag(M68K_SR_N)) neg_b(D(1));
        add_b(D(2), M68K.d[1]);
        add_w(D(2), 1);
        tst_w(M68K.d[0]);
        if (!flag(M68K_SR_N)) {
            bset_m8(a0 + o_status, 0);
            cmp_w(M68K.d[2], M68K.d[0]);
            if (!bcs()) { move_w(D(2), M68K.d[0]); moveq(D(0), 0); }
            neg_w(D(2));
        } else {
            bclr_m8(a0 + o_status, 0);
            neg_w(D(0));
            cmp_w(M68K.d[2], M68K.d[0]);
            if (!bcs()) { move_b(D(2), M68K.d[0]); moveq(D(0), 0); }
        }
        add_m16(a0 + o_x, lo_w(M68K.d[2]));
    }
    moveq(D(2), 1);                                                /* the y step: 1 pixel */
    move_w(D(1), m68k_rd16(a0 + o_y));
    sub_w(D(1), m68k_rd16(Tails_CPU_target_y));
    if (!flag(M68K_SR_Z)) {
        if (!flag(M68K_SR_N)) neg_w(D(2));
        add_m16(a0 + o_y, lo_w(M68K.d[2]));
    }
    A[2] = Sonic_Stat_Record_Buf;
    move_b(D(2), m68k_rd8(at(A[2], 3) + 2));
    and_b(D(2), 0xD2);
    if (!flag(M68K_SR_Z)) return;
    or_w(D(1), lo_w(M68K.d[0]));
    if (!flag(M68K_SR_Z)) return;
    wr16_flags(Tails_CPU_routine, 6);                              /* there: => TailsCPU_Normal */
    wr8_flags(a0 + o_obj_control, 0);
    wr8_flags(a0 + o_anim, 0);
    wr16_flags(a0 + o_x_vel, 0);
    wr16_flags(a0 + o_y_vel, 0);
    wr16_flags(a0 + o_inertia, 0);
    wr8_flags(a0 + o_status, 2);
    wr16_flags(a0 + o_move_lock, 0);
    andi_m16(a0 + o_art_tile, 0x7FFF);
    if (tst_m8(a1 + o_art_tile) & 0x80) ori_m16(a0 + o_art_tile, 0x8000);
    wr8_flags(a0 + o_top_solid, m68k_rd8(a1 + o_top_solid));
    wr8_flags(a0 + o_lrb_solid, m68k_rd8(a1 + o_lrb_solid));
    cmp_b(m68k_rd8(a1 + o_anim), 9);                               /* AniIDSonAni_Spindash */
    if (flag(M68K_SR_Z)) return;
    move_b(D(0), m68k_rd8(a0 + o_spindash_flag));
    if (flag(M68K_SR_Z)) return;
    wr8_flags(a1 + o_spindash_flag, M68K.d[0]);
    call_routine(Tails_spindash_release);
}

/* TailsCPU_Normal: Sonic's input 17 frames back, steered towards where he was; jumps */
static void cpu_normal(void)
{
    uint32_t a0 = A[0];
    cmp_b(m68k_rd8(MainCharacter + o_routine), 6);
    if (!bcs()) {                                                  /* Sonic dead: fly to him */
        wr16_flags(Tails_CPU_routine, 4);
        wr8_flags(a0 + o_spindash_flag, 0);
        wr16_flags(a0 + o_spindash_counter, 0);
        wr8_flags(a0 + o_obj_control, 0x81);
        wr8_flags(a0 + o_status, 2);
        wr8_flags(a0 + o_anim, 0x20);
        return;
    }
    cpu_check_despawn();
    if (tst_m16(Tails_control_counter) || (tst_m8(a0 + o_obj_control) & 0x80)) {
        if (tst_m16(Tails_control_counter)) sub_m16(Tails_control_counter, 1);   /* player 2's */
        return;
    }
    if (tst_m16(a0 + o_move_lock) && !tst_m16(a0 + o_inertia))
        wr16_flags(Tails_CPU_routine, 8);                          /* => TailsCPU_Panic */
    A[1] = Sonic_Pos_Record_Buf;
    back_index(1, 0);
    move_w(D(2), m68k_rd16(at(A[1], 0)));
    move_w(D(3), m68k_rd16(at(A[1], 0) + 2));
    A[1] = Sonic_Stat_Record_Buf;
    move_w(D(1), m68k_rd16(at(A[1], 0)));
    move_b(D(4), m68k_rd8(at(A[1], 0) + 2));
    move_w(D(0), M68K.d[1]);
    bool part2 = false;
    if (btst_m8(a0 + o_status, ST_PUSHING) && !btst(M68K.d[4], ST_PUSHING)) part2 = true;
    if (!part2) {
        sub_w(D(2), m68k_rd16(a0 + o_x));
        if (flag(M68K_SR_Z)) {                                     /* lined up: Sonic's facing */
            bclr_m8(a0 + o_status, 0);
            move_b(D(0), M68K.d[4]);
            and_b(D(0), 1);
            if (!flag(M68K_SR_Z)) bset_m8(a0 + o_status, 0);
        } else {
            bool right = !flag(M68K_SR_N);
            if (!right) neg_w(D(2));
            cmp_w(M68K.d[2], 0x10);
            if (!bcs()) { and_w(D(1), 0xF3F3); or_w(D(1), right ? 0x0808 : 0x0404); }
            if (tst_m16(a0 + o_inertia)) {
                bool facing_left = btst_m8(a0 + o_status, 0);
                if (!right && facing_left) sub_m16(a0 + o_x, 1);
                if (right && !facing_left) add_m16(a0 + o_x, 1);
            }
        }
        /* TailsCPU_Normal_FilterAction */
        if (tst_m8(Tails_CPU_jumping)) {
            or_w(D(1), 0x7000);
            if (btst_m8(a0 + o_status, 1)) goto send;              /* still in the air */
            wr8_flags(Tails_CPU_jumping, 0);
        }
        move_w(D(0), m68k_rd16(Level_frame_counter));
        and_w(D(0), 0xFF);
        if (!flag(M68K_SR_Z)) {
            cmp_w(M68K.d[2], 0x40);
            if (!bcs()) goto send;
        }
        sub_w(D(3), m68k_rd16(a0 + o_y));
        if (flag(M68K_SR_Z) || !flag(M68K_SR_N)) goto send;        /* Sonic not above */
        neg_w(D(3));
        cmp_w(M68K.d[3], 0x20);
        if (bcs()) goto send;
    }
    /* TailsCPU_Normal_FilterAction_Part2: jump every 64 frames (not while ducking) */
    move_b(D(0), m68k_rd8(Level_frame_counter + 1));
    and_b(D(0), 0x3F);
    if (flag(M68K_SR_Z)) {
        cmp_b(m68k_rd8(a0 + o_anim), 8);                           /* AniIDSonAni_Duck */
        if (!flag(M68K_SR_Z)) {
            or_w(D(1), 0x7070);
            wr8_flags(Tails_CPU_jumping, 1);
        }
    }
send:
    wr16_flags(Ctrl_2_Logical, M68K.d[1]);
}

/* TailsCPU_Panic: stopped and locked: duck, charge a spindash towards Sonic, let it go */
static void cpu_panic(void)
{
    uint32_t a0 = A[0], a1 = A[1];
    cpu_check_despawn();
    if (tst_m16(Tails_control_counter)) return;
    if (tst_m16(a0 + o_move_lock)) return;
    if (!tst_m8(a0 + o_spindash_flag)) {
        if (tst_m16(a0 + o_inertia)) return;
        bclr_m8(a0 + o_status, 0);
        move_w(D(0), m68k_rd16(a0 + o_x));
        sub_w(D(0), m68k_rd16(a1 + o_x));
        if (!bcs()) bset_m8(a0 + o_status, 0);
        wr16_flags(Ctrl_2_Logical, 0x0202);                        /* down */
        move_b(D(0), m68k_rd8(Level_frame_counter + 1));
        and_b(D(0), 0x7F);
        if (!flag(M68K_SR_Z)) {
            cmp_b(m68k_rd8(a0 + o_anim), 8);
            if (flag(M68K_SR_Z)) wr16_flags(Ctrl_2_Logical, 0x7272);   /* down and A / B / C */
            return;
        }
    } else {
        wr16_flags(Ctrl_2_Logical, 0x0202);
        move_b(D(0), m68k_rd8(Level_frame_counter + 1));
        and_b(D(0), 0x7F);
        if (!flag(M68K_SR_Z)) {                                    /* rev the dash */
            and_b(D(0), 0x1F);
            if (flag(M68K_SR_Z)) ori_m16(Ctrl_2_Logical, 0x7070);
            return;
        }
    }
    wr16_flags(Ctrl_2_Logical, 0);                                 /* release */
    wr16_flags(Tails_CPU_routine, 6);
}

void abi_TailsCPU_Control(void)
{
    move_b(D(0), m68k_rd8(Ctrl_2));                                /* Ctrl_2_Held */
    and_b(D(0), 0x7F);
    if (!flag(M68K_SR_Z)) wr16_flags(Tails_control_counter, 600);  /* player 2 takes over */
    A[1] = MainCharacter;
    move_w(D(0), m68k_rd16(Tails_CPU_routine));
    move_w(D(0), m68k_rd16(TailsCPU_States + sext_w(lo_w(M68K.d[0]))));
    uint32_t target = TailsCPU_States + sext_w(lo_w(M68K.d[0]));
    switch (target) {
    case 0x01BAFEu: cpu_init(); break;
    case 0x01BB30u: cpu_spawning(); break;
    case 0x01BB8Au: cpu_flying(); break;
    case 0x01BCE0u: cpu_normal(); break;
    case 0x01BEB8u: cpu_panic(); break;
    default: jump_routine(target); break;
    }
}

/* ---- Obj02_Control: a frame of Tails ----------------------------------------------------------- */

static void tails_after_display(void)
{
    abi_Tails_RecordPos();
    abi_Tails_Water();
}

void abi_Obj02_Control(void)
{
    uint32_t a0 = A[0];
    ccr_cmp(a0, MainCharacter, 32);                                /* cmpa.w #MainCharacter,a0 */
    if (a0 == MainCharacter) {                                     /* Tails alone: player 1's pad */
        wr16_flags(Ctrl_2_Logical, m68k_rd16(Ctrl_1_Logical));
        if (!tst_m8(Control_Locked)) {
            wr16_flags(Ctrl_2_Logical, m68k_rd16(Ctrl_1));
            wr16_flags(Ctrl_1_Logical, m68k_rd16(Ctrl_1));
        }
    } else {
        if (!tst_m8(Control_Locked_P2)) wr16_flags(Ctrl_2_Logical, m68k_rd16(Ctrl_2));
        if (!tst_m16(Two_player_mode)) abi_TailsCPU_Control();
    }
    frame_end(Obj02_Modes, abi_Tails_Display, tails_after_display, Tails_Animate, LoadTailsDynPLC);
}

/* ---- Obj02_Init ------------------------------------------------------------------------------------ */

void abi_Obj02_Init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    wr8_flags(a0 + o_y_radius, 0x0F);
    wr8_flags(a0 + o_x_radius, 0x09);
    wr32_flags(a0 + o_mappings, MapUnc_Tails);
    wr8_flags(a0 + o_priority, 2);
    wr8_flags(a0 + o_width, 0x18);
    wr8_flags(a0 + o_render_flags, 0x84);
    speeds(&TAILS, 0x600, 0x0C, 0x80);
    cmpi_m16(Player_mode, 2);
    if (flag(M68K_SR_Z)) {                                         /* Tails alone */
        if (!tst_m8(Last_star_pole_hit)) {
            wr16_flags(a0 + o_art_tile, 0x7A0);
            call_routine(Adjust2PArtPointer);
            wr8_flags(a0 + o_top_solid, 0x0C);
            wr8_flags(a0 + o_lrb_solid, 0x0D);
            wr16_flags(Saved_x_pos, m68k_rd16(a0 + o_x));
            wr16_flags(Saved_y_pos, m68k_rd16(a0 + o_y));
            wr16_flags(Saved_art_tile, m68k_rd16(a0 + o_art_tile));
            wr16_flags(Saved_Solid_bits, m68k_rd16(a0 + o_top_solid));
        }
    } else {                                                       /* with Sonic */
        wr16_flags(a0 + o_art_tile, 0x7A0);
        call_routine(Adjust2PArtPointer);
        wr16_flags(a0 + o_top_solid, m68k_rd16(MainCharacter + o_top_solid));
        if (tst_m16(MainCharacter + o_art_tile) & 0x8000) ori_m16(a0 + o_art_tile, 0x8000);
    }
    wr16_flags(Saved_x_pos_2P, m68k_rd16(a0 + o_x));
    wr16_flags(Saved_y_pos_2P, m68k_rd16(a0 + o_y));
    wr16_flags(Saved_art_tile_2P, m68k_rd16(a0 + o_art_tile));
    wr16_flags(Saved_Solid_bits_2P, m68k_rd16(a0 + o_top_solid));
    wr8_flags(a0 + o_flips_remaining, 0);
    wr8_flags(a0 + o_flip_speed, 4);
    wr8_flags(a0 + o_air_left, 30);
    wr16_flags(Tails_CPU_routine, 0);
    wr16_flags(Tails_control_counter, 0);
    wr16_flags(Tails_respawn_counter, 0);
    wr8_flags(Tails_Tails + 0x00, 0x05);                           /* ObjID_TailsTails */
    wr16_flags(Tails_Tails + o_parent, a0);
    abi_Obj02_Control();
}

/* ---- Obj02: the bounds (Tails alone), the routine ---------------------------------------------- */

void abi_Obj02(void)
{
    cmpi_m16(Player_mode, 2);
    if (flag(M68K_SR_Z)) {
        wr16_flags(Tails_Min_X_pos, m68k_rd16(Camera_Min_X_pos));
        wr16_flags(Tails_Max_X_pos, m68k_rd16(Camera_Max_X_pos));
        wr16_flags(Tails_Max_Y_pos, m68k_rd16(Camera_Max_Y_pos));
    }
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[0] + o_routine));
    move_w(D(1), m68k_rd16(Obj02_Index + lo_w(M68K.d[0])));
    jump_routine(Obj02_Index + sext_w(lo_w(M68K.d[1])));
}

/* ==== Hurt, dead, gone, respawning (both players) ============================================== */

#define Scroll_lock             W(0xEEBE)
#define Scroll_lock_P2          W(0xEEBF)
#define Camera_X_pos_diff       W(0xEEB0)
#define Camera_Y_pos_diff       W(0xEEB2)
#define Camera_X_pos_diff_P2    W(0xEEB8)
#define Camera_Y_pos_diff_P2    W(0xEEBA)
#define Level_Inactive_flag     W(0xFE02)
#define Life_count              W(0xFE12)
#define Time_Over_flag          W(0xFE1A)
#define Extra_life_flags        W(0xFE1B)
#define Update_HUD_lives        W(0xFE1C)
#define Update_HUD_timer        W(0xFE1E)
#define Ring_count              W(0xFE20)
#define Life_count_2P           W(0xFEC6)
#define Extra_life_flags_2P     W(0xFEC7)
#define Update_HUD_lives_2P     W(0xFEC8)
#define Update_HUD_timer_2P     W(0xFECA)
#define Time_Over_flag_2P       W(0xFECC)
#define Ring_count_2P           W(0xFED0)
#define GameOver_GameText       W(0xB080)
#define GameOver_OverText       W(0xB0C0)
#define JmpTo_KillCharacter     0x01B89Cu
#define JmpTo2_KillCharacter    0x01D318u

enum { o_routine_secondary = 0x25, o_restart_countdown = 0x3A, o_obj39_parent = 0x3E,
       o_mapping_frame = 0x1A };

/* clr.w (a): read, then write */
static void clr_m16(uint32_t a) { (void)m68k_rd16(a); m68k_wr16(a, 0); ccr_logic(0, 16); }
/* move.w (src).w,(dst): one read */
static void copy_w(uint32_t dst, uint32_t src) { wr16_flags(dst, m68k_rd16(src)); }

typedef struct {
    bool sonic;
    uint32_t max_y, kill, level_bound, collision, animate, dplc;
    void (*record_pos)(void);
} mortal;
static const mortal M_SONIC = { true, Camera_Max_Y_pos, JmpTo_KillCharacter, S2_Sonic_LevelBound,
                                S2_Sonic_DoLevelCollision, Sonic_Animate, LoadSonicDynPLC,
                                abi_Sonic_RecordPos };
static const mortal M_TAILS = { false, Tails_Max_Y_pos, JmpTo2_KillCharacter, S2_Tails_LevelBound,
                                S2_Tails_DoLevelCollision, Tails_Animate, LoadTailsDynPLC,
                                abi_Tails_RecordPos };

/* Debug mode and B pressed: the player becomes the debug item (Sonic's routines only). */
static bool debug_b(void)
{
    if (!tst_m16(Debug_mode_flag) || !btst_m8(Ctrl_1_Press, BUTTON_B)) return false;
    wr16_flags(Debug_placement_mode, 1);
    clr_m8(Control_Locked);
    return true;
}

/* bsr animate; bsr dplc; jmp DisplaySprite */
static void show(const mortal *m)
{
    call_routine(m->animate);
    call_routine(m->dplc);
    jump_routine(S2_DisplaySprite);
}

/* Sonic_HurtStop / Tails_HurtStop: dead below the bottom; else back to control on landing. */
static void hurt_stop(const mortal *m)
{
    uint32_t a0 = A[0];
    move_w(D(0), m68k_rd16(m->max_y));
    add_w(D(0), 0xE0);
    cmp_w(M68K.d[0], m68k_rd16(a0 + o_y));
    if (!bge()) { jump_routine(m->kill); return; }
    call_routine(m->collision);
    if (btst_m8(a0 + o_status, 1)) return;                         /* still in the air */
    moveq(D(0), 0);
    wr16_flags(a0 + o_y_vel, 0);
    wr16_flags(a0 + o_x_vel, 0);
    wr16_flags(a0 + o_inertia, 0);
    wr8_flags(a0 + o_obj_control, 0);
    wr8_flags(a0 + o_anim, 0);                                     /* AniIDSonAni_Walk */
    if (m->sonic) subi_m8(a0 + o_routine, 2);                      /* => Obj01_Control */
    else wr8_flags(a0 + o_routine, 2);                             /* => Obj02_Control */
    wr16_flags(a0 + o_invulnerable, 0x78);
    wr8_flags(a0 + o_spindash_flag, 0);
}

static void hurt(const mortal *m)
{
    uint32_t a0 = A[0];
    call_routine(S2_ObjectMove);
    add_m16(a0 + o_y_vel, 0x30);
    if (btst_m8(a0 + o_status, ST_UNDERWATER)) sub_m16(a0 + o_y_vel, 0x20);
    cmpi_m16(Camera_Min_Y_pos, 0xFF00);
    if (flag(M68K_SR_Z)) andi_m16(a0 + o_y, 0x7FF);
    hurt_stop(m);
    call_routine(m->level_bound);
    m->record_pos();
    show(m);
}

void abi_Sonic_HurtStop(void) { hurt_stop(&M_SONIC); }
void abi_Tails_HurtStop(void) { hurt_stop(&M_TAILS); }

void abi_Obj01_Hurt(void)
{
    uint32_t a0 = A[0];
    if (debug_b()) return;
    if (tst_m8(a0 + o_routine_secondary) & 0x80) {                 /* Sonic_HurtInstantRecover */
        subi_m8(a0 + o_routine, 2);
        wr8_flags(a0 + o_routine_secondary, 0);
        abi_Sonic_RecordPos();
        show(&M_SONIC);
        return;
    }
    hurt(&M_SONIC);
}
void abi_Obj02_Hurt(void) { hurt(&M_TAILS); }

/* The game / time over texts (Obj39) */
static void obj39(uint8_t first_frame, uint8_t second_frame)
{
    wr8_flags(GameOver_GameText, 0x39);
    wr8_flags(GameOver_OverText, 0x39);
    if (first_frame) wr8_flags(GameOver_GameText + o_mapping_frame, first_frame);
    wr8_flags(GameOver_OverText + o_mapping_frame, second_frame);
    wr16_flags(GameOver_GameText + o_obj39_parent, (uint16_t)A[0]);
}

/* Obj01_Finished / Obj02_Finished: the timers stop, game over music and art. */
static void finished(void)
{
    clr_m8(Update_HUD_timer);
    clr_m8(Update_HUD_timer_2P);
    wr8_flags(A[0] + o_routine, 8);                                /* => Gone */
    move_w(D(0), 0x9B);                                            /* MusID_GameOver */
    call_routine(S2_PlayMusic);
    moveq(D(0), 3);                                                /* PLCID_GameOver */
    jump_routine(S2_LoadPLC);
}

/* Obj01_ResetLevel_Part2 / Obj02_ResetLevel_Part3: back at the checkpoint (two players). */
static void respawn(uint32_t scroll_lock, uint32_t saved, uint32_t rings, uint32_t extra_life,
                    bool countdown)
{
    uint32_t a0 = A[0];
    wr8_flags(scroll_lock, 0);
    wr8_flags(a0 + o_routine, 0x0A);                               /* => Respawning */
    copy_w(a0 + o_x, saved + 0);
    copy_w(a0 + o_y, saved + 2);
    copy_w(a0 + o_art_tile, saved + 0x0A);
    copy_w(a0 + o_top_solid, saved + 0x0C);
    clr_m16(rings);
    clr_m8(extra_life);
    wr8_flags(a0 + o_obj_control, 0);
    wr8_flags(a0 + o_anim, 5);
    wr16_flags(a0 + o_x_vel, 0);
    wr16_flags(a0 + o_y_vel, 0);
    wr16_flags(a0 + o_inertia, 0);
    wr8_flags(a0 + o_status, 2);
    wr16_flags(a0 + o_move_lock, 0);
    if (countdown) wr16_flags(a0 + o_restart_countdown, 0);
}

/* below the bottom by $100? (cmp.w y_pos(a0),d0; bge: not yet) */
static bool fallen(uint32_t max_y)
{
    move_w(D(0), m68k_rd16(max_y));
    add_w(D(0), 0x100);
    cmp_w(M68K.d[0], m68k_rd16(A[0] + o_y));
    return !bge();
}

void abi_CheckGameOver(void)
{
    uint32_t a0 = A[0];
    wr8_flags(Scroll_lock, 1);
    wr8_flags(a0 + o_spindash_flag, 0);
    if (!fallen(Camera_Max_Y_pos)) return;
    wr8_flags(a0 + o_routine, 8);                                  /* => Obj01_Gone */
    wr16_flags(a0 + o_restart_countdown, 60);
    addi_m8(Update_HUD_lives, 1);
    subi_m8(Life_count, 1);
    if (flag(M68K_SR_Z)) {                                         /* game over */
        wr16_flags(a0 + o_restart_countdown, 0);
        obj39(0, 1);
        clr_m8(Time_Over_flag);
        finished();
        return;
    }
    if (tst_m8(Time_Over_flag)) {                                  /* Obj01_ResetLevel: time over */
        wr16_flags(a0 + o_restart_countdown, 0);
        obj39(2, 3);
        finished();
        return;
    }
    if (!tst_m16(Two_player_mode)) return;
    respawn(Scroll_lock, Saved_x_pos, Ring_count, Extra_life_flags, true);
}

void abi_Obj02_CheckGameOver(void)
{
    uint32_t a0 = A[0];
    cmpi_m16(Player_mode, 2);
    if (flag(M68K_SR_Z)) { abi_CheckGameOver(); return; }          /* Tails alone */
    wr8_flags(Scroll_lock_P2, 1);
    wr8_flags(a0 + o_spindash_flag, 0);
    if (!fallen(Tails_Max_Y_pos)) return;
    wr8_flags(a0 + o_routine, 2);
    if (!tst_m16(Two_player_mode)) { cpu_despawn(); return; }      /* the CPU flies back */
    addi_m8(Update_HUD_lives_2P, 1);
    subi_m8(Life_count_2P, 1);
    if (flag(M68K_SR_Z)) {
        wr16_flags(a0 + o_restart_countdown, 0);
        obj39(0, 1);
        clr_m8(Time_Over_flag_2P);
        finished();
        return;
    }
    if (tst_m8(Time_Over_flag)) {                                  /* Obj02_ResetLevel (REV01) */
        if (tst_m8(Time_Over_flag_2P)) {
            wr16_flags(a0 + o_restart_countdown, 0);
            clr_m8(Update_HUD_timer);
            clr_m8(Update_HUD_timer_2P);
            wr8_flags(a0 + o_routine, 8);
            return;
        }
    } else if (tst_m8(Time_Over_flag_2P)) {                        /* Obj02_ResetLevel_Part2 */
        wr16_flags(a0 + o_restart_countdown, 0);
        obj39(2, 3);
        finished();
        return;
    }
    respawn(Scroll_lock_P2, Saved_x_pos_2P, Ring_count_2P, Extra_life_flags_2P, false);
}

static void dead(const mortal *m, void (*game_over)(void))
{
    game_over();
    call_routine(S2_ObjectMoveAndFall);
    m->record_pos();
    show(m);
}
void abi_Obj01_Dead(void) { if (!debug_b()) dead(&M_SONIC, abi_CheckGameOver); }
void abi_Obj02_Dead(void) { dead(&M_TAILS, abi_Obj02_CheckGameOver); }

/* Obj01_Gone / Obj02_Gone: the level restarts when the countdown runs out. */
void abi_Obj01_Gone(void)
{
    uint32_t a = A[0] + o_restart_countdown;
    if (tst_m16(a) && subq1_m16(a)) wr16_flags(Level_Inactive_flag, 1);
}
void abi_Obj02_Gone(void) { abi_Obj01_Gone(); }

/* Obj01_Respawning / Obj02_Respawning: control back once the camera stops. */
static void respawning(const mortal *m, uint32_t xdiff, uint32_t ydiff)
{
    if (!tst_m16(xdiff) && !tst_m16(ydiff)) wr8_flags(A[0] + o_routine, 2);
    show(m);
}
void abi_Obj01_Respawning(void) { respawning(&M_SONIC, Camera_X_pos_diff, Camera_Y_pos_diff); }
void abi_Obj02_Respawning(void) { respawning(&M_TAILS, Camera_X_pos_diff_P2, Camera_Y_pos_diff_P2); }

/* ==== Super Sonic ================================================================================ */

#define Super_Sonic_palette     W(0xF65F)
#define Palette_timer           W(0xF65E)
#define Palette_frame           W(0xF65C)
#define Super_Sonic_frame_count W(0xF670)
#define Emerald_count           W(0xFFB1)
#define Update_HUD_rings        W(0xFE1D)
#define SuperSonicStars         W(0xD040)

/* Sonic_CheckGoSuper: 7 emeralds and 50 rings at the jump's peak. */
void abi_Sonic_CheckGoSuper(void)
{
    uint32_t a0 = A[0];
    if (tst_m8(Super_Sonic_flag)) return;
    cmp_b(m68k_rd8(Emerald_count), 7);
    if (!flag(M68K_SR_Z)) return;
    cmp_w(m68k_rd16(Ring_count), 50);
    if (flag(M68K_SR_C)) return;
    wr8_flags(Super_Sonic_palette, 1);
    wr8_flags(Palette_timer, 0x0F);
    wr8_flags(Super_Sonic_flag, 1);
    wr8_flags(a0 + o_obj_control, 0x81);
    wr8_flags(a0 + o_anim, 0x1F);                                  /* AniIDSupSonAni_Transform */
    wr8_flags(SuperSonicStars, 0x7E);                              /* ObjID_SuperSonicStars */
    speeds(&SONIC, 0xA00, 0x30, 0x100);
    wr16_flags(a0 + o_invincibility, 0);
    bset_m8(a0 + o_status2, ST2_INVINCIBLE);
    move_w(D(0), 0xDF);                                            /* SndID_SuperTransform */
    call_routine(S2_PlaySound);
    move_w(D(0), 0x96);                                            /* MusID_SuperSonic */
    jump_routine(S2_PlayMusic);
}

/* Sonic_Super: a ring a second; back to normal at none, or when the act ends. */
void abi_Sonic_Super(void)
{
    uint32_t a0 = A[0];
    if (!tst_m8(Super_Sonic_flag)) return;
    if (tst_m8(Update_HUD_timer)) {
        sub_m16(Super_Sonic_frame_count, 1);
        if (!flag(M68K_SR_N)) return;
        wr16_flags(Super_Sonic_frame_count, 60);
        if (tst_m16(Ring_count)) {
            ori_m8(Update_HUD_rings, 1);
            uint16_t r = m68k_rd16(Ring_count);                    /* three cmpi.w reads */
            cmp_w(r, 1);
            bool redraw = flag(M68K_SR_Z);
            if (!redraw) { r = m68k_rd16(Ring_count); cmp_w(r, 10); redraw = flag(M68K_SR_Z); }
            if (!redraw) { r = m68k_rd16(Ring_count); cmp_w(r, 100); redraw = flag(M68K_SR_Z); }
            if (redraw) ori_m8(Update_HUD_rings, 0x80);
            sub_m16(Ring_count, 1);
            if (!flag(M68K_SR_Z)) return;
        }
    }
    wr8_flags(Super_Sonic_palette, 2);                             /* Sonic_RevertToNormal */
    wr16_flags(Palette_frame, 0x28);
    wr8_flags(Super_Sonic_flag, 0);
    wr8_flags(a0 + o_prev_anim, 1);                                /* AniIDSonAni_Run */
    wr16_flags(a0 + o_invincibility, 1);
    speeds(&SONIC, 0x600, 0x0C, 0x80);
    if (!btst_m8(a0 + o_status, ST_UNDERWATER)) return;
    speeds(&SONIC, 0x300, 0x06, 0x40);
}
