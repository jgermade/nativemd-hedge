/*
 * bridge.c - Sonic 2's object 11: the bridge of Emerald Hill and Hidden Palace (s2disasm
 * Obj11, Obj11_MakeBdgSegment, sub_F872, sub_F912 and Obj11_Depress; REV01, fixBugs = 0).
 * Init (the logs in one or two child multi-sprite objects), the sag's angle and the log each
 * player stands on, the players standing on it (on the sagging log's height) or getting on
 * (PlatformObject11_cont), HPZ's logs' frames by the players' speed, the unload with the
 * children; the children only display.
 *
 * Every register and flag as the original leaves them; the tables are read from the ROM like
 * the original. AllocateObjectAfterCurrent, PlatformObject11_cont and CalcSine are reached
 * through their JmpTo stubs like the original; the movem / move.w stack saves are kept in C
 * locals (the contract leaves the stack range out). Every address and immediate checked
 * against the ROM's bytes (nmd-disasm F66C-FA98).
 */
#include "sonic2.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A    M68K.a
#define W(a) (0xFFFF0000u | (a))

#define Current_Zone            W(0xFE10)
#define Two_player_mode_w       W(0xFFD8)
#define Camera_X_pos_coarse     W(0xF7DA)
#define Vint_runcount_3         W(0xFE0F)
#define MainCharacter           W(0xB000)
#define Sidekick                W(0xB040)

#define Obj11_Index             0x00F68Cu
#define Obj11_MapUnc_FC28       0x00FC28u
#define Obj11_MapUnc_FC70       0x00FC70u
#define byte_F950               0x00F950u
#define Obj11_DepressionOffsets_80 0x00FA18u   /* Obj11_DepressionOffsets-$80 */
#define byte_FB28               0x00FB28u
#define Adjust2PArtPointer      0x016D6Eu
#define JmpTo_AllocateObjectAfterCurrent 0x00FC88u
#define JmpTo_PlatformObject11_cont 0x00FC8Eu
#define JmpTo_CalcSine          0x00FC94u

