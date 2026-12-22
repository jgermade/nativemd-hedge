/*
 * segalogo.c - Sonic 2's objects B0 and B1: Sonic running across the "SEGA" screen, the
 * letters appearing behind him, and the sprites that hide the trademark (s2disasm ObjB0 /
 * ObjB1), with the screen's part of the VBlank (SegaScr_VInt) and Scale_2x, which makes
 * Sonic's tiles twice as large; REV01.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 3A1DC-3A49E, 3A68A-3A78F, 3E89E-3EA1C).
 */
#include "objops.h"

#define ObjB0_Index             0x03A1EAu
#define off_3A294               0x03A294u
#define SonicRunningSpriteScaleData 0x03A2A4u
#define ObjB1_Index             0x03A406u
#define Scale_2x                0x03E89Eu
#define word_3A49E              0x03A49Eu
#define word_3A514              0x03A514u
#define Ani_objB0               0x03A59Eu
#define SegaScr_VInt_Index      0x03A69Eu
#define ObjB1_Streak_fade_to_right 0x03A74Cu
#define ObjB1_Streak_fade_to_left  0x03A75Cu
#define Streak_Horizontal_offsets  0x03A76Cu
#define ArtUnc_Sonic            0x050000u
#define Horiz_Scroll_Buf        W(0xE000)
#define SegaScr_PalDone_Flag    W(0xF660)
#define SegaScr_VInt_Subrout    W(0xF662)
#define DMA_data_thunk          W(0xF640)
#define VDP_data_port           0xC00000u
#define VDP_control_port        0xC00004u

enum { o_y_pixel = 0x0A, o_timer = 0x2A, o_wait = 0x2C, o_column = 0x2D };

/* Scale_2x_LeftPixels / _RightPixels (and 2): four pixels to eight, on two lines, twice */
static void scale_pixels(uint32_t *to)
{
    for (unsigned i = 0; i < 2; i++) {
        move_b(D(2), m68k_rd8(A[1]));
        A[1] += 1;
        move_b(D(3), M68K.d[2]);
        and_b(D(2), 0xF0);
        move_b(D(4), M68K.d[2]);
        lsr_b(D(4), 4);
        or_b(D(4), M68K.d[2]);
        mv8(*to, lo_b(M68K.d[4]));
        *to += 1;
        mv8(*to + 3, lo_b(M68K.d[4]));
        and_b(D(3), 0x0F);
        move_b(D(4), M68K.d[3]);
        lsl_b(D(4), 4);
        or_b(D(4), M68K.d[3]);
        mv8(*to, lo_b(M68K.d[4]));
        *to += 1;
        mv8(*to + 3, lo_b(M68K.d[4]));
    }
}

/* Scale2x_SingleTile / _SingleTile2: d5 + 1 tiles, each to two columns of two tiles */
static void scale_tiles(uint32_t *left, uint32_t *right)
{
    do {
        moveq(D(6), 7);
        do {
            scale_pixels(left);
            *left += 4;
            scale_pixels(right);
            *right += 4;
        } while (dbra(D(6)));
    } while (dbra(D(5)));
}

