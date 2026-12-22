/*
 * fallingpillar.c - Sonic 2's object 23: Aquatic Ruin's falling pillar (s2disasm Obj23; REV01).
 * Init (its lower piece, a second object), solid; the lower piece shakes when a player comes
 * within $80 pixels, then falls to the floor.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 2588C-259E6).
 */
#include "objops.h"

#define Obj23_Index             0x02589Au
#define off_25956               0x025956u
#define byte_259B0              0x0259B0u
#define Obj23_MapUnc_259E6      0x0259E6u

enum { o_base_x = 0x30, o_floor_y = 0x32, o_shake = 0x34 };

/* loc_2596E: the player at p near it */
static void near_player(uint32_t p)
{
    A[1] = p;
    move_w(D(0), m68k_rd16(A[0] + o_x_pos));
    sub_w(D(0), m68k_rd16(p + o_x_pos));
    if (f_cs()) neg_w(D(0));
    cmp_w(M68K.d[0], 0x80);
    if (!f_cs()) return;
    mv8(A[0] + o_routine_secondary, 4);
    mv16(A[0] + o_shake, 8);
}

static void shake(void)
{
    uint32_t a0 = A[0];
    move_w(D(0), m68k_rd16(a0 + o_shake));
    sub_w(D(0), 1);
    if (f_cs()) {
        addi_m8(a0 + o_routine_secondary, 2);
        return;
    }
    mv16(a0 + o_shake, lo_w(M68K.d[0]));
    move_b(D(0), m68k_rd8(byte_259B0 + idx(M68K.d[0])));
    ext_w(D(0));
    add_w(D(0), m68k_rd16(a0 + o_base_x));
    mv16(a0 + o_x_pos, lo_w(M68K.d[0]));
}

static void fall(void)
{
    call_routine(S2_ObjectMove);
    add_m16(A[0] + o_y_vel, 0x38);
    call_routine(S2_ObjCheckFloorDist);
    tst_w(M68K.d[1]);
    if (!f_mi()) return;
    uint32_t a0 = A[0];
    add_m16(a0 + o_y_pos, lo_w(M68K.d[1]));
    clr16(a0 + o_y_vel);
    mv16(a0 + o_floor_y, m68k_rd16(a0 + o_y_pos));
    mv8(a0 + o_mapping_frame, 2);
    clr8(a0 + o_routine_secondary);
}

static void pillar(void)
{
    uint16_t x = m68k_rd16(A[0] + o_x_pos);
    ccr_logic(x, 16);
    uint32_t t = indexed(off_25956, A[0] + o_routine_secondary);
    switch (t) {
    case 0x02598C: break;
    case 0x02595E:
        if (tst16(Debug_placement_mode) == 0) {
            near_player(MainCharacter);
            near_player(Sidekick);
        }
        break;
    case 0x02598E: shake(); break;
    case 0x0259B8: fall(); break;
    default: call_routine(t); break;
    }
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(A[0] + o_width_pixels));
    add_w(D(1), 0x0B);
    moveq(D(2), 0);
    move_b(D(2), m68k_rd8(A[0] + o_y_radius));
    move_w(D(3), M68K.d[2]);
    add_w(D(3), 1);
    move_w(D(4), x);
    call_routine(S2_SolidObject);
    jump_routine(S2_MarkObjGone);
}

static void init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv32(a0 + o_mappings, Obj23_MapUnc_259E6);
    mv16(a0 + o_art_tile, 0x2000);
    call_routine(Adjust2PArtPointer);
    a0 = A[0];
    ori_m8(a0 + o_render_flags, 4);
    mv8(a0 + o_width_pixels, 0x10);
    mv8(a0 + o_y_radius, 0x20);
    mv8(a0 + o_priority, 4);
    call_routine(S2_AllocateObjectAfterCurrent);
    if (f_eq()) {
        a0 = A[0];
        uint32_t a1 = A[1];
        mv8(a1 + o_id, m68k_rd8(a0 + o_id));
        addi_m8(a1 + o_routine, 2);
        addi_m8(a1 + o_routine_secondary, 2);
        mv32(a1 + o_mappings, m68k_rd32(a0 + o_mappings));
        mv16(a1 + o_art_tile, m68k_rd16(a0 + o_art_tile));
        mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
        mv16(a1 + o_base_x, m68k_rd16(a0 + o_x_pos));
        mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
        add_m16(a1 + o_y_pos, 0x30);
        mv8(a1 + o_render_flags, m68k_rd8(a0 + o_render_flags));
        mv8(a1 + o_width_pixels, 0x10);
        mv8(a1 + o_y_radius, 0x10);
        mv8(a1 + o_priority, 4);
        mv8(a1 + o_mapping_frame, 1);
    }
    pillar();
}

void abi_Obj23(void)
{
    uint32_t t = indexed(Obj23_Index, A[0] + o_routine);
    switch (t) {
    case 0x02589E: init(); break;
    case 0x025922: pillar(); break;
    default: jump_routine(t); break;
    }
}