enum { o_id = 0x00, o_render_flags = 0x01, o_art_tile = 0x02, o_mappings = 0x04, o_x_pos = 0x08,
       o_y_pos = 0x0C, o_mainspr_width = 0x0E, o_mainspr_childsprites = 0x0F, o_subspr = 0x10,
       o_x_vel = 0x10, o_y_radius = 0x16, o_priority = 0x18, o_width_pixels = 0x19,
       o_status = 0x22, o_routine = 0x24, o_subtype = 0x28, o_child1 = 0x30, o_child2 = 0x34,
       o_p2_log = 0x3B, o_base_y = 0x3C, o_angle = 0x3E, o_p1_log = 0x3F };

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static bool dbf(int n) { uint16_t c = (uint16_t)(lo_w(M68K.d[n]) - 1); M68K.d[n] = set_w(M68K.d[n], c); return c != 0xFFFF; }
static void mv8(uint32_t a, uint8_t v)   { m68k_wr8(a, v);  ccr_logic(v, 8); }
static void mv16(uint32_t a, uint16_t v) { m68k_wr16(a, v); ccr_logic(v, 16); }
static void mv32(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static uint8_t tst8(uint32_t a) { uint8_t v = m68k_rd8(a); ccr_logic(v, 8); return v; }
/* btst / bclr Dn,(ea): the bit number mod 8 */
static bool btst_m(uint32_t a, uint32_t n) { return btst(m68k_rd8(a), n & 7); }
static void bclr_m(uint32_t a, uint32_t n) { bclr_m8(a, n & 7); }
/* cmpa.w An,Am / CMPA.L: the long compare */
static void cmpa(uint32_t dst, uint32_t src) { ccr_cmp(dst, src, 32); }
/* MULU.W ea,Dn */
static void mulu_w(uint32_t *d, uint16_t s) { *d = (uint32_t)lo_w(*d) * s; ccr_logic(*d, 32); }
static void neg_b(uint32_t *d) { ccr_sub(0, lo_b(*d), 8); *d = set_b(*d, (uint8_t)(0u - lo_b(*d))); }
static bool bhi(void) { return !flag(M68K_SR_C) && !flag(M68K_SR_Z); }

/* Obj11_MakeBdgSegment: a child at a1 with d1.b logs from x d3, y d2 */
static void make_segment(void)
{
    call_routine(JmpTo_AllocateObjectAfterCurrent);
    if (!flag(M68K_SR_Z)) return;
    uint32_t a0 = A[0], a1 = A[1];
    mv8(a1 + o_id, m68k_rd8(a0 + o_id));
    mv16(a1 + o_x_pos, m68k_rd16(a0 + o_x_pos));
    mv16(a1 + o_y_pos, m68k_rd16(a0 + o_y_pos));
    mv32(a1 + o_mappings, m68k_rd32(a0 + o_mappings));
    mv16(a1 + o_art_tile, m68k_rd16(a0 + o_art_tile));
    mv8(a1 + o_render_flags, m68k_rd8(a0 + o_render_flags));
    bset_m8(a1 + o_render_flags, 6);
    mv8(a1 + o_mainspr_width, 0x40);
    mv8(a1 + o_mainspr_childsprites, lo_b(M68K.d[1]));
    sub_b(D(1), 1);
    A[2] = a1 + o_subspr;
    do {
        mv16(A[2], lo_w(M68K.d[3])); A[2] += 2;
        mv16(A[2], lo_w(M68K.d[2])); A[2] += 2;
        mv16(A[2], 0);               A[2] += 2;
        add_w(D(3), 0x10);
    } while (dbf(1));
}

/* Obj11_Depress: the logs' heights by the sag angle and the log stood on */
static void depress(void)
{
    uint32_t a0 = A[0];
    move_b(D(0), m68k_rd8(a0 + o_angle));
    call_routine(JmpTo_CalcSine);
    move_w(D(4), M68K.d[0]);
    A[4] = byte_FB28;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + o_subtype));
    lsl_w(D(0), 4);
    moveq(D(3), 0);
    move_b(D(3), m68k_rd8(a0 + o_p1_log));
    move_w(D(2), M68K.d[3]);
    add_w(D(3), M68K.d[0]);
    moveq(D(5), 0);
    A[5] = Obj11_DepressionOffsets_80;
    move_b(D(5), m68k_rd8(A[5] + sext_w(lo_w(M68K.d[3]))));
    and_w(D(3), 0x0F);
    lsl_w(D(3), 4);
    A[3] = A[4] + sext_w(lo_w(M68K.d[3]));
    A[1] = m68k_rd32(a0 + o_child1);
    A[2] = A[1] + 0x42;                                 /* sub9_y_pos+next_subspr */
    A[1] += 0x12;                                       /* sub2_y_pos */
    for (int pass = 0; pass < 2; pass++) {
        if (pass == 1) {
            moveq(D(0), 0);
            move_b(D(0), m68k_rd8(a0 + o_subtype));
            moveq(D(3), 0);
            move_b(D(3), m68k_rd8(a0 + o_p1_log));
            add_b(D(3), 1);
            sub_b(D(3), M68K.d[0]);
            neg_b(D(3));
            if (flag(M68K_SR_N)) return;
            move_w(D(2), M68K.d[3]);
            lsl_w(D(3), 4);
            A[3] = A[4] + sext_w(lo_w(M68K.d[3]));
            A[3] += sext_w(lo_w(M68K.d[2]));
            sub_w(D(2), 1);
            if (flag(M68K_SR_C)) return;
        }
        do {
            moveq(D(0), 0);
            if (pass == 0) { move_b(D(0), m68k_rd8(A[3])); A[3] += 1; }
            else           { A[3] -= 1; move_b(D(0), m68k_rd8(A[3])); }
            add_w(D(0), 1);
            mulu_w(D(0), lo_w(M68K.d[5]));
            mulu_w(D(0), lo_w(M68K.d[4]));
            swap_l(D(0));
            add_w(D(0), m68k_rd16(a0 + o_base_y));
            mv16(A[1], lo_w(M68K.d[0]));
            A[1] += 6;
            cmpa(A[1], sext_w(lo_w(A[2])));
            if (!flag(M68K_SR_Z)) continue;
            A[1] = m68k_rd32(a0 + o_child2);
            A[1] += 0x12;
        } while (dbf(2));
    }
}

