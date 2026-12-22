/*
 * sonic.c - Sonic 2's players' movement subroutines (s2disasm Obj01's and their copies in
 * Obj02, Tails': one C body each, run for the player in P; see mover).
 *
 * Not Sonic 1's (sonic1/src/sonic.c): the speeds come from Sonic_top_speed /
 * Sonic_acceleration, the camera bias aims at $60, the jump height depends on the water,
 * the level's right bound moves with a boss, the slope resistance is $20 / $50 (no 1/4
 * when rolling uphill both ways), the slope repel locks for $1E frames, the jump has flips.
 * Every register and the flags reach the callers, so each instruction is written with the
 * flags it sets (ops.h).
 */
#include "sonic2.h"
#include "ops.h"

#define D(n) (&M68K.d[n])

enum { x_pos = 0x08, y_pos = 0x0C, x_vel = 0x10, y_vel = 0x12, inertia = 0x14, status = 0x22,
       angle = 0x26, flip_angle = 0x27, flip_turned = 0x29, flips_remaining = 0x2C,
       flip_speed = 0x2D, move_lock = 0x2E, stick_to_convex = 0x38, pinball_mode = 0x39,
       jumping = 0x3C };
enum { ST_X_FLIP = 0, ST_IN_AIR = 1, ST_ROLLJUMPING = 4, ST_UNDERWATER = 6 };
enum { BUTTON_LEFT = 2, BUTTON_RIGHT = 3 };

#define CURRENT_BOSS_ID  0xFFF7AAu
#define SUPER_SONIC_FLAG 0xFFFE19u

/* Sonic's and Tails' copies of the movement differ only in these (s2disasm Sonic_* / Obj01_*
 * against Tails_* / Obj02_*, REV01, fixBugs = 0); Tails also has no Super form, Sonic 1's
 * rolling deceleration (Tails_deceleration / 4) and one balancing animation. */
typedef struct {
    bool sonic;
    uint32_t held, press;               /* Ctrl_1 / Ctrl_2 _Held_Logical, _Press_Logical */
    uint32_t top_speed, accel, decel;
    uint32_t bias;                      /* Camera_Y_pos_bias / _P2 */
    uint32_t min_x, max_x, max_y;       /* the camera's bounds / Tails_Min_X_pos etc. */
    uint32_t look_delay, dust, hscroll_delay, spindash_speeds, kill;
    uint8_t y_radius;                   /* standing: 38 / 2, 30 / 2 */
    uint16_t dy;                        /* y moved when rolling starts or ends: 5, 1 */
} mover;
static const mover SONIC = { true, 0xFFF602u, 0xFFF603u, 0xFFF760u, 0xFFF762u, 0xFFF764u, 0xFFEED8u,
                             0xFFEEC8u, 0xFFEECAu, 0xFFEECEu, 0xFFF66Cu, 0xFFD100u, 0xFFEED0u,
                             0x01AD0Cu, 0x01B89Cu, 38 / 2, 5 };
static const mover TAILS = { false, 0xFFF66Au, 0xFFF66Bu, 0xFFFEC0u, 0xFFFEC2u, 0xFFFEC4u, 0xFFEEDAu,
                             0xFFEEF8u, 0xFFEEFAu, 0xFFEEFEu, 0xFFF66Eu, 0xFFD140u, 0xFFEED4u,
                             0x01C7CEu, 0x01D318u, 30 / 2, 1 };
static const mover *P = &SONIC;

/* tst.b (Super_Sonic_flag).w: Sonic's code only (Tails' copy reads nothing) */
static bool super_flag(void)
{
    if (!P->sonic) return false;
    uint8_t v = m68k_rd8(SUPER_SONIC_FLAG);
    ccr_logic(v, 8);
    return v != 0;
}

/* move.w dN,field(a0) / move.w #v,field(a0): logic flags */
static void store_w(uint32_t a, uint16_t v) { m68k_wr16(a, v); ccr_logic(v, 16); }
static void store_b(uint32_t a, uint8_t v)  { m68k_wr8(a, v); ccr_logic(v, 8); }
/* subq.b #1,(a): true on a borrow (the byte was 0) */
static bool subq1_m8(uint32_t a)
{
    uint8_t v = m68k_rd8(a);
    ccr_sub(v, 1, 8);
    m68k_wr8(a, (uint8_t)(v - 1));
    return v == 0;
}
/* clr.w (a): the 68000 reads before it writes */
static void clr_m16(uint32_t a) { (void)m68k_rd16(a); m68k_wr16(a, 0); ccr_logic(0, 16); }

/* ---- In the air: steering, the camera bias, the deceleration at the peak --------------- */

/* Sonic_JumpPeakDecelerate: near the peak (y_vel >= -$400), x_vel loses 1/32 */
static void m_JumpPeakDecelerate(void)
{
    uint32_t a0 = M68K.a[0];
    uint16_t yv = m68k_rd16(a0 + y_vel);
    cmp_w(yv, 0xFC00);
    if (yv < 0xFC00) return;                                       /* blo.s */
    move_w(D(0), m68k_rd16(a0 + x_vel));
    move_w(D(1), lo_w(M68K.d[0]));
    asr_w(D(1), 5);
    if (lo_w(M68K.d[1]) == 0) return;
    bool left = lo_w(M68K.d[1]) & 0x8000;
    uint16_t d0 = lo_w(M68K.d[0]), d1 = lo_w(M68K.d[1]);
    sub_w(D(0), d1);
    if (!left) { if (d0 < d1) move_w(D(0), 0); }                   /* bcc.s: no borrow */
    else       { if (d0 >= d1) move_w(D(0), 0); }                  /* bcs.s: borrow */
    store_w(a0 + x_vel, lo_w(M68K.d[0]));
}

/* Obj01_Jump_ResetScr: the camera bias back towards $60 (by 2, or up by 2 from below) */
static void m_Jump_ResetScr(void)
{
    uint16_t bias = m68k_rd16(P->bias);
    cmp_w(bias, 0x60);
    if (bias != 0x60) {
        if (bias < 0x60) add_m16(P->bias, 4);
        sub_m16(P->bias, 2);
    }
    m_JumpPeakDecelerate();
}

/* Sonic_ChgJumpDir: left / right in the air at twice the acceleration, up to the top speed */
static void m_ChgJumpDir(void)
{
    uint32_t a0 = M68K.a[0];
    move_w(D(6), m68k_rd16(P->top_speed));
    move_w(D(5), m68k_rd16(P->accel));
    add_w(D(5), M68K.d[5]);                                        /* asl.w #1,d5 */
    if (!btst(m68k_rd8(a0 + status), ST_ROLLJUMPING)) {
        move_w(D(0), m68k_rd16(a0 + x_vel));
        if (btst(m68k_rd8(P->held), BUTTON_LEFT)) {
            bset_m8(a0 + status, ST_X_FLIP);
            sub_w(D(0), M68K.d[5]);
            move_w(D(1), lo_w(M68K.d[6]));
            neg_w(D(1));
            cmp_w(M68K.d[0], M68K.d[1]);
            if (!((int16_t)lo_w(M68K.d[0]) > (int16_t)lo_w(M68K.d[1]))) move_w(D(0), lo_w(M68K.d[1]));
        }
        if (btst(m68k_rd8(P->held), BUTTON_RIGHT)) {
            bclr_m8(a0 + status, ST_X_FLIP);
            add_w(D(0), M68K.d[5]);
            cmp_w(M68K.d[0], M68K.d[6]);
            if (!((int16_t)lo_w(M68K.d[0]) < (int16_t)lo_w(M68K.d[6]))) move_w(D(0), lo_w(M68K.d[6]));
        }
        store_w(a0 + x_vel, lo_w(M68K.d[0]));
    }
    m_Jump_ResetScr();
}

/*
 * MOD(widescreen): the player's sides follow the wide view's: with the camera held (a boss, the
 * end of an act) he can go into the sides the picture shows. Never past the act's own left limit,
 * nor, right, to where its layout has no ground.
 */
