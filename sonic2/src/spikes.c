/*
 * spikes.c - Sonic 2's object 36: spikes (s2disasm Obj36; REV01, fixBugs = 0). Init (the size
 * and frame by the subtype's high nibble, sideways art for frames 4 and up, upside down by the
 * status' y flip, the home position), the three orientations (MoveSpikes, the solid body,
 * the hurt for each player standing on or pushing against the points), Touch_ChkHurt2 (the
 * player moved back by its y speed, then HurtCharacter unless invincible, flashing or already
 * hurt), MoveSpikes (still, up and down, left and right: out, a pause, back in with the sound
 * on screen).
 *
 * Every register and flag as the original leaves them; the tables are read from the ROM like
 * the original. The move.w stack save is kept in a C local (the contract leaves the stack
 * range out). Every address and immediate checked against the ROM's bytes
 * (nmd-disasm 15900-15B68).
 */
#include "sonic2.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A    M68K.a
#define W(a) (0xFFFF0000u | (a))

#define MainCharacter           W(0xB000)
#define Sidekick                W(0xB040)

#define Obj36_Index             0x01590Eu
#define Obj36_InitData          0x015916u
#define MoveSpikes_Behaviors    0x015AD6u
#define Obj36_MapUnc_15B68      0x015B68u
#define Adjust2PArtPointer      0x016D6Eu

enum { o_render_flags = 0x01, o_art_tile = 0x02, o_mappings = 0x04, o_x_pos = 0x08,
       o_y_pos = 0x0C, o_y_vel = 0x12, o_y_radius = 0x16, o_priority = 0x18,
       o_width_pixels = 0x19, o_mapping_frame = 0x1A, o_status = 0x22, o_routine = 0x24,
       o_subtype = 0x28, o_status_secondary = 0x2B, o_invulnerable_time = 0x30,
       o_x_home = 0x30, o_y_home = 0x32, o_offset = 0x34, o_retracted = 0x36,
       o_delay = 0x38 };

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static void mv8(uint32_t a, uint8_t v)   { m68k_wr8(a, v);  ccr_logic(v, 8); }
static void mv16(uint32_t a, uint16_t v) { m68k_wr16(a, v); ccr_logic(v, 16); }
static void mv32(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static uint8_t tst8(uint32_t a)  { uint8_t v = m68k_rd8(a);   ccr_logic(v, 8);  return v; }
static uint16_t tst16(uint32_t a) { uint16_t v = m68k_rd16(a); ccr_logic(v, 16); return v; }

/* MoveSpikes_Delay */
static void move_delay(void)
{
    uint32_t a0 = A[0];
    if (tst16(a0 + o_delay) != 0) {
        sub_m16(a0 + o_delay, 1);
        if (!flag(M68K_SR_Z)) return;
        if (!(tst8(a0 + o_render_flags) & 0x80)) return;
        move_w(D(0), 0xB6);
        call_routine(S2_PlaySound);
        return;
    }
    if (tst16(a0 + o_retracted) != 0) {
        sub_m16(a0 + o_offset, 0x800);
        if (!flag(M68K_SR_C)) return;
        mv16(a0 + o_offset, 0);
        mv16(a0 + o_retracted, 0);
        mv16(a0 + o_delay, 0x3C);
        return;
    }
    add_m16(a0 + o_offset, 0x800);
    ccr_cmp(m68k_rd16(a0 + o_offset), 0x2000, 16);
    if (flag(M68K_SR_C)) return;
    mv16(a0 + o_offset, 0x2000);
    mv16(a0 + o_retracted, 1);
    mv16(a0 + o_delay, 0x3C);
}

/* MoveSpikes: the offset (high byte of $34) from the home position */
static void move_spikes(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    add_w(D(0), M68K.d[0]);
    move_w(D(1), m68k_rd16(MoveSpikes_Behaviors + (uint32_t)(int16_t)lo_w(M68K.d[0])));
    uint32_t t = (MoveSpikes_Behaviors + (uint32_t)(int16_t)lo_w(M68K.d[1])) & 0xFFFFFFu;
    uint32_t home, pos;
    switch (t) {
    case 0x015ADC: return;
    case 0x015ADE: home = o_y_home; pos = o_y_pos; break;
    case 0x015AF2: home = o_x_home; pos = o_x_pos; break;
    default: call_routine(t); return;
    }
    move_delay();
    a0 = A[0];
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_offset));
    add_w(D(0), m68k_rd16(a0 + home));
    mv16(a0 + pos, lo_w(M68K.d[0]));
}

