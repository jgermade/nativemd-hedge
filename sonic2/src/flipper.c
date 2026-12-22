/*
 * flipper.c - Sonic 2's object 86: Casino Night Zone's flippers (s2disasm Obj86; REV01,
 * fixBugs = 0). Init, the upwards flipper (a sloped solid by its frame; each player standing on
 * it is held rolling, slid along it, and launched by a jump: the launch speed by the distance
 * from the pivot through CalcSine) and the horizontal flipper (solid for each player alone; a
 * push from either side bounces the player away); the animation, then MarkObjGone.
 *
 * Every register and flag as the original leaves them; the tables are read from the ROM like
 * the original. SlopedSolid, SolidObject_Always_SingleCharacter, CalcSine, AnimateSprite,
 * Adjust2PArtPointer and MarkObjGone are reached through their JmpTo stubs like the original,
 * PlaySound directly; the movem stack save is kept in C locals (the contract leaves the stack
 * range out). Every address and immediate checked against the ROM's bytes (nmd-disasm
 * 2B140-2B45A).
 */
#include "sonic2.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A    M68K.a
#define W(a) (0xFFFF0000u | (a))

#define Debug_placement_mode    W(0xFE08)
#define Ctrl_1_Logical          W(0xF602)
#define Ctrl_2_Logical          W(0xF606)
#define MainCharacter           W(0xB000)
#define Sidekick                W(0xB040)

#define Obj86_Index             0x02B152u
#define Obj86_Slope0            0x02B3C6u
#define Obj86_Slope1            0x02B3EAu
#define Obj86_Slope2            0x02B40Eu
#define Ani_obj86               0x02B432u
#define Obj86_MapUnc            0x02B45Au
#define JmpTo27_MarkObjGone     0x02B504u
#define JmpTo9_AnimateSprite    0x02B50Au
#define JmpTo50_Adjust2PArtPointer 0x02B510u
#define JmpTo11_CalcSine        0x02B516u
#define JmpTo6_SolidObject_Always_SingleCharacter 0x02B51Cu
#define JmpTo2_SlopedSolid      0x02B522u

enum { o_render_flags = 0x01, o_art_tile = 0x02, o_mappings = 0x04, o_x_pos = 0x08,
       o_y_pos = 0x0C, o_x_vel = 0x10, o_y_vel = 0x12, o_inertia = 0x14, o_y_radius = 0x16,
       o_x_radius = 0x17, o_priority = 0x18, o_width_pixels = 0x19, o_mapping_frame = 0x1A,
       o_anim = 0x1C, o_status = 0x22, o_routine = 0x24, o_obj_control = 0x2A, o_subtype = 0x28,
       o_move_lock = 0x2E, o_flags = 0x36, o_launch = 0x38 };

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static void mv8(uint32_t a, uint8_t v)   { m68k_wr8(a, v);  ccr_logic(v, 8); }
static void mv16(uint32_t a, uint16_t v) { m68k_wr16(a, v); ccr_logic(v, 16); }
static void mv32(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static uint8_t tst8(uint32_t a)  { uint8_t v = m68k_rd8(a);   ccr_logic(v, 8);  return v; }
static uint16_t tst16(uint32_t a) { uint16_t v = m68k_rd16(a); ccr_logic(v, 16); return v; }
static void clr8(uint32_t a) { (void)m68k_rd8(a); m68k_wr8(a, 0); ccr_logic(0, 8); }
/* btst / bclr Dn,(ea): the bit number mod 8 */
static bool btst_m(uint32_t a, uint32_t n) { return btst(m68k_rd8(a), n & 7); }

/* the player rolls (held on the flipper) */
static void roll(uint32_t a1)
{
    mv8(a1 + o_y_radius, 0x0E);
    mv8(a1 + o_x_radius, 0x07);
    mv8(a1 + o_anim, 2);
    if (!bset_m8(a1 + o_status, 2)) add_m16(a1 + o_y_pos, 5);
}

/* loc_2B20A: the player at a1 (standing bit d6, buttons d5, its flag at a3) */
static void hold(void)
{
    uint32_t a0 = A[0], a1 = A[1], a3 = A[3];
    move_b(D(0), m68k_rd8(a3));
    if (flag(M68K_SR_Z)) {
        if (!btst_m(a0 + o_status, M68K.d[6])) return;
        mv8(a1 + o_obj_control, 1);
        roll(a1);
        addi_m8(a3, 1);
        return;
    }
    and_w(D(5), 0x70);
    if (!flag(M68K_SR_Z)) { mv8(a0 + o_launch, 1); return; }
    if (!btst_m(a0 + o_status, M68K.d[6])) {
        mv8(a1 + o_obj_control, 0);
        mv8(a3, 0);
        return;
    }
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a0 + o_mapping_frame));
    sub_w(D(1), 1);
    bset_m8(a1 + o_status, 0);
    if (!btst(m68k_rd8(a0 + o_status), 0)) {
        neg_w(D(1));
        bclr_m8(a1 + o_status, 0);
    }
    add_m16(a1 + o_x_pos, lo_w(M68K.d[1]));
    lsl_w(D(1), 8);
    mv16(a1 + o_x_vel, lo_w(M68K.d[1]));
    mv16(a1 + o_inertia, lo_w(M68K.d[1]));
    mv16(a1 + o_y_vel, 0);
}