static void wide_bound(bool right)
{
    int d0 = (int16_t)lo_w(M68K.d[0]), x = d0, lim;
    if (!right) {
        lim = s2_wide_act_limit(0) + 0x10;
        x = d0 - s2_wide_px > lim ? d0 - s2_wide_px : lim;
        if (x > d0) x = d0;
    } else {
        int end = (s2_wide_act_limit(1) + 320 + 127) / 128;
        x = d0 + s2_wide_px;
        lim = end * 128 - 16;
        if (end < 128 && x > lim && s2_wide_empty_column(end)) x = lim > d0 ? lim : d0;
    }
    M68K.d[0] = set_w(M68K.d[0], (uint16_t)x);
}

/* ---- Sonic_LevelBound: the level's sides (stop there) and bottom (death) -------------- */

static void m_LevelBound(void)
{
    uint32_t a0 = M68K.a[0];
    M68K.d[1] = m68k_rd32(a0 + x_pos);
    ccr_logic(M68K.d[1], 32);
    move_w(D(0), m68k_rd16(a0 + x_vel));
    ext_l(D(0));
    asl_l(D(0), 8);
    add_l(D(1), M68K.d[0]);
    swap_l(D(1));                                                   /* next frame's x */
    move_w(D(0), m68k_rd16(P->min_x));
    add_w(D(0), 0x10);
    if (s2_wide_px) wide_bound(false);                              /* MOD(widescreen) */
    cmp_w(M68K.d[0], M68K.d[1]);
    bool side = lo_w(M68K.d[0]) > lo_w(M68K.d[1]);                  /* bhi.s */
    if (!side) {
        move_w(D(0), m68k_rd16(P->max_x));
        add_w(D(0), 320 - 24);
        uint8_t boss = m68k_rd8(CURRENT_BOSS_ID);
        ccr_logic(boss, 8);
        if (!boss) add_w(D(0), 0x40);
        if (s2_wide_px) wide_bound(true);                           /* MOD(widescreen) */
        cmp_w(M68K.d[0], M68K.d[1]);
        side = lo_w(M68K.d[0]) <= lo_w(M68K.d[1]);                  /* bls.s */
    }
    if (side) {                                                     /* Sonic_Boundary_Sides */
        store_w(a0 + x_pos, lo_w(M68K.d[0]));
        store_w(a0 + x_pos + 2, 0);
        store_w(a0 + x_vel, 0);
        store_w(a0 + inertia, 0);
    }
    move_w(D(0), m68k_rd16(P->max_y));                          /* Sonic_Boundary_CheckBottom */
    add_w(D(0), 224);
    uint16_t y = m68k_rd16(a0 + y_pos);
    cmp_w(M68K.d[0], y);
    if ((int16_t)lo_w(M68K.d[0]) < (int16_t)y) call_routine(P->kill);
}

/* ---- Jump height: let go of the buttons early for a lower jump ----------------------- */

static void m_UpVelCap(void)
{
    uint32_t a0 = M68K.a[0];
    uint8_t pin = m68k_rd8(a0 + pinball_mode);
    ccr_logic(pin, 8);
    if (pin) return;
    uint16_t yv = m68k_rd16(a0 + y_vel);
    cmp_w(yv, 0xF040);
    if ((int16_t)yv >= -0xFC0) return;
    store_w(a0 + y_vel, 0xF040);
}

static void m_JumpHeight(void)
{
    uint32_t a0 = M68K.a[0];
    uint8_t j = m68k_rd8(a0 + jumping);
    ccr_logic(j, 8);
    if (!j) { m_UpVelCap(); return; }
    move_w(D(1), 0xFC00);
    if (btst(m68k_rd8(a0 + status), ST_UNDERWATER)) move_w(D(1), 0xFE00);
    uint16_t yv = m68k_rd16(a0 + y_vel);
    cmp_w(M68K.d[1], yv);
    if ((int16_t)lo_w(M68K.d[1]) > (int16_t)yv) {                  /* ble.s not taken */
        move_b(D(0), m68k_rd8(P->held));
        and_b(D(0), 0x70);                                          /* A, B, C */
        if (lo_b(M68K.d[0]) == 0) store_w(a0 + y_vel, lo_w(M68K.d[1]));
    }
    if (!P->sonic) return;
    uint8_t hi = m68k_rd8(a0 + y_vel);
    ccr_logic(hi, 8);
    if (hi == 0) call_routine(S2_Sonic_CheckGoSuper);              /* beq.s Sonic_CheckGoSuper */
}

/* ---- Slopes ----------------------------------------------------------------------------- */

/* move.b angle(a0),d0; addi.b #$60,d0; cmpi.b #$C0,d0: false on a steep slope or ceiling */
static bool on_slope(uint32_t a0)
{
    move_b(D(0), m68k_rd8(a0 + angle));
    addi_b(D(0), 0x60);
    cmp_b(M68K.d[0], 0xC0);
    return lo_b(M68K.d[0]) < 0xC0;
}

/* move.b angle(a0),d0; jsr (CalcSine).l; muls.w #k,d0; asr.l #8,d0 */
static void slope_force(uint32_t a0, int16_t k)
{
    move_b(D(0), m68k_rd8(a0 + angle));
    abi_CalcSine();
    muls_w(D(0), k);
    asr_l(D(0), 8);
}

static void m_SlopeResist(void)
{
    uint32_t a0 = M68K.a[0];
    if (!on_slope(a0)) return;
    slope_force(a0, 0x20);
    uint16_t in = m68k_rd16(a0 + inertia);
    tst_w(in);
    if (in == 0) return;
    if (!(in & 0x8000)) {
        tst_w(M68K.d[0]);
        if (lo_w(M68K.d[0]) == 0) return;
    }
    add_m16(a0 + inertia, lo_w(M68K.d[0]));
}

static void m_RollRepel(void)
{
    uint32_t a0 = M68K.a[0];
    if (!on_slope(a0)) return;
    slope_force(a0, 0x50);
    uint16_t in = m68k_rd16(a0 + inertia);
    tst_w(in);
    tst_w(M68K.d[0]);
    bool down = (in & 0x8000) ? (lo_w(M68K.d[0]) & 0x8000) != 0 : !(lo_w(M68K.d[0]) & 0x8000);
    if (!down) asr_l(D(0), 2);                                      /* uphill: a quarter */
    add_m16(a0 + inertia, lo_w(M68K.d[0]));
}

static void m_SlopeRepel(void)
{
    uint32_t a0 = M68K.a[0];
    uint8_t disc = m68k_rd8(a0 + stick_to_convex);
    ccr_logic(disc, 8);
    if (disc) return;
    uint16_t lock = m68k_rd16(a0 + move_lock);
    tst_w(lock);
    if (lock) { sub_m16(a0 + move_lock, 1); return; }
    move_b(D(0), m68k_rd8(a0 + angle));
    addi_b(D(0), 0x20);
    and_b(D(0), 0xC0);
    if (lo_b(M68K.d[0]) == 0) return;                               /* on the floor */
    move_w(D(0), m68k_rd16(a0 + inertia));                          /* mvabs.w */
    if (lo_w(M68K.d[0]) & 0x8000) neg_w(D(0));
    cmp_w(M68K.d[0], 0x280);
    if (lo_w(M68K.d[0]) >= 0x280) return;
    clr_m16(a0 + inertia);                                          /* falls off */
    bset_m8(a0 + status, ST_IN_AIR);
    store_w(a0 + move_lock, 0x1E);
}

/* ---- In the air: the angle back to 0, the flips ---------------------------------------- */

static void m_JumpAngle(void)
{
    uint32_t a0 = M68K.a[0];
    move_b(D(0), m68k_rd8(a0 + angle));
    if (lo_b(M68K.d[0]) != 0) {
        uint8_t v = lo_b(M68K.d[0]);
        if (v & 0x80) {
            add_b(D(0), 2);                                         /* addq.b #2: carry at 0 */
            if (v >= 0xFE) moveq(D(0), 0);
        } else {
            sub_b(D(0), 2);
            if (v < 2) moveq(D(0), 0);
        }
        store_b(a0 + angle, lo_b(M68K.d[0]));
    }
    move_b(D(0), m68k_rd8(a0 + flip_angle));                       /* Sonic_JumpFlip */
    if (lo_b(M68K.d[0]) == 0) return;
    uint16_t in = m68k_rd16(a0 + inertia);
    tst_w(in);
    bool right = !(in & 0x8000);
    if (!right) {
        uint8_t t = m68k_rd8(a0 + flip_turned);
        ccr_logic(t, 8);
        if (t) right = true;
    }
    move_b(D(1), m68k_rd8(a0 + flip_speed));
    uint8_t d0 = lo_b(M68K.d[0]), d1 = lo_b(M68K.d[1]);
    bool carry;
    if (right) { add_b(D(0), d1); carry = d0 + d1 > 0xFF; }
    else       { sub_b(D(0), d1); carry = d0 < d1; }
    if (carry) {
        if (subq1_m8(a0 + flips_remaining)) {                                            /* bcc.s not taken */
            store_b(a0 + flips_remaining, 0);
            moveq(D(0), 0);
        }
    }
    store_b(a0 + flip_angle, lo_b(M68K.d[0]));
}

