/*
 * scroll.c - the camera (s2disasm: s2.asm DeformBgLayer, ScrollHoriz, SetHorizScrollFlags,
 * ScrollVerti, SetVertiScrollFlags; REV01, fixBugs = 0).
 *
 * DeformBgLayer moves both players' cameras, runs RunDynamicLevelEvents and jumps to the
 * zone's SwScrl_* routine (SwScrl_Index; bgscroll.c). Every address
 * and immediate checked against the ROM's bytes (nmd-disasm C3D0-C51E, D6E2-D89A).
 */
#include "sonic2.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A    M68K.a

#define SwScrl_Index             0x00C4FCu
#define W(a)                     (0xFFFF0000u | (a))     /* (addr).w: sign-extended */
enum { o_x_pos = 0x08, o_y_pos = 0x0C, o_inertia = 0x14, o_status = 0x22 };

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static bool lt(void) { return flag(M68K_SR_N) != flag(M68K_SR_V); }
static bool gt(void) { return !flag(M68K_SR_Z) && !lt(); }
static void wr16_flags(uint32_t a, uint32_t v) { m68k_wr16(a, (uint16_t)v); ccr_logic(v & 0xFFFF, 16); }
static void clr16(uint32_t a) { m68k_clr16(a); ccr_logic(0, 16); }
static void eor_b(uint32_t *d, uint8_t s) { move_b(d, lo_b(*d) ^ s); }
static void ror_l8(uint32_t *d)                         /* ROR.L #8: C = bit 31 of the result */
{
    uint32_t v = (*d >> 8) | (*d << 24);
    *d = v;
    ccr_logic(v, 32);
    ccr_set(M68K_SR_C, (v >> 31) & 1);
}
static void and_m16(uint32_t a, uint16_t m) { wr16_flags(a, m68k_rd16(a) & m); }

/* a1 the camera's x, a2 its bounds-crossed flags byte, a3 the scroll flags, d4 the old x */
void abi_SetHorizScrollFlags(void)
{
    move_w(D(0), m68k_rd16(A[1]));
    and_w(D(0), 0x10);
    move_b(D(1), m68k_rd8(A[2]));
    eor_b(D(0), lo_b(M68K.d[1]));
    if (!flag(M68K_SR_Z)) return;
    { uint8_t v = (uint8_t)(m68k_rd8(A[2]) ^ 0x10); m68k_wr8(A[2], v); ccr_logic(v, 8); }
    move_w(D(0), m68k_rd16(A[1]));
    sub_w(D(0), M68K.d[4]);
    bset_m8(A[3], flag(M68K_SR_N) ? 2 : 3);
}

void abi_SetVertiScrollFlags(void)
{
    move_w(D(0), m68k_rd16(A[1]));
    and_w(D(0), 0x10);
    move_b(D(1), m68k_rd8(A[2]));
    eor_b(D(0), lo_b(M68K.d[1]));
    if (!flag(M68K_SR_Z)) return;
    { uint8_t v = (uint8_t)(m68k_rd8(A[2]) ^ 0x10); m68k_wr8(A[2], v); ccr_logic(v, 8); }
    move_w(D(0), m68k_rd16(A[1]));
    sub_w(D(0), M68K.d[4]);
    bset_m8(A[3], flag(M68K_SR_N) ? 0 : 1);
}

/* a0 the player, a1 the camera's x, a2 its bounds, a4 the x difference, a5 the delay,
 * a6 the player's position record */
void abi_ScrollHoriz(void)
{
    move_w(D(4), m68k_rd16(A[1]));
    uint8_t t = m68k_rd8(S2_Teleport_flag);
    ccr_logic(t, 8);
    if (t) return;
    move_w(D(1), m68k_rd16(A[5]));
    if (!flag(M68K_SR_Z)) {                             /* the camera delayed (spin dash) */
        sub_w(D(1), 0x100);
        wr16_flags(A[5], M68K.d[1]);
        moveq(D(1), 0);
        move_b(D(1), m68k_rd8(A[5]));
        lsl_b(D(1), 2);
        add_b(D(1), 4);
        move_w(D(0), m68k_rd16(A[5] + 2));
        sub_b(D(0), M68K.d[1]);
        move_w(D(0), m68k_rd16(A[6] + sext_w(lo_w(M68K.d[0]))));
        and_w(D(0), 0x3FFF);
    } else {
        move_w(D(0), m68k_rd16(A[0] + o_x_pos));        /* .scrollNotDelayed */
    }
    sub_w(D(0), m68k_rd16(A[1]));                       /* .checkIfShouldScroll */
    sub_w(D(0), 0x90);
    if (lt()) {                                         /* .scrollLeft */
        cmp_w(M68K.d[0], 0xFFF0);
        if (!gt()) move_w(D(0), 0xFFF0);
        add_w(D(0), m68k_rd16(A[1]));
        cmp_w(M68K.d[0], m68k_rd16(A[2]));
        if (!gt()) move_w(D(0), m68k_rd16(A[2]));
    } else {
        sub_w(D(0), 0x10);
        if (lt()) { clr16(A[4]); return; }
        cmp_w(M68K.d[0], 0x10);                         /* .scrollRight */
        if (!flag(M68K_SR_C)) move_w(D(0), 0x10);
        add_w(D(0), m68k_rd16(A[1]));
        cmp_w(M68K.d[0], m68k_rd16(A[2] + 2));
        if (!lt()) move_w(D(0), m68k_rd16(A[2] + 2));
    }
    move_w(D(1), M68K.d[0]);                            /* .doScroll */
    sub_w(D(1), m68k_rd16(A[1]));
    asl_w_reg(D(1), 8);
    wr16_flags(A[1], M68K.d[0]);
    wr16_flags(A[4], M68K.d[1]);
}

