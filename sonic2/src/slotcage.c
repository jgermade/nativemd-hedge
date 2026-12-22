/*
 * slotcage.c - Sonic 2's object D6: Casino Night's point cages (s2disasm ObjD6; REV01,
 * fixBugs = 0). Init, and the cage for each player (its state at $30 for Sonic, $34 for
 * Tails): a player not under object control who lands on it is caught (centred, rolled, under
 * object control); the cage then holds him for $78 frames, ringing and paying 10 points every
 * 16th frame, or, a slot-machine cage (subtype set), runs the slot machine and hands out its
 * prize (rings, object D3, or bombs, object DC, along a circle) before it lets the player go,
 * launched downwards; then it waits $1E frames before catching again.
 *
 * Every register and flag as the original leaves them; the cage code runs on the registers
 * themselves (a1 the player or the spawned object, a2 the state, d6 the status bit), as the
 * original does. Every address and immediate checked against the ROM's bytes
 * (nmd-disasm 2BB6C-2BEB0).
 */
#include "sonic2.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A    M68K.a
#define W(a) (0xFFFF0000u | (a))

#define SlotMachineInUse        W(0xFF4C)
#define SlotMachineVariables    W(0xFF4E)
#define SlotMachine_Reward      W(0xFF52)
#define Bonus_Countdown_3       W(0xFF92)
#define Vint_runcount_3         W(0xFE05)
#define Timer_frames_1          W(0xFE0F)
#define MainCharacter           W(0xB000)
#define Sidekick                W(0xB040)

#define ObjD6_Index             0x02BB7Au
#define off_2BBF2               0x02BBF2u
#define Ani_objD6               0x02BEB0u
#define ObjD6_MapUnc_2BEBC      0x02BEBCu
#define Map_objD6_a             0x02B8D4u
#define Map_objDC               0x012382u
#define PlaySound               0x001370u
#define AddPoints2              0x040D42u
#define JmpTo10_AllocateObject  0x02C41Cu
#define JmpTo29_MarkObjGone     0x02C422u
#define JmpTo10_AnimateSprite   0x02C428u
#define JmpTo6_Adjust2PArtPointer2 0x02C42Eu
#define JmpTo54_Adjust2PArtPointer 0x02C434u
#define JmpTo12_CalcSine        0x02C43Au
#define JmpTo7_SolidObject_Always_SingleCharacter 0x02C440u

