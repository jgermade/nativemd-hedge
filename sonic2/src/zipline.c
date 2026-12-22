/*
 * zipline.c - Sonic 2's object 16: Hill Top's diagonal lift (s2disasm Obj16; REV01). Init,
 * waiting for a player to stand on it, sliding down its line (as far as its subtype), then
 * falling: at the level's bottom the players are off it and it goes away.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 21DAC-21F14).
 */
#include "objops.h"

#define Obj16_Index             0x021DBAu
#define Obj16_Modes             0x021E3Au
#define Obj16_MapUnc_21F14      0x021F14u
#define Camera_Max_Y_pos        W(0xEECE)

enum { o_base_x = 0x30, o_base_y = 0x32, o_left = 0x34 };

static void wait(void)
{
    uint32_t a0 = A[0];
    move_b(D(0), m68k_rd8(a0 + o_status));
    and_b(D(0), 0x18);
    if (f_eq()) return;
    addi_m8(a0 + o_routine_secondary, 2);
    mv16(a0 + o_x_vel, 0x200);
    if (btst(m68k_rd8(a0 + o_status), 0)) neg_m16(a0 + o_x_vel);
    mv16(a0 + o_y_vel, 0x100);
}

static void slide(void)
{
    move_w(D(0), m68k_rd16(Level_frame_counter));
    and_w(D(0), 0x0F);
    if (f_eq()) {
        move_w(D(0), 0xE4);
        call_routine(S2_PlaySound);
    }
    call_routine(S2_ObjectMove);
    uint32_t a0 = A[0];
    sub_m16(a0 + o_left, 1);
    if (!f_eq()) return;
    addi_m8(a0 + o_routine_secondary, 2);
    mv8(a0 + o_mapping_frame, 2);
    mv16(a0 + o_x_vel, 0);
    mv16(a0 + o_y_vel, 0);
    call_routine(S2_AllocateObjectAfterCurrent);
    if (!f_eq()) return;
    a0 = A[0];
    uint32_t a1 = A[1];
    mv8(a1 + o_id, 0x1C);
    mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
    mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
    mv8(a1 + o_render_flags, m68k_rd8(a0 + o_render_flags));
    mv8(a1 + o_subtype, 6);
}

/* The player at p off it */
static void drop(uint32_t p, unsigned bit)
{
    if (!bclr_m8(A[0] + o_status, bit)) return;
    bclr_m8(p + o_status, 3);
    bset_m8(p + o_status, 1);
}

static void fall(void)
{
    call_routine(S2_ObjectMove);
    uint32_t a0 = A[0];
    add_m16(a0 + o_y_vel, 0x38);
    move_w(D(0), m68k_rd16(Camera_Max_Y_pos));
    add_w(D(0), 0xE0);
    cmp_w(M68K.d[0], m68k_rd16(a0 + o_y_pos));
    if (!f_cs()) return;
    move_b(D(0), m68k_rd8(a0 + o_status));
    and_b(D(0), 0x18);
    if (!f_eq()) {
        drop(MainCharacter, 3);
        drop(Sidekick, 4);
    }
    mv16(a0 + o_x_pos, 0x4000);
}

static void lift(void)
{
    uint16_t x = m68k_rd16(A[0] + o_x_pos);
    uint32_t t = indexed(Obj16_Modes, A[0] + o_routine_secondary);
    switch (t) {
    case 0x021E40: wait(); break;
    case 0x021E68: slide(); break;
    case 0x021EC2: fall(); break;
    default: call_routine(t); break;
    }
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(A[0] + o_width_pixels));
    move_w(D(3), 0xFFD8);
    move_w(D(4), x);
    call_routine(S2_PlatformObject);
    jump_routine(S2_MarkObjGone);
}

static void init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv32(a0 + o_mappings, Obj16_MapUnc_21F14);
    mv16(a0 + o_art_tile, 0x43E6);
    call_routine(Adjust2PArtPointer);
    a0 = A[0];
    ori_m8(a0 + o_render_flags, 4);
    mv8(a0 + o_width_pixels, 0x20);
    mv8(a0 + o_mapping_frame, 0);
    mv8(a0 + o_priority, 1);
    mv16(a0 + o_base_x, m68k_rd16(a0 + o_x_pos));
    mv16(a0 + o_base_y, m68k_rd16(a0 + o_y_pos));
    mv8(a0 + o_y_radius, 0x40);
    bset_m8(a0 + o_render_flags, 4);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    lsl_w(D(0), 3);
    mv16(a0 + o_left, lo_w(M68K.d[0]));
    lift();
}

void abi_Obj16(void)
{
    uint32_t t = indexed(Obj16_Index, A[0] + o_routine);
    switch (t) {
    case 0x021DBE: init(); break;
    case 0x021E10: lift(); break;
    default: jump_routine(t); break;
    }
}
