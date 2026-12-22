/*
 * tailstails.c - Sonic 2's object 05: Tails' tails (s2disasm Obj05; REV01), at Tails' place,
 * their animation by Tails' own, and object 88, the same in the special stage, with their art
 * queued when their frame changes (LoadSSTailsTailsDynPLC).
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 1D200-1D29E, 34A5C-34B1C).
 */
#include "objops.h"

#define Obj05_Index             0x01D20Eu
#define Obj05_MapUnc            0x0739E2u
#define Obj05AniSelection       0x01D29Eu
#define Obj05AniData            0x01D2C0u
#define LoadTailsTailsDynPLC    0x01D184u
#define Ani_obj88               0x034D86u
#define dword_34AA0             0x034AA0u
#define Obj09_MapRUnc_345FA     0x0345FAu
#define QueueDMATransfer        0x00144Eu
#define TailsTails_LastLoadedDPLC W(0xF7DF)

enum { o_tails_anim = 0x30, o_ss_parent = 0x38, o_parent = 0x3E, p_ss_dplc_timer = 0x23 };

static void tails(void)
{
    uint32_t a0 = A[0];
    movea_w(2, m68k_rd16(a0 + o_parent));
    uint32_t a2 = A[2];
    mv8(a0 + o_angle, m68k_rd8(a2 + o_angle));
    mv8(a0 + o_status, m68k_rd8(a2 + o_status));
    mv16(a0 + o_x_pos, m68k_rd16(a2 + o_x_pos));
    mv16(a0 + o_y_pos, m68k_rd16(a2 + o_y_pos));
    uint16_t tile = m68k_rd16(a0 + o_art_tile) & 0x7FFF;
    mv16(a0 + o_art_tile, tile);
    tst16(a2 + o_art_tile);
    if (f_mi()) {
        tile = m68k_rd16(a0 + o_art_tile) | 0x8000;
        mv16(a0 + o_art_tile, tile);
    }
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a2 + o_anim));
    if (btst(m68k_rd8(a2 + o_status), 5)) moveq(D(0), 4);   /* pushing */
    cmp_b(M68K.d[0], m68k_rd8(a0 + o_tails_anim));
    if (!f_eq()) {
        mv8(a0 + o_tails_anim, lo_b(M68K.d[0]));
        mv8(a0 + o_anim, m68k_rd8(Obj05AniSelection + idx(M68K.d[0])));
    }
    A[1] = Obj05AniData;
    call_routine(S2_Tails_Animate_Part2);
    call_routine(LoadTailsTailsDynPLC);
    call_routine(S2_DisplaySprite);
}

void abi_Obj05(void)
{
    uint32_t t = indexed(Obj05_Index, A[0] + o_routine);
    uint32_t a0 = A[0];
    switch (t) {
    case 0x01D212:
        addi_m8(a0 + o_routine, 2);
        mv32(a0 + o_mappings, Obj05_MapUnc);
        mv16(a0 + o_art_tile, 0x07B0);
        call_routine(Adjust2PArtPointer);
        a0 = A[0];
        mv8(a0 + o_priority, 2);
        mv8(a0 + o_width_pixels, 0x18);
        mv8(a0 + o_render_flags, 4);
        tails();
        break;
    case 0x01D23A: tails(); break;
    default: jump_routine(t); break;
    }
}

/* LoadSSTailsTailsDynPLC */
static void load_ss_tails(void)
{
    A[1] = m68k_rd32(A[0] + o_ss_parent);
    move_b(D(0), m68k_rd8(A[1] + p_ss_dplc_timer));
    if (!f_eq()) {
        and_b(D(0), 1);
        if (!f_eq()) return;
    }
    call_routine(S2_DisplaySprite);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[0] + o_mapping_frame));
    cmp_b(M68K.d[0], m68k_rd8(TailsTails_LastLoadedDPLC));
    if (f_eq()) return;
    mv8(TailsTails_LastLoadedDPLC, lo_b(M68K.d[0]));
    moveq(D(6), 0);
    cmp_b(M68K.d[0], 7);
    if (!f_lt()) {
        add_w(D(6), 4);
        cmp_b(M68K.d[0], 0x0E);
        if (!f_lt()) add_w(D(6), 4);
    }
    M68K.d[6] = m68k_rd32(dword_34AA0 + idx(M68K.d[6]));
    add_w(D(0), 0x24);
    add_w(D(0), M68K.d[0]);
    A[2] = Obj09_MapRUnc_345FA;
    A[2] += sext_w(m68k_rd16(A[2] + idx(M68K.d[0])));
    move_w(D(2), 0x62C0);
    moveq(D(1), 0);
    move_w(D(1), next_word());
    move_w(D(3), M68K.d[1]);
    lsr_w(D(3), 8);
    and_w(D(3), 0xF0);
    add_w(D(3), 0x10);
    and_w(D(1), 0x0FFF);
    lsl_w(D(1), 1);
    add_l(D(1), M68K.d[6]);
    call_routine(QueueDMATransfer);
}

void abi_Obj88(void)
{
    uint32_t a0 = A[0];
    A[1] = m68k_rd32(a0 + o_ss_parent);
    uint32_t a1 = A[1];
    mv16(a0 + o_x_pos, m68k_rd16(a1 + o_x_pos));
    mv16(a0 + o_y_pos, m68k_rd16(a1 + o_y_pos));
    mv8(a0 + o_render_flags, m68k_rd8(a1 + o_render_flags));
    mv8(a0 + o_status, m68k_rd8(a1 + o_status));
    mv8(a0 + o_anim, m68k_rd8(a1 + o_anim));
    move_b(D(0), m68k_rd8(a1 + o_priority));
    sub_b(D(0), 1);
    mv8(a0 + o_priority, lo_b(M68K.d[0]));
    cmp_m8(a0 + o_anim, 3);
    if (!f_cs()) return;
    animate(Ani_obj88);
    load_ss_tails();
}
