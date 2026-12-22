/*
 * cnzbumpers.c - Casino Night's bumpers of the level layout, not objects (s2disasm: s2.asm
 * SpecialCNZBumpers and Check_CNZ_bumpers; REV01): the window of them on screen for each
 * player, as the rings' (rings.c), and the player's touch, a bounce by their six shapes.
 *
 * Every register and flag as the original leaves them. Every address and immediate checked
 * against the ROM's bytes (nmd-disasm 173BC-1781A).
 */
#include "objops.h"

#define CNZ_Bumper_routine      W(0xF71A)
#define CNZ_Bumper_UnkFlag      W(0xF71B)   /* set once, never read */
#define CNZ_Visible_bumpers     W(0xF71C)   /* start, end; the second player's at F724, F728 */
#define CNZ_Visible_bumpers_P2  W(0xF724)
#define Camera_X_pos            W(0xEE00)
#define Camera_X_pos_P2         W(0xEE20)
#define Current_Act             W(0xFE11)
#define MainCharacter           W(0xB000)
#define Bounce_angle            W(0xFFDC)   /* debug values: the speed's angle, the new one... */

#define SpecialCNZBumpers_Index 0x0173CAu
#define SpecialCNZBumpers_Act1  0x01781Au   /* 6 bytes each, sorted: type, x, y */
#define SpecialCNZBumpers_Act2  0x01795Eu
#define CNZ_Bumper_sizes        0x017558u   /* by type: half width, half height */
#define CNZ_Bumper_touch        0x01757Au   /* by type: offsets to its code */
#define SndID_LargeBumper       0xD9

/* ---- the window -------------------------------------------------------------------------- */

static void left_edge(uint32_t cam)                     /* d4 = 8 pixels left of the screen */
{
    move_w(D(4), m68k_rd16(cam));
    sub_w(D(4), 8);
    if (!f_hi()) moveq(D(4), 1);
}
static void forward(uint32_t *a)                        /* past the bumpers left of d4 */
{
    for (;; *a += 6) {
        cmp_w(M68K.d[4], m68k_rd16(*a + 2));
        if (!f_hi()) return;
    }
}
static void back(uint32_t *a)                           /* to the first one from d4 on */
{
    for (;; *a -= 6) {
        cmp_w(M68K.d[4], m68k_rd16(*a - 4));
        if (f_hi()) return;
    }
}

static void bumpers_init(void)
{
    addi_m8(CNZ_Bumper_routine, 2);
    A[1] = SpecialCNZBumpers_Act1;
    if (tst8(Current_Act)) A[1] = SpecialCNZBumpers_Act2;
    left_edge(Camera_X_pos);
    forward(&A[1]);
    mv32(CNZ_Visible_bumpers, A[1]);
    mv32(CNZ_Visible_bumpers_P2, A[1]);
    add_w(D(4), 0x150);
    forward(&A[1]);
    mv32(CNZ_Visible_bumpers + 4, A[1]);
    mv32(CNZ_Visible_bumpers_P2 + 4, A[1]);
    mv8(CNZ_Bumper_UnkFlag, 1);
}

static void window(uint32_t visible, uint32_t cam)      /* a1 = its start, a2 = its end */
{
    A[1] = m68k_rd32(visible);
    left_edge(cam);
    forward(&A[1]);
    back(&A[1]);
    mv32(visible, A[1]);
    A[2] = m68k_rd32(visible + 4);
    add_w(D(4), 0x150);
    forward(&A[2]);
    back(&A[2]);
    mv32(visible + 4, A[2]);
}

void abi_SpecialCNZBumpers(void)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(CNZ_Bumper_routine));
    uint32_t state = SpecialCNZBumpers_Index + idx(M68K.d[0]);
    move_w(D(0), m68k_rd16(state));
    if (state == SpecialCNZBumpers_Index) { bumpers_init(); return; }
    window(CNZ_Visible_bumpers, Camera_X_pos);
    if (tst16(Two_player_mode)) {
        window(CNZ_Visible_bumpers_P2, Camera_X_pos_P2);
    } else {
        mv32(CNZ_Visible_bumpers_P2, A[1]);
        mv32(CNZ_Visible_bumpers_P2 + 4, A[2]);
    }
}

