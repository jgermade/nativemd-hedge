/*
 * oozlid.c - Sonic 2's object 33: Oil Ocean's green platform, the burner's lid (s2disasm Obj33;
 * REV01, fixBugs = 0). Init (with its flame, a child), the platform: popping by itself every
 * $78 frames and bouncing to rest (subtype 0), or (any other) waiting for the players on it to
 * be near its middle, both of them if both stand on it, holding them, rising $7D pixels and
 * throwing them up; and the flame, hurting while the lid is $14 pixels above it.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 23AF4-23DD0). The original keeps the platform's old x on
 * the stack; a C local here.
 */
#include "objops.h"

#define Obj33_Index                 0x023B02u
#define Obj33_Modes                 0x023BBCu
#define Ani_obj33                   0x023DD0u
#define Obj33_MapUnc_23DDC          0x023DDCu
#define Obj33_MapUnc_23DF0          0x023DF0u
#define JmpTo10_MarkObjGone         0x023E2Cu
#define JmpTo7_AllocateObjectAfterCurrent 0x023E32u
#define JmpTo4_SolidObject          0x023E38u

enum { o_base_y = 0x30, o_speed = 0x32, o_timer = 0x36, o_parent = 0x3C };

/* The lid pops: its speed, the next mode, the sound */
static void pop(void)
{
    mv32(A[0] + o_speed, 0xFFF69800);
    addi_m8(A[0] + o_routine_secondary, 2);
    move_w(D(0), 0xD4);
    call_routine(S2_PlaySoundLocal);
}

/* The player at p held on the lid */
static void hold(uint32_t p)
{
    mv8(p + o_obj_control, 1);
    mv16(p + o_inertia, 0);
    mv16(p + o_x_vel, 0);
    mv16(p + o_y_vel, 0);
    bclr_m8(p + o_status, 5);
    bclr_m8(p + o_art_tile, 7);
}

/* The x of the player at p against d2-d3 */
static bool in_middle(uint32_t p)
{
    move_w(D(0), m68k_rd16(p + o_x_pos));
    cmp_w(M68K.d[0], M68K.d[2]);
    if (f_cs()) return false;
    cmp_w(M68K.d[0], M68K.d[3]);
    return f_cs();
}

/* The player at a1, standing bit d6 */
static void catch_one(void)
{
    if (!btst(m68k_rd8(A[0] + o_status), M68K.d[6] & 7)) return;
    if (!in_middle(A[1])) return;
    hold(A[1]);
    pop();
}

/* loc_23C26: waiting for the players */
static void wait_players(void)
{
    uint32_t a0 = A[0];
    move_w(D(2), m68k_rd16(a0 + o_x_pos));
    move_w(D(3), M68K.d[2]);
    sub_w(D(2), 0x10);
    add_w(D(3), 0x10);
    move_b(D(0), m68k_rd8(a0 + o_status));
    and_b(D(0), 0x18);
    if (f_eq()) return;
    cmp_b(M68K.d[0], 0x18);
    if (!f_eq()) {
        A[1] = MainCharacter;
        moveq(D(6), 3);
        catch_one();
        A[1] = Sidekick;
        addi_b(D(6), 1);
        catch_one();
        return;
    }
    A[1] = MainCharacter;                           /* loc_23CA0: both on it */
    if (!in_middle(A[1])) return;
    A[2] = Sidekick;
    if (!in_middle(A[2])) return;
    hold(A[1]);
    hold(A[2]);
    pop();
}

/* The platform moved by its speed, with gravity; d1 = its new y */
static void fall(void)
{
    uint32_t a0 = A[0];
    M68K.d[1] = m68k_rd32(a0 + o_y_pos);
    add_l(D(1), m68k_rd32(a0 + o_speed));
    mv32(a0 + o_y_pos, M68K.d[1]);
    addi_m32(a0 + o_speed, 0x3800);
    swap_l(D(1));
}

/* loc_23D60: the player at a1 thrown up, if standing on it (d0's flags) */
static void throw_player(uint8_t standing)
{
    uint32_t a1 = A[1];
    move_b(D(0), m68k_rd8(A[0] + o_status));
    and_b(D(0), standing);
    if (f_eq()) return;
    mv16(a1 + o_x_pos, m68k_rd16(A[0] + o_x_pos));
    mv8(a1 + o_anim, 2);
    mv16(a1 + o_inertia, 0x0800);
    bset_m8(a1 + o_status, 1);
    mv16(a1 + o_y_vel, 0xF000);
    bclr_m8(a1 + o_status, 3);
    mv8(a1 + o_obj_control, 0);
    move_w(D(0), 0xCC);
    call_routine(S2_PlaySoundLocal);
}