/* sub_F872's per-player part (loc_F88C): a1 the player, d6 its standing bit, d5 its log's
 * offset; d1 = half the width + 8, d2 the width */
static void player_part(void)
{
    uint32_t a0 = A[0], a1 = A[1];
    if (!btst_m(a0 + o_status, M68K.d[6])) {           /* loc_F8F0: getting on? */
        uint16_t saved_d1 = lo_w(M68K.d[1]);            /* move.w d1,-(sp) */
        call_routine(JmpTo_PlatformObject11_cont);
        move_w(D(1), saved_d1);                         /* move.w (sp)+,d1 */
        a0 = A[0]; a1 = A[1];
        if (!btst_m(a0 + o_status, M68K.d[6])) return;
        moveq(D(0), 0);
        move_w(D(0), m68k_rd16(a1 + o_x_pos));
        sub_w(D(0), m68k_rd16(a0 + o_x_pos));
        add_w(D(0), M68K.d[1]);
        lsr_w(D(0), 4);
        mv8(a0 + sext_w(lo_w(M68K.d[5])), lo_b(M68K.d[0]));
        return;
    }
    bool off = btst_m(a1 + o_status, 1);                /* in the air */
    if (!off) {
        moveq(D(0), 0);
        move_w(D(0), m68k_rd16(a1 + o_x_pos));
        sub_w(D(0), m68k_rd16(a0 + o_x_pos));
        add_w(D(0), M68K.d[1]);
        if (flag(M68K_SR_N)) off = true;
        else {
            cmp_w(M68K.d[0], M68K.d[2]);
            if (!flag(M68K_SR_C)) off = true;
        }
    }
    if (off) {
        bclr_m8(a1 + o_status, 3);
        bclr_m(a0 + o_status, M68K.d[6]);
        moveq(D(4), 0);
        return;
    }
    lsr_w(D(0), 4);
    mv8(a0 + sext_w(lo_w(M68K.d[5])), lo_b(M68K.d[0]));
    A[2] = m68k_rd32(a0 + o_child1);
    cmp_w(M68K.d[0], 8);
    if (!flag(M68K_SR_C)) {
        A[2] = m68k_rd32(a0 + o_child2);
        sub_w(D(0), 8);
    }
    add_w(D(0), M68K.d[0]);
    move_w(D(1), M68K.d[0]);
    add_w(D(0), M68K.d[0]);
    add_w(D(0), M68K.d[1]);
    move_w(D(0), m68k_rd16(A[2] + 0x12 + sext_w(lo_w(M68K.d[0]))));
    sub_w(D(0), 8);
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a1 + o_y_radius));
    sub_w(D(0), M68K.d[1]);
    mv16(a1 + o_y_pos, lo_w(M68K.d[0]));
    moveq(D(4), 0);
}

/* sub_F872: Tails, then Sonic */
static void players(void)
{
    A[1] = Sidekick;
    moveq(D(6), 4);
    moveq(D(5), 0x3B);
    uint32_t s1 = M68K.d[1], s2 = M68K.d[2], s3 = M68K.d[3], s4 = M68K.d[4];   /* movem.l d1-d4 */
    player_part();
    M68K.d[1] = s1; M68K.d[2] = s2; M68K.d[3] = s3; M68K.d[4] = s4;
    A[1] = MainCharacter;
    sub_b(D(6), 1);
    moveq(D(5), 0x3F);
    player_part();
}

/* sub_F912's frame pair from byte_F950 by a player's speed (still: by the frame count) */
static void frame_pair(int d, uint32_t x_vel)
{
    moveq(D(0), 0);
    uint16_t v = m68k_rd16(x_vel);
    tst_w(v);
    if (!v) {
        move_b(D(0), m68k_rd8(Vint_runcount_3));
        and_w(D(0), 0x1C);
        lsr_w(D(0), 1);
    }
    moveq(D(d), 0);
    move_b(D(d), m68k_rd8(byte_F950 + 1 + sext_w(lo_w(M68K.d[0]))));
    swap_l(D(d));
    move_b(D(d), m68k_rd8(byte_F950 + sext_w(lo_w(M68K.d[0]))));
}

