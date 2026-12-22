/*
 * cnzblocks.c - Sonic 2's moving things of Casino Night: the blocks that appear along an arc
 * (object D2), the bombs of the slot machine's penalty (D3) and the elevators (D5) (s2disasm
 * ObjD2, ObjD3, ObjD5; REV01).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 2B528-2B694, 2B84C-2B8D4, 2BA08-2BB40).
 */
#include "objops.h"

#define ObjD2_Index             0x02B536u
#define ObjD2_Places            0x02B654u
#define ObjD2_MapUnc_2B694      0x02B694u
#define ObjD5_Index             0x02BA16u
#define ObjD5_States            0x02BA94u
#define ObjD5_MapUnc_2BB40      0x02BB40u
#define Ring_count              W(0xFE20)
#define Update_HUD_rings        W(0xFE1D)
#define Ring_count_2P           W(0xFED0)
#define Update_HUD_rings_2P     W(0xFEC9)
#define Bonus_Countdown_3       W(0xFF92)

enum { o_x_home = 0x30, o_y_home = 0x32, o_width = 0x34, o_height = 0x36, o_wait = 0x38, o_time = 0x3A,
       o_count = 0x2A, o_x_long = 0x30, o_y_long = 0x34, o_x_goal = 0x38, o_y_goal = 0x3A, o_frames = 0x3C,
       o_tails = 0x3F, o_y_center = 0x32, o_state = 0x34 };

/* ---- Object D2 ---- */

/* loc_2B60C: the frame's place and size */
static void place(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_mapping_frame));
    add_w(D(0), M68K.d[0]);
    add_w(D(0), M68K.d[0]);
    A[1] = ObjD2_Places + idx(M68K.d[0]);
    move_b(D(0), m68k_rd8(A[1]));
    A[1] += 1;
    ext_w(D(0));
    if (btst(m68k_rd8(a0 + o_status), 0)) neg_w(D(0));
    add_w(D(0), m68k_rd16(a0 + o_x_home));
    mv16(a0 + o_x_pos, lo_w(M68K.d[0]));
    move_b(D(0), m68k_rd8(A[1]));
    A[1] += 1;
    ext_w(D(0));
    add_w(D(0), m68k_rd16(a0 + o_y_home));
    mv16(a0 + o_y_pos, lo_w(M68K.d[0]));
    moveq(D(1), 0);
    moveq(D(2), 0);
    moveq(D(3), 0);
    move_b(D(1), m68k_rd8(A[1]));
    A[1] += 1;
    move_b(D(2), m68k_rd8(A[1]));
    A[1] += 1;
    mv16(a0 + o_width, lo_w(M68K.d[1]));
    mv8(a0 + o_width_pixels, lo_b(M68K.d[1]));
    mv16(a0 + o_height, lo_w(M68K.d[2]));
}

/* The wait before the next round, by the subtype */
static void wait_again(void)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    lsl_w(D(0), 4);
    mv16(a0 + o_wait, lo_w(M68K.d[0]));
}

static void drop(unsigned bit, uint32_t player)
{
    if (!bclr_m8(A[0] + o_status, bit)) return;
    bclr_m8(player + o_status, 3);
    bset_m8(player + o_status, 1);
}

static void snake_block(void)
{
    uint32_t a0 = A[0];
    if (tst16(a0 + o_wait) != 0) {
        sub_m16(a0 + o_wait, 1);
        jump_routine(S2_MarkObjGone3);
        return;
    }
    sub_m16(a0 + o_time, 1);
    if (f_mi()) {
        mv16(a0 + o_time, 0x0F);
        addi_m8(a0 + o_mapping_frame, 1);
        andi_m8(a0 + o_mapping_frame, 0x0F);
        if (f_eq()) {                               /* the round's end: who was on it falls */
            wait_again();
            move_b(D(0), m68k_rd8(a0 + o_status));
            and_b(D(0), 0x18);
            if (!f_eq()) {
                drop(3, MainCharacter);
                drop(4, Sidekick);
            }
            mv16(a0 + o_x_pos, m68k_rd16(a0 + o_x_home));
            place();
            return;
        }
        place();
    }
    move_w(D(1), m68k_rd16(a0 + o_width));
    add_w(D(1), 0x0B);
    move_w(D(2), m68k_rd16(a0 + o_height));
    move_w(D(3), M68K.d[2]);
    add_w(D(3), 1);
    move_w(D(4), m68k_rd16(a0 + o_x_pos));
    call_routine(S2_SolidObject);
    move_w(D(0), m68k_rd16(a0 + o_x_home));
    jump_routine(S2_MarkObjGone2);
}

void abi_ObjD2(void)
{
    uint32_t t = indexed(ObjD2_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x02B53A:
        addi_m8(a0 + o_routine, 2);
        mv32(a0 + o_mappings, ObjD2_MapUnc_2B694);
        mv16(a0 + o_art_tile, 0x437C);
        call_routine(Adjust2PArtPointer);
        ori_m8(a0 + o_render_flags, 4);
        mv8(a0 + o_width_pixels, 8);
        mv8(a0 + o_priority, 4);
        mv16(a0 + o_x_home, m68k_rd16(a0 + o_x_pos));
        mv16(a0 + o_y_home, m68k_rd16(a0 + o_y_pos));
        wait_again();
        place();
        /* fall through */
    case 0x02B57E: snake_block(); break;
    default: jump_routine(t); break;
    }
}