/* ---- On the ground: walking, turning, rolling ----------------------------------------- */

enum { anim = 0x1C, prev_anim = 0x1D, air_left = 0x28, status_secondary = 0x2B,
       routine = 0x24, mapping_frame = 0x1A };
enum { ST_ROLLING = 2, ST_PUSHING = 5 };
enum { ANI_WALK = 0, ANI_RUN = 1, ANI_ROLL = 2, ANI_WAIT = 5, ANI_STOP = 0xD };
#define SND_SKIDDING     0xA4

/* ASL.W #n (1..8): C = X = last bit out, V = the sign changed at any step */
static void asl_w(uint32_t *d, unsigned n)
{
    uint16_t v = lo_w(*d);
    bool c = false, vf = false;
    for (unsigned i = 0; i < n; i++) {
        uint16_t r = (uint16_t)(v << 1);
        c = v & 0x8000;
        if ((r ^ v) & 0x8000) vf = true;
        v = r;
    }
    move_w(d, v);
    ccr_set(M68K_SR_V, vf);
    ccr_set(M68K_SR_C, c);
    ccr_set(M68K_SR_X, c);
}

/* move.b #v,field(a0) etc. */
static void store_ab(uint32_t a, uint8_t v) { store_b(a, v); }

/* Obj01_CheckWallsOnGround: a wall ahead stops Sonic (x / y speed adjusted, pushing) */
static void m_CheckWallsOnGround(void)
{
    uint32_t a0 = M68K.a[0];
    move_b(D(0), m68k_rd8(a0 + angle));
    addi_b(D(0), 0x40);
    if (lo_b(M68K.d[0]) & 0x80) return;                            /* on a ceiling or a wall */
    move_b(D(1), 0x40);
    uint16_t in = m68k_rd16(a0 + inertia);
    tst_w(in);
    if (in == 0) return;
    if (!(in & 0x8000)) neg_w(D(1));
    move_b(D(0), m68k_rd8(a0 + angle));
    add_b(D(0), M68K.d[1]);
    uint16_t saved = lo_w(M68K.d[0]);                              /* move.w d0,-(sp) */
    abi_CalcRoomInFront();
    move_w(D(0), saved);                                           /* move.w (sp)+,d0 */
    tst_w(M68K.d[1]);
    if (!(lo_w(M68K.d[1]) & 0x8000)) return;                       /* room enough */
    asl_w(D(1), 8);
    addi_b(D(0), 0x20);
    and_b(D(0), 0xC0);
    uint8_t q = lo_b(M68K.d[0]);
    if (q == 0) { add_m16(a0 + y_vel, lo_w(M68K.d[1])); return; }
    cmp_b(q, 0x40);
    if (q == 0x40) {
        sub_m16(a0 + x_vel, lo_w(M68K.d[1]));
        bset_m8(a0 + status, ST_PUSHING);
        store_w(a0 + inertia, 0);
        return;
    }
    cmp_b(q, 0x80);
    if (q == 0x80) { sub_m16(a0 + y_vel, lo_w(M68K.d[1])); return; }
    add_m16(a0 + x_vel, lo_w(M68K.d[1]));
    bset_m8(a0 + status, ST_PUSHING);
    store_w(a0 + inertia, 0);
}

/* Obj01_Traction: x_vel / y_vel from the ground speed and the angle, then the walls */
static void m_Traction(void)
{
    uint32_t a0 = M68K.a[0];
    move_b(D(0), m68k_rd8(a0 + angle));
    abi_CalcSine();
    muls_w(D(1), (int16_t)m68k_rd16(a0 + inertia));
    asr_l(D(1), 8);
    store_w(a0 + x_vel, lo_w(M68K.d[1]));
    muls_w(D(0), (int16_t)m68k_rd16(a0 + inertia));
    asr_l(D(0), 8);
    store_w(a0 + y_vel, lo_w(M68K.d[0]));
    m_CheckWallsOnGround();
}

/* Obj01_UpdateSpeedOnGround: no direction held: the ground speed settles by d5 ($C as
 * Super Sonic), then Obj01_Traction */
static void m_UpdateSpeedOnGround(void)
{
    uint32_t a0 = M68K.a[0];
    bool super = super_flag();
    if (super) move_w(D(5), 0xC);
    move_b(D(0), m68k_rd8(P->held));
    and_b(D(0), 0x0C);
    if (lo_b(M68K.d[0]) == 0) {
        move_w(D(0), m68k_rd16(a0 + inertia));
        uint16_t d0 = lo_w(M68K.d[0]), d5 = lo_w(M68K.d[5]);
        if (d0 != 0) {
            if (!(d0 & 0x8000)) { sub_w(D(0), d5); if (d0 < d5) move_w(D(0), 0); }
            else { add_w(D(0), d5); if ((uint32_t)d0 + d5 > 0xFFFF) move_w(D(0), 0); }
            store_w(a0 + inertia, lo_w(M68K.d[0]));
        }
    }
    m_Traction();
}

/* Sonic_TurnLeft / Sonic_TurnRight's tail: skid on flat ground at $400 or more */
static void skid(uint32_t a0, bool left)
{
    move_b(D(0), m68k_rd8(a0 + angle));
    addi_b(D(0), 0x20);
    and_b(D(0), 0xC0);
    if (lo_b(M68K.d[0]) != 0) return;
    int16_t d0 = (int16_t)lo_w(M68K.d[0]);
    if (left) { cmp_w(M68K.d[0], 0x400);  if (d0 < 0x400) return; }
    else      { cmp_w(M68K.d[0], 0xFC00); if (d0 > -0x400) return; }
    store_ab(a0 + anim, ANI_STOP);
    if (left) bclr_m8(a0 + status, ST_X_FLIP);
    else bset_m8(a0 + status, ST_X_FLIP);
    move_w(D(0), SND_SKIDDING);
    call_routine(S2_PlaySound);
    uint8_t air = m68k_rd8(a0 + air_left);
    cmp_b(air, 12);
    if (air < 12) return;
    store_b(P->dust + routine, 6);
    store_b(P->dust + mapping_frame, 0x15);
}

static void m_MoveLeft(void)
{
    uint32_t a0 = M68K.a[0];
    move_w(D(0), m68k_rd16(a0 + inertia));
    uint16_t d0 = lo_w(M68K.d[0]);
    if (d0 != 0 && !(d0 & 0x8000)) {                               /* Sonic_TurnLeft */
        uint16_t d4 = lo_w(M68K.d[4]);
        sub_w(D(0), d4);
        if (d0 < d4) move_w(D(0), 0xFF80);
        store_w(a0 + inertia, lo_w(M68K.d[0]));
        skid(a0, true);
        return;
    }
    if (!bset_m8(a0 + status, ST_X_FLIP)) {
        bclr_m8(a0 + status, ST_PUSHING);
        store_b(a0 + prev_anim, ANI_RUN);
    }
    sub_w(D(0), M68K.d[5]);
    move_w(D(1), lo_w(M68K.d[6]));
    neg_w(D(1));
    cmp_w(M68K.d[0], M68K.d[1]);
    if (!((int16_t)lo_w(M68K.d[0]) > (int16_t)lo_w(M68K.d[1]))) {
        add_w(D(0), M68K.d[5]);
        cmp_w(M68K.d[0], M68K.d[1]);
        if ((int16_t)lo_w(M68K.d[0]) > (int16_t)lo_w(M68K.d[1])) move_w(D(0), lo_w(M68K.d[1]));
    }
    store_w(a0 + inertia, lo_w(M68K.d[0]));
    store_b(a0 + anim, ANI_WALK);
}