/* sub_F912: HPZ's logs' frames around each player's log */
static void hpz_frames(void)
{
    uint32_t a0 = A[0];
    frame_pair(2, MainCharacter + o_x_vel);
    frame_pair(6, Sidekick + o_x_vel);
    moveq(D(3), -2);
    moveq(D(4), -2);
    move_b(D(0), m68k_rd8(a0 + o_status));
    and_b(D(0), 0x08);
    if (!flag(M68K_SR_Z)) move_b(D(3), m68k_rd8(a0 + o_p1_log));
    move_b(D(0), m68k_rd8(a0 + o_status));
    and_b(D(0), 0x10);
    if (!flag(M68K_SR_Z)) move_b(D(4), m68k_rd8(a0 + o_p2_log));
    A[1] = m68k_rd32(a0 + o_child1);
    A[2] = A[1] + 0x45;                                 /* sub9_mapframe+next_subspr */
    A[1] += 0x15;                                       /* sub2_mapframe */
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a0 + o_subtype));
    sub_b(D(1), 1);
    moveq(D(5), 0);
    do {
        moveq(D(0), 0);
        sub_w(D(3), 1);
        cmp_b(M68K.d[5], M68K.d[3]);
        if (flag(M68K_SR_Z)) move_w(D(0), M68K.d[2]);
        add_w(D(3), 2);
        cmp_b(M68K.d[5], M68K.d[3]);
        if (flag(M68K_SR_Z)) move_w(D(0), M68K.d[2]);
        sub_w(D(3), 1);
        sub_w(D(4), 1);
        cmp_b(M68K.d[5], M68K.d[4]);
        if (flag(M68K_SR_Z)) move_w(D(0), M68K.d[6]);
        add_w(D(4), 2);
        cmp_b(M68K.d[5], M68K.d[4]);
        if (flag(M68K_SR_Z)) move_w(D(0), M68K.d[6]);
        sub_w(D(4), 1);
        cmp_b(M68K.d[5], M68K.d[3]);
        if (flag(M68K_SR_Z)) { swap_l(D(2)); move_w(D(0), M68K.d[2]); swap_l(D(2)); }
        cmp_b(M68K.d[5], M68K.d[4]);
        if (flag(M68K_SR_Z)) { swap_l(D(6)); move_w(D(0), M68K.d[6]); swap_l(D(6)); }
        mv8(A[1], lo_b(M68K.d[0]));
        add_w(D(5), 1);
        A[1] += 6;
        cmpa(A[1], sext_w(lo_w(A[2])));
        if (flag(M68K_SR_Z)) {
            A[1] = m68k_rd32(a0 + o_child2);
            A[1] += 0x15;
        }
    } while (dbf(1));
}

/* Obj11_Unload: MarkObjGone with the children */
static void unload(void)
{
    uint32_t a0 = A[0];
    uint16_t two = m68k_rd16(Two_player_mode_w);
    tst_w(two);
    if (two) return;
    move_w(D(0), m68k_rd16(a0 + o_x_pos));
    and_w(D(0), 0xFF80);
    sub_w(D(0), m68k_rd16(Camera_X_pos_coarse));
    cmp_w(M68K.d[0], 0x280);
    if (!bhi()) return;
    A[1] = m68k_rd32(a0 + o_child1);
    call_routine(S2_DeleteObject2);
    cmp_b(m68k_rd8(A[0] + o_subtype), 8);
    if (!(flag(M68K_SR_C) || flag(M68K_SR_Z))) {
        A[1] = m68k_rd32(A[0] + o_child2);
        call_routine(S2_DeleteObject2);
    }
    jump_routine(S2_DeleteObject);
}

/* Obj11_EHZ / Obj11_HPZ: the sag angle and the log stood on, the players, (HPZ's frames),
 * the unload */