/* loc_2B290: launch the player at a1 if it stands on the flipper (bit d6) */
static void launch(void)
{
    uint32_t a0 = A[0], a1 = A[1];
    if (!bclr_m8(a0 + o_status, M68K.d[6] & 7)) return;
    move_w(D(0), m68k_rd16(a1 + o_x_pos));
    sub_w(D(0), m68k_rd16(a0 + o_x_pos));
    if (btst(m68k_rd8(a0 + o_status), 0)) neg_w(D(0));
    add_w(D(0), 0x23);
    move_w(D(2), M68K.d[0]);
    cmp_w(M68K.d[2], 0x40);
    if (!flag(M68K_SR_C)) move_w(D(2), 0x40);
    lsl_w(D(2), 5);
    add_w(D(2), 0x800);
    neg_w(D(2));
    asr_w(D(0), 2);
    add_w(D(0), 0x40);
    call_routine(JmpTo11_CalcSine);
    muls_w(D(0), (int16_t)lo_w(M68K.d[2]));
    muls_w(D(1), (int16_t)lo_w(M68K.d[2]));
    asr_l(D(0), 8);
    asr_l(D(1), 8);
    mv16(a1 + o_y_vel, lo_w(M68K.d[0]));
    if (btst(m68k_rd8(a0 + o_status), 0)) neg_w(D(1));
    mv16(a1 + o_x_vel, lo_w(M68K.d[1]));
    bset_m8(a1 + o_status, 1);
    bclr_m8(a1 + o_status, 3);
    mv8(a1 + o_routine, 2);
    mv8(a1 + o_obj_control, 0);
    mv8(a0 + o_anim, 1);
    mv8(A[3], 0);
    move_w(D(0), 0xE3);
    call_routine(S2_PlaySound);
}

/* Obj86_UpwardsType */
static void upwards(void)
{
    uint32_t a0 = A[0];
    if (tst16(Debug_placement_mode) != 0) return;
    A[2] = Obj86_Slope0;
    move_b(D(0), m68k_rd8(a0 + o_mapping_frame));
    if (!flag(M68K_SR_Z)) {
        A[2] = Obj86_Slope1;
        sub_b(D(0), 1);
        if (!flag(M68K_SR_Z)) A[2] = Obj86_Slope2;
    }
    move_w(D(1), 0x23);
    move_w(D(2), 6);
    move_w(D(4), m68k_rd16(a0 + o_x_pos));
    call_routine(JmpTo2_SlopedSolid);
    A[3] = a0 + o_flags;
    A[1] = MainCharacter;
    move_w(D(5), m68k_rd16(Ctrl_1_Logical));
    moveq(D(6), 3);
    hold();
    A[3] += 1;
    A[1] = Sidekick;
    move_w(D(5), m68k_rd16(Ctrl_2_Logical));
    moveq(D(6), 4);
    hold();
    if (tst8(a0 + o_launch) != 0) {
        clr8(a0 + o_launch);
        launch();
        A[3] -= 1;
        A[1] = MainCharacter;
        moveq(D(6), 3);
        launch();
    }
    A[1] = Ani_obj86;
    call_routine(JmpTo9_AnimateSprite);
}