/* loc_3E8CA: two columns of the piece */
static void scale_columns(void)
{
    A[4] = A[2];
    swap_l(D(2));
    A[3] = A[2] + idx(M68K.d[2]);
    swap_l(D(2));
    move_w(D(5), M68K.d[1]);
    and_w(D(5), 1);
    scale_tiles(&A[2], &A[3]);
    if (btst(M68K.d[1], 1)) {
        swap_l(D(2));
        move_w(D(4), M68K.d[2]);
        swap_l(D(2));
        add_w(D(4), M68K.d[4]);
        move_w(D(3), M68K.d[0]);
        and_w(D(3), 1);
        if (lo_w(M68K.d[3]) != 0) {
            lsl_w(D(4), 1);
        } else {
            tst_w(M68K.d[4]);
        }
        A[4] += idx(M68K.d[4]);
        move_w(D(5), M68K.d[1]);
        lsr_w(D(5), 1);
        swap_l(D(3));
        A[5] = A[4] + idx(M68K.d[3]);
        swap_l(D(3));
        scale_tiles(&A[4], &A[5]);
    }
    if (!btst(M68K.d[0], 0) && !btst(M68K.d[0], 1)) return;
    swap_l(D(2));
    A[2] += idx(M68K.d[2]);
    A[3] = A[2] + idx(M68K.d[2]);
    swap_l(D(2));
    move_w(D(5), M68K.d[1]);
    and_w(D(5), 1);
    scale_tiles(&A[2], &A[3]);
    if (!btst(M68K.d[1], 1)) return;
    move_w(D(5), M68K.d[1]);
    lsr_w(D(5), 1);
    swap_l(D(3));
    A[4] += idx(M68K.d[3]);
    A[5] = A[4] + idx(M68K.d[3]);
    swap_l(D(3));
    scale_tiles(&A[4], &A[5]);
}

/* Scale_2x: the piece of tiles at a1, d0 + 1 wide and d1 + 1 high, to a2 */
void abi_Scale_2x(void)
{
    move_w(D(2), M68K.d[1]);
    and_w(D(2), 1);
    add_w(D(2), 1);
    lsl_w(D(2), 6);
    swap_l(D(2));
    move_w(D(3), M68K.d[1]);
    lsr_w(D(3), 1);
    add_w(D(3), 1);
    lsl_w(D(3), 6);
    swap_l(D(3));
    scale_columns();
    if (!btst(M68K.d[0], 1)) return;
    if (!btst(M68K.d[1], 1)) A[5] = A[3];
    A[2] = A[5];
    scale_columns();
}

/* The streaks' lines of the scroll buffer from a1 on, every other one, n to a side */
static void move_streaks(uint32_t first, bool left)
{
    A[1] = first;
    move_w(D(6), 0x22);
    do {
        if (left) sub_m16(A[1], 0x20);
        else add_m16(A[1], 0x20);
        A[1] += 8;
    } while (dbra(D(6)));
}

/* loc_3A44E: the next column of the letters at a1 to the palette; Z until the last */
static void wipe(uint32_t data)
{
    A[1] = data;
    uint32_t a0 = A[0], a1 = A[1];
    subi_m8(a0 + o_wait, 1);
    if (f_eq()) {
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + o_column));
        add_b(D(0), 1);
        cmp_b(M68K.d[0], m68k_rd8(a1 + 1));
        if (!f_cs() && tst8(a1 + 3) != 0) {
            moveq(D(0), 1);
            return;
        }
        mv8(a0 + o_column, lo_b(M68K.d[0]));
        mv8(a0 + o_wait, m68k_rd8(a1));
        A[2] = a1 + 6;
        moveq(D(1), 0);
        move_b(D(1), m68k_rd8(a1 + 2));
        move_w(D(2), M68K.d[1]);
        tst_w(M68K.d[0]);
        if (!f_eq()) {
            for (;;) {
                sub_b(D(0), 1);
                if (f_eq()) break;
                add_w(D(1), M68K.d[2]);
            }
            A[2] += idx(M68K.d[1]);
        }
        movea_w(3, m68k_rd16(a1 + 4));
        do {
            mv16(A[3], next_word());
            A[3] += 2;
            sub_w(D(2), 2);
        } while (!f_eq());
    }
    moveq(D(0), 0);
}