/* ---- the touch --------------------------------------------------------------------------- */

static void to_bumper_x(void) { move_w(D(0), m68k_rd16(A[1] + 2)); sub_w(D(0), m68k_rd16(A[0] + o_x_pos)); }
static void to_bumper_y(void) { move_w(D(0), m68k_rd16(A[1] + 4)); sub_w(D(0), m68k_rd16(A[0] + o_y_pos)); }

/* Off a side: d0 at least n from the bumper, and a speed of 10 that way; false if nearer */
static bool side(uint16_t n, uint32_t speed, uint16_t value)
{
    cmp_w(M68K.d[0], n);
    if (f_lt()) return false;
    mv16(A[0] + speed, value);
    return true;
}

/* Off a face whose normal's angle is d3: the speed's angle mirrored on it (or the normal
 * itself from $38 on), at a speed of 10 */
static void bounce(void)
{
    move_w(D(1), m68k_rd16(A[0] + o_x_vel));
    move_w(D(2), m68k_rd16(A[0] + o_y_vel));
    call_routine(S2_CalcAngle);
    mv8(Bounce_angle, lo_b(M68K.d[0]));
    sub_w(D(0), M68K.d[3]);
    move_w(D(1), M68K.d[0]);
    if (f_mi()) neg_w(D(1));
    neg_w(D(0));
    add_w(D(0), M68K.d[3]);
    mv8(Bounce_angle + 1, lo_b(M68K.d[0]));
    mv8(Bounce_angle + 3, lo_b(M68K.d[1]));
    cmp_b(M68K.d[1], 0x38);
    if (!f_cs()) move_w(D(0), M68K.d[3]);
    mv8(Bounce_angle + 2, lo_b(M68K.d[0]));
    call_routine(S2_CalcSine);
    muls_w(D(1), -0xA00);
    asr_l(D(1), 8);
    mv16(A[0] + o_x_vel, lo_w(M68K.d[1]));
    muls_w(D(0), -0xA00);
    asr_l(D(0), 8);
    mv16(A[0] + o_y_vel, lo_w(M68K.d[0]));
}

/* The two triangles: a slope facing left or right over a square. False: under the slope. */
static bool slope(bool right)
{
    to_bumper_y();
    neg_w(D(0));
    if (side(0x20, o_y_vel, 0x0A00)) return true;
    to_bumper_x();
    if (!right) neg_w(D(0));
    if (side(0x20, o_x_vel, right ? 0xF600 : 0x0A00)) return true;
    to_bumper_x();
    if (right) neg_w(D(0));
    cmp_w(M68K.d[0], 0x20);
    if (!f_lt()) move_w(D(0), 0x20);
    add_w(D(0), m68k_rd16(A[1] + 4));
    sub_w(D(0), 8);
    move_w(D(1), m68k_rd16(A[0] + o_y_pos));
    add_w(D(1), 0x0E);
    sub_w(D(0), M68K.d[1]);
    if (!f_cs()) return false;
    move_w(D(3), right ? 0x60 : 0x20);
    bounce();
    return true;
}

