/*
 * platform18.c - Sonic 2's object 18: the stationary / floating platforms of Emerald Hill and
 * Aquatic Ruin (s2disasm Obj18; REV01, fixBugs = 0). Init (width and frame by the subtype, ARZ's
 * mappings, top-solid for positive subtypes, fully solid with a taller body for negative ones),
 * the sag under a player, the movement by the subtype's low nibble (still, horizontal or
 * vertical by the oscillators, falling after a delay with the players dropped, a button
 * trigger, rising), the nudge, the solid body and the despawn.
 *
 * Every register and flag as the original leaves them; the tables are read from the ROM like
 * the original. CalcSine, PlatformObject and SolidObject are reached through their JmpTo stubs,
 * Adjust2PArtPointer, DisplaySprite and DeleteObject directly, like the original; the move.w
 * stack saves are kept in C locals (the contract leaves the stack range out). Every address and
 * immediate checked against the ROM's bytes (nmd-disasm 104AC-107F6).
 */
#include "sonic2.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A    M68K.a
#define W(a) (0xFFFF0000u | (a))

#define Current_Zone            W(0xFE10)
#define Two_player_mode_w       W(0xFFD8)
#define Camera_X_pos_coarse     W(0xF7DA)
#define Camera_Max_Y_pos        W(0xEECE)
#define Oscillating_Data_6C     W(0xFE6C)
#define Oscillating_Data_78     W(0xFE78)
#define ButtonVine_Trigger      W(0xF7E0)
#define MainCharacter           W(0xB000)
#define Sidekick                W(0xB040)

#define Obj18_InitData          0x0104C4u
#define Obj18_Behaviours        0x01064Cu
#define Obj18_MapUnc_107F6      0x0107F6u
#define Obj18_MapUnc_1084E      0x01084Eu
#define JmpTo3_CalcSine         0x0108A8u
#define JmpTo_PlatformObject    0x0108AEu
#define JmpTo_SolidObject       0x0108B4u
#define Adjust2PArtPointer      0x016D6Eu