/* a0 the player, a1 the camera's y, a2 the bounds, a4 the y difference, d3 the bias */
void abi_ScrollVerti(void)
{
    enum { up, down, near } way;                        /* .scrollUp(_max), .scrollDown(_max), .scrollUpOrDown */
    moveq(D(1), 0);
    move_w(D(0), m68k_rd16(A[0] + o_y_pos));
    sub_w(D(0), m68k_rd16(A[1]));
    ccr_cmp(m68k_rd16(W(0xEECC)), 0xFF00, 16);          /* Camera_Min_Y_pos: the level wraps */
    if (flag(M68K_SR_Z)) and_w(D(0), 0x7FF);
    if (btst(m68k_rd8(A[0] + o_status), 2)) sub_w(D(0), 5);   /* rolling */
    if (btst(m68k_rd8(A[0] + o_status), 1)) {           /* in the air */
        add_w(D(0), 0x20);
        sub_w(D(0), M68K.d[3]);
        if (flag(M68K_SR_C)) goto fast;
        sub_w(D(0), 0x40);
        if (!flag(M68K_SR_C)) goto fast;
        uint8_t m = m68k_rd8(W(0xEEDE)); ccr_logic(m, 8);
        if (m) goto max_changing;
        clr16(A[4]);
        return;
    }
    sub_w(D(0), M68K.d[3]);                             /* .checkBoundaryCrossed_onGround */
    if (flag(M68K_SR_Z)) {
        uint8_t m = m68k_rd8(W(0xEEDE)); ccr_logic(m, 8);
        if (m) goto max_changing;
        clr16(A[4]);                                    /* .doNotScroll */
        return;
    }
    cmp_w(M68K.d[3], 0x60);                             /* .decideScrollType */
    if (!flag(M68K_SR_Z)) {
        move_w(D(1), 0x200);                            /* .doScroll_slow */
        cmp_w(M68K.d[0], 2);
        if (gt()) way = down;
        else { cmp_w(M68K.d[0], 0xFFFE); way = lt() ? up : near; }
        goto scroll;
    }
    move_w(D(1), m68k_rd16(A[0] + o_inertia));
    if (flag(M68K_SR_N)) neg_w(D(1));
    cmp_w(M68K.d[1], 0x800);
    if (!flag(M68K_SR_C)) goto fast;
    move_w(D(1), 0x600);
    cmp_w(M68K.d[0], 6);
    if (gt()) way = down;
    else { cmp_w(M68K.d[0], 0xFFFA); way = lt() ? up : near; }
    goto scroll;
fast:
    move_w(D(1), 0x1000);                               /* .doScroll_fast */
    cmp_w(M68K.d[0], 0x10);
    if (gt()) way = down;
    else { cmp_w(M68K.d[0], 0xFFF0); way = lt() ? up : near; }
    goto scroll;
max_changing:
    moveq(D(0), 0);                                     /* .scrollUpOrDown_maxYPosChanging */
    m68k_wr8(W(0xEEDE), lo_b(M68K.d[0])); ccr_logic(lo_b(M68K.d[0]), 8);
    way = near;
scroll:
    if (way == near) {                                  /* .scrollUpOrDown */
        moveq(D(1), 0);
        move_w(D(1), M68K.d[0]);
        add_w(D(1), m68k_rd16(A[1]));
        ccr_logic(lo_w(M68K.d[0]), 16);                 /* tst.w d0 */
        way = flag(M68K_SR_N) ? up + 3 : down + 3;      /* past the speed scaling */
    }
    if (way == up) {                                    /* .scrollUp_max */
        neg_w(D(1));
        ext_l(D(1));
        asl_l(D(1), 8);
        add_l(D(1), m68k_rd32(A[1]));
        swap_l(D(1));
    }
    if (way == up || way == up + 3) {                   /* .scrollUp */
        cmp_w(M68K.d[1], m68k_rd16(A[2] + 4));
        if (!gt()) {
            cmp_w(M68K.d[1], 0xFF00);
            if (gt()) move_w(D(1), m68k_rd16(A[2] + 4));   /* .minYPosReached */
            else { and_w(D(1), 0x7FF); and_m16(A[1], 0x7FF); }
        }
    } else {
        if (way == down) {                              /* .scrollDown_max */
            ext_l(D(1));
            asl_l(D(1), 8);
            add_l(D(1), m68k_rd32(A[1]));
            swap_l(D(1));
        }
        cmp_w(M68K.d[1], m68k_rd16(A[2] + 6));          /* .scrollDown */
        if (!lt()) {
            sub_w(D(1), 0x800);
            if (!flag(M68K_SR_C)) sub_m16(A[1], 0x800);
            else move_w(D(1), m68k_rd16(A[2] + 6));     /* .maxYPosReached */
        }
    }
    move_w(D(4), m68k_rd16(A[1]));                      /* .doScroll */
    swap_l(D(1));
    M68K.d[3] = M68K.d[1]; ccr_logic(M68K.d[3], 32);
    sub_l(D(3), m68k_rd32(A[1]));
    ror_l8(D(3));
    wr16_flags(A[4], M68K.d[3]);
    m68k_wr32(A[1], M68K.d[1]); ccr_logic(M68K.d[1], 32);
}