/* loc_2B35C: the player at a1 pushes the flipper: bounced away */
static void bounce(void)
{
    uint32_t a0 = A[0], a1 = A[1];
    mv16(a0 + o_anim, 0x300);
    mv16(a1 + o_x_vel, 0xF000);
    add_m16(a1 + o_x_pos, 8);
    bset_m8(a1 + o_status, 0);
    move_w(D(0), m68k_rd16(a0 + o_x_pos));
    sub_w(D(0), m68k_rd16(a1 + o_x_pos));
    if (flag(M68K_SR_C)) {
        bclr_m8(a1 + o_status, 0);
        sub_m16(a1 + o_x_pos, 0x10);
        neg_m16(a1 + o_x_vel);
        mv16(a0 + o_anim, 0x400);
    }
    mv16(a1 + o_move_lock, 0x0F);
    mv16(a1 + o_inertia, m68k_rd16(a1 + o_x_vel));
    roll(a1);
    move_w(D(0), 0xE3);
    call_routine(S2_PlaySound);
}

/* Obj86_HorizontalType */
static void horizontal(void)
{
    uint32_t a0 = A[0];
    move_w(D(1), 0x13);
    move_w(D(2), 0x18);
    move_w(D(3), 0x19);
    move_w(D(4), m68k_rd16(a0 + o_x_pos));
    A[1] = MainCharacter;
    moveq(D(6), 3);
    uint32_t s1 = M68K.d[1], s2 = M68K.d[2], s3 = M68K.d[3], s4 = M68K.d[4];
    call_routine(JmpTo6_SolidObject_Always_SingleCharacter);
    if (btst(m68k_rd8(a0 + o_status), 5)) bounce();
    M68K.d[1] = s1; M68K.d[2] = s2; M68K.d[3] = s3; M68K.d[4] = s4;
    A[1] = Sidekick;
    moveq(D(6), 4);
    call_routine(JmpTo6_SolidObject_Always_SingleCharacter);
    if (btst(m68k_rd8(a0 + o_status), 6)) bounce();
    A[1] = Ani_obj86;
    call_routine(JmpTo9_AnimateSprite);
}

/* Obj86_Init */
static void init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv32(a0 + o_mappings, Obj86_MapUnc);
    mv16(a0 + o_art_tile, 0x43B2);
    call_routine(JmpTo50_Adjust2PArtPointer);
    ori_m8(a0 + o_render_flags, 4);
    mv8(a0 + o_width_pixels, 0x18);
    mv8(a0 + o_priority, 4);
    if (tst8(a0 + o_subtype) == 0) { upwards(); return; }
    addi_m8(a0 + o_routine, 2);
    mv8(a0 + o_anim, 2);
    horizontal();
}

void abi_Obj86(void)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[0] + o_routine));
    move_w(D(1), m68k_rd16(Obj86_Index + (uint32_t)(int16_t)lo_w(M68K.d[0])));
    uint32_t target = (Obj86_Index + (uint32_t)(int16_t)lo_w(M68K.d[1])) & 0xFFFFFFu;
    switch (target) {
    case 0x02B158: init(); break;
    case 0x02B194: upwards(); break;
    case 0x02B312: horizontal(); break;
    default: call_routine(target); break;
    }
    jump_routine(JmpTo27_MarkObjGone);
}
