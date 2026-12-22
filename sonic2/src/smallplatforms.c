/*
 * smallplatforms.c - Sonic 2's objects 0B, 0C, 12, 3B and 31: Chemical Plant's platforms that
 * tip over and that float (unused), Hidden Palace's emerald, a rock (Green Hill's, unused)
 * and the invisible blocks that hurt (s2disasm; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 2009C-2018C, 20210-202FA, 2031C-20382, 15CC8-15D2E,
 * 20DEC-20E6C).
 */
#include "objops.h"

#define Obj0B_Index             0x0200AAu
#define Ani_obj0B               0x02018Cu
#define Obj0B_MapUnc_201A0      0x0201A0u
#define Obj0C_Index             0x02021Eu
#define Obj0C_MapUnc_202FA      0x0202FAu
#define Obj12_Index             0x02032Au
#define Obj12_MapUnc_20382      0x020382u
#define Obj3B_Index             0x015CD6u
#define Obj3B_MapUnc_15D2E      0x015D2Eu
#define Obj31_Index             0x020DFAu
#define Obj31_CollisionFlagsBySubtype 0x020DFEu
#define Obj31_MapUnc_20E6C      0x020E6Cu
#define Obj31_MapUnc_20E74      0x020E74u

enum { o_time = 0x30, o_period = 0x32, o_phase = 0x36, o_y_home = 0x3A, o_float = 0x3C, o_dip = 0x3D,
       o_dips_left = 0x3E, o_dips = 0x3F };

static void init(uint32_t mappings, uint16_t tile, uint8_t width)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv32(a0 + o_mappings, mappings);
    mv16(a0 + o_art_tile, tile);
    call_routine(Adjust2PArtPointer);
    ori_m8(a0 + o_render_flags, 4);
    mv8(a0 + o_width_pixels, width);
    mv8(a0 + o_priority, 4);
}

/* The subtype's high digit, in sixteens of frames */
static void read_period(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    and_w(D(0), 0xF0);
    add_w(D(0), 0x10);
    move_w(D(1), M68K.d[0]);
    sub_w(D(0), 1);
    mv16(a0 + o_time, lo_w(M68K.d[0]));
    mv16(a0 + o_period, lo_w(M68K.d[0]));
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    and_w(D(0), 0x0F);
}

/* A player off it */
static void drop(unsigned bit, uint32_t player)
{
    if (!bclr_m8(A[0] + o_status, bit)) return;
    bclr_m8(player + o_status, 3);
    bset_m8(player + o_status, 1);
}

static void tip(void)
{
    uint32_t a0 = A[0];
    if (tst8(a0 + o_mapping_frame) == 0) {
        moveq(D(1), 0);
        move_b(D(1), m68k_rd8(a0 + o_width_pixels));
        moveq(D(3), 0x11);
        move_w(D(4), m68k_rd16(a0 + o_x_pos));
        call_routine(S2_PlatformObject);
    } else {
        move_b(D(0), m68k_rd8(a0 + o_status));
        and_b(D(0), 0x18);
        if (!f_eq()) {
            drop(3, MainCharacter);
            drop(4, Sidekick);
        }
    }
    jump_routine(S2_MarkObjGone);
}

static void tipping(void)
{
    uint32_t a0 = A[0];
    sub_m16(a0 + o_time, 1);
    if (f_mi()) {
        mv16(a0 + o_time, 0x7F);
        if (tst8(a0 + o_anim) != 0) mv16(a0 + o_time, m68k_rd16(a0 + o_period));
        bchg_m8(a0 + o_anim, 0);
    }
    animate(Ani_obj0B);
    tip();
}

void abi_Obj0B(void)
{
    uint32_t t = indexed(Obj0B_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x0200B0:
        init(Obj0B_MapUnc_201A0, 0xE3B0, 0x10);
        read_period();
        add_w(D(0), 1);
        lsl_w(D(0), 4);
        mv8(a0 + o_phase, lo_b(M68K.d[0]));
        /* fall through */
    case 0x020104:                                  /* until its turn */
        move_b(D(0), m68k_rd8(Vint_runcount_low));
        add_b(D(0), m68k_rd8(a0 + o_phase));
        if (!f_eq()) {
            tip();
            break;
        }
        addi_m8(a0 + o_routine, 2);
        /* fall through */
    case 0x020112: tipping(); break;
    default: jump_routine(t); break;
    }
}