/* ---- Object D3 ---- */

/* A sixteenth of the way to its goal */
static void approach(uint32_t place_long, uint32_t goal, uint32_t pos)
{
    uint32_t a0 = A[0];
    moveq(D(1), 0);
    move_w(D(1), m68k_rd16(a0 + goal));
    swap_l(D(1));
    M68K.d[0] = m68k_rd32(a0 + place_long);
    sub_l(D(0), M68K.d[1]);
    asr_l(D(0), 4);
    sub_m32(a0 + place_long, M68K.d[0]);
    mv16(a0 + pos, m68k_rd16(a0 + place_long));
}

/* A ring less for the player of `rings` */
static void take_ring(uint32_t rings, uint32_t update)
{
    if (tst16(rings) == 0) return;
    sub_m16(rings, 1);
    ori_m8(update, 0x81);
}

void abi_ObjD3(void)
{
    uint32_t a0 = A[0];
    approach(o_x_long, o_x_goal, o_x_pos);
    approach(o_y_long, o_y_goal, o_y_pos);
    sub_m16(a0 + o_frames, 1);
    if (!f_eq()) {
        jump_routine(S2_DisplaySprite);
        return;
    }
    A[1] = m68k_rd32(a0 + o_count);
    sub_m16(A[1], 1);
    cmp_m16(Bonus_Countdown_3, 5);
    if (!f_cs()) {
        clr16(Bonus_Countdown_3);
        move_w(D(0), 0xA6);
        call_routine(S2_PlaySound2);
    }
    bool main_player = tst8(a0 + o_tails) == 0;
    if (!main_player) {
        take_ring(Ring_count_2P, Update_HUD_rings_2P);
        main_player = tst16(Two_player_mode) == 0;
    }
    if (main_player) take_ring(Ring_count, Update_HUD_rings);
    jump_routine(S2_DeleteObject);
}

/* ---- Object D5 ---- */

/* The end of its way, above or below its middle */
static void rest(bool below)
{
    uint32_t a0 = A[0];
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    lsl_w(D(0), 2);
    sub_m16(a0 + o_y_pos, lo_w(M68K.d[0]));
    if (btst(m68k_rd8(a0 + o_status), 0) != below) return;
    add_w(D(0), M68K.d[0]);
    add_m16(a0 + o_y_pos, lo_w(M68K.d[0]));
}

/* Faster to its middle, slower from it; true when it stops */
static bool travel(void)
{
    uint32_t a0 = A[0];
    moveq(D(1), 8);
    move_w(D(0), m68k_rd16(a0 + o_y_center));
    cmp_w(M68K.d[0], m68k_rd16(a0 + o_y_pos));
    if (f_cs()) neg_w(D(1));
    add_m16(a0 + o_y_vel, lo_w(M68K.d[1]));
    return f_eq();
}

static void go(void)
{
    move_w(D(0), 0xD6);
    call_routine(S2_PlaySound);
    add_m16(A[0] + o_state, 2);
}

static void elevator(void)
{
    uint32_t a0 = A[0];
    call_routine(S2_ObjectMove);
    move_w(D(0), m68k_rd16(a0 + o_state));
    move_w(D(1), m68k_rd16(ObjD5_States + idx(M68K.d[0])));
    uint32_t t = ObjD5_States + idx(M68K.d[1]);
    switch (t) {
    case 0x02BA9C:                                  /* stood on: it goes */
        move_b(D(0), m68k_rd8(a0 + o_status));
        and_w(D(0), 0x18);
        if (!f_eq()) go();
        break;
    case 0x02BAB6:
        if (travel()) {
            add_m16(a0 + o_state, 2);
            mv16(a0 + o_y_pos, lo_w(M68K.d[0]));
            rest(false);
        }
        break;
    case 0x02BAEE:                                  /* left: it comes back */
        move_b(D(0), m68k_rd8(a0 + o_status));
        and_w(D(0), 0x18);
        if (f_eq()) go();
        break;
    case 0x02BB08:
        if (travel()) {
            clr16(a0 + o_state);
            mv16(a0 + o_y_pos, lo_w(M68K.d[0]));
            rest(true);
        }
        break;
    default: call_routine(t); break;
    }
    cmp_m16(a0 + o_state, 6);
    if (f_cs()) {
        move_w(D(1), 0x10);
        move_w(D(3), 9);
        move_w(D(4), m68k_rd16(a0 + o_x_pos));
        call_routine(S2_PlatformObjectD5);
    }
    jump_routine(S2_MarkObjGone);
}

void abi_ObjD5(void)
{
    uint32_t t = indexed(ObjD5_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x02BA1A:
        addi_m8(a0 + o_routine, 2);
        mv32(a0 + o_mappings, ObjD5_MapUnc_2BB40);
        mv16(a0 + o_art_tile, 0x4384);
        call_routine(Adjust2PArtPointer);
        mv8(a0 + o_render_flags, 4);
        mv8(a0 + o_width_pixels, 0x10);
        mv8(a0 + o_priority, 4);
        mv16(a0 + o_y_center, m68k_rd16(a0 + o_y_pos));
        mv16(a0 + o_y_pos + 2, 0x8000);
        rest(true);
        /* fall through */
    case 0x02BA68: elevator(); break;
    default: jump_routine(t); break;
    }
}