static void m_MoveRight(void)
{
    uint32_t a0 = M68K.a[0];
    move_w(D(0), m68k_rd16(a0 + inertia));
    uint16_t d0 = lo_w(M68K.d[0]);
    if (d0 & 0x8000) {                                             /* Sonic_TurnRight */
        uint16_t d4 = lo_w(M68K.d[4]);
        add_w(D(0), d4);
        if ((uint32_t)d0 + d4 > 0xFFFF) move_w(D(0), 0x80);
        store_w(a0 + inertia, lo_w(M68K.d[0]));
        skid(a0, false);
        return;
    }
    if (bclr_m8(a0 + status, ST_X_FLIP)) {
        bclr_m8(a0 + status, ST_PUSHING);
        store_b(a0 + prev_anim, ANI_RUN);
    }
    add_w(D(0), M68K.d[5]);
    cmp_w(M68K.d[0], M68K.d[6]);
    if (!((int16_t)lo_w(M68K.d[0]) < (int16_t)lo_w(M68K.d[6]))) {
        sub_w(D(0), M68K.d[5]);
        cmp_w(M68K.d[0], M68K.d[6]);
        if ((int16_t)lo_w(M68K.d[0]) < (int16_t)lo_w(M68K.d[6])) move_w(D(0), lo_w(M68K.d[6]));
    }
    store_w(a0 + inertia, lo_w(M68K.d[0]));
    store_b(a0 + anim, ANI_WALK);
}

static void m_RollLeft(void)
{
    uint32_t a0 = M68K.a[0];
    move_w(D(0), m68k_rd16(a0 + inertia));
    uint16_t d0 = lo_w(M68K.d[0]);
    if (d0 != 0 && !(d0 & 0x8000)) {                               /* Sonic_BrakeRollingRight */
        uint16_t d4 = lo_w(M68K.d[4]);
        sub_w(D(0), d4);
        if (d0 < d4) move_w(D(0), 0xFF80);
        store_w(a0 + inertia, lo_w(M68K.d[0]));
        return;
    }
    bset_m8(a0 + status, ST_X_FLIP);
    store_b(a0 + anim, ANI_ROLL);
}

static void m_RollRight(void)
{
    uint32_t a0 = M68K.a[0];
    move_w(D(0), m68k_rd16(a0 + inertia));
    uint16_t d0 = lo_w(M68K.d[0]);
    if (d0 & 0x8000) {                                             /* Sonic_BrakeRollingLeft */
        uint16_t d4 = lo_w(M68K.d[4]);
        add_w(D(0), d4);
        if ((uint32_t)d0 + d4 > 0xFFFF) move_w(D(0), 0x80);
        store_w(a0 + inertia, lo_w(M68K.d[0]));
        return;
    }
    bclr_m8(a0 + status, ST_X_FLIP);
    store_b(a0 + anim, ANI_ROLL);
}

/* Sonic_SetRollSpeeds: x_vel / y_vel from the ground speed (x_vel within +/-$1000), walls */
static void set_roll_speeds(uint32_t a0)
{
    move_b(D(0), m68k_rd8(a0 + angle));
    abi_CalcSine();
    muls_w(D(0), (int16_t)m68k_rd16(a0 + inertia));
    asr_l(D(0), 8);
    store_w(a0 + y_vel, lo_w(M68K.d[0]));
    muls_w(D(1), (int16_t)m68k_rd16(a0 + inertia));
    asr_l(D(1), 8);
    cmp_w(M68K.d[1], 0x1000);
    if ((int16_t)lo_w(M68K.d[1]) > 0x1000) move_w(D(1), 0x1000);
    cmp_w(M68K.d[1], 0xF000);
    if ((int16_t)lo_w(M68K.d[1]) < -0x1000) move_w(D(1), 0xF000);
    store_w(a0 + x_vel, lo_w(M68K.d[1]));
    m_CheckWallsOnGround();
}

/* Obj01_Roll_ResetScr: the camera bias back to $60, then Sonic_SetRollSpeeds */
static void roll_reset_scr(uint32_t a0)
{
    uint16_t bias = m68k_rd16(P->bias);
    cmp_w(bias, 0x60);
    if (bias != 0x60) {
        if (bias < 0x60) add_m16(P->bias, 4);
        sub_m16(P->bias, 2);
    }
    set_roll_speeds(a0);
}

/* Sonic_RollSpeed: rolling on the ground: braking, friction, stop (or keep rolling in
 * pinball mode), speeds */
static void m_RollSpeed(void)
{
    uint32_t a0 = M68K.a[0];
    move_w(D(6), m68k_rd16(P->top_speed));
    add_w(D(6), M68K.d[6]);                                        /* asl.w #1,d6 */
    move_w(D(5), m68k_rd16(P->accel));
    asr_w(D(5), 1);
    if (P->sonic) move_w(D(4), 0x20);
    else { move_w(D(4), m68k_rd16(P->decel)); asr_w(D(4), 2); }   /* Tails: Sonic 1's */
    uint8_t sec = m68k_rd8(a0 + status_secondary);
    ccr_logic(sec, 8);
    if (sec & 0x80) { roll_reset_scr(a0); return; }                /* sliding */
    uint16_t lock = m68k_rd16(a0 + move_lock);
    tst_w(lock);
    if (!lock) {
        if (btst(m68k_rd8(P->held), BUTTON_LEFT)) m_RollLeft();
        if (btst(m68k_rd8(P->held), BUTTON_RIGHT)) m_RollRight();
    }
    move_w(D(0), m68k_rd16(a0 + inertia));                         /* Sonic_ApplyRollSpeed */
    uint16_t d0 = lo_w(M68K.d[0]), d5 = lo_w(M68K.d[5]);
    if (d0 != 0) {
        if (!(d0 & 0x8000)) { sub_w(D(0), d5); if (d0 < d5) move_w(D(0), 0); }
        else { add_w(D(0), d5); if ((uint32_t)d0 + d5 > 0xFFFF) move_w(D(0), 0); }
        store_w(a0 + inertia, lo_w(M68K.d[0]));
    }
    uint16_t in = m68k_rd16(a0 + inertia);                         /* Sonic_CheckRollStop */
    tst_w(in);
    if (in == 0) {
        uint8_t pin = m68k_rd8(a0 + pinball_mode);
        ccr_logic(pin, 8);
        if (!pin) {
            bclr_m8(a0 + status, ST_ROLLING);
            store_b(a0 + 0x16, P->y_radius);                       /* y_radius: standing */
            store_b(a0 + 0x17, 18 / 2);                            /* x_radius */
            store_b(a0 + anim, ANI_WAIT);
            sub_m16(a0 + y_pos, P->dy);
        } else {                                                   /* Sonic_KeepRolling */
            store_w(a0 + inertia, 0x400);
            if (btst(m68k_rd8(a0 + status), ST_X_FLIP)) neg_m16(a0 + inertia);
        }
    }
    roll_reset_scr(a0);
}

/* ---- In the air: hitting walls, ceilings and the floor; landing ---------------------- */

enum { obj_id = 0x00, x_radius = 0x17, y_radius = 0x16 };
#define CHAIN_BONUS_COUNTER 0xFFF7D0u
#define ANI_HANG2           0x14

/* move.w field(a0),field2(a0): logic flags */
static void copy_w(uint32_t a0, unsigned from, unsigned to)
{
    store_w(a0 + to, m68k_rd16(a0 + from));
}

/* Sonic_ResetOnFloor_Part3: on the ground again: no air, pushing, jump, flips, chain */
static void reset_part3(uint32_t a0)
{
    bclr_m8(a0 + status, ST_IN_AIR);
    bclr_m8(a0 + status, ST_PUSHING);
    bclr_m8(a0 + status, ST_ROLLJUMPING);
    store_b(a0 + jumping, 0);
    store_w(CHAIN_BONUS_COUNTER, 0);
    store_b(a0 + flip_angle, 0);
    store_b(a0 + flip_turned, 0);
    store_b(a0 + flips_remaining, 0);
    store_w(P->look_delay, 0);
    uint8_t an = m68k_rd8(a0 + anim);
    cmp_b(an, ANI_HANG2);
    if (an == ANI_HANG2) store_b(a0 + anim, ANI_WALK);
}

