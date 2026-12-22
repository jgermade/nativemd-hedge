/*
 * buzzer.c - Sonic 2's object 4B: Buzzer, Emerald Hill's wasp badnik (s2disasm Obj4B; REV01,
 * fixBugs = 0). Init (the body and its flame child), roaming (flying, turning around, pausing),
 * spotting a player at $28-$30 pixels in front (one player a frame by the frame counter),
 * shooting a projectile, the flame following the body while it flies and the projectile.
 *
 * Every register and flag as the original leaves them; the tables are read from the ROM like
 * the original, also the add of d0 to the x of a1 when no object is free (the original's
 * bne to that add). The engine routines are reached through their JmpTo stubs like the
 * original, AllocateObjectAfterCurrent for the projectile directly. Every address and immediate
 * checked against the ROM's bytes (nmd-disasm 2D068-2D2CE).
 */
#include "sonic2.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A    M68K.a
#define W(a) (0xFFFF0000u | (a))

#define Vint_runcount_3         W(0xFE0F)
#define MainCharacter           W(0xB000)
#define Sidekick                W(0xB040)

#define Obj4B_Index             0x02D076u
#define Obj4B_Buzzer_States     0x02D190u
#define Ani_obj4B               0x02D2CEu
#define Obj4B_MapUnc_2D2EA      0x02D2EAu
#define JmpTo49_DeleteObject    0x02D368u
#define JmpTo20_AllocateObjectAfterCurrent 0x02D36Eu
#define JmpTo15_AnimateSprite   0x02D374u
#define JmpTo7_Adjust2PArtPointer2 0x02D37Au
#define JmpTo_MarkObjGone_P1    0x02D380u
#define JmpTo57_Adjust2PArtPointer 0x02D386u
#define JmpTo21_ObjectMove      0x02D38Cu