/* The four bars: off their back (8 pixels), their ends (64), or their slightly bent face. */
static void face(uint16_t before, uint16_t after)       /* d0 = from the player to the middle */
{
    move_w(D(3), before);
    tst_w(M68K.d[0]);
    if (!f_mi()) move_w(D(3), after);
    bounce();
}
static void bar_flat(bool below)                        /* its back below it, or above */
{
    to_bumper_y();
    if (!below) neg_w(D(0));
    if (side(8, o_y_vel, below ? 0xF600 : 0x0A00)) return;
    to_bumper_x();
    if (side(0x40, o_x_vel, 0xF600)) return;
    neg_w(D(0));
    if (side(0x40, o_x_vel, 0x0A00)) return;
    if (below) face(0xC8, 0xB8);
    else face(0x38, 0x48);
}
static void bar_upright(bool left)
{
    to_bumper_x();
    if (!left) neg_w(D(0));
    if (side(8, o_x_vel, 0x0A00)) return;               /* (right too from the left: a bug) */
    to_bumper_y();
    if (side(0x40, o_y_vel, 0xF600)) return;
    neg_w(D(0));
    if (side(0x40, o_x_vel, 0x0A00)) return;            /* (x: the same bug) */
    if (left) face(0x78, 0x88);
    else face(0x08, 0xF8);
}

/* Within the bumper's box and the player's, d0 (from their edges) in size by size */
static bool in_box(uint32_t at, uint32_t pos, uint32_t size)
{
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(A[3]));
    A[3] += 1;
    move_w(D(0), m68k_rd16(at));
    sub_w(D(0), M68K.d[1]);
    sub_w(D(0), pos);
    if (f_cs()) {
        add_w(D(1), M68K.d[1]);
        add_w(D(0), M68K.d[1]);
        return f_cs();
    }
    cmp_w(M68K.d[0], size);
    return !f_hi();
}

void abi_Check_CNZ_bumpers(void)                        /* a0 = a player */
{
    A[1] = m68k_rd32(CNZ_Visible_bumpers);
    A[2] = m68k_rd32(CNZ_Visible_bumpers + 4);
    cmpa_w(0, lo_w(MainCharacter));
    if (!f_eq()) {
        A[1] = m68k_rd32(CNZ_Visible_bumpers_P2);
        A[2] = m68k_rd32(CNZ_Visible_bumpers_P2 + 4);
    }
    ccr_cmp(A[2], A[1], 32);
    if (f_eq()) return;
    move_w(D(2), m68k_rd16(A[0] + o_x_pos));
    move_w(D(3), m68k_rd16(A[0] + o_y_pos));
    sub_w(D(2), 9);
    moveq(D(5), 0);
    move_b(D(5), m68k_rd8(A[0] + o_y_radius));
    sub_b(D(5), 3);
    sub_w(D(3), M68K.d[5]);
    cmp_m8(A[0] + o_mapping_frame, 0x4D);               /* Sonic ducking */
    if (f_eq()) {
        add_w(D(3), 0x0C);
        moveq(D(5), 0x0A);
    }
    move_w(D(4), 0x12);
    add_w(D(5), M68K.d[5]);
    for (;;) {
        move_w(D(0), m68k_rd16(A[1]));
        and_w(D(0), 0x0E);
        A[3] = CNZ_Bumper_sizes + idx(M68K.d[0]);
        if (in_box(A[1] + 2, M68K.d[2], M68K.d[4]) && in_box(A[1] + 4, M68K.d[3], M68K.d[5])) break;
        A[1] += 6;
        ccr_cmp(A[2], A[1], 32);
        if (f_eq()) return;
    }
    uint16_t type = m68k_rd16(A[1]);
    move_w(D(0), m68k_rd16(CNZ_Bumper_touch + idx(type)));
    switch (type) {
    case 0x0: if (!slope(false)) return; break;
    case 0x2: if (!slope(true)) return; break;
    case 0x4: bar_flat(false); break;
    case 0x6: bar_flat(true); break;
    case 0x8: bar_upright(false); break;
    default:  bar_upright(true); break;
    }
    bset_m8(A[0] + o_status, 1);                        /* in the air, not rolljumping or pushing */
    bclr_m8(A[0] + o_status, 4);
    bclr_m8(A[0] + o_status, 5);
    clr8(A[0] + 0x3C);                                  /* jumping */
    move_w(D(0), SndID_LargeBumper);
    jump_routine(S2_PlaySound);
}