static void action(bool hpz)
{
    uint32_t a0 = A[0];
    move_b(D(0), m68k_rd8(a0 + o_status));
    and_b(D(0), 0x18);
    bool sag = true;
    if (flag(M68K_SR_Z)) {
        if (!tst8(a0 + o_angle)) sag = false;
        else subi_m8(a0 + o_angle, 4);
    } else {
        and_b(D(0), 0x10);
        if (!flag(M68K_SR_Z)) {
            move_b(D(0), m68k_rd8(a0 + o_p1_log));
            sub_b(D(0), m68k_rd8(a0 + o_p2_log));
            if (!flag(M68K_SR_Z)) {
                if (flag(M68K_SR_C)) addi_m8(a0 + o_p1_log, 1);
                else subi_m8(a0 + o_p1_log, 1);
            }
        }
        cmp_b(m68k_rd8(a0 + o_angle), 0x40);
        if (!flag(M68K_SR_Z)) addi_m8(a0 + o_angle, 4);
    }
    if (sag) depress();
    a0 = A[0];
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a0 + o_subtype));
    lsl_w(D(1), 3);
    move_w(D(2), M68K.d[1]);
    add_w(D(1), 8);
    add_w(D(2), M68K.d[2]);
    moveq(D(3), 8);
    move_w(D(4), m68k_rd16(a0 + o_x_pos));
    players();
    if (hpz) hpz_frames();
    unload();
}

static void init(void)
{
    uint32_t a0 = A[0];
    addi_m8(a0 + o_routine, 2);
    mv32(a0 + o_mappings, Obj11_MapUnc_FC70);
    mv16(a0 + o_art_tile, 0x43B6);
    mv8(a0 + o_priority, 3);
    cmp_b(m68k_rd8(Current_Zone), 8);
    if (flag(M68K_SR_Z)) {
        addi_m8(a0 + o_routine, 4);
        mv32(a0 + o_mappings, Obj11_MapUnc_FC28);
        mv16(a0 + o_art_tile, 0x6300);
    }
    call_routine(Adjust2PArtPointer);
    a0 = A[0];
    mv8(a0 + o_render_flags, 4);
    mv8(a0 + o_width_pixels, 0x80);
    move_w(D(2), m68k_rd16(a0 + o_y_pos));
    mv16(a0 + o_base_y, lo_w(M68K.d[2]));
    move_w(D(3), m68k_rd16(a0 + o_x_pos));
    A[2] = a0 + o_subtype;
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(A[2]));
    move_w(D(0), M68K.d[1]);
    lsr_w(D(0), 1);
    lsl_w(D(0), 4);
    sub_w(D(3), M68K.d[0]);
    swap_l(D(1));
    move_w(D(1), 8);
    make_segment();
    move_w(D(0), m68k_rd16(A[1] + 0x28));               /* sub6_x_pos */
    sub_w(D(0), 8);
    mv16(A[1] + o_x_pos, lo_w(M68K.d[0]));
    mv32(A[0] + o_child1, A[1]);
    swap_l(D(1));
    sub_w(D(1), 8);
    if (!(flag(M68K_SR_C) || flag(M68K_SR_Z))) {        /* bls */
        move_w(D(4), M68K.d[1]);
        make_segment();
        mv32(A[0] + o_child2, A[1]);
        move_w(D(0), M68K.d[4]);
        add_w(D(0), M68K.d[0]);
        add_w(D(0), M68K.d[4]);
        move_w(D(0), m68k_rd16(A[1] + 0x10 + sext_w(lo_w(M68K.d[0]))));   /* sub2_x_pos */
        sub_w(D(0), 8);
        mv16(A[1] + o_x_pos, lo_w(M68K.d[0]));
    }
    action(false);                                      /* bra.s Obj11_EHZ */
}

void abi_Obj11(void)
{
    if (btst(m68k_rd8(A[0] + o_render_flags), 6)) {    /* a child: only drawn */
        move_w(D(0), 0x180);
        jump_routine(S2_DisplaySprite3);
        return;
    }
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(A[0] + o_routine));
    move_w(D(1), m68k_rd16(Obj11_Index + sext_w(lo_w(M68K.d[0]))));
    uint32_t target = Obj11_Index + sext_w(lo_w(M68K.d[1]));
    switch (target) {
    case 0x00F694: init(); break;
    case 0x00F77A: action(false); break;
    case 0x00F80C: jump_routine(S2_DisplaySprite); break;   /* Obj11_Display */
    case 0x00F810: action(true); break;
    default:       jump_routine(target); break;
    }
}