/* Sonic_ResetOnFloor_Part2 (Sonic: any other object goes to Tails') / Tails_ResetOnFloor_Part2:
 * no longer rolling: standing radius, back up */
static void reset_part2(uint32_t a0)
{
    if (P->sonic) {
        uint8_t id = m68k_rd8(a0 + obj_id);
        cmp_b(id, 1);
        if (id != 1) { call_routine(S2_Tails_ResetOnFloor_Part2); return; }
    }
    if (btst(m68k_rd8(a0 + status), ST_ROLLING)) {
        bclr_m8(a0 + status, ST_ROLLING);
        store_b(a0 + y_radius, P->y_radius);
        store_b(a0 + x_radius, 18 / 2);
        store_b(a0 + anim, ANI_WALK);
        sub_m16(a0 + y_pos, P->dy);
    }
    reset_part3(a0);
}

static void m_ResetOnFloor(void)
{
    uint32_t a0 = M68K.a[0];
    uint8_t pin = m68k_rd8(a0 + pinball_mode);
    ccr_logic(pin, 8);
    if (pin) { reset_part3(a0); return; }
    store_b(a0 + anim, ANI_WALK);
    reset_part2(a0);
}
static void m_ResetOnFloor_Part2(void) { reset_part2(M68K.a[0]); }

/* bsr.w probe; tst.w d1: true if inside (d1 < 0) */
static bool hit(void (*probe)(void))
{
    probe();
    tst_w(M68K.d[1]);
    return lo_w(M68K.d[1]) & 0x8000;
}

/* neg.b dN */
static void neg_b(uint32_t *d)
{
    uint8_t v = lo_b(*d);
    ccr_sub(0, v, 8);
    *d = set_b(*d, (uint8_t)(0u - v));
}

/* the tail after landing: inertia = y_vel, negated if the angle is on the left half */
static void inertia_from_y(uint32_t a0)
{
    copy_w(a0, y_vel, inertia);
    ccr_logic(M68K.d[3], 8);                                       /* tst.b d3 */
    if (lo_b(M68K.d[3]) & 0x80) neg_m16(a0 + inertia);
}

/* Sonic_HitFloor / Sonic_HitFloor2 */
static void hit_floor(uint32_t a0)
{
    uint16_t yv = m68k_rd16(a0 + y_vel);
    tst_w(yv);
    if (yv & 0x8000) return;
    if (!hit(abi_Sonic_CheckFloor)) return;
    add_m16(a0 + y_pos, lo_w(M68K.d[1]));
    store_b(a0 + angle, lo_b(M68K.d[3]));
    m_ResetOnFloor();
    store_w(a0 + y_vel, 0);
    copy_w(a0, x_vel, inertia);
}

/* Sonic_HitCeiling / Sonic_HitCeiling2, then the floor */
static void hit_ceiling(uint32_t a0)
{
    if (!hit(abi_Sonic_CheckCeiling)) { hit_floor(a0); return; }
    sub_m16(a0 + y_pos, lo_w(M68K.d[1]));
    uint16_t yv = m68k_rd16(a0 + y_vel);
    tst_w(yv);
    if (yv & 0x8000) store_w(a0 + y_vel, 0);
}

static void m_DoLevelCollision(void)
{
    uint32_t a0 = M68K.a[0];
    m68k_wr32(0xFFF796u, 0xFFFFD600u);                             /* Collision_addr */
    ccr_logic(0xFFFFD600u, 32);
    uint8_t top = m68k_rd8(a0 + 0x3E);
    cmp_b(top, 0xC);
    if (top != 0xC) { m68k_wr32(0xFFF796u, 0xFFFFD900u); ccr_logic(0xFFFFD900u, 32); }
    move_b(D(5), m68k_rd8(a0 + 0x3F));                             /* lrb_solid_bit */
    move_w(D(1), m68k_rd16(a0 + x_vel));
    move_w(D(2), m68k_rd16(a0 + y_vel));
    abi_CalcAngle();
    sub_b(D(0), 0x20);
    and_b(D(0), 0xC0);
    uint8_t q = lo_b(M68K.d[0]);
    cmp_b(q, 0x40);
    if (q == 0x40) {                                               /* Sonic_HitLeftWall */
        if (!hit(abi_CheckLeftWallDist)) { hit_ceiling(a0); return; }
        sub_m16(a0 + x_pos, lo_w(M68K.d[1]));
        store_w(a0 + x_vel, 0);
        copy_w(a0, y_vel, inertia);
        return;
    }
    cmp_b(q, 0x80);
    if (q == 0x80) {                                               /* Sonic_HitCeilingAndWalls */
        if (hit(abi_CheckLeftWallDist)) { sub_m16(a0 + x_pos, lo_w(M68K.d[1])); store_w(a0 + x_vel, 0); }
        if (hit(abi_CheckRightWallDist)) { add_m16(a0 + x_pos, lo_w(M68K.d[1])); store_w(a0 + x_vel, 0); }
        if (!hit(abi_Sonic_CheckCeiling)) return;
        sub_m16(a0 + y_pos, lo_w(M68K.d[1]));
        move_b(D(0), lo_b(M68K.d[3]));
        addi_b(D(0), 0x20);
        and_b(D(0), 0x40);
        if (lo_b(M68K.d[0]) == 0) { store_w(a0 + y_vel, 0); return; }
        store_b(a0 + angle, lo_b(M68K.d[3]));                      /* a steep ceiling: land on it */
        m_ResetOnFloor();
        inertia_from_y(a0);
        return;
    }
    cmp_b(q, 0xC0);
    if (q == 0xC0) {                                               /* Sonic_HitRightWall */
        if (!hit(abi_CheckRightWallDist)) { hit_ceiling(a0); return; }
        add_m16(a0 + x_pos, lo_w(M68K.d[1]));
        store_w(a0 + x_vel, 0);
        copy_w(a0, y_vel, inertia);
        return;
    }
    /* moving down */
    if (hit(abi_CheckLeftWallDist)) { sub_m16(a0 + x_pos, lo_w(M68K.d[1])); store_w(a0 + x_vel, 0); }
    if (hit(abi_CheckRightWallDist)) { add_m16(a0 + x_pos, lo_w(M68K.d[1])); store_w(a0 + x_vel, 0); }
    if (!hit(abi_Sonic_CheckFloor)) return;
    move_b(D(2), m68k_rd8(a0 + y_vel));
    add_b(D(2), 8);
    neg_b(D(2));
    cmp_b(M68K.d[1], M68K.d[2]);
    if (!((int8_t)lo_b(M68K.d[1]) >= (int8_t)lo_b(M68K.d[2]))) {
        cmp_b(M68K.d[0], M68K.d[2]);
        if ((int8_t)lo_b(M68K.d[0]) < (int8_t)lo_b(M68K.d[2])) return;
    }
    add_m16(a0 + y_pos, lo_w(M68K.d[1]));
    store_b(a0 + angle, lo_b(M68K.d[3]));
    m_ResetOnFloor();
    move_b(D(0), lo_b(M68K.d[3]));
    addi_b(D(0), 0x20);
    and_b(D(0), 0x40);
    if (lo_b(M68K.d[0]) != 0) {                                    /* loc_1AF68: a steep slope */
        store_w(a0 + x_vel, 0);
        uint16_t yv = m68k_rd16(a0 + y_vel);
        cmp_w(yv, 0xFC0);
        if ((int16_t)yv > 0xFC0) store_w(a0 + y_vel, 0xFC0);
        inertia_from_y(a0);
        return;
    }
    move_b(D(0), lo_b(M68K.d[3]));
    addi_b(D(0), 0x10);
    and_b(D(0), 0x20);
    if (lo_b(M68K.d[0]) != 0) {                                    /* a medium slope: half */
        asr_m16(a0 + y_vel);
        inertia_from_y(a0);
        return;
    }
    store_w(a0 + y_vel, 0);                                        /* flat */
    copy_w(a0, x_vel, inertia);
}

/* ---- Sonic_Move: walking, standing still (balancing at edges), looking up, ducking ---- */