/* Its height: floating, now and then dipping */
static void float_about(void)
{
    uint32_t a0 = A[0];
    move_b(D(0), m68k_rd8(a0 + o_float));
    if (f_eq()) {
        move_w(D(1), m68k_rd16(Vint_runcount_low - 1));
        and_w(D(1), 0x3FF);
        if (f_eq()) {
            mv8(a0 + o_dip, 1);
            addi_m8(a0 + o_float, 1);
        }
    } else {
        cmp_b(M68K.d[0], 0x80);
        if (f_eq()) {
            move_b(D(1), m68k_rd8(a0 + o_dip));
            bool dips = !f_eq();
            if (!dips) {
                subi_m8(a0 + o_dips_left, 1);
                if (f_mi()) mv8(a0 + o_dips_left, m68k_rd8(a0 + o_dips));
                else dips = true;
            }
            if (dips) {
                addi_m8(a0 + o_dip, 1);
                move_b(D(0), M68K.d[1]);
                call_routine(S2_CalcSine);
                add_w(D(0), 8);
                asr_w(D(0), 6);
                sub_w(D(0), 0x10);
                add_w(D(0), m68k_rd16(a0 + o_y_home));
                mv16(a0 + o_y_pos, lo_w(M68K.d[0]));
                return;
            }
        }
        addi_m8(a0 + o_float, 1);
    }
    call_routine(S2_CalcSine);
    add_w(D(1), 8);
    asr_w(D(1), 4);
    add_w(D(1), m68k_rd16(a0 + o_y_home));
    mv16(a0 + o_y_pos, lo_w(M68K.d[1]));
}

void abi_Obj0C(void)
{
    uint32_t t = indexed(Obj0C_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x020222:
        init(Obj0C_MapUnc_202FA, 0xE418, 0x10);
        move_w(D(0), m68k_rd16(a0 + o_y_pos));
        sub_w(D(0), 0x10);
        mv16(a0 + o_y_home, lo_w(M68K.d[0]));
        read_period();
        mv8(a0 + o_dips_left, lo_b(M68K.d[0]));
        mv8(a0 + o_dips, lo_b(M68K.d[0]));
        /* fall through */
    case 0x020282:
        float_about();
        moveq(D(1), 0);
        move_b(D(1), m68k_rd8(a0 + o_width_pixels));
        moveq(D(3), 9);
        move_w(D(4), m68k_rd16(a0 + o_x_pos));
        call_routine(S2_PlatformObject);
        jump_routine(S2_MarkObjGone);
        break;
    default: jump_routine(t); break;
    }
}

/* A solid block, its first routine's fields */
static void block(uint32_t mappings, uint16_t tile, uint8_t width)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv32(a0 + o_mappings, mappings);
    mv16(a0 + o_art_tile, tile);
    call_routine(Adjust2PArtPointer);
    mv8(a0 + o_render_flags, 4);
    mv8(a0 + o_width_pixels, width);
    mv8(a0 + o_priority, 4);
}

static void solid(uint16_t width)
{
    move_w(D(1), width);
    move_w(D(2), 0x10);
    move_w(D(3), 0x10);
    move_w(D(4), m68k_rd16(A[0] + o_x_pos));
    call_routine(S2_SolidObject);
    display_in_range(A[0] + o_x_pos);
}

void abi_Obj12(void)
{
    uint32_t t = indexed(Obj12_Index, A[0] + o_routine);
    switch (t) {
    case 0x02032E: block(Obj12_MapUnc_20382, 0x6392, 0x20); /* fall through */
    case 0x020356: solid(0x20); break;
    default: jump_routine(t); break;
    }
}

void abi_Obj3B(void)
{
    uint32_t t = indexed(Obj3B_Index, A[0] + o_routine);
    switch (t) {
    case 0x015CDA: block(Obj3B_MapUnc_15D2E, 0x66C0, 0x13); /* fall through */
    case 0x015D02: solid(0x1B); break;
    default: jump_routine(t); break;
    }
}

void abi_Obj31(void)
{
    uint32_t t = indexed(Obj31_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x020E02:
        addi_m8(a0 + o_routine, 2);
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + o_subtype));
        mv8(a0 + o_collision_flags, m68k_rd8(Obj31_CollisionFlagsBySubtype + idx(M68K.d[0])));
        mv32(a0 + o_mappings, Obj31_MapUnc_20E6C);
        if (tst16(Debug_placement_mode) != 0) mv32(a0 + o_mappings, Obj31_MapUnc_20E74);
        mv16(a0 + o_art_tile, 0x8680);
        mv8(a0 + o_render_flags, 0x84);
        mv8(a0 + o_width_pixels, 0x80);
        mv8(a0 + o_priority, 4);
        mv8(a0 + o_mapping_frame, m68k_rd8(a0 + o_subtype));
        /* fall through */
    case 0x020E46:
        if (tst16(Two_player_mode) == 0 && out_of_range(a0 + o_x_pos)) {
            jump_routine(S2_DeleteObject);
            break;
        }
        if (tst16(Debug_placement_mode) != 0) jump_routine(S2_DisplaySprite);
        break;
    default: jump_routine(t); break;
    }
}
