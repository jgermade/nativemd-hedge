/*
 * crackerclaw.c - Sonic 2's object A0: the pieces of Shellcracker's claw (s2disasm ObjA0;
 * REV01, fixBugs = 0). Init (the sub-object data, the parent's flip, the claw's own frame and
 * offset for the tip, the wait by its place in the arm), and the piece: while the parent
 * Shellcracker lives, it waits, shoots out ($400 a frame, the reach by its place), pauses 8
 * frames, comes back, and is deleted (the tip resetting the parent's frame and letting it walk
 * again); once the parent is gone it falls for $40 frames and is deleted.
 *
 * Every register and flag as the original leaves them. The return address the original drops
 * (addq.w #4,a7) when the claw is back is a return to the caller here, which then deletes
 * the piece. Every address and immediate checked against the ROM's bytes
 * (nmd-disasm 3815C-38292; loc_38292, Obj9F's claw loader, is Obj9F's).
 */
#include "sonic2.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A    M68K.a

#define ObjA0_Index             0x03816Au
#define byte_381A4              0x0381A4u
#define off_381C8               0x0381C8u
#define byte_38222              0x038222u
#define LoadSubObject           0x0365F4u
#define JmpTo65_DeleteObject    0x03EA48u
#define JmpTo39_MarkObjGone     0x03EA54u
#define JmpTo8_ObjectMoveAndFall 0x03EABAu
#define JmpTo26_ObjectMove      0x03EAC0u

enum { o_id = 0x00, o_render_flags = 0x01, o_x_pos = 0x08, o_y_pos = 0x0C, o_x_vel = 0x10,
       o_mapping_frame = 0x1A, o_routine = 0x24, o_routine_secondary = 0x25, o_timer = 0x2A,
       o_timer2 = 0x2B, o_parent = 0x2C, o_place = 0x2E };

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static void mv8(uint32_t a, uint8_t v)   { m68k_wr8(a, v);  ccr_logic(v, 8); }
static void mv16(uint32_t a, uint16_t v) { m68k_wr16(a, v); ccr_logic(v, 16); }
static uint16_t tst16(uint32_t a) { uint16_t v = m68k_rd16(a); ccr_logic(v, 16); return v; }
static void movea_w(int n, uint16_t v) { A[n] = (uint32_t)(int32_t)(int16_t)v; }

/* subq.b #1 at a; beq / bmi: the count is out */
static bool count_out(uint32_t a)
{
    subi_m8(a, 1);
    return flag(M68K_SR_Z) || flag(M68K_SR_N);
}

/* loc_381E0: waiting to shoot out */
static void wait_shoot(void)
{
    uint32_t a0 = A[0];
    if (!count_out(a0 + o_timer)) return;
    addi_m8(a0 + o_routine_secondary, 2);
    move_w(D(0), m68k_rd16(a0 + o_place));
    cmp_w(M68K.d[0], 0x0E);
    if (!flag(M68K_SR_C)) { mv16(a0 + o_timer, 0x0B); return; }
    move_w(D(2), 0xFC00);
    if (btst(m68k_rd8(a0 + o_render_flags), 0)) neg_w(D(2));
    mv16(a0 + o_x_vel, lo_w(M68K.d[2]));
    lsr_w(D(0), 1);
    move_b(D(1), m68k_rd8(byte_38222 + (uint32_t)(int16_t)lo_w(M68K.d[0])));
    mv8(a0 + o_timer, lo_b(M68K.d[1]));
    mv8(a0 + o_timer2, lo_b(M68K.d[1]));
}

/* loc_3822A: shooting out */
static void shoot(void)
{
    call_routine(JmpTo26_ObjectMove);
    uint32_t a0 = A[0];
    if (!count_out(a0 + o_timer)) return;
    addi_m8(a0 + o_routine_secondary, 2);
    mv8(a0 + o_timer, 8);
}

/* loc_38244: the pause at full reach */
static void pause_out(void)
{
    uint32_t a0 = A[0];
    if (!count_out(a0 + o_timer)) return;
    addi_m8(a0 + o_routine_secondary, 2);
    neg_m16(a0 + o_x_vel);
}

/* loc_38258: coming back; true once back (the original drops its return address) */
static bool come_back(void)
{
    call_routine(JmpTo26_ObjectMove);
    uint32_t a0 = A[0];
    if (!count_out(a0 + o_timer2)) return false;
    if (tst16(a0 + o_place) == 0) {
        movea_w(1, m68k_rd16(a0 + o_parent));
        mv8(A[1] + o_mapping_frame, 0);
        m68k_wr8(A[1] + o_parent, 0xFF);
    }
    return true;
}

/* loc_381AC */
static void claw(void)
{
    uint32_t a0 = A[0];
    movea_w(1, m68k_rd16(a0 + o_parent));
    ccr_cmp(m68k_rd8(A[1] + o_id), 0x9F, 8);
    if (!flag(M68K_SR_Z)) {                         /* the parent is gone: fall */
        mv8(a0 + o_routine, 4);
        mv16(a0 + o_timer, 0x40);
        jump_routine(JmpTo39_MarkObjGone);
        return;
    }
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_routine_secondary));
    move_w(D(1), m68k_rd16(off_381C8 + (uint32_t)(int16_t)lo_w(M68K.d[0])));
    uint32_t t = (off_381C8 + (uint32_t)(int16_t)lo_w(M68K.d[1])) & 0xFFFFFFu;
    switch (t) {
    case 0x0381E0: wait_shoot(); break;
    case 0x03822A: shoot(); break;
    case 0x038244: pause_out(); break;
    case 0x038258:
        if (come_back()) { jump_routine(JmpTo65_DeleteObject); return; }
        break;
    default: call_routine(t); break;
    }
    jump_routine(JmpTo39_MarkObjGone);
}

void abi_ObjA0(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_routine));
    move_w(D(1), m68k_rd16(ObjA0_Index + (uint32_t)(int16_t)lo_w(M68K.d[0])));
    uint32_t t = (ObjA0_Index + (uint32_t)(int16_t)lo_w(M68K.d[1])) & 0xFFFFFFu;
    switch (t) {
    case 0x038170:                                  /* Init */
        call_routine(LoadSubObject);
        a0 = A[0];
        movea_w(1, m68k_rd16(a0 + o_parent));
        move_b(D(0), m68k_rd8(A[1] + o_render_flags));
        and_b(D(0), 1);
        ori_m8(a0 + o_render_flags, lo_b(M68K.d[0]));
        move_w(D(0), m68k_rd16(a0 + o_place));
        if (!flag(M68K_SR_Z)) {
            mv8(a0 + o_mapping_frame, 4);
            add_m16(a0 + o_x_pos, 6);
            add_m16(a0 + o_y_pos, 6);
        }
        lsr_w(D(0), 1);
        mv8(a0 + o_timer, m68k_rd8(byte_381A4 + (uint32_t)(int16_t)lo_w(M68K.d[0])));
        jump_routine(JmpTo39_MarkObjGone);
        break;
    case 0x0381AC: claw(); break;
    case 0x038280:                                  /* falling */
        call_routine(JmpTo8_ObjectMoveAndFall);
        a0 = A[0];
        sub_m16(a0 + o_timer, 1);
        if (flag(M68K_SR_N)) { jump_routine(JmpTo65_DeleteObject); return; }
        jump_routine(JmpTo39_MarkObjGone);
        break;
    default: jump_routine(t); break;
    }
}