enum { width_pixels = 0x19, next_tilt = 0x36, tilt = 0x37, interact = 0x3D };
enum { ST_ON_OBJECT = 3, BUTTON_UP = 0, BUTTON_DOWN = 1 };
enum { ANI_BALANCE = 6, ANI_LOOKUP = 7, ANI_DUCK = 8, ANI_BALANCE2 = 0xC, ANI_BALANCE3 = 0x1D,
       ANI_BALANCE4 = 0x1E };
#define OBJECT_RAM   0xFFFFB000u

/* Obj01_ResetScr_Part2: the camera bias back to $60, then Obj01_UpdateSpeedOnGround */
static void move_reset_scr_part2(void)
{
    uint16_t bias = m68k_rd16(P->bias);
    cmp_w(bias, 0x60);
    if (bias != 0x60) {
        if (bias < 0x60) add_m16(P->bias, 4);
        sub_m16(P->bias, 2);
    }
    m_UpdateSpeedOnGround();
}

/* Obj01_ResetScr: the look delay back to 0 */
static void move_reset_scr(void)
{
    store_w(P->look_delay, 0);
    move_reset_scr_part2();
}

/* Sonic_Lookup / Sonic_Duck: after $78 frames the camera bias moves to $C8 / 8 by 2 */
static void lookup(uint32_t a0)
{
    uint8_t held = m68k_rd8(P->held);
    bool up = btst(held, BUTTON_UP);
    if (!up && !btst(m68k_rd8(P->held), BUTTON_DOWN)) { move_reset_scr(); return; }
    store_b(a0 + anim, up ? ANI_LOOKUP : ANI_DUCK);
    add_m16(P->look_delay, 1);
    uint16_t n = m68k_rd16(P->look_delay);
    cmp_w(n, 0x78);
    if (n < 0x78) { move_reset_scr_part2(); return; }
    store_w(P->look_delay, 0x78);
    uint16_t end = up ? 0xC8 : 8;
    uint16_t bias = m68k_rd16(P->bias);
    cmp_w(bias, end);
    if (bias != end) {
        if (up) add_m16(P->bias, 2);
        else sub_m16(P->bias, 2);
    }
    m_UpdateSpeedOnGround();
}

/* the far balance animation: Balance2, or Balance4 turning to face the edge (bclr on the
 * right, bset on the left) */
static void balance_far(uint32_t a0, bool facing, bool right)
{
    if (!facing) { store_b(a0 + anim, ANI_BALANCE2); return; }
    store_b(a0 + anim, ANI_BALANCE4);
    if (right) bclr_m8(a0 + status, ST_X_FLIP); else bset_m8(a0 + status, ST_X_FLIP);
}

/* Sonic_BalanceOnObjRight / Sonic_BalanceOnObjLeft (d1 = x on the object, d2 = its width - 2) */
static void balance_on_obj(uint32_t a0, bool right)
{
    bool flip = btst(m68k_rd8(a0 + status), ST_X_FLIP);
    bool facing = right ? flip : !flip;                            /* facing away from the edge */
    store_b(a0 + anim, facing ? ANI_BALANCE3 : ANI_BALANCE);
    bool far;
    if (right) {
        add_w(D(2), 6);                                            /* addq.w #6,d2 */
        cmp_w(M68K.d[1], M68K.d[2]);
        far = (int16_t)lo_w(M68K.d[1]) >= (int16_t)lo_w(M68K.d[2]);
    } else {
        cmp_w(M68K.d[1], 0xFFFC);
        far = (int16_t)lo_w(M68K.d[1]) < -4;
    }
    if (far) balance_far(a0, facing, right);
    move_reset_scr();
}

/* Sonic_Balance's edges: d3 = x -/+ 6 checked, then the far animation */
static void balance_edge(uint32_t a0, bool right)
{
    bool flip = btst(m68k_rd8(a0 + status), ST_X_FLIP);
    bool facing = right ? flip : !flip;
    store_b(a0 + anim, facing ? ANI_BALANCE3 : ANI_BALANCE);
    move_w(D(3), m68k_rd16(a0 + x_pos));
    if (right) sub_w(D(3), 6); else add_w(D(3), 6);
    abi_ChkFloorEdge_Part2();
    cmp_w(M68K.d[1], 0xC);
    if ((int16_t)lo_w(M68K.d[1]) >= 0xC) balance_far(a0, facing, right);
    move_reset_scr();
}

/* SuperSonic_Balance*: one animation, facing the edge */
static void super_balance(uint32_t a0, bool right)
{
    if (right) bclr_m8(a0 + status, ST_X_FLIP); else bset_m8(a0 + status, ST_X_FLIP);
    store_b(a0 + anim, ANI_BALANCE);
    move_reset_scr();
}

static void m_Move(void)
{
    uint32_t a0 = M68K.a[0];
    move_w(D(6), m68k_rd16(P->top_speed));
    move_w(D(5), m68k_rd16(P->accel));
    move_w(D(4), m68k_rd16(P->decel));
    uint8_t sec = m68k_rd8(a0 + status_secondary);
    ccr_logic(sec, 8);
    if (sec & 0x80) { m_Traction(); return; }              /* sliding */
    uint16_t lock = m68k_rd16(a0 + move_lock);
    tst_w(lock);
    if (lock) { move_reset_scr(); return; }
    if (btst(m68k_rd8(P->held), BUTTON_LEFT)) m_MoveLeft();
    if (btst(m68k_rd8(P->held), BUTTON_RIGHT)) m_MoveRight();
    move_b(D(0), m68k_rd8(a0 + angle));
    addi_b(D(0), 0x20);
    and_b(D(0), 0xC0);
    if (lo_b(M68K.d[0]) != 0) { move_reset_scr(); return; }
    uint16_t in = m68k_rd16(a0 + inertia);
    tst_w(in);
    if (in != 0) { move_reset_scr(); return; }
    bclr_m8(a0 + status, ST_PUSHING);                              /* standing still */
    store_b(a0 + anim, ANI_WAIT);
    if (btst(m68k_rd8(a0 + status), ST_ON_OBJECT)) {
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + interact));
        lsl_w(D(0), 6);
        M68K.a[1] = OBJECT_RAM + (uint32_t)(int32_t)(int16_t)lo_w(M68K.d[0]);
        uint32_t a1 = M68K.a[1];
        uint8_t st = m68k_rd8(a1 + status);
        ccr_logic(st, 8);
        if (st & 0x80) { lookup(a0); return; }                     /* no balancing on it */
        moveq(D(1), 0);
        move_b(D(1), m68k_rd8(a1 + width_pixels));
        move_w(D(2), lo_w(M68K.d[1]));
        add_w(D(2), M68K.d[2]);
        sub_w(D(2), 2);
        add_w(D(1), m68k_rd16(a0 + x_pos));
        sub_w(D(1), m68k_rd16(a1 + x_pos));
        if (!P->sonic) sub_w(D(2), 2);                             /* Tails: width * 2 - 4 */
        bool super = super_flag();
        uint16_t lim = P->sonic ? 2 : 4;
        cmp_w(M68K.d[1], lim);
        if ((int16_t)lo_w(M68K.d[1]) < (int16_t)lim) {
            if (super || !P->sonic) super_balance(a0, false); else balance_on_obj(a0, false);
            return;
        }
        cmp_w(M68K.d[1], M68K.d[2]);
        if ((int16_t)lo_w(M68K.d[1]) >= (int16_t)lo_w(M68K.d[2])) {
            if (super || !P->sonic) super_balance(a0, true); else balance_on_obj(a0, true);
            return;
        }
        lookup(a0);
        return;
    }
    abi_ChkFloorEdge();                                            /* Sonic_Balance */
    cmp_w(M68K.d[1], 0xC);
    if ((int16_t)lo_w(M68K.d[1]) < 0xC) { lookup(a0); return; }
    bool super = super_flag();
    uint8_t nt = m68k_rd8(a0 + next_tilt);
    cmp_b(nt, 3);
    if (nt == 3) { if (super || !P->sonic) super_balance(a0, true); else balance_edge(a0, true); return; }
    uint8_t t = m68k_rd8(a0 + tilt);
    cmp_b(t, 3);
    if (t != 3) { lookup(a0); return; }
    if (super || !P->sonic) super_balance(a0, false); else balance_edge(a0, false);
}

/* ---- Sonic_Roll: down at $80 or more of ground speed (no left / right) rolls ---------- */

#define SND_ROLL 0xBE