enum { o_render_flags = 0x01, o_art_tile = 0x02, o_mappings = 0x04, o_x_pos = 0x08,
       o_y_pos = 0x0C, o_y_vel = 0x12, o_y_radius = 0x16, o_priority = 0x18,
       o_width_pixels = 0x19, o_mapping_frame = 0x1A, o_status = 0x22, o_routine = 0x24,
       o_angle = 0x26, o_subtype = 0x28, o_base_y = 0x2C, o_base_x = 0x32, o_orig_y = 0x34,
       o_sag = 0x38, o_timer = 0x3A };

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static void mv8(uint32_t a, uint8_t v)   { m68k_wr8(a, v);  ccr_logic(v, 8); }
static void mv16(uint32_t a, uint16_t v) { m68k_wr16(a, v); ccr_logic(v, 16); }
static void mv32(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static uint8_t tst8(uint32_t a)  { uint8_t v = m68k_rd8(a);   ccr_logic(v, 8);  return v; }
static uint16_t tst16(uint32_t a) { uint16_t v = m68k_rd16(a); ccr_logic(v, 16); return v; }
static void andi_m8(uint32_t a, uint8_t m) { uint8_t v = (uint8_t)(m68k_rd8(a) & m); m68k_wr8(a, v); ccr_logic(v, 8); }
static void clr8(uint32_t a) { (void)m68k_rd8(a); m68k_wr8(a, 0); ccr_logic(0, 8); }

/* Obj18_UpdateAngle */
static void update_angle(void)
{
    mv8(A[0] + o_angle, m68k_rd8(Oscillating_Data_78));
}

/* the oscillation d1.b: neg + $40 / $30 (reversed) or - $40 / $30 */
static void osc(uint32_t from, bool reversed, uint8_t off)
{
    move_b(D(1), m68k_rd8(from));
    if (reversed) {
        ccr_sub(0, lo_b(M68K.d[1]), 8);                       /* neg.b d1 */
        M68K.d[1] = set_b(M68K.d[1], (uint8_t)(0u - lo_b(M68K.d[1])));
        addi_b(D(1), off);
    }
    else sub_b(D(1), off);
}

static void move_x(bool reversed)
{
    move_w(D(0), m68k_rd16(A[0] + o_base_x));
    osc(A[0] + o_angle, reversed, 0x40);
    ext_w(D(1));
    add_w(D(0), M68K.d[1]);
    mv16(A[0] + o_x_pos, lo_w(M68K.d[0]));
    update_angle();
}

static void move_y(uint32_t from, bool reversed, uint8_t off, bool half)
{
    move_w(D(0), m68k_rd16(A[0] + o_orig_y));
    osc(from, reversed, off);
    ext_w(D(1));
    if (half) asr_w(D(1), 1);
    add_w(D(0), M68K.d[1]);
    mv16(A[0] + o_base_y, lo_w(M68K.d[0]));
    update_angle();
}

/* Obj18_DropPlayer */
static void drop_player(void)
{
    uint32_t a1 = A[1];
    bset_m8(a1 + o_status, 1);
    bclr_m8(a1 + o_status, 3);
    mv8(a1 + 0x24, 2);
    mv16(a1 + o_y_vel, m68k_rd16(A[0] + o_y_vel));
}

/* Obj18_Fall */
static void fall(void)
{
    uint32_t a0 = A[0];
    if (tst16(a0 + o_timer) != 0) {
        sub_m16(a0 + o_timer, 1);
        if (flag(M68K_SR_Z)) {
            if (bclr_m8(a0 + o_status, 3)) { A[1] = MainCharacter; drop_player(); }
            if (bclr_m8(a0 + o_status, 4)) { A[1] = Sidekick; drop_player(); }
            mv8(a0 + o_routine, 6);
        }
    }
    M68K.d[3] = m68k_rd32(a0 + o_base_y);                     /* move.l */
    ccr_logic(M68K.d[3], 32);
    move_w(D(0), m68k_rd16(a0 + o_y_vel));
    ext_l(D(0));
    asl_l(D(0), 8);
    add_l(D(3), M68K.d[0]);
    mv32(a0 + o_base_y, M68K.d[3]);
    add_m16(a0 + o_y_vel, 0x38);
    move_w(D(0), m68k_rd16(Camera_Max_Y_pos));
    add_w(D(0), 0x120);
    cmp_w(M68K.d[0], m68k_rd16(a0 + o_base_y));
    if (flag(M68K_SR_C)) mv8(a0 + o_routine, 4);
}

/* Obj18_Move: the behaviour by the subtype's low nibble */
static void move_platform(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    and_w(D(0), 0x0F);
    add_w(D(0), M68K.d[0]);
    move_w(D(1), m68k_rd16(Obj18_Behaviours + (uint32_t)(int16_t)lo_w(M68K.d[0])));
    uint32_t t = (Obj18_Behaviours + (uint32_t)(int16_t)lo_w(M68K.d[1])) & 0xFFFFFFu;
    switch (t) {
    case 0x010668: break;
    case 0x01066A: move_x(true); break;
    case 0x01067A: move_x(false); break;
    case 0x010692: move_y(Oscillating_Data_6C, true, 0x30, false); break;
    case 0x0106A2: move_y(Oscillating_Data_6C, false, 0x30, false); break;
    case 0x0106B0: move_y(a0 + o_angle, true, 0x40, false); break;
    case 0x0106C0: move_y(a0 + o_angle, false, 0x40, false); break;
    case 0x0107BC: move_y(a0 + o_angle, false, 0x40, true); break;
    case 0x0107D6: move_y(a0 + o_angle, true, 0x40, true); break;
    case 0x0106D8:   /* Obj18_Falling */
        if (tst16(a0 + o_timer) == 0) {
            move_b(D(0), m68k_rd8(a0 + o_status));
            and_b(D(0), 0x18);
            if (!flag(M68K_SR_Z)) mv16(a0 + o_timer, 0x1E);
        } else {
            sub_m16(a0 + o_timer, 1);
            if (flag(M68K_SR_Z)) {
                mv16(a0 + o_timer, 0x20);
                addi_m8(a0 + o_subtype, 1);
            }
        }
        break;
    case 0x010702: fall(); break;
    case 0x010778:   /* Obj18_ButtonTrigger */
        if (tst16(a0 + o_timer) == 0) {
            A[2] = ButtonVine_Trigger;
            moveq(D(0), 0);
            move_b(D(0), m68k_rd8(a0 + o_subtype));
            lsr_w(D(0), 4);
            if (tst8(A[2] + (uint32_t)(int16_t)lo_w(M68K.d[0])) != 0) mv16(a0 + o_timer, 0x3C);
        } else {
            sub_m16(a0 + o_timer, 1);
            if (flag(M68K_SR_Z)) addi_m8(a0 + o_subtype, 1);
        }
        break;
    case 0x0107A4:   /* Obj18_Rise */
        sub_m16(a0 + o_base_y, 2);
        move_w(D(0), m68k_rd16(a0 + o_orig_y));
        sub_w(D(0), 0x200);
        cmp_w(M68K.d[0], m68k_rd16(a0 + o_base_y));
        if (flag(M68K_SR_Z)) clr8(a0 + o_subtype);
        break;
    default: call_routine(t); break;
    }
}

/* Obj18_Nudge: y = base_y + sin(sag) * $400 >> 16 */
static void nudge(void)
{
    move_b(D(0), m68k_rd8(A[0] + o_sag));
    call_routine(JmpTo3_CalcSine);
    move_w(D(1), 0x400);
    muls_w(D(0), (int16_t)lo_w(M68K.d[1]));
    swap_l(D(0));
    add_w(D(0), m68k_rd16(A[0] + o_base_y));
    mv16(A[0] + o_y_pos, lo_w(M68K.d[0]));
}

/* the sag: deeper while a player stands on it, back up otherwise */
static void sag(void)
{
    uint32_t a0 = A[0];
    move_b(D(0), m68k_rd8(a0 + o_status));
    and_b(D(0), 0x18);
    if (!flag(M68K_SR_Z)) {
        ccr_cmp(m68k_rd8(a0 + o_sag), 0x40, 8);
        if (!flag(M68K_SR_Z)) addi_m8(a0 + o_sag, 4);
    } else if (tst8(a0 + o_sag) != 0) {
        subi_m8(a0 + o_sag, 4);
    }
}

/* Obj18_Despawn */
static void despawn(void)
{
    if (tst16(Two_player_mode_w) == 0) {
        move_w(D(0), m68k_rd16(A[0] + o_base_x));
        and_w(D(0), 0xFF80);
        sub_w(D(0), m68k_rd16(Camera_X_pos_coarse));
        cmp_w(M68K.d[0], 0x280);
        if (!flag(M68K_SR_C) && !flag(M68K_SR_Z)) { jump_routine(S2_DeleteObject); return; }
    }
    jump_routine(S2_DisplaySprite);
}

static void top_solid(void)
{
    uint32_t a0 = A[0];
    sag();
    uint16_t x = m68k_rd16(a0 + o_x_pos);
    move_platform();
    nudge();
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a0 + o_width_pixels));
    moveq(D(3), 8);
    move_w(D(4), x);
    call_routine(JmpTo_PlatformObject);
    despawn();
}

