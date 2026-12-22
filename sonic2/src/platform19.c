/*
 * platform19.c - Sonic 2's object 19: the platforms of Chemical Plant, Oil Ocean and Wing
 * Fortress (s2disasm Obj19; REV01, fixBugs = 0). Init (the art by zone, the width and frame by
 * the subtype's high nibble, types 3 flipped and 7 starting $C0 pixels up), and the platform,
 * moved by its type (the low nibble): across ($40 or $60) or up and down ($80) with the
 * oscillators, waiting to be stood on (3), rising to a stop (4), bobbing for ever (6, 7), and
 * around a circle, each quarter, both ways (8-B, C-F). Displayed or deleted by its range.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 22018-2222A). The original keeps the old x on the stack;
 * a C local here.
 */
#include "objops.h"

#define Oscillating_Data            W(0xFE60)
#define Obj19_Index                 0x022026u
#define Obj19_SubtypeProperties     0x02202Au
#define Obj19_MoveTypes             0x0220FCu
#define Obj19_MapUnc_2222A          0x02222Au
#define JmpTo11_DisplaySprite       0x02228Cu
#define JmpTo20_DeleteObject        0x022292u
#define JmpTo15_Adjust2PArtPointer  0x022298u
#define JmpTo4_PlatformObject       0x02229Eu
#define JmpTo5_ObjectMove           0x0222A4u

enum { o_base_x = 0x30, o_base_y = 0x32 };

/* The oscillator's offset (d0 of d1), turned around when flipped, taken from base into pos */
static void oscillate(uint32_t base, uint32_t pos)
{
    uint32_t a0 = A[0];
    if (btst(m68k_rd8(a0 + o_status), 0)) {
        neg_w(D(0));
        add_w(D(0), M68K.d[1]);
    }
    move_w(D(1), m68k_rd16(a0 + base));
    sub_w(D(1), M68K.d[0]);
    mv16(a0 + pos, lo_w(M68K.d[1]));
}

/* Moving around the height $60 pixels above the base */
static void bob(void)
{
    call_routine(JmpTo5_ObjectMove);
    uint32_t a0 = A[0];
    moveq(D(1), 8);
    move_w(D(0), m68k_rd16(a0 + o_base_y));
    sub_w(D(0), 0x60);
    cmp_w(M68K.d[0], m68k_rd16(a0 + o_y_pos));
    if (f_cs()) neg_w(D(1));
    add_m16(a0 + o_y_vel, lo_w(M68K.d[1]));
}

/* An oscillator's byte centred on 0 */
static void centred(uint32_t *d, uint32_t osc)
{
    move_b(d, m68k_rd8(osc));
    sub_b(d, 0x40);
    ext_w(d);
}

/* Obj19_MoveRoutine7 / 8: around a circle, 8 the other way */
static void circle(bool back)
{
    uint32_t a0 = A[0];
    centred(D(1), Oscillating_Data + 0x38);
    centred(D(2), Oscillating_Data + 0x3C);
    if (btst(M68K.d[0], 2)) {
        neg_w(D(1));
        neg_w(D(2));
    }
    if (btst(M68K.d[0], 1)) {
        neg_w(D(1));
        uint32_t d1 = M68K.d[1];                    /* exg d1,d2 */
        M68K.d[1] = M68K.d[2];
        M68K.d[2] = d1;
    }
    if (back) neg_w(D(1));
    add_w(D(1), m68k_rd16(a0 + o_base_x));
    mv16(a0 + o_x_pos, lo_w(M68K.d[1]));
    add_w(D(2), m68k_rd16(a0 + o_base_y));
    mv16(a0 + o_y_pos, lo_w(M68K.d[2]));
}

/* Obj19_Move */
static void move_platform(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    and_w(D(0), 0x0F);
    add_w(D(0), M68K.d[0]);
    move_w(D(1), m68k_rd16(Obj19_MoveTypes + idx(M68K.d[0])));
    uint32_t t = (Obj19_MoveTypes + idx(M68K.d[1])) & 0xFFFFFFu;
    switch (t) {
    case 0x02211C:
        move_b(D(0), m68k_rd8(Oscillating_Data + 8));
        move_w(D(1), 0x40);
        oscillate(o_base_x, o_x_pos);
        break;
    case 0x022126:
        move_b(D(0), m68k_rd8(Oscillating_Data + 0x0C));
        move_w(D(1), 0x60);
        oscillate(o_base_x, o_x_pos);
        break;
    case 0x022146:
        move_b(D(0), m68k_rd8(Oscillating_Data + 0x1C));
        move_w(D(1), 0x80);
        oscillate(o_base_y, o_y_pos);
        break;
    case 0x022166:                                  /* waiting to be stood on */
        move_b(D(0), m68k_rd8(a0 + o_status));
        and_b(D(0), 0x18);
        if (!f_eq()) addi_m8(a0 + o_subtype, 1);
        break;
    case 0x022176:                                  /* rising to a stop */
        bob();
        if (f_eq()) addi_m8(A[0] + o_subtype, 1);
        break;
    case 0x022196: break;
    case 0x022198: bob(); break;
    case 0x0221B4: circle(false); break;
    case 0x0221EE: circle(true); break;
    default: call_routine(t); break;                /* no other in the table */
    }
}

/* Obj19_Main */
static void platform(void)
{
    uint16_t x = m68k_rd16(A[0] + o_x_pos);
    move_platform();
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(A[0] + o_width_pixels));
    move_w(D(3), 0x11);
    move_w(D(4), x);
    call_routine(JmpTo4_PlatformObject);
    jump_routine(out_of_range(A[0] + o_base_x) ? JmpTo20_DeleteObject : JmpTo11_DisplaySprite);
}

static void init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv32(a0 + o_mappings, Obj19_MapUnc_2222A);
    mv16(a0 + o_art_tile, 0x63A0);
    cmp_m8(Current_Zone, 0x0A);
    if (f_eq()) mv16(a0 + o_art_tile, 0x62F4);
    cmp_m8(Current_Zone, 0x06);
    if (f_eq()) mv16(a0 + o_art_tile, 0xA46D);
    call_routine(JmpTo15_Adjust2PArtPointer);
    a0 = A[0];
    mv8(a0 + o_render_flags, 4);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    lsr_w(D(0), 3);
    and_w(D(0), 0x1E);
    A[2] = Obj19_SubtypeProperties + idx(M68K.d[0]);
    mv8(a0 + o_width_pixels, m68k_rd8(A[2]++));
    mv8(a0 + o_mapping_frame, m68k_rd8(A[2]++));
    mv8(a0 + o_priority, 4);
    mv16(a0 + o_base_x, m68k_rd16(a0 + o_x_pos));
    mv16(a0 + o_base_y, m68k_rd16(a0 + o_y_pos));
    andi_m8(a0 + o_subtype, 0x0F);
    cmp_m8(a0 + o_subtype, 3);
    bool up = f_eq() && btst(m68k_rd8(a0 + o_status), 0);
    if (!up) {
        cmp_m8(a0 + o_subtype, 7);
        up = f_eq();
    }
    if (up) sub_m16(a0 + o_y_pos, 0xC0);
    platform();
}

void abi_Obj19(void)
{
    uint32_t t = indexed(Obj19_Index, A[0] + o_routine);
    switch (t) {
    case 0x022032: init(); break;
    case 0x0220B8: platform(); break;
    default: jump_routine(t); break;
    }
}