static void init(void)
{
    uint32_t a0 = A[0];
    call_routine(LoadSubObject);
    mv16(a0 + o_x_pos, 0x1E8);
    mv16(a0 + o_y_pixel, 0xF0);
    mv16(a0 + o_timer, 0x0B);
    mv16(SegaScr_VInt_Subrout, 2);
    bset_m8(a0 + o_render_flags, 0);
    bset_m8(a0 + o_status, 0);
    A[1] = Horiz_Scroll_Buf + 0x138;
    A[2] = Streak_Horizontal_offsets;
    moveq(D(0), 0);
    moveq(D(6), 0x22);
    do {
        move_b(D(0), m68k_rd8(A[2]));
        A[2] += 1;
        add_m16(A[1], lo_w(M68K.d[0]));
        A[1] += 8;
    } while (dbra(D(6)));
    A[1] = off_3A294;
    A[3] = ArtUnc_Sonic;
    A[5] = 0xFFFF0000u;
    moveq(D(5), 3);
    do {
        A[2] = m68k_rd32(A[1]);
        A[1] += 4;
        move_w(D(6), next_word());
        sub_w(D(6), 1);
        do {
            move_w(D(0), next_word());
            move_w(D(1), M68K.d[0]);
            and_w(D(0), 0x0FFF);
            lsl_w(D(0), 5);
            A[4] = A[3] + idx(M68K.d[0]);
            and_w(D(1), 0xF000);
            rol_w(D(1), 4);
            add_w(D(1), 1);
            lsl_w(D(1), 3);
            sub_w(D(1), 1);
            do {
                mv32(A[5], m68k_rd32(A[4]));
                A[4] += 4;
                A[5] += 4;
            } while (dbra(D(1)));
        } while (dbra(D(6)));
    } while (dbra(D(5)));
    uint16_t d7 = lo_w(M68K.d[7]);
    moveq(D(0), 0);
    moveq(D(1), 0);
    A[6] = SonicRunningSpriteScaleData;
    moveq(D(7), 7);
    do {
        A[1] = m68k_rd32(A[6]);
        A[2] = m68k_rd32(A[6] + 4);
        move_b(D(0), m68k_rd8(A[6] + 8));
        move_b(D(1), m68k_rd8(A[6] + 9));
        A[6] += 10;
        call_routine(Scale_2x);
    } while (dbra(D(7)));
    move_w(D(7), d7);
}

static void start_wipe(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv16(a0 + o_timer, 0x0C);
    mv8(a0 + o_wait, 1);
    mv8(a0 + o_column, 0xFF);
}

static void turn(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    bchg_m8(a0 + o_render_flags, 0);
    mv16(a0 + o_timer, 0x0B);
    mv16(SegaScr_VInt_Subrout, 4);
    sub_m16(a0 + o_x_pos, 0x28);
    bchg_m8(a0 + o_render_flags, 0);
    bchg_m8(a0 + o_status, 0);
    A[1] = Horiz_Scroll_Buf;
    moveq(D(0), 0);
    move_w(D(1), 0x400);
    do {
        mv32(A[1], M68K.d[0]);
        A[1] += 4;
    } while (dbra(D(1)));
    A[1] = Horiz_Scroll_Buf + 0x13C;
    A[2] = Streak_Horizontal_offsets;
    moveq(D(0), 0);
    moveq(D(6), 0x22);
    do {
        move_b(D(0), m68k_rd8(A[2]));
        A[2] += 1;
        sub_m16(A[1], lo_w(M68K.d[0]));
        A[1] += 8;
    } while (dbra(D(6)));
}

void abi_ObjB0(void)
{
    uint32_t t = indexed(ObjB0_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x03A1F6: init(); break;
    case 0x03A2F4:
        sub_m16(a0 + o_x_pos, 0x20);
        sub_m16(a0 + o_timer, 1);
        if (f_mi()) {
            start_wipe();
        } else {
            move_streaks(Horiz_Scroll_Buf + 0x138, true);
            animate(Ani_objB0);
        }
        jump_routine(S2_DisplaySprite);
        break;
    case 0x03A32C:
        if (tst16(a0 + o_timer) != 0) {
            sub_m16(a0 + o_timer, 1);
            move_streaks(Horiz_Scroll_Buf + 0x138, true);
        }
        wipe(word_3A49E);
        if (!f_eq()) turn();
        break;
    case 0x03A396:
        sub_m16(a0 + o_timer, 1);
        if (f_mi()) {
            start_wipe();
            break;
        }
        add_m16(a0 + o_x_pos, 0x20);
        move_streaks(Horiz_Scroll_Buf + 0x13C, false);
        animate(Ani_objB0);
        jump_routine(S2_DisplaySprite);
        break;
    case 0x03A3CC:
        if (tst16(a0 + o_timer) != 0) {
            sub_m16(a0 + o_timer, 1);
            move_streaks(Horiz_Scroll_Buf + 0x13C, false);
        }
        wipe(word_3A514);
        if (f_eq()) break;
        addi_m8(a0 + o_routine, 2);
        st8(SegaScr_PalDone_Flag);
        move_b(D(0), 0xFA);
        call_routine(S2_PlaySound);
        break;
    case 0x03A3F6: break;
    default: jump_routine(t); break;
    }
}