/* One player's camera: a0..a6, d3 as DeformBgLayer sets them. */
static void camera(uint32_t player, uint32_t cam, uint32_t bounds, uint32_t flags, uint32_t xdiff,
                   uint32_t delay, uint32_t record, uint32_t hcross, uint32_t ydiff, uint32_t bias_at,
                   uint32_t vcross)
{
    A[0] = player; A[1] = cam; A[2] = bounds; A[3] = flags; A[4] = xdiff; A[5] = delay; A[6] = record;
    abi_ScrollHoriz();
    A[2] = hcross;
    abi_SetHorizScrollFlags();
    A[1] = cam + 4; A[2] = bounds; A[4] = ydiff;
    move_w(D(3), m68k_rd16(bias_at));
    if (bias_at == W(0xEED8)) {                         /* the main camera: Tails alone uses P2's bias */
        ccr_cmp(m68k_rd16(W(0xFF70)), 2, 16);
        if (flag(M68K_SR_Z)) move_w(D(3), m68k_rd16(W(0xEEDA)));
    }
    abi_ScrollVerti();
    A[2] = vcross;
    abi_SetVertiScrollFlags();
}

void abi_DeformBgLayer(void)
{
    uint8_t lock = m68k_rd8(W(0xEEDC));
    ccr_logic(lock, 8);
    if (lock) return;
    static const uint16_t cleared[] = { 0xEE50, 0xEE52, 0xEE54, 0xEE56, 0xEE58, 0xEE5A, 0xEE5C, 0xEE5E,
                                        0xEEB0, 0xEEB2, 0xEEB8, 0xEEBA };
    for (unsigned i = 0; i < sizeof cleared / sizeof cleared[0]; i++) clr16(W(cleared[i]));
    bool run = true;
    ccr_cmp(m68k_rd8(S2_Current_Zone), 0x10, 8);        /* Sky Chase: no camera but in debug */
    if (flag(M68K_SR_Z)) {
        uint16_t dbg = m68k_rd16(W(0xFE08)); ccr_logic(dbg, 16);
        if (!dbg) run = false;
    }
    if (run) {
        uint8_t l1 = m68k_rd8(W(0xEEBE)); ccr_logic(l1, 8);   /* Scroll_lock */
        if (!l1) {
            uint32_t delay = W(0xEED0), record = W(0xE500);
            ccr_cmp(m68k_rd16(W(0xFF70)), 2, 16);       /* Player_mode: Tails alone */
            if (flag(M68K_SR_Z)) { delay = W(0xEED4); record = W(0xE600); }
            camera(W(0xB000), W(0xEE00), W(0xEEC8), W(0xEE50), W(0xEEB0), delay, record,
                   W(0xEE40), W(0xEEB2), W(0xEED8), W(0xEE41));
        }
        uint16_t two = m68k_rd16(S2_Two_player_mode); ccr_logic(two, 16);   /* DeformBgLayerAfterScrollVert */
        if (two) {
            uint8_t l2 = m68k_rd8(W(0xEEBF)); ccr_logic(l2, 8);
            if (!l2)
                camera(W(0xB040), W(0xEE20), W(0xEEF8), W(0xEE58), W(0xEEB8), W(0xEED4), W(0xE600),
                       W(0xEE48), W(0xEEBA), W(0xEEDA), W(0xEE49));
        }
    }
    call_routine(S2_RunDynamicLevelEvents);
    wr16_flags(W(0xF616), m68k_rd16(W(0xEE04)));        /* Vscroll_Factor_FG */
    wr16_flags(W(0xF618), m68k_rd16(W(0xEE0C)));        /* Vscroll_Factor_BG */
    uint32_t x = m68k_rd32(W(0xEE00)); m68k_wr32(W(0xEEF0), x); ccr_logic(x, 32);   /* Camera_X_pos_copy */
    uint32_t y = m68k_rd32(W(0xEE04)); m68k_wr32(W(0xEEF4), y); ccr_logic(y, 32);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(S2_Current_Zone));
    add_w(D(0), M68K.d[0]);
    move_w(D(0), m68k_rd16(SwScrl_Index + sext_w(lo_w(M68K.d[0]))));
    jump_routine(SwScrl_Index + sext_w(lo_w(M68K.d[0])));   /* jmp SwScrl_Index(pc,d0.w) */
}