enum { o_id = 0x00, o_render_flags = 0x01, o_art_tile = 0x02, o_mappings = 0x04,
       o_x_pos = 0x08, o_y_pos = 0x0C, o_x_vel = 0x10, o_y_vel = 0x12, o_inertia = 0x14,
       o_y_radius = 0x16, o_x_radius = 0x17, o_priority = 0x18, o_width_pixels = 0x19,
       o_mapping_frame = 0x1A, o_anim = 0x1C, o_status = 0x22, o_routine = 0x24,
       o_subtype = 0x28, o_obj_control = 0x2A, o_count = 0x2A, o_pieces = 0x2C,
       o_angle = 0x2E, o_x_cur = 0x30, o_y_cur = 0x34, o_x_home = 0x38, o_y_home = 0x3A,
       o_timer = 0x3C, o_player = 0x3E };

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static void mv8(uint32_t a, uint8_t v)   { m68k_wr8(a, v);  ccr_logic(v, 8); }
static void mv16(uint32_t a, uint16_t v) { m68k_wr16(a, v); ccr_logic(v, 16); }
static void mv32(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static uint8_t tst8(uint32_t a)  { uint8_t v = m68k_rd8(a);   ccr_logic(v, 8);  return v; }
static uint16_t tst16(uint32_t a) { uint16_t v = m68k_rd16(a); ccr_logic(v, 16); return v; }
static void clr16(uint32_t a) { (void)m68k_rd16(a); mv16(a, 0); }

/* loc_2BE2E: let the player go, launched downwards; wait $1E frames */
static void release(void)
{
    uint32_t a0 = A[0], a1 = A[1];
    mv16(a0 + o_pieces, 0);
    mv8(a0 + o_anim, 0);
    mv8(a1 + o_obj_control, 0);
    bclr_m8(a0 + o_status, M68K.d[6] & 7);
    bclr_m8(a1 + o_status, 3);
    bset_m8(a1 + o_status, 1);
    mv16(a1 + o_y_vel, 0x400);
    add_m16(A[2], 2);
    A[2] += 2;
    mv16(A[2], 0x1E);
}

/* the prize piece at a1 (rings or bombs) on its circle around the cage */
static void place_piece(uint8_t id, uint32_t map, uint16_t art, uint8_t priority,
                        uint8_t width, uint16_t timer, uint16_t step)
{
    uint32_t a0 = A[0], a1 = A[1];
    mv8(a1 + o_id, id);
    mv32(a1 + o_mappings, map);
    mv16(a1 + o_art_tile, art);
    call_routine(JmpTo6_Adjust2PArtPointer2);
    a0 = A[0];
    a1 = A[1];
    mv8(a1 + o_render_flags, 4);
    if (id == 0xD3) {
        mv8(a1 + o_width_pixels, width);
        mv8(a1 + o_priority, priority);
    } else {
        mv8(a1 + o_priority, priority);
        mv8(a1 + o_width_pixels, width);
    }
    mv16(a1 + o_timer, timer);
    mv16(a1 + o_angle, m68k_rd16(a0 + o_angle));
    add_m16(a0 + o_angle, step);
    mv16(a1 + o_x_home, m68k_rd16(a0 + o_x_pos));
    mv16(a1 + o_y_home, m68k_rd16(a0 + o_y_pos));
    move_w(D(0), m68k_rd16(a1 + o_angle));
    call_routine(JmpTo12_CalcSine);
    a0 = A[0];
    a1 = A[1];
    asr_w(D(1), 1);
    add_w(D(1), m68k_rd16(a1 + o_x_home));
    mv16(a1 + o_x_cur, lo_w(M68K.d[1]));
    mv16(a1 + o_x_pos, lo_w(M68K.d[1]));
    asr_w(D(0), 1);
    add_w(D(0), m68k_rd16(a1 + o_y_home));
    mv16(a1 + o_y_cur, lo_w(M68K.d[0]));
    mv16(a1 + o_y_pos, lo_w(M68K.d[0]));
    A[2] = a0 + o_pieces;
    mv32(a1 + o_count, A[2]);
    mv16(a1 + o_player, m68k_rd16(a0 + o_player));
    add_m16(a0 + o_pieces, 1);
}

/* the next prize piece may be spawned: every other frame, at most $10 out at once */
static bool may_spawn(void)
{
    if (!btst(m68k_rd8(Vint_runcount_3), 0)) return false;
    ccr_cmp(m68k_rd16(A[0] + o_pieces), 0x10, 16);
    if (!flag(M68K_SR_C)) return false;
    call_routine(JmpTo10_AllocateObject);
    return flag(M68K_SR_Z);
}

/* loc_2BC86: the slot machine has stopped; hand out the prize */
static void reward(void)
{
    uint32_t a0 = A[0];
    move_w(D(0), m68k_rd16(SlotMachine_Reward));
    if (flag(M68K_SR_N)) {                          /* bombs */
        if (tst16(a0 + o_count) & 0x8000) mv16(a0 + o_count, 0x64);
        if (tst16(a0 + o_count) != 0) {
            if (!may_spawn()) {
                add_m16(Bonus_Countdown_3, 1);
                return;
            }
            place_piece(0xD3, Map_objD6_a, 0x0380, 4, 0x10, 0x1E, 0x90);
            sub_m16(A[0] + o_count, 1);
        }
        if (tst16(A[0] + o_pieces) == 0) { release(); return; }
        add_m16(Bonus_Countdown_3, 1);
        return;
    }
    if (!flag(M68K_SR_Z)) {                         /* rings */
        if (!may_spawn()) return;
        place_piece(0xDC, Map_objDC, 0x26BC, 3, 8, 0x1A, 0x89);
        sub_m16(SlotMachine_Reward, 1);
    }
    if (tst16(A[0] + o_pieces) == 0) release();
}

/* loc_2BBF8: waiting for the player at a1 to land */
static void wait_player(void)
{
    if (tst8(A[1] + o_obj_control) != 0) return;
    if (tst8(A[0] + o_subtype) != 0 && tst16(SlotMachineInUse) != 0) return;
    call_routine(JmpTo7_SolidObject_Always_SingleCharacter);
    tst_w(M68K.d[4]);
    if (!flag(M68K_SR_N)) return;
    uint32_t a0 = A[0], a1 = A[1];
    mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
    mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
    mv16(a1 + o_x_vel, 0);
    mv16(a1 + o_y_vel, 0);
    mv16(a1 + o_inertia, 0);
    mv8(a1 + o_obj_control, 0x81);
    bset_m8(a1 + o_status, 2);
    mv8(a1 + o_y_radius, 0x0E);
    mv8(a1 + o_x_radius, 7);
    mv8(a1 + o_anim, 2);
    mv8(a0 + o_anim, 1);
    add_m16(A[2], 2);
    A[2] += 2;
    mv16(A[2], 0x78);
    mv16(a0 + o_player, (uint16_t)a1);
    if (tst8(a0 + o_subtype) == 0) return;
    ccr_cmp(m68k_rd8(SlotMachineVariables), 0x18, 8);
    if (!flag(M68K_SR_Z)) return;
    mv8(SlotMachineVariables, 8);
    clr16(a0 + o_angle);
    mv16(SlotMachineInUse, 0xFFFF);
    mv16(a0 + o_count, 0xFFFF);
}

/* loc_2BDF8: holding the player at a1 */
static void hold_player(void)
{
    uint32_t a0 = A[0];
    if (!(tst8(a0 + o_render_flags) & 0x80)) { release(); return; }
    if (tst8(a0 + o_subtype) != 0) {
        mv16(a0 + o_player, (uint16_t)A[1]);
        ccr_cmp(m68k_rd8(SlotMachineVariables), 0x18, 8);
        if (flag(M68K_SR_Z)) { reward(); return; }
        move_b(D(0), m68k_rd8(Timer_frames_1));
        and_w(D(0), 0x0F);
        if (flag(M68K_SR_Z)) {
            move_w(D(0), 0xC0);
            call_routine(PlaySound);
        }
        return;
    }
    sub_m16(A[2] + 2, 1);
    if (flag(M68K_SR_N)) { release(); return; }
    move_w(D(0), m68k_rd16(A[2] + 2));
    and_w(D(0), 0x0F);
    if (!flag(M68K_SR_Z)) return;
    move_w(D(0), 0xC0);
    call_routine(PlaySound);
    moveq(D(0), 0x0A);
    A[3] = (uint32_t)(int32_t)(int16_t)lo_w(A[1]);
    call_routine(AddPoints2);
    call_routine(JmpTo10_AllocateObject);
    if (!flag(M68K_SR_Z)) return;
    uint32_t a1 = A[1];
    a0 = A[0];
    mv8(a1 + o_id, 0x29);
    mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
    mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
    mv8(a1 + o_mapping_frame, 0);
}

/* loc_2BE9C: waiting to catch again */
static void cooldown(void)
{
    sub_m16(A[2] + 2, 1);
    if (!flag(M68K_SR_N)) return;
    clr16(A[2]);
    if (tst8(A[0] + o_subtype) == 0) return;
    clr16(SlotMachineInUse);
}

/* loc_2BBE8: the cage for the player at a1, its state at a2 */
static void cage(void)
{
    move_w(D(0), m68k_rd16(A[2]));
    move_w(D(0), m68k_rd16(off_2BBF2 + (uint32_t)(int16_t)lo_w(M68K.d[0])));
    uint32_t t = (off_2BBF2 + (uint32_t)(int16_t)lo_w(M68K.d[0])) & 0xFFFFFFu;
    switch (t) {
    case 0x02BBF8: wait_player(); break;
    case 0x02BDF8: hold_player(); break;
    case 0x02BE9C: cooldown(); break;
    default: call_routine(t); break;
    }
}

/* ObjD6_Main */
static void cages(void)
{
    move_w(D(1), 0x23);
    move_w(D(2), 0x10);
    move_w(D(3), 0x11);
    move_w(D(4), m68k_rd16(A[0] + o_x_pos));
    A[2] = A[0] + 0x30;
    A[1] = MainCharacter;
    moveq(D(6), 3);
    uint32_t d1 = M68K.d[1], d2 = M68K.d[2], d3 = M68K.d[3], d4 = M68K.d[4];
    cage();
    M68K.d[1] = d1; M68K.d[2] = d2; M68K.d[3] = d3; M68K.d[4] = d4;
    A[2] = A[0] + 0x34;
    A[1] = Sidekick;
    moveq(D(6), 4);
    cage();
    A[1] = Ani_objD6;
    call_routine(JmpTo10_AnimateSprite);
    jump_routine(JmpTo29_MarkObjGone);
}

void abi_ObjD6(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_routine));
    move_w(D(1), m68k_rd16(ObjD6_Index + (uint32_t)(int16_t)lo_w(M68K.d[0])));
    uint32_t t = (ObjD6_Index + (uint32_t)(int16_t)lo_w(M68K.d[1])) & 0xFFFFFFu;
    switch (t) {
    case 0x02BB7E:                                  /* Init */
        addi_m8(a0 + o_routine, 2);
        mv32(a0 + o_mappings, ObjD6_MapUnc_2BEBC);
        mv16(a0 + o_art_tile, 0x0388);
        call_routine(JmpTo54_Adjust2PArtPointer);
        a0 = A[0];
        mv8(a0 + o_render_flags, 4);
        mv8(a0 + o_width_pixels, 0x18);
        mv8(a0 + o_priority, 1);
        cages();
        break;
    case 0x02BBA6: cages(); break;
    default: jump_routine(t); break;
    }
}