/* Touch_ChkHurt2: the player at a1 */
void abi_Touch_ChkHurt2(void)
{
    uint32_t a1 = A[1];
    if (btst(m68k_rd8(a1 + o_status_secondary), 1)) return;
    if (tst16(a1 + o_invulnerable_time) != 0) return;
    ccr_cmp(m68k_rd8(a1 + o_routine), 4, 8);
    if (!flag(M68K_SR_C)) return;
    M68K.d[3] = m68k_rd32(a1 + o_y_pos);
    ccr_logic(M68K.d[3], 32);
    move_w(D(0), m68k_rd16(a1 + o_y_vel));
    ext_l(D(0));
    asl_l(D(0), 8);
    sub_l(D(3), M68K.d[0]);
    mv32(a1 + o_y_pos, M68K.d[3]);
    A[2] = A[0];
    A[0] = A[1];
    call_routine(S2_HurtCharacter);
    A[0] = A[2];
}

/* the solid body: d1-d3 by the size, d4 the x (read here when saved is negative) */
static void solid(int32_t saved)
{
    uint32_t a0 = A[0];
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a0 + o_width_pixels));
    add_w(D(1), 0x0B);
    moveq(D(2), 0);
    move_b(D(2), m68k_rd8(a0 + o_y_radius));
    move_w(D(3), M68K.d[2]);
    add_w(D(3), 1);
    move_w(D(4), saved < 0 ? m68k_rd16(a0 + o_x_pos) : (uint16_t)saved);
    call_routine(S2_SolidObject);
}

static void mark_gone(void)
{
    move_w(D(0), m68k_rd16(A[0] + o_x_home));
    jump_routine(S2_MarkObjGone2);
}

/* the players touched: d6's bits m1 (leader) and m2 (sidekick) */
static void hurt_players(uint8_t m1, uint8_t m2, int clr1, int clr2)
{
    move_b(D(0), lo_b(M68K.d[6]));
    and_b(D(0), m1);
    if (!flag(M68K_SR_Z)) {
        A[1] = MainCharacter;
        abi_Touch_ChkHurt2();
        if (clr1 >= 0) bclr_m8(A[0] + o_status, (unsigned)clr1);
    }
    and_b(D(6), m2);
    if (flag(M68K_SR_Z)) return;
    A[1] = Sidekick;
    abi_Touch_ChkHurt2();
    if (clr2 >= 0) bclr_m8(A[0] + o_status, (unsigned)clr2);
}

/* Obj36_Init */
static void init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv32(a0 + o_mappings, Obj36_MapUnc_15B68);
    mv16(a0 + o_art_tile, 0x2434);
    ori_m8(a0 + o_render_flags, 4);
    mv8(a0 + o_priority, 4);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    uint8_t s = (uint8_t)(m68k_rd8(a0 + o_subtype) & 0x0F);
    ccr_logic(s, 8);
    m68k_wr8(a0 + o_subtype, s);
    and_w(D(0), 0xF0);
    A[1] = Obj36_InitData;
    lsr_w(D(0), 3);
    A[1] += (uint32_t)(int16_t)lo_w(M68K.d[0]);
    mv8(a0 + o_width_pixels, m68k_rd8(A[1]));
    A[1]++;
    mv8(a0 + o_y_radius, m68k_rd8(A[1]));
    A[1]++;
    lsr_w(D(0), 1);
    mv8(a0 + o_mapping_frame, lo_b(M68K.d[0]));
    cmp_b(M68K.d[0], 4);
    if (!flag(M68K_SR_C)) {
        addi_m8(a0 + o_routine, 2);
        mv16(a0 + o_art_tile, 0x242C);
    }
    if (btst(m68k_rd8(a0 + o_status), 1)) mv8(a0 + o_routine, 6);
    mv16(a0 + o_x_home, m68k_rd16(a0 + o_x_pos));
    mv16(a0 + o_y_home, m68k_rd16(a0 + o_y_pos));
    jump_routine(Adjust2PArtPointer);
}

void abi_Obj36(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_routine));
    move_w(D(1), m68k_rd16(Obj36_Index + (uint32_t)(int16_t)lo_w(M68K.d[0])));
    uint32_t t = (Obj36_Index + (uint32_t)(int16_t)lo_w(M68K.d[1])) & 0xFFFFFFu;
    switch (t) {
    case 0x015926: init(); return;
    case 0x015996:                                  /* upright: standing on the points */
        move_spikes();
        solid(-1);
        move_b(D(6), m68k_rd8(A[0] + o_status));
        and_b(D(6), 0x18);
        if (!flag(M68K_SR_Z)) hurt_players(0x08, 0x10, -1, -1);
        mark_gone();
        return;
    case 0x0159E6: {                                /* sideways: pushing */
        uint16_t x = m68k_rd16(a0 + o_x_pos);
        move_spikes();
        solid(x);
        swap_l(D(6));
        and_w(D(6), 0x03);
        if (!flag(M68K_SR_Z)) hurt_players(0x01, 0x02, 5, 6);
        mark_gone();
        return;
    }
    case 0x015A42:                                  /* upside down: hit from below */
        move_spikes();
        solid(-1);
        swap_l(D(6));
        and_w(D(6), 0x0C);
        if (!flag(M68K_SR_Z)) hurt_players(0x04, 0x08, -1, -1);
        mark_gone();
        return;
    default: jump_routine(t); return;
    }
}