static void m_Roll(void)
{
    uint32_t a0 = M68K.a[0];
    uint8_t sec = m68k_rd8(a0 + status_secondary);
    ccr_logic(sec, 8);
    if (sec & 0x80) return;                                        /* sliding */
    move_w(D(0), m68k_rd16(a0 + inertia));                         /* mvabs.w */
    if (lo_w(M68K.d[0]) & 0x8000) neg_w(D(0));
    cmp_w(M68K.d[0], 0x80);
    if (lo_w(M68K.d[0]) < 0x80) return;
    move_b(D(0), m68k_rd8(P->held));
    and_b(D(0), 0x0C);
    if (lo_b(M68K.d[0]) != 0) return;
    if (!btst(m68k_rd8(P->held), BUTTON_DOWN)) return;
    if (btst(m68k_rd8(a0 + status), ST_ROLLING)) return;
    bset_m8(a0 + status, ST_ROLLING);                              /* Obj01_DoRoll */
    store_b(a0 + y_radius, 28 / 2);
    store_b(a0 + x_radius, 14 / 2);
    store_b(a0 + anim, ANI_ROLL);
    add_m16(a0 + y_pos, P->dy);
    move_w(D(0), SND_ROLL);
    call_routine(S2_PlaySound);
    uint16_t in = m68k_rd16(a0 + inertia);
    tst_w(in);
    if (in == 0) store_w(a0 + inertia, 0x200);
}

/* ---- Jumping and the spindash: both leave the mode routine early (addq.l #4,sp) -------- */

enum { anim_frame = 0x1B, spindash_flag = 0x39, spindash_counter = 0x3A };
enum { ANI_SPINDASH = 9, ANI_BLINK = 0xA, ANI_GETUP = 0xB };
#define SPINDASH_SPEEDS_SUPER 0x01AD1Eu
#define SND_JUMP            0xA0
#define SND_SPINDASH_RELEASE 0xBC
#define SND_SPINDASH_REV    0xE0

/* clr.b (a): the 68000 reads before it writes */
static void clr_m8(uint32_t a) { (void)m68k_rd8(a); m68k_wr8(a, 0); ccr_logic(0, 8); }

/* move.b (Ctrl_1_Press_Logical).w,d0; andi.b #A|B|C,d0: true if one was pressed */
static bool pressed_abc(void)
{
    move_b(D(0), m68k_rd8(P->press));
    and_b(D(0), 0x70);
    return lo_b(M68K.d[0]) != 0;
}

/* Sonic_Jump: A, B or C with room overhead: true when Sonic jumped (the mode ends) */
static bool sonic_jump(uint32_t a0)
{
    if (!pressed_abc()) return false;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + angle));
    addi_b(D(0), 0x80);
    abi_CalcRoomOverHead();
    cmp_w(M68K.d[1], 6);
    if ((int16_t)lo_w(M68K.d[1]) < 6) return false;
    move_w(D(2), 0x680);
    bool super = super_flag();
    if (super) move_w(D(2), 0x800);
    if (btst(m68k_rd8(a0 + status), ST_UNDERWATER)) move_w(D(2), 0x380);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + angle));
    sub_b(D(0), 0x40);
    abi_CalcSine();
    muls_w(D(1), (int16_t)lo_w(M68K.d[2]));
    asr_l(D(1), 8);
    add_m16(a0 + x_vel, lo_w(M68K.d[1]));
    muls_w(D(0), (int16_t)lo_w(M68K.d[2]));
    asr_l(D(0), 8);
    add_m16(a0 + y_vel, lo_w(M68K.d[0]));
    bset_m8(a0 + status, ST_IN_AIR);
    bclr_m8(a0 + status, ST_PUSHING);
    store_b(a0 + jumping, 1);
    clr_m8(a0 + stick_to_convex);
    move_w(D(0), SND_JUMP);
    call_routine(S2_PlaySound);
    store_b(a0 + y_radius, P->y_radius);
    store_b(a0 + x_radius, 18 / 2);
    if (btst(m68k_rd8(a0 + status), ST_ROLLING)) {                /* Sonic_RollJump */
        bset_m8(a0 + status, ST_ROLLJUMPING);
        return true;
    }
    store_b(a0 + y_radius, 28 / 2);
    store_b(a0 + x_radius, 14 / 2);
    store_b(a0 + anim, ANI_ROLL);
    bset_m8(a0 + status, ST_ROLLING);
    add_m16(a0 + y_pos, P->dy);
    return true;
}

/* Obj01_Spindash_ResetScr: the camera bias back to $60, the level bounds, the ground */
static void spindash_reset_scr(void)
{
    uint16_t bias = m68k_rd16(P->bias);
    cmp_w(bias, 0x60);
    if (bias != 0x60) {
        if (bias < 0x60) add_m16(P->bias, 4);
        sub_m16(P->bias, 2);
    }
    m_LevelBound();
    abi_AnglePos();
}

/* Sonic_UpdateSpindash: down held charges (A / B / C revs, the charge decays), else the
 * release: rolling at $800-$C00 ($B00-$F00 as Super Sonic) */
static void update_spindash(uint32_t a0)
{
    move_b(D(0), m68k_rd8(P->held));
    if (btst(M68K.d[0], BUTTON_DOWN)) {                            /* Sonic_ChargingSpindash */
        uint16_t c = m68k_rd16(a0 + spindash_counter);
        tst_w(c);
        if (c) {
            move_w(D(0), m68k_rd16(a0 + spindash_counter));
            lsr_w(D(0), 5);
            uint16_t d0 = lo_w(M68K.d[0]);
            sub_m16(a0 + spindash_counter, d0);
            if (c < d0) store_w(a0 + spindash_counter, 0);
        }
        if (pressed_abc()) {
            store_w(a0 + anim, ANI_SPINDASH << 8 | ANI_WALK);
            move_w(D(0), SND_SPINDASH_REV);
            call_routine(S2_PlaySound);
            add_m16(a0 + spindash_counter, 0x200);
            uint16_t n = m68k_rd16(a0 + spindash_counter);
            cmp_w(n, 0x800);
            if (n >= 0x800) store_w(a0 + spindash_counter, 0x800);
        }
        spindash_reset_scr();
        return;
    }
    store_b(a0 + y_radius, 28 / 2);
    store_b(a0 + x_radius, 14 / 2);
    store_b(a0 + anim, ANI_ROLL);
    add_m16(a0 + y_pos, P->dy);
    store_b(a0 + spindash_flag, 0);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + spindash_counter));
    add_w(D(0), M68K.d[0]);
    uint16_t i = lo_w(M68K.d[0]);
    store_w(a0 + inertia, m68k_rd16(P->spindash_speeds + i));
    bool super = super_flag();
    if (super) store_w(a0 + inertia, m68k_rd16(SPINDASH_SPEEDS_SUPER + i));
    move_w(D(0), m68k_rd16(a0 + inertia));
    sub_w(D(0), 0x800);
    add_w(D(0), M68K.d[0]);
    and_w(D(0), 0x1F00);
    neg_w(D(0));
    add_w(D(0), 0x2000);
    store_w(P->hscroll_delay, lo_w(M68K.d[0]));
    if (btst(m68k_rd8(a0 + status), ST_X_FLIP)) neg_m16(a0 + inertia);
    bset_m8(a0 + status, ST_ROLLING);
    store_b(P->dust + anim, 0);
    move_w(D(0), SND_SPINDASH_RELEASE);
    call_routine(S2_PlaySound);
    spindash_reset_scr();
}

/* Sonic_CheckSpindash: ducking + A / B / C starts it: true when the mode ends here */
static bool check_spindash(uint32_t a0)
{
    uint8_t f = m68k_rd8(a0 + spindash_flag);
    ccr_logic(f, 8);
    if (f) { update_spindash(a0); return true; }
    uint8_t an = m68k_rd8(a0 + anim);
    cmp_b(an, ANI_DUCK);
    if (an != ANI_DUCK) return false;
    if (!pressed_abc()) return false;
    store_b(a0 + anim, ANI_SPINDASH);
    move_w(D(0), SND_SPINDASH_REV);
    call_routine(S2_PlaySound);
    store_b(a0 + spindash_flag, 1);
    store_w(a0 + spindash_counter, 0);
    uint8_t air = m68k_rd8(a0 + air_left);
    cmp_b(air, 12);
    if (air >= 12) store_b(P->dust + anim, 2);
    m_LevelBound();
    abi_AnglePos();
    return true;
}