static void mode(uint32_t t)
{
    uint32_t a0 = A[0];
    switch (t) {
    case 0x023BC6:                                  /* waiting to pop */
        sub_m16(a0 + o_timer, 1);
        if (!f_mi()) break;
        mv16(a0 + o_timer, 0x78);
        pop();
        break;
    case 0x023BEA:                                  /* bouncing */
        fall();
        cmp_w(M68K.d[1], m68k_rd16(a0 + o_base_y));
        if (f_cs()) break;
        M68K.d[0] = m68k_rd32(a0 + o_speed);
        ccr_cmp(M68K.d[0], 0x10000, 32);
        if (f_cs()) subi_m8(a0 + o_routine_secondary, 2);
        lsr_l(D(0), 2);
        neg_l(D(0));
        mv32(a0 + o_speed, M68K.d[0]);
        mv16(a0 + o_y_pos, m68k_rd16(a0 + o_base_y));
        break;
    case 0x023C26: wait_players(); break;
    case 0x023D20:                                  /* rising with the players */
        fall();
        move_w(D(0), m68k_rd16(a0 + o_base_y));
        sub_w(D(0), 0x7D);
        cmp_w(M68K.d[1], M68K.d[0]);
        if (!f_eq()) break;
        addi_m8(a0 + o_routine_secondary, 2);
        A[1] = MainCharacter;
        throw_player(0x08);
        A[1] = Sidekick;
        throw_player(0x10);
        break;
    case 0x023D98: break;
    default: call_routine(t); break;
    }
}

/* Obj33_Main */
static void platform(void)
{
    uint16_t x = m68k_rd16(A[0] + o_x_pos);
    mode(indexed(Obj33_Modes, A[0] + o_routine_secondary));
    move_w(D(4), x);
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(A[0] + o_width_pixels));
    add_w(D(1), 0x0B);
    moveq(D(2), 8);
    move_w(D(3), M68K.d[2]);
    add_w(D(3), 1);
    call_routine(JmpTo4_SolidObject);
    jump_routine(JmpTo10_MarkObjGone);
}

static void init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv32(a0 + o_mappings, Obj33_MapUnc_23DDC);
    mv16(a0 + o_art_tile, 0x632C);
    mv8(a0 + o_render_flags, 4);
    mv8(a0 + o_priority, 3);
    mv8(a0 + o_width_pixels, 0x18);
    mv16(a0 + o_base_y, m68k_rd16(a0 + o_y_pos));
    addi_m8(a0 + o_routine_secondary, 2);
    mv16(a0 + o_timer, 0x78);
    if (tst8(a0 + o_subtype) != 0) mv8(a0 + o_routine_secondary, 4);
    call_routine(JmpTo7_AllocateObjectAfterCurrent);
    if (f_eq()) {                                   /* the flame */
        a0 = A[0];
        uint32_t a1 = A[1];
        mv8(a1 + o_id, m68k_rd8(a0 + o_id));
        mv8(a1 + o_routine, 4);
        mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
        mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
        sub_m16(a1 + o_y_pos, 0x10);
        mv32(a1 + o_mappings, Obj33_MapUnc_23DF0);
        mv16(a1 + o_art_tile, 0x62E2);
        mv8(a1 + o_render_flags, 4);
        mv8(a1 + o_priority, 4);
        mv8(a1 + o_width_pixels, 0x10);
        mv32(a1 + o_parent, a0);
    }
    platform();
}

static void flame(void)
{
    uint32_t a0 = A[0];
    A[1] = m68k_rd32(a0 + o_parent);
    move_w(D(0), m68k_rd16(a0 + o_y_pos));
    sub_w(D(0), m68k_rd16(A[1] + o_y_pos));
    cmp_w(M68K.d[0], 0x14);
    if (f_lt()) {                                   /* off */
        mv8(a0 + o_collision_flags, 0);
        mv8(a0 + o_anim_frame, 0);
        return;
    }
    mv8(a0 + o_collision_flags, 0x9B);
    A[1] = Ani_obj33;
    call_routine(S2_AnimateSprite);
    jump_routine(JmpTo10_MarkObjGone);
}

void abi_Obj33(void)
{
    uint32_t t = indexed(Obj33_Index, A[0] + o_routine);
    switch (t) {
    case 0x023B08: init(); break;
    case 0x023B90: platform(); break;
    case 0x023D9A: flame(); break;
    default: jump_routine(t); break;
    }
}