void abi_ObjB1(void)
{
    uint32_t t = indexed(ObjB1_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x03A40A:
        call_routine(LoadSubObject);
        mv8(a0 + o_mapping_frame, 4);
        mv16(a0 + o_x_pos, 0x174);
        mv16(a0 + o_y_pixel, 0xD8);
        break;
    case 0x03A422: jump_routine(S2_DisplaySprite); break;
    default: jump_routine(t); break;
    }
}

/* loc_3A710: ten lines of the streaks' end, eight tiles each, the last of a side repeated */
static void draw_streaks(uint32_t tiles, uint32_t command)
{
    A[1] = tiles;
    M68K.d[0] = command;
    A[6] = VDP_data_port;
    M68K.d[6] = 0x01000000;
    moveq(D(1), 7);
    moveq(D(2), 9);
    do {
        mv32(A[6] + 4, M68K.d[0]);
        move_w(D(3), M68K.d[1]);
        A[2] = A[1];
        do {
            move_w(D(4), next_word());
            bool more = btst(M68K.d[4], 10);
            ccr_set(M68K_SR_Z, !more);
            M68K.d[4] &= ~(1u << 10);
            if (more) {
                moveq(D(5), 0x28);
                do mv16(A[6], lo_w(M68K.d[4]));
                while (dbra(D(5)));
            }
            mv16(A[6], lo_w(M68K.d[4]));
        } while (dbra(D(3)));
        add_l(D(0), M68K.d[6]);
    } while (dbra(D(2)));
}

void abi_SegaScr_VInt(void)
{
    move_w(D(0), m68k_rd16(SegaScr_VInt_Subrout));
    if (f_eq()) return;
    clr16(SegaScr_VInt_Subrout);
    move_w(D(0), m68k_rd16(SegaScr_VInt_Index - 2 + idx(M68K.d[0])));
    uint32_t t = SegaScr_VInt_Index + idx(M68K.d[0]);
    if (t == 0x03A6A2) {                            /* the tiles to VRAM $D100, by DMA */
        A[5] = VDP_control_port;
        mv32(A[5], 0x94169300);
        mv32(A[5], 0x96859580);
        mv16(A[5], 0x977F);
        mv16(A[5], 0x5100);
        mv16(DMA_data_thunk, 0x80);
        mv16(A[5], m68k_rd16(DMA_data_thunk));
        draw_streaks(ObjB1_Streak_fade_to_right, 0x49500003);
    } else if (t == 0x03A6D4) {                     /* plane B cleared, by a DMA fill */
        A[5] = VDP_control_port;
        mv16(A[5], 0x8F01);
        mv32(A[5], 0x941F93FF);
        mv16(A[5], 0x9780);
        mv32(A[5], 0x40000083);
        mv16(VDP_data_port, 0);
        do move_w(D(1), m68k_rd16(A[5]));           /* the DMA's busy bit */
        while (btst(M68K.d[1], 1));
        mv16(A[5], 0x8F02);
        draw_streaks(ObjB1_Streak_fade_to_left, 0x49A00003);
    } else {
        jump_routine(t);
    }
}