/* ---- The modes: on the ground, in the air, rolling, jumping --------------------------- */

static void m_MdNormal(void)
{
    uint32_t a0 = M68K.a[0];
    if (check_spindash(a0)) return;
    if (sonic_jump(a0)) return;
    m_SlopeResist();
    m_Move();
    m_Roll();
    m_LevelBound();
    abi_SpeedToPos();
    abi_AnglePos();
    m_SlopeRepel();
}

/* Obj01_MdNormal_Checks: waiting: the blink / get up animations while a button is held */
static void m_MdNormal_Checks(void)
{
    uint32_t a0 = M68K.a[0];
    if (pressed_abc()) { m_MdNormal(); return; }
    uint8_t an = m68k_rd8(a0 + anim);
    cmp_b(an, ANI_BLINK);
    if (an == ANI_BLINK) return;
    an = m68k_rd8(a0 + anim);
    cmp_b(an, ANI_GETUP);
    if (an == ANI_GETUP) return;
    an = m68k_rd8(a0 + anim);
    cmp_b(an, ANI_WAIT);
    if (an != ANI_WAIT) { m_MdNormal(); return; }
    uint8_t fr = m68k_rd8(a0 + anim_frame);
    cmp_b(fr, 0x1E);
    if (fr < 0x1E) { m_MdNormal(); return; }
    move_b(D(0), m68k_rd8(P->held));
    and_b(D(0), 0x7F);
    if (lo_b(M68K.d[0]) == 0) return;
    store_b(a0 + anim, ANI_BLINK);
    fr = m68k_rd8(a0 + anim_frame);
    cmp_b(fr, 0xAC);
    if (fr < 0xAC) return;
    store_b(a0 + anim, ANI_GETUP);
}

/* Obj01_MdAir / Obj01_MdJump (the same code) */
static void md_air(void)
{
    uint32_t a0 = M68K.a[0];
    m_JumpHeight();
    m_ChgJumpDir();
    m_LevelBound();
    abi_ObjectFall();
    if (btst(m68k_rd8(a0 + status), ST_UNDERWATER)) sub_m16(a0 + y_vel, 0x28);
    m_JumpAngle();
    m_DoLevelCollision();
}

static void m_MdRoll(void)
{
    uint32_t a0 = M68K.a[0];
    uint8_t pin = m68k_rd8(a0 + pinball_mode);
    ccr_logic(pin, 8);
    if (!pin && sonic_jump(a0)) return;
    m_RollRepel();
    m_RollSpeed();
    m_LevelBound();
    abi_SpeedToPos();
    abi_AnglePos();
    m_SlopeRepel();
}

/* ---- The routines: Sonic's and Tails' entry points -------------------------------------- */

/* run m for the player p (P restored after: original code called from here could come back) */
static void as(const mover *p, void (*m)(void))
{
    const mover *old = P;
    P = p;
    m();
    P = old;
}
void abi_Sonic_JumpPeakDecelerate(void) { as(&SONIC, m_JumpPeakDecelerate); }
void abi_Tails_JumpPeakDecelerate(void) { as(&TAILS, m_JumpPeakDecelerate); }
void abi_Obj01_Jump_ResetScr(void) { as(&SONIC, m_Jump_ResetScr); }
void abi_Obj02_Jump_ResetScr(void) { as(&TAILS, m_Jump_ResetScr); }
void abi_Sonic_ChgJumpDir(void) { as(&SONIC, m_ChgJumpDir); }
void abi_Tails_ChgJumpDir(void) { as(&TAILS, m_ChgJumpDir); }
void abi_Sonic_LevelBound(void) { as(&SONIC, m_LevelBound); }
void abi_Tails_LevelBound(void) { as(&TAILS, m_LevelBound); }
void abi_Sonic_UpVelCap(void) { as(&SONIC, m_UpVelCap); }
void abi_Tails_UpVelCap(void) { as(&TAILS, m_UpVelCap); }
void abi_Sonic_JumpHeight(void) { as(&SONIC, m_JumpHeight); }
void abi_Tails_JumpHeight(void) { as(&TAILS, m_JumpHeight); }
void abi_Sonic_SlopeResist(void) { as(&SONIC, m_SlopeResist); }
void abi_Tails_SlopeResist(void) { as(&TAILS, m_SlopeResist); }
void abi_Sonic_RollRepel(void) { as(&SONIC, m_RollRepel); }
void abi_Tails_RollRepel(void) { as(&TAILS, m_RollRepel); }
void abi_Sonic_SlopeRepel(void) { as(&SONIC, m_SlopeRepel); }
void abi_Tails_SlopeRepel(void) { as(&TAILS, m_SlopeRepel); }
void abi_Sonic_JumpAngle(void) { as(&SONIC, m_JumpAngle); }
void abi_Tails_JumpAngle(void) { as(&TAILS, m_JumpAngle); }
void abi_Obj01_CheckWallsOnGround(void) { as(&SONIC, m_CheckWallsOnGround); }
void abi_Obj02_CheckWallsOnGround(void) { as(&TAILS, m_CheckWallsOnGround); }
void abi_Obj01_Traction(void) { as(&SONIC, m_Traction); }
void abi_Obj02_Traction(void) { as(&TAILS, m_Traction); }
void abi_Obj01_UpdateSpeedOnGround(void) { as(&SONIC, m_UpdateSpeedOnGround); }
void abi_Obj02_UpdateSpeedOnGround(void) { as(&TAILS, m_UpdateSpeedOnGround); }
void abi_Sonic_MoveLeft(void) { as(&SONIC, m_MoveLeft); }
void abi_Tails_MoveLeft(void) { as(&TAILS, m_MoveLeft); }
void abi_Sonic_MoveRight(void) { as(&SONIC, m_MoveRight); }
void abi_Tails_MoveRight(void) { as(&TAILS, m_MoveRight); }
void abi_Sonic_RollLeft(void) { as(&SONIC, m_RollLeft); }
void abi_Tails_RollLeft(void) { as(&TAILS, m_RollLeft); }
void abi_Sonic_RollRight(void) { as(&SONIC, m_RollRight); }
void abi_Tails_RollRight(void) { as(&TAILS, m_RollRight); }
void abi_Sonic_RollSpeed(void) { as(&SONIC, m_RollSpeed); }
void abi_Tails_RollSpeed(void) { as(&TAILS, m_RollSpeed); }
void abi_Sonic_ResetOnFloor(void) { as(&SONIC, m_ResetOnFloor); }
void abi_Sonic_ResetOnFloor_Part2(void) { as(&SONIC, m_ResetOnFloor_Part2); }
void abi_Tails_ResetOnFloor(void) { as(&TAILS, m_ResetOnFloor); }
void abi_Tails_ResetOnFloor_Part2(void) { as(&TAILS, m_ResetOnFloor_Part2); }
void abi_Sonic_DoLevelCollision(void) { as(&SONIC, m_DoLevelCollision); }
void abi_Tails_DoLevelCollision(void) { as(&TAILS, m_DoLevelCollision); }
void abi_Sonic_Move(void) { as(&SONIC, m_Move); }
void abi_Tails_Move(void) { as(&TAILS, m_Move); }
void abi_Sonic_Roll(void) { as(&SONIC, m_Roll); }
void abi_Tails_Roll(void) { as(&TAILS, m_Roll); }
void abi_Obj01_MdNormal(void) { as(&SONIC, m_MdNormal); }
void abi_Obj02_MdNormal(void) { as(&TAILS, m_MdNormal); }
void abi_Obj01_MdNormal_Checks(void) { as(&SONIC, m_MdNormal_Checks); }
void abi_Obj01_MdAir(void) { as(&SONIC, md_air); }
void abi_Obj02_MdAir(void) { as(&TAILS, md_air); }
void abi_Obj01_MdJump(void) { as(&SONIC, md_air); }
void abi_Obj02_MdJump(void) { as(&TAILS, md_air); }
void abi_Obj01_MdRoll(void) { as(&SONIC, m_MdRoll); }
void abi_Obj02_MdRoll(void) { as(&TAILS, m_MdRoll); }