enum { o_id = 0x00, o_render_flags = 0x01, o_art_tile = 0x02, o_mappings = 0x04, o_x_pos = 0x08,
       o_y_pos = 0x0C, o_x_vel = 0x10, o_y_vel = 0x12, o_y_radius = 0x16, o_x_radius = 0x17,
       o_priority = 0x18, o_width_pixels = 0x19, o_anim = 0x1C, o_collision_flags = 0x20,
       o_status = 0x22, o_routine = 0x24, o_routine_secondary = 0x25, o_parent = 0x2A,
       o_move_timer = 0x2E, o_turn_delay = 0x30, o_shooting = 0x32, o_shot_timer = 0x34 };

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static void mv8(uint32_t a, uint8_t v)   { m68k_wr8(a, v);  ccr_logic(v, 8); }
static void mv16(uint32_t a, uint16_t v) { m68k_wr16(a, v); ccr_logic(v, 16); }
static void mv32(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static uint8_t tst8(uint32_t a)  { uint8_t v = m68k_rd8(a);   ccr_logic(v, 8);  return v; }
static bool blt(void) { return flag(M68K_SR_N) != flag(M68K_SR_V); }
static bool bgt(void) { return !flag(M68K_SR_Z) && flag(M68K_SR_N) == flag(M68K_SR_V); }

static void animate_and_mark(void)
{
    A[1] = Ani_obj4B;
    call_routine(JmpTo15_AnimateSprite);
    jump_routine(JmpTo_MarkObjGone_P1);
}

/* Obj4B_TurnAround */
static void turn_around(void)
{
    uint32_t a0 = A[0];
    m68k_wr8(a0 + o_shooting, 0);                  /* sf: no flags */
    neg_m16(a0 + o_x_vel);
    bchg_m8(a0 + o_render_flags, 0);
    bchg_m8(a0 + o_status, 0);
    mv16(a0 + o_move_timer, 0x100);
}

/* Obj4B_ChkPlayers: a player $28-$30 pixels in front starts the shot */
static void chk_players(void)
{
    uint32_t a0 = A[0];
    if (tst8(a0 + o_shooting) != 0) return;
    move_w(D(0), m68k_rd16(a0 + o_x_pos));
    A[1] = MainCharacter;
    if (btst(m68k_rd8(Vint_runcount_3), 0)) A[1] = Sidekick;
    sub_w(D(0), m68k_rd16(A[1] + o_x_pos));
    move_w(D(1), M68K.d[0]);
    if (flag(M68K_SR_N)) neg_w(D(0));
    cmp_w(M68K.d[0], 0x28);
    if (blt()) return;
    cmp_w(M68K.d[0], 0x30);
    if (bgt()) return;
    tst_w(M68K.d[1]);
    if (flag(M68K_SR_N)) {
        if (!btst(m68k_rd8(a0 + o_render_flags), 0)) return;
    } else if (btst(m68k_rd8(a0 + o_render_flags), 0)) {
        return;
    }
    m68k_wr8(a0 + o_shooting, 0xFF);               /* st: no flags */
    addi_m8(a0 + o_routine_secondary, 2);
    mv8(a0 + o_anim, 3);
    mv16(a0 + o_shot_timer, 0x32);
}

/* Obj4B_Roaming */
static void roaming(void)
{
    uint32_t a0 = A[0];
    chk_players();
    sub_m16(a0 + o_turn_delay, 1);
    move_w(D(0), m68k_rd16(a0 + o_turn_delay));
    cmp_w(M68K.d[0], 0x0F);
    if (flag(M68K_SR_Z)) { turn_around(); return; }
    tst_w(M68K.d[0]);
    if (!flag(M68K_SR_N)) return;
    sub_m16(a0 + o_move_timer, 1);
    if (bgt()) { call_routine(JmpTo21_ObjectMove); return; }
    mv16(a0 + o_turn_delay, 0x1E);
}

/* Obj4B_ShootProjectile */
static void shoot(void)
{
    uint32_t a0 = A[0];
    call_routine(S2_AllocateObjectAfterCurrent);
    if (flag(M68K_SR_Z)) {
        uint32_t a1 = A[1];
        mv8(a1 + o_id, 0x4B);
        mv8(a1 + o_routine, 6);
        mv32(a1 + o_mappings, Obj4B_MapUnc_2D2EA);
        mv16(a1 + o_art_tile, 0x03D2);
        call_routine(JmpTo7_Adjust2PArtPointer2);
        a1 = A[1];
        mv8(a1 + o_priority, 4);
        mv8(a1 + o_collision_flags, 0x98);
        mv8(a1 + o_width_pixels, 0x10);
        mv8(a1 + o_status, m68k_rd8(a0 + o_status));
        mv8(a1 + o_render_flags, m68k_rd8(a0 + o_render_flags));
        mv8(a1 + o_anim, 2);
        mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
        mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
        add_m16(a1 + o_y_pos, 0x18);
        move_w(D(0), 0x0D);
        mv16(a1 + o_y_vel, 0x180);
        mv16(a1 + o_x_vel, 0xFE80);
        if (btst(m68k_rd8(a1 + o_render_flags), 0)) {
            neg_m16(a1 + o_x_vel);
            neg_w(D(0));
        }
    }
    add_m16(A[1] + o_x_pos, lo_w(M68K.d[0]));
}

/* Obj4B_Shooting */
static void shooting(void)
{
    uint32_t a0 = A[0];
    move_w(D(0), m68k_rd16(a0 + o_shot_timer));
    sub_w(D(0), 1);
    if (blt()) { subi_m8(a0 + o_routine_secondary, 2); return; }
    mv16(a0 + o_shot_timer, lo_w(M68K.d[0]));
    cmp_w(M68K.d[0], 0x14);
    if (flag(M68K_SR_Z)) shoot();
}

/* Obj4B_Init */
static void init(void)
{
    uint32_t a0 = A[0];
    mv32(a0 + o_mappings, Obj4B_MapUnc_2D2EA);
    mv16(a0 + o_art_tile, 0x03D2);
    call_routine(JmpTo57_Adjust2PArtPointer);
    ori_m8(a0 + o_render_flags, 4);
    mv8(a0 + o_collision_flags, 0x0A);
    mv8(a0 + o_priority, 4);
    mv8(a0 + o_width_pixels, 0x10);
    mv8(a0 + o_y_radius, 0x10);
    mv8(a0 + o_x_radius, 0x18);
    mv8(a0 + o_priority, 3);
    addi_m8(a0 + o_routine, 2);
    call_routine(JmpTo20_AllocateObjectAfterCurrent);
    if (!flag(M68K_SR_Z)) return;
    uint32_t a1 = A[1];
    mv8(a1 + o_id, 0x4B);
    mv8(a1 + o_routine, 4);
    mv32(a1 + o_mappings, Obj4B_MapUnc_2D2EA);
    mv16(a1 + o_art_tile, 0x03D2);
    call_routine(JmpTo7_Adjust2PArtPointer2);
    a1 = A[1];
    mv8(a1 + o_priority, 4);
    mv8(a1 + o_width_pixels, 0x10);
    mv8(a1 + o_status, m68k_rd8(a0 + o_status));
    mv8(a1 + o_render_flags, m68k_rd8(a0 + o_render_flags));
    mv8(a1 + o_anim, 1);
    mv32(a1 + o_parent, a0);
    mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
    mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
    mv16(a0 + o_move_timer, 0x100);
    mv16(a0 + o_x_vel, 0xFF00);
    if (btst(m68k_rd8(a0 + o_render_flags), 0)) neg_m16(a0 + o_x_vel);
}

/* Obj4B_Flame: follows the body while it flies (turn delay negative), gone with it */
static void flame(void)
{
    uint32_t a0 = A[0];
    A[1] = m68k_rd32(a0 + o_parent);
    uint32_t a1 = A[1];
    if (tst8(a1) == 0) { jump_routine(JmpTo49_DeleteObject); return; }
    uint16_t d = m68k_rd16(a1 + o_turn_delay);
    ccr_logic(d, 16);
    if (!(d & 0x8000)) return;
    mv16(a0 + o_x_pos, m68k_rd16(a1 + o_x_pos));
    mv16(a0 + o_y_pos, m68k_rd16(a1 + o_y_pos));
    mv8(a0 + o_status, m68k_rd8(a1 + o_status));
    mv8(a0 + o_render_flags, m68k_rd8(a1 + o_render_flags));
    animate_and_mark();
}

void abi_Obj4B(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_routine));
    move_w(D(1), m68k_rd16(Obj4B_Index + (uint32_t)(int16_t)lo_w(M68K.d[0])));
    uint32_t t = (Obj4B_Index + (uint32_t)(int16_t)lo_w(M68K.d[1])) & 0xFFFFFFu;
    switch (t) {
    case 0x02D0C8: init(); break;
    case 0x02D174: {
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + o_routine_secondary));
        move_w(D(1), m68k_rd16(Obj4B_Buzzer_States + (uint32_t)(int16_t)lo_w(M68K.d[0])));
        uint32_t s = (Obj4B_Buzzer_States + (uint32_t)(int16_t)lo_w(M68K.d[1])) & 0xFFFFFFu;
        if (s == 0x02D194) roaming();
        else if (s == 0x02D234) shooting();
        else call_routine(s);
        animate_and_mark();
        break;
    }
    case 0x02D090: flame(); break;
    case 0x02D07E:
        call_routine(JmpTo21_ObjectMove);
        animate_and_mark();
        break;
    default: jump_routine(t); break;
    }
}
