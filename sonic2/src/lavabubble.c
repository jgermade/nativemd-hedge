/*
 * lavabubble.c - Sonic 2's object 20: Hill Top's lava bubbles, which burst in two flames that
 * burn along the ground (s2disasm Obj20; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 22FF8-23236).
 */
#include "objops.h"

#define Obj20_Index             0x023006u
#define Ani_obj20               0x023236u
#define Obj20_MapUnc_23254      0x023254u
#define Obj20_MapUnc_23294      0x023294u
#define Camera_Max_Y_pos        W(0xEECE)

enum { o_y_home = 0x30, o_time = 0x32, o_period = 0x34, o_spreads = 0x36 };

static void finish(void)
{
    animate(Ani_obj20);
    jump_routine(S2_MarkObjGone);
}

static void init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv8(a0 + o_y_radius, 8);
    mv8(a0 + o_x_radius, 8);
    mv32(a0 + o_mappings, Obj20_MapUnc_23254);
    mv16(a0 + o_art_tile, 0x8416);
    call_routine(Adjust2PArtPointer);
    ori_m8(a0 + o_render_flags, 4);
    mv8(a0 + o_priority, 3);
    mv8(a0 + o_width_pixels, 8);
    mv16(a0 + o_y_home, m68k_rd16(a0 + o_y_pos));
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    lsl_w(D(0), 3);
    and_w(D(0), 0x780);
    neg_w(D(0));
    mv16(a0 + o_x_vel, lo_w(M68K.d[0]));
    mv16(a0 + o_y_vel, lo_w(M68K.d[0]));
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    and_w(D(0), 0x0F);
    lsl_w(D(0), 4);
    mv16(a0 + o_time, lo_w(M68K.d[0]));
    mv16(a0 + o_period, lo_w(M68K.d[0]));
}

static void init_flame(void)
{
    uint32_t a0 = A[0], a1 = A[1];
    mv8(a1 + o_id, 0x20);
    mv8(a1 + o_routine, 8);
    mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
    mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
    mv16(a1 + o_x_vel, m68k_rd16(a0 + o_x_vel));
    mv16(a1 + o_y_vel, m68k_rd16(a0 + o_y_vel));
    mv8(a1 + o_y_radius, 8);
    mv8(a1 + o_x_radius, 8);
    mv32(a1 + o_mappings, m68k_rd32(a0 + o_mappings));
    mv16(a1 + o_art_tile, m68k_rd16(a0 + o_art_tile));
    ori_m8(a1 + o_render_flags, 4);
    mv8(a1 + o_priority, 3);
    mv8(a1 + o_width_pixels, 8);
    mv8(a1 + o_collision_flags, 0x8B);
    mv16(a1 + o_y_home, m68k_rd16(a1 + o_y_pos));
}

static void burst(void)
{
    uint32_t a0 = A[0];
    cmp_m8(a0 + o_anim_frame_duration, 5);
    if (!f_eq()) return;
    call_routine(S2_AllocateObjectAfterCurrent);
    if (f_eq()) {
        init_flame();
        call_routine(S2_AllocateObjectAfterCurrent);
        if (f_eq()) {
            init_flame();
            neg_m16(A[1] + o_x_vel);
            bset_m8(A[1] + o_render_flags, 0);
        }
    }
    move_w(D(0), 0xAE);
    call_routine(S2_PlaySound);
    addi_m8(a0 + o_routine, 2);
}

/* A flame in the air, to the ground */
static void fly(void)
{
    uint32_t a0 = A[0];
    subi_m8(a0 + o_anim_frame_duration, 1);
    if (f_mi()) {
        mv8(a0 + o_anim_frame_duration, 7);
        addi_m8(a0 + o_mapping_frame, 1);
        andi_m8(a0 + o_mapping_frame, 1);
    }
    call_routine(S2_ObjectMove);
    add_m16(a0 + o_y_vel, 0x18);
    move_w(D(0), m68k_rd16(Camera_Max_Y_pos));
    add_w(D(0), 0xE0);
    cmp_w(M68K.d[0], m68k_rd16(a0 + o_y_pos));
    if (f_cs()) {
        jump_routine(S2_DeleteObject);
        return;
    }
    bclr_m8(a0 + o_render_flags, 1);
    tst16(a0 + o_y_vel);
    if (!f_mi()) {
        bset_m8(a0 + o_render_flags, 1);
        call_routine(S2_ObjCheckFloorDist);
        tst_w(M68K.d[1]);
        if (f_mi()) {
            add_m16(a0 + o_y_pos, lo_w(M68K.d[1]));
            addi_m8(a0 + o_routine, 2);
            mv8(a0 + o_anim, 2);
            mv8(a0 + o_mapping_frame, 4);
            mv16(a0 + o_y_vel, 0);
            mv32(a0 + o_mappings, Obj20_MapUnc_23294);
            mv16(a0 + o_art_tile, 0x839E);
            call_routine(Adjust2PArtPointer);
            mv8(a0 + o_mapping_frame, 0);
            mv16(a0 + o_time, 9);
            mv8(a0 + o_spreads, 3);
        }
    }
    jump_routine(S2_MarkObjGone);
}

/* On the ground: another 14 pixels further, three times */
static void spread(void)
{
    uint32_t a0 = A[0];
    sub_m16(a0 + o_time, 1);
    if (!f_mi()) return;
    mv16(a0 + o_time, 0x7F);
    subi_m8(a0 + o_spreads, 1);
    if (f_mi()) return;
    call_routine(S2_AllocateObjectAfterCurrent);
    if (!f_eq()) return;
    uint32_t a1 = A[1];
    moveq(D(0), 0);
    move_w(D(1), 0x0F);
    do {
        mv32(a1 + idx(M68K.d[0]), m68k_rd32(a0 + idx(M68K.d[0])));
        add_w(D(0), 4);
    } while (dbra(D(1)));
    mv16(a1 + o_time, 9);
    mv16(a1 + o_anim, 0x200);
    move_w(D(0), 0x0E);
    tst16(a1 + o_x_vel);
    if (f_mi()) neg_w(D(0));
    add_m16(a1 + o_x_pos, lo_w(M68K.d[0]));
    call_routine(S2_FireCheckFloorDist);
    A[1] = a1;
    add_m16(a1 + o_y_pos, lo_w(M68K.d[1]));
}

void abi_Obj20(void)
{
    uint32_t t = indexed(Obj20_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x023014: init(); finish(); break;
    case 0x023076: finish(); break;
    case 0x023084: burst(); finish(); break;
    case 0x02311E:
        sub_m16(a0 + o_time, 1);
        if (f_mi()) {
            mv16(a0 + o_time, m68k_rd16(a0 + o_period));
            mv8(a0 + o_routine, 2);
            mv16(a0 + o_anim, 1);
        }
        finish();
        break;
    case 0x023144: fly(); break;
    case 0x0231D2: spread(); finish(); break;
    case 0x023232: jump_routine(S2_DeleteObject); break;
    default: jump_routine(t); break;
    }
}