static void full_solid(void)
{
    uint32_t a0 = A[0];
    sag();
    uint16_t x = m68k_rd16(a0 + o_x_pos);
    move_platform();
    nudge();
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a0 + o_width_pixels));
    add_w(D(1), 0x0B);
    moveq(D(2), 0);
    move_b(D(2), m68k_rd8(a0 + o_y_radius));
    move_w(D(3), M68K.d[2]);
    add_w(D(3), 1);
    move_w(D(4), x);
    call_routine(JmpTo_SolidObject);
    despawn();
}

/* Obj18_Init */
static void init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    lsr_w(D(0), 3);
    and_w(D(0), 0x0E);
    uint32_t a2 = Obj18_InitData + (uint32_t)(int16_t)lo_w(M68K.d[0]);
    mv8(a0 + o_width_pixels, m68k_rd8(a2++));
    mv8(a0 + o_mapping_frame, m68k_rd8(a2++));
    A[2] = a2;
    mv32(a0 + o_mappings, Obj18_MapUnc_107F6);
    mv16(a0 + o_art_tile, 0x4000);
    ccr_cmp(m68k_rd8(Current_Zone), 0x0F, 8);
    if (flag(M68K_SR_Z)) {
        mv32(a0 + o_mappings, Obj18_MapUnc_1084E);
        mv16(a0 + o_art_tile, 0x4000);
    }
    call_routine(Adjust2PArtPointer);
    mv8(a0 + o_render_flags, 4);
    mv8(a0 + o_priority, 4);
    mv16(a0 + o_base_y, m68k_rd16(a0 + o_y_pos));
    mv16(a0 + o_orig_y, m68k_rd16(a0 + o_y_pos));
    mv16(a0 + o_base_x, m68k_rd16(a0 + o_x_pos));
    mv16(a0 + o_angle, 0x80);
    if (tst8(a0 + o_subtype) & 0x80) {
        addi_m8(a0 + o_routine, 6);
        andi_m8(a0 + o_subtype, 0x0F);
        mv8(a0 + o_y_radius, 0x30);
        ccr_cmp(m68k_rd8(Current_Zone), 0x0F, 8);
        if (flag(M68K_SR_Z)) mv8(a0 + o_y_radius, 0x28);
        bset_m8(a0 + o_render_flags, 4);
        full_solid();
        return;
    }
    andi_m8(a0 + o_subtype, 0x0F);
    top_solid();
}

void abi_Obj18(void)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[0] + o_routine));
    move_w(D(1), m68k_rd16(0x0104BAu + (uint32_t)(int16_t)lo_w(M68K.d[0])));
    uint32_t t = (0x0104BAu + (uint32_t)(int16_t)lo_w(M68K.d[1])) & 0xFFFFFFu;
    switch (t) {
    case 0x0104CE: init(); break;
    case 0x01056A: top_solid(); break;
    case 0x0105D0: jump_routine(S2_DeleteObject); break;
    case 0x0105A8: move_platform(); nudge(); despawn(); break;
    case 0x0105D4: full_solid(); break;
    default: jump_routine(t); break;
    }
}
