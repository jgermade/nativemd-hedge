/*
 * sonic.c - Sonic's object, the parts in C so far (s1disasm: _incObj/01 Sonic.asm;
 * FixBugs = 0). Leaf subroutines first: slope resistance, slope repel, jump angle,
 * reset on floor.
 */
#include "sonic1.h"
#include "ops.h"

#define D(n) (&M68K.d[n])

enum { obY = 0x0C, obInertia = 0x14, obHeight = 0x16, obWidth = 0x17, obAnim = 0x1C,
       obStatus = 0x22, obAngle = 0x26, sticktoconvex = 0x38, jumping = 0x3C, locktime = 0x3E };
enum { IN_AIR = 1, ROLLING = 2, ROLLJUMPING = 4, PUSHING = 5 };

/* Sonic_SlopeResistWalk / Sonic_SlopeResistRoll: gravity along the slope into obInertia */
static bool slope_force(uint32_t a0, int16_t factor)
{
    move_b(D(0), m68k_rd8(a0 + obAngle));
    addi_b(D(0), 0x60);
    cmp_b(M68K.d[0], 0xC0);
    if (lo_b(M68K.d[0]) >= 0xC0) return false;   /* not steep enough */
    move_b(D(0), m68k_rd8(a0 + obAngle));
    abi_CalcSine();
    muls_w(D(0), factor);
    asr_l(D(0), 8);
    return true;
}

void abi_Sonic_SlopeResistWalk(void)
{
    uint32_t a0 = M68K.a[0];
    if (!slope_force(a0, 0x20)) return;
    uint16_t in = m68k_rd16(a0 + obInertia);
    tst_w(in);
    if (in == 0) return;                     /* standing still */
    if (!(in & 0x8000)) {
        tst_w(M68K.d[0]);
        if (lo_w(M68K.d[0]) == 0) return;
    }
    add_m16(a0 + obInertia, lo_w(M68K.d[0]));
}

void abi_Sonic_SlopeResistRoll(void)
{
    uint32_t a0 = M68K.a[0];
    if (!slope_force(a0, 0x50)) return;
    uint16_t in = m68k_rd16(a0 + obInertia);
    tst_w(in);
    tst_w(M68K.d[0]);
    bool down = (in & 0x8000) ? (lo_w(M68K.d[0]) & 0x8000) != 0 : !(lo_w(M68K.d[0]) & 0x8000);
    if (!down) asr_l(D(0), 2);               /* uphill: a quarter of the force */
    add_m16(a0 + obInertia, lo_w(M68K.d[0]));
}

void abi_Sonic_SlopeRepel(void)
{
    uint32_t a0 = M68K.a[0];
    uint8_t gear = m68k_rd8(a0 + sticktoconvex);
    ccr_logic(gear, 8);
    if (gear) return;                        /* on an SBZ gear */
    uint16_t lock = m68k_rd16(a0 + locktime);
    tst_w(lock);
    if (lock) { sub_m16(a0 + locktime, 1); return; }
    move_b(D(0), m68k_rd8(a0 + obAngle));
    addi_b(D(0), 0x20);
    and_b(D(0), 0xC0);
    if (lo_b(M68K.d[0]) == 0) return;        /* on the floor */
    move_w(D(0), m68k_rd16(a0 + obInertia));
    if (lo_w(M68K.d[0]) & 0x8000) neg_w(D(0));
    cmp_w(M68K.d[0], 0x280);
    if (lo_w(M68K.d[0]) >= 0x280) return;    /* fast enough to stay on the wall */
    m68k_clr16(a0 + obInertia);
    ccr_logic(0, 16);
    bset_m8(a0 + obStatus, IN_AIR);
    m68k_wr16(a0 + locktime, 30);
    ccr_logic(30, 16);
}

void abi_Sonic_JumpAngle(void)
{
    uint32_t a0 = M68K.a[0];
    move_b(D(0), m68k_rd8(a0 + obAngle));
    uint8_t a = lo_b(M68K.d[0]);
    if (a == 0) return;
    if (a & 0x80) {
        addi_b(D(0), 2);                     /* addq.b #2: towards 0 */
        if (M68K.sr & M68K_SR_C) moveq(D(0), 0);
    } else {
        sub_b(D(0), 2);
        if (M68K.sr & M68K_SR_C) moveq(D(0), 0);
    }
    m68k_wr8(a0 + obAngle, lo_b(M68K.d[0]));
    ccr_logic(M68K.d[0], 8);
}

void abi_Sonic_ResetOnFloor(void)
{
    uint32_t a0 = M68K.a[0];
    btst(m68k_rd8(a0 + obStatus), ROLLJUMPING);  /* (three nops either way) */
    bclr_m8(a0 + obStatus, PUSHING);
    bclr_m8(a0 + obStatus, IN_AIR);
    bclr_m8(a0 + obStatus, ROLLJUMPING);
    if (s1_fixbugs) m68k_wr8(a0 + obAnim, 0);   /* MOD(fixbugs): id_Walk on every landing */
    if (btst(m68k_rd8(a0 + obStatus), ROLLING)) {
        bclr_m8(a0 + obStatus, ROLLING);
        m68k_wr8(a0 + obHeight, 38 / 2);
        m68k_wr8(a0 + obWidth, 18 / 2);
        if (!s1_fixbugs)
        m68k_wr8(a0 + obAnim, 0);            /* id_Walk (FixBugs = 0: only from a roll) */
        sub_m16(a0 + obY, 38 / 2 - 28 / 2);
    }
    m68k_wr8(a0 + jumping, 0);
    m68k_wr16(S1_v_itembonus, 0);            /* end of the combo chain */
    ccr_logic(0, 16);
}

/* ---- Sonic_Move: walking on the ground (and Sonic_MoveLeft / Sonic_MoveRight) ------------ */

enum { obX = 0x08, obVelX = 0x10, obVelY = 0x12, obActWid = 0x19, obPrevAni = 0x1D,
       angleright = 0x36, angleleft = 0x37, standonobject = 0x3D };
enum { XFLIP = 0, ON_OBJECT = 3 };
#define ID_WALK 0
#define ID_RUN 1
#define ID_WAIT 5
#define ID_BALANCE 6
#define ID_LOOKUP 7
#define ID_DUCK 8
#define ID_STOP 0x0D
#define SFX_SKID 0xA4

static void move_b_mem(uint32_t a, uint8_t v)  { m68k_wr8(a, v); ccr_logic(v, 8); }
static void move_w_mem(uint32_t a, uint16_t v) { m68k_wr16(a, v); ccr_logic(v, 16); }

/* the skid check after a change of direction (FixBugs = 0: the angle overwrites d0.b) */
static void skid_check(uint32_t a0, bool left)
{
    int r = s1_fixbugs ? 1 : 0;              /* MOD(fixbugs): the angle in d1, d0 kept */
    move_b(D(r), m68k_rd8(a0 + obAngle));
    addi_b(D(r), 0x20);
    and_b(D(r), 0xC0);
    if (lo_b(M68K.d[r]) != 0) return;        /* on a wall or ceiling */
    int16_t v = (int16_t)lo_w(M68K.d[0]);
    cmp_w(M68K.d[0], left ? 0x400 : 0xFC00);
    if (left ? v < 0x400 : v > -0x400) return;
    m68k_wr8(a0 + obAnim, ID_STOP);
    if (left) bclr_m8(a0 + obStatus, XFLIP);
    else bset_m8(a0 + obStatus, XFLIP);
    move_w(D(0), SFX_SKID);
    abi_QueueSound2();
}

void abi_Sonic_MoveLeft(void)
{
    uint32_t a0 = M68K.a[0];
    move_w(D(0), m68k_rd16(a0 + obInertia));
    uint16_t in = lo_w(M68K.d[0]);
    if (in != 0 && !(in & 0x8000)) {         /* moving right: decelerate */
        sub_w(D(0), M68K.d[4]);
        if (M68K.sr & M68K_SR_C) move_w(D(0), 0xFF80);
        move_w_mem(a0 + obInertia, lo_w(M68K.d[0]));
        skid_check(a0, true);
        return;
    }
    if (!bset_m8(a0 + obStatus, XFLIP)) {    /* turning to face left */
        bclr_m8(a0 + obStatus, PUSHING);
        move_b_mem(a0 + obPrevAni, ID_RUN);
    }
    sub_w(D(0), M68K.d[5]);                  /* accelerate */
    move_w(D(1), lo_w(M68K.d[6]));
    neg_w(D(1));
    cmp_w(M68K.d[0], M68K.d[1]);
    if ((int16_t)lo_w(M68K.d[0]) <= (int16_t)lo_w(M68K.d[1])) move_w(D(0), lo_w(M68K.d[1]));
    m68k_wr16(a0 + obInertia, lo_w(M68K.d[0]));
    move_b_mem(a0 + obAnim, ID_WALK);
}

void abi_Sonic_MoveRight(void)
{
    uint32_t a0 = M68K.a[0];
    move_w(D(0), m68k_rd16(a0 + obInertia));
    if (lo_w(M68K.d[0]) & 0x8000) {          /* moving left: decelerate */
        add_w(D(0), M68K.d[4]);
        if (M68K.sr & M68K_SR_C) move_w(D(0), 0x80);
        move_w_mem(a0 + obInertia, lo_w(M68K.d[0]));
        skid_check(a0, false);
        return;
    }
    if (bclr_m8(a0 + obStatus, XFLIP)) {     /* turning to face right */
        bclr_m8(a0 + obStatus, PUSHING);
        move_b_mem(a0 + obPrevAni, ID_RUN);
    }
    add_w(D(0), M68K.d[5]);
    cmp_w(M68K.d[0], M68K.d[6]);
    if (!((int16_t)lo_w(M68K.d[0]) < (int16_t)lo_w(M68K.d[6]))) move_w(D(0), lo_w(M68K.d[6]));
    m68k_wr16(a0 + obInertia, lo_w(M68K.d[0]));
    move_b_mem(a0 + obAnim, ID_WALK);
}

/* Sonic_AngleSpeed: ground speed along the surface into obVelX / obVelY */
static void angle_speed(uint32_t a0)
{
    move_b(D(0), m68k_rd8(a0 + obAngle));
    abi_CalcSine();
    muls_w(D(1), (int16_t)m68k_rd16(a0 + obInertia));
    asr_l(D(1), 8);
    move_w_mem(a0 + obVelX, lo_w(M68K.d[1]));
    muls_w(D(0), (int16_t)m68k_rd16(a0 + obInertia));
    asr_l(D(0), 8);
    move_w_mem(a0 + obVelY, lo_w(M68K.d[0]));
}

/* asl.w #8,dN */
static void asl_w8(uint32_t *d) { asl_w_reg(d, 8); }

void abi_Sonic_WallSpeedAdjust(void)
{
    uint32_t a0 = M68K.a[0];
    bool flat = false;
    if (s1_fixbugs) {                        /* MOD(fixbugs): flat in any quadrant: no exit */
        move_b(D(0), m68k_rd8(a0 + obAngle));
        and_b(D(0), 0x3F);
        flat = lo_b(M68K.d[0]) == 0;
    }
    if (!flat) {
    move_b(D(0), m68k_rd8(a0 + obAngle));
    addi_b(D(0), 0x40);
    if (lo_b(M68K.d[0]) & 0x80) return;      /* upside down */
    }
    move_b(D(1), 0x40);
    uint16_t in = m68k_rd16(a0 + obInertia);
    tst_w(in);
    if (in == 0) return;
    if (!(in & 0x8000)) neg_w(D(1));         /* moving right */
    move_b(D(0), m68k_rd8(a0 + obAngle));
    add_b(D(0), M68K.d[1]);
    uint16_t saved = lo_w(M68K.d[0]);        /* move.w d0,-(sp) */
    abi_Sonic_CalcRoomAhead();
    move_w(D(0), saved);                     /* move.w (sp)+,d0 */
    tst_w(M68K.d[1]);
    if (!(lo_w(M68K.d[1]) & 0x8000)) return; /* no wall */
    asl_w8(D(1));
    addi_b(D(0), 0x20);
    and_b(D(0), 0xC0);
    uint8_t q = lo_b(M68K.d[0]);
    if (q == 0) { add_m16(a0 + obVelY, lo_w(M68K.d[1])); return; }   /* .hitdown */
    cmp_b(q, 0x40);
    if (q == 0x40) {                         /* .hitleft */
        sub_m16(a0 + obVelX, lo_w(M68K.d[1]));
        if (s1_fixbugs) {                    /* MOD(fixbugs): pushing only facing the wall */
            move_w_mem(a0 + obInertia, 0);
            if (btst(m68k_rd8(a0 + obStatus), XFLIP)) bset_m8(a0 + obStatus, PUSHING);
            return;
        }
        bset_m8(a0 + obStatus, PUSHING);
        move_w_mem(a0 + obInertia, 0);
        return;
    }
    cmp_b(q, 0x80);
    if (q == 0x80) { sub_m16(a0 + obVelY, lo_w(M68K.d[1])); return; } /* .hitup */
    add_m16(a0 + obVelX, lo_w(M68K.d[1]));   /* .hitright */
    if (s1_fixbugs) {                        /* MOD(fixbugs) */
        move_w_mem(a0 + obInertia, 0);
        if (!btst(m68k_rd8(a0 + obStatus), XFLIP)) bset_m8(a0 + obStatus, PUSHING);
        return;
    }
    bset_m8(a0 + obStatus, PUSHING);
    move_w_mem(a0 + obInertia, 0);
}

/*
 * MOD(spindash): the view held still for the first 2 seconds of looking up or ducking, as in
 * Sonic 2 (Sonic_Look_delay_counter, $78 frames), so ducking to charge a spin dash does not
 * pan it down. The count is the mod's (not in the game's RAM); off, Sonic 1's own camera.
 */
static uint16_t look_delay;
static uint64_t look_frame;                              /* the frame it last counted in */

/* Sonic_LookUp .. Sonic_CheckDpadLetGo .. Sonic_AngleSpeed .. Sonic_WallSpeedAdjust */
static void look_up_and_on(uint32_t a0, int from)
{
    enum { LOOKUP, RESETSCR, LETGO, ANGLESPEED };
    uint64_t now = nmd_frame_count();
    uint16_t delay = look_frame + 1 == now ? look_delay : 0;   /* only frame after frame */
    bool held;
    look_frame = now;
    look_delay = 0;                          /* a frame not looking: again from 0 */
    if (from <= LOOKUP) {
        uint8_t pad = m68k_rd8(S1_v_jpadhold2);
        held = !s1_spindash || delay >= 0x78;   /* MOD(spindash): after the delay */
        if (btst(pad, 0)) {                  /* up */
            m68k_wr8(a0 + obAnim, ID_LOOKUP);
            uint16_t ls = m68k_rd16(S1_v_lookshift);
            cmp_w(ls, 0xC8);
            look_delay = held ? delay : (uint16_t)(delay + 1);
            if (held && ls != 0xC8) add_m16(S1_v_lookshift, 2);
            from = LETGO;
        } else if (btst(m68k_rd8(S1_v_jpadhold2), 1)) {  /* down: Sonic_Duck */
            m68k_wr8(a0 + obAnim, ID_DUCK);
            uint16_t ls = m68k_rd16(S1_v_lookshift);
            cmp_w(ls, 8);
            look_delay = held ? delay : (uint16_t)(delay + 1);
            if (held && ls != 8) sub_m16(S1_v_lookshift, 2);
            from = LETGO;
        } else from = RESETSCR;
    }
    if (from == RESETSCR) {                  /* camera back to its default height */
        uint16_t ls = m68k_rd16(S1_v_lookshift);
        cmp_w(ls, 0x60);
        if (ls != 0x60) {
            if (ls < 0x60) add_m16(S1_v_lookshift, 4);
            sub_m16(S1_v_lookshift, 2);
        }
        from = LETGO;
    }
    if (from == LETGO) {                     /* no left / right: slow down */
        move_b(D(0), m68k_rd8(S1_v_jpadhold2));
        and_b(D(0), 0x0C);
        if (lo_b(M68K.d[0]) == 0) {
            move_w(D(0), m68k_rd16(a0 + obInertia));
            uint16_t in = lo_w(M68K.d[0]);
            if (in != 0) {
                if (in & 0x8000) {
                    add_w(D(0), M68K.d[5]);
                    if (M68K.sr & M68K_SR_C) move_w(D(0), 0);
                } else {
                    sub_w(D(0), M68K.d[5]);
                    if (M68K.sr & M68K_SR_C) move_w(D(0), 0);
                }
                move_w_mem(a0 + obInertia, lo_w(M68K.d[0]));
            }
        }
    }
    angle_speed(a0);
    abi_Sonic_WallSpeedAdjust();
}

void abi_Sonic_Move(void)
{
    uint32_t a0 = M68K.a[0];
    move_w(D(6), m68k_rd16(S1_v_sonspeedmax));
    move_w(D(5), m68k_rd16(S1_v_sonspeedacc));
    move_w(D(4), m68k_rd16(S1_v_sonspeeddec));
    uint8_t slide = m68k_rd8(S1_f_slidemode);
    ccr_logic(slide, 8);
    if (slide) { look_up_and_on(a0, 3); return; }      /* LZ water slide: Sonic_AngleSpeed */
    uint16_t lock = m68k_rd16(a0 + locktime);
    tst_w(lock);
    if (lock) { look_up_and_on(a0, 1); return; }       /* Sonic_ResetScr */
    if (btst(m68k_rd8(S1_v_jpadhold2), 2)) abi_Sonic_MoveLeft();
    if (btst(m68k_rd8(S1_v_jpadhold2), 3)) abi_Sonic_MoveRight();
    move_b(D(0), m68k_rd8(a0 + obAngle));
    addi_b(D(0), 0x20);
    and_b(D(0), 0xC0);
    if (lo_b(M68K.d[0]) != 0) { look_up_and_on(a0, 1); return; }   /* on a slope */
    uint16_t in = m68k_rd16(a0 + obInertia);
    tst_w(in);
    if (in != 0) { look_up_and_on(a0, 1); return; }
    bclr_m8(a0 + obStatus, PUSHING);         /* standing still */
    m68k_wr8(a0 + obAnim, ID_WAIT);
    int balance = 0;                         /* 0 none, 1 right edge, 2 left edge */
    if (btst(m68k_rd8(a0 + obStatus), ON_OBJECT)) {
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + standonobject));
        lsl_w(D(0), 6);
        M68K.a[1] = sext_w(S1_v_objspace & 0xFFFF);
        M68K.a[1] += sext_w(lo_w(M68K.d[0]));          /* lea (a1,d0.w),a1 */
        uint32_t a1 = M68K.a[1];
        uint8_t st = m68k_rd8(a1 + obStatus);
        ccr_logic(st, 8);
        if (!(st & 0x80)) {                  /* the object allows balancing */
            moveq(D(1), 0);
            move_b(D(1), m68k_rd8(a1 + obActWid));
            move_w(D(2), lo_w(M68K.d[1]));
            add_w(D(2), M68K.d[2]);
            sub_w(D(2), 4);
            add_w(D(1), m68k_rd16(a0 + obX));
            sub_w(D(1), m68k_rd16(a1 + obX));
            cmp_w(M68K.d[1], 4);
            if ((int16_t)lo_w(M68K.d[1]) < 4) balance = 2;
            else {
                cmp_w(M68K.d[1], M68K.d[2]);
                if ((int16_t)lo_w(M68K.d[1]) >= (int16_t)lo_w(M68K.d[2])) balance = 1;
            }
        }
    } else {                                 /* .chkbalance: on the level */
        abi_ObjFloorDist();
        cmp_w(M68K.d[1], 12);
        if (!((int16_t)lo_w(M68K.d[1]) < 12)) {
            uint8_t r = m68k_rd8(a0 + angleright);
            cmp_b(r, 3);
            if (r == 3) balance = 1;
            else {
                uint8_t l = m68k_rd8(a0 + angleleft);
                cmp_b(l, 3);
                if (l == 3) balance = 2;
            }
        }
    }
    if (balance == 0) { look_up_and_on(a0, 0); return; }
    if (balance == 1) bclr_m8(a0 + obStatus, XFLIP);   /* .rightbalance */
    else bset_m8(a0 + obStatus, XFLIP);                /* .leftbalance */
    m68k_wr8(a0 + obAnim, ID_BALANCE);
    look_up_and_on(a0, 1);                   /* bra.s Sonic_ResetScr */
}

/* ---- Sonic_RollSpeed: rolling on the ground (and Sonic_RollLeft / Sonic_RollRight) ------- */

#define ID_ROLL 2

void abi_Sonic_RollLeft(void)
{
    uint32_t a0 = M68K.a[0];
    move_w(D(0), m68k_rd16(a0 + obInertia));
    uint16_t in = lo_w(M68K.d[0]);
    if (in != 0 && !(in & 0x8000)) {         /* rolling right: decelerate */
        sub_w(D(0), M68K.d[4]);
        if (M68K.sr & M68K_SR_C) move_w(D(0), 0xFF80);
        move_w_mem(a0 + obInertia, lo_w(M68K.d[0]));
        return;
    }
    bset_m8(a0 + obStatus, XFLIP);
    move_b_mem(a0 + obAnim, ID_ROLL);
}

void abi_Sonic_RollRight(void)
{
    uint32_t a0 = M68K.a[0];
    move_w(D(0), m68k_rd16(a0 + obInertia));
    if (lo_w(M68K.d[0]) & 0x8000) {          /* rolling left: decelerate */
        add_w(D(0), M68K.d[4]);
        if (M68K.sr & M68K_SR_C) move_w(D(0), 0x80);
        move_w_mem(a0 + obInertia, lo_w(M68K.d[0]));
        return;
    }
    bclr_m8(a0 + obStatus, XFLIP);
    move_b_mem(a0 + obAnim, ID_ROLL);
}

/* Sonic_AngledRollSpeed (FixBugs = 0: no camera reset, Y speed not capped) */
static void angled_roll_speed(uint32_t a0)
{
    if (s1_fixbugs) {                        /* MOD(fixbugs): the camera back to its place */
        uint16_t ls = m68k_rd16(S1_v_lookshift);
        ccr_cmp(ls, 0x60, 16);
        if (ls != 0x60) {
            if (ls < 0x60) add_m16(S1_v_lookshift, 4);
            sub_m16(S1_v_lookshift, 2);
        }
    }
    move_b(D(0), m68k_rd8(a0 + obAngle));
    abi_CalcSine();
    muls_w(D(0), (int16_t)m68k_rd16(a0 + obInertia));
    asr_l(D(0), 8);
    if (s1_fixbugs) {                        /* MOD(fixbugs): Y speed capped too */
        cmp_w(M68K.d[0], 0x1000);
        if ((int16_t)lo_w(M68K.d[0]) > 0x1000) move_w(D(0), 0x1000);
        cmp_w(M68K.d[0], 0xF000);
        if ((int16_t)lo_w(M68K.d[0]) < -0x1000) move_w(D(0), 0xF000);
    }
    move_w_mem(a0 + obVelY, lo_w(M68K.d[0]));
    muls_w(D(1), (int16_t)m68k_rd16(a0 + obInertia));
    asr_l(D(1), 8);
    cmp_w(M68K.d[1], 0x1000);
    if ((int16_t)lo_w(M68K.d[1]) > 0x1000) move_w(D(1), 0x1000);
    cmp_w(M68K.d[1], 0xF000);
    if ((int16_t)lo_w(M68K.d[1]) < -0x1000) move_w(D(1), 0xF000);
    move_w_mem(a0 + obVelX, lo_w(M68K.d[1]));
    abi_Sonic_WallSpeedAdjust();             /* bra.w */
}

void abi_Sonic_RollSpeed(void)
{
    uint32_t a0 = M68K.a[0];
    move_w(D(6), m68k_rd16(S1_v_sonspeedmax));
    asl_w_reg(D(6), 1);                      /* doubled while rolling */
    move_w(D(5), m68k_rd16(S1_v_sonspeedacc));
    asr_w(D(5), 1);                          /* halved */
    move_w(D(4), m68k_rd16(S1_v_sonspeeddec));
    asr_w(D(4), 2);                          /* a quarter */
    uint8_t slide = m68k_rd8(S1_f_slidemode);
    ccr_logic(slide, 8);
    if (slide) { angled_roll_speed(a0); return; }      /* LZ water slide */
    uint16_t lock = m68k_rd16(a0 + locktime);
    tst_w(lock);
    if (!lock) {
        if (btst(m68k_rd8(S1_v_jpadhold2), 2)) abi_Sonic_RollLeft();
        if (btst(m68k_rd8(S1_v_jpadhold2), 3)) abi_Sonic_RollRight();
    }
    move_w(D(0), m68k_rd16(a0 + obInertia));
    uint16_t in = lo_w(M68K.d[0]);
    if (in != 0) {                           /* friction */
        if (in & 0x8000) {
            add_w(D(0), M68K.d[5]);
            if (M68K.sr & M68K_SR_C) move_w(D(0), 0);
        } else {
            sub_w(D(0), M68K.d[5]);
            if (M68K.sr & M68K_SR_C) move_w(D(0), 0);
        }
        move_w_mem(a0 + obInertia, lo_w(M68K.d[0]));
    }
    uint16_t now = m68k_rd16(a0 + obInertia);          /* Sonic_RollSlowdownDone */
    tst_w(now);
    if (now == 0) {                          /* stopped: stand up */
        bclr_m8(a0 + obStatus, ROLLING);
        move_b_mem(a0 + obHeight, 38 / 2);
        move_b_mem(a0 + obWidth, 18 / 2);
        move_b_mem(a0 + obAnim, ID_WAIT);
        sub_m16(a0 + obY, 38 / 2 - 28 / 2);
    }
    angled_roll_speed(a0);
}

/* ---- Sonic_Roll (and Sonic_ChkRoll): starting a roll on the ground --------------------- */

#define SFX_ROLL 0xBE
static void sonic_chkroll(uint32_t a0);

void abi_Sonic_Roll(void)
{
    uint32_t a0 = M68K.a[0];
    uint8_t slide = m68k_rd8(S1_f_slidemode);
    ccr_logic(slide, 8);
    if (slide) return;                       /* no rolling on a water slide */
    move_w(D(0), m68k_rd16(a0 + obInertia));
    if (lo_w(M68K.d[0]) & 0x8000) neg_w(D(0));
    cmp_w(M68K.d[0], 0x80);
    if (lo_w(M68K.d[0]) < 0x80) return;      /* too slow */
    move_b(D(0), m68k_rd8(S1_v_jpadhold2));
    and_b(D(0), 0x0C);
    if (lo_b(M68K.d[0]) != 0) return;        /* left / right held */
    if (!btst(m68k_rd8(S1_v_jpadhold2), 1)) return;   /* down not held */
    sonic_chkroll(a0);
}

/* Sonic_ChkRoll: also entered from Sonic_Loops (roll tunnels) */
static void sonic_chkroll(uint32_t a0)
{
    if (btst(m68k_rd8(a0 + obStatus), ROLLING)) return;   /* already rolling */
    bset_m8(a0 + obStatus, ROLLING);
    move_b_mem(a0 + obHeight, 28 / 2);
    move_b_mem(a0 + obWidth, 14 / 2);
    move_b_mem(a0 + obAnim, ID_ROLL);
    if (s1_fixbugs) move_b_mem(a0 + 0x1A, 0x2E);   /* MOD(fixbugs): obFrame = fr_Roll1 at once */
    add_m16(a0 + obY, 38 / 2 - 28 / 2);
    move_w(D(0), SFX_ROLL);
    abi_QueueSound2();
    uint16_t in = m68k_rd16(a0 + obInertia);
    tst_w(in);
    if (in == 0) move_w_mem(a0 + obInertia, 0x200);   /* GHZ S-tunnels: keep moving */
}

void abi_Sonic_ChkRoll(void) { sonic_chkroll(M68K.a[0]); }   /* called by SLZ's boss spikeball */

/* ---- Sonic_JumpHeight: releasing the button ends the jump's rise (FixBugs = 0) -------- */

enum { UNDERWATER = 6 };

void abi_Sonic_JumpHeight(void)
{
    uint32_t a0 = M68K.a[0];
    uint8_t j = m68k_rd8(a0 + jumping);
    ccr_logic(j, 8);
    if (j) {
        move_w(D(1), 0xFC00);
        if (btst(m68k_rd8(a0 + obStatus), UNDERWATER)) move_w(D(1), 0xFE00);
        uint16_t vy = m68k_rd16(a0 + obVelY);
        cmp_w(M68K.d[1], vy);
        if ((int16_t)lo_w(M68K.d[1]) <= (int16_t)vy) goto ret;   /* rising slower than the cap */
        move_b(D(0), m68k_rd8(S1_v_jpadhold2));
        and_b(D(0), 0x70);
        if (lo_b(M68K.d[0]) != 0) goto ret;  /* A, B or C still held */
        move_w_mem(a0 + obVelY, lo_w(M68K.d[1]));
    ret:
        if (!s1_fixbugs) return;             /* FixBugs = 0: the cap below is skipped (MOD(fixbugs)) */
    }
    uint16_t vy = m68k_rd16(a0 + obVelY);
    ccr_cmp(vy, 0xF040, 16);
    if ((int16_t)vy < -0xFC0) move_w_mem(a0 + obVelY, 0xF040);
    if (s1_fixbugs) {                        /* MOD(fixbugs): falling capped too */
        vy = m68k_rd16(a0 + obVelY);
        ccr_cmp(vy, 0x0FC0, 16);
        if ((int16_t)vy > 0xFC0) move_w_mem(a0 + obVelY, 0x0FC0);
    }
}

/* ---- Sonic_JumpDirection (and Sonic_JumpMove, Sonic_RollJumpLock, Sonic_AirDrag) ------- */

void abi_Sonic_JumpDirection(void)
{
    uint32_t a0 = M68K.a[0];
    move_w(D(6), m68k_rd16(S1_v_sonspeedmax));
    move_w(D(5), m68k_rd16(S1_v_sonspeedacc));
    asl_w_reg(D(5), 1);                      /* doubled in the air */
    if (!btst(m68k_rd8(a0 + obStatus), ROLLJUMPING)) {
        move_w(D(0), m68k_rd16(a0 + obVelX));
        if (btst(m68k_rd8(S1_v_jpadhold2), 2)) {          /* left */
            bset_m8(a0 + obStatus, XFLIP);
            sub_w(D(0), M68K.d[5]);
            move_w(D(1), lo_w(M68K.d[6]));
            neg_w(D(1));
            cmp_w(M68K.d[0], M68K.d[1]);
            if (!((int16_t)lo_w(M68K.d[0]) > (int16_t)lo_w(M68K.d[1]))) move_w(D(0), lo_w(M68K.d[1]));
        }
        if (btst(m68k_rd8(S1_v_jpadhold2), 3)) {          /* right */
            bclr_m8(a0 + obStatus, XFLIP);
            add_w(D(0), M68K.d[5]);
            cmp_w(M68K.d[0], M68K.d[6]);
            if (!((int16_t)lo_w(M68K.d[0]) < (int16_t)lo_w(M68K.d[6]))) move_w(D(0), lo_w(M68K.d[6]));
        }
        move_w_mem(a0 + obVelX, lo_w(M68K.d[0]));        /* Sonic_JumpMove */
    }
    uint16_t ls = m68k_rd16(S1_v_lookshift);             /* Sonic_RollJumpLock: camera back */
    cmp_w(ls, 0x60);
    if (ls != 0x60) {
        if (ls < 0x60) add_m16(S1_v_lookshift, 4);
        sub_m16(S1_v_lookshift, 2);
    }
    uint16_t vy = m68k_rd16(a0 + obVelY);                /* Sonic_AirDrag */
    ccr_cmp(vy, 0xFC00, 16);
    if (vy < 0xFC00) return;                 /* unsigned: rising fast, or falling */
    move_w(D(0), m68k_rd16(a0 + obVelX));
    move_w(D(1), lo_w(M68K.d[0]));
    asr_w(D(1), 5);
    uint16_t drag = lo_w(M68K.d[1]);
    if (drag == 0) return;
    if (!(drag & 0x8000)) {
        sub_w(D(0), M68K.d[1]);
        if (M68K.sr & M68K_SR_C) move_w(D(0), 0);
    } else {
        sub_w(D(0), M68K.d[1]);
        if (!(M68K.sr & M68K_SR_C)) move_w(D(0), 0);
    }
    move_w_mem(a0 + obVelX, lo_w(M68K.d[0]));
}

/* ---- Sonic_LevelBound: level sides, bottomless pits, SBZ2 -> SBZ3 (FixBugs = 0) ------- */

enum { obSubpixelX = 0x0A };
#define ID_SBZ_ACT2 0x0501
#define ID_LZ_ACT4  0x0103

/*
 * MOD(widescreen): Sonic's sides follow the wide view's, not the 320 view's: with the camera
 * held (a boss's arena, the end of an act) he can move into the sides the picture shows,
 * instead of meeting an invisible wall inside it. Each bound moves by the side's width; the
 * left one never past the act's own left limit (LevelSizeArray: the level's start), so he
 * does not walk out of the level there.
 */
static void wide_bound_left(void)
{
    unsigned za = m68k_rd16(S1_v_zone);
    unsigned idx = (((za >> 8) & 7) * 4 + (za & 3)) * 12;
    const uint8_t *rom = nmd_rom(NULL);
    int act_left = (int16_t)(rom[S1_LevelSizeArray + idx + 2] << 8 | rom[S1_LevelSizeArray + idx + 3]);
    int left = (int16_t)lo_w(M68K.d[0]) - s1_wide_px, floor = act_left + 16;
    if (left < floor) left = floor;
    if (left < (int16_t)lo_w(M68K.d[0])) M68K.d[0] = set_w(M68K.d[0], (uint16_t)left);
}

void abi_Sonic_LevelBound(void)
{
    uint32_t a0 = M68K.a[0];
    M68K.d[1] = m68k_rd32(a0 + obX);
    ccr_logic(M68K.d[1], 32);
    move_w(D(0), m68k_rd16(a0 + obVelX));
    ext_l(D(0));
    asl_l(D(0), 8);
    add_l(D(1), M68K.d[0]);
    swap_l(D(1));
    move_w(D(0), m68k_rd16(S1_v_limitleft2));
    add_w(D(0), 16);
    if (s1_wide_px) wide_bound_left();                  /* MOD(widescreen) */
    cmp_w(M68K.d[0], M68K.d[1]);
    bool side = lo_w(M68K.d[0]) > lo_w(M68K.d[1]);
    if (!side) {
        move_w(D(0), m68k_rd16(S1_v_limitright2));
        add_w(D(0), 320 - 24);
        uint8_t lock = m68k_rd8(S1_f_lockscreen);
        ccr_logic(lock, 8);
        if (!lock) add_w(D(0), 64);
        if (s1_wide_px) M68K.d[0] = set_w(M68K.d[0], (uint16_t)(lo_w(M68K.d[0]) + s1_wide_px));   /* MOD(widescreen) */
        cmp_w(M68K.d[0], M68K.d[1]);
        side = lo_w(M68K.d[0]) <= lo_w(M68K.d[1]);
    }
    if (side) {                              /* Boundary_Sides */
        move_w_mem(a0 + obX, lo_w(M68K.d[0]));
        move_w_mem(a0 + obSubpixelX, 0);
        move_w_mem(a0 + obVelX, 0);
        move_w_mem(a0 + obInertia, 0);
    }
    move_w(D(0), m68k_rd16(S1_v_limitbtm2)); /* .chkbottom */
    if (s1_fixbugs) {                        /* MOD(fixbugs): the boundary while it lowers */
        move_w(D(1), m68k_rd16(S1_v_limitbtm1));
        cmp_w(M68K.d[1], M68K.d[0]);
        if (!(lo_w(M68K.d[1]) < lo_w(M68K.d[0]))) move_w(D(0), lo_w(M68K.d[1]));
    }
    add_w(D(0), 224);
    uint16_t y = m68k_rd16(a0 + obY);
    cmp_w(M68K.d[0], y);
    if (!((int16_t)lo_w(M68K.d[0]) < (int16_t)y)) return;
    uint16_t za = m68k_rd16(S1_v_zone);      /* Boundary_Bottom */
    ccr_cmp(za, ID_SBZ_ACT2, 16);
    if (za != ID_SBZ_ACT2) { abi_KillSonic(); return; }   /* bne.w KillSonic */
    uint16_t px = m68k_rd16(S1_v_player + obX);
    ccr_cmp(px, 0x2000, 16);
    if (px < 0x2000) { abi_KillSonic(); return; }
    m68k_clr8(S1_v_lastlamp);                /* to SBZ3 */
    ccr_logic(0, 8);
    move_w_mem(S1_f_restart, 1);
    move_w_mem(S1_v_zone, ID_LZ_ACT4);
}

/* ---- Sonic_Floor: landing and bumping while airborne (FixBugs = 0, UnusedOptimization = 0) */

void abi_CalcAngle(void);
void abi_Sonic_FindFloor(void);
void abi_Sonic_FindCeiling(void);
void abi_Sonic_FindWallLeft_Quick_UsePos(void);
void abi_Sonic_FindWallRight_Quick_UsePos(void);

#define S1_v_unused3 0xFFFFECu

static void neg_b(uint32_t *d) { uint8_t v = lo_b(*d); ccr_sub(0, v, 8); *d = (*d & ~0xFFu) | (uint8_t)(0 - v); }
static void move_mw(uint32_t dst, uint32_t src) { move_w_mem(dst, m68k_rd16(src)); }   /* move.w mem,mem */

/* tst.w d1 / bpl: a wall to the left / right; align and stop */
static bool wall_left(uint32_t a0)
{
    abi_Sonic_FindWallLeft_Quick_UsePos();
    tst_w(M68K.d[1]);
    if (!(lo_w(M68K.d[1]) & 0x8000)) return false;
    sub_m16(a0 + obX, lo_w(M68K.d[1]));
    move_w_mem(a0 + obVelX, 0);
    return true;
}

static bool wall_right(uint32_t a0)
{
    abi_Sonic_FindWallRight_Quick_UsePos();
    tst_w(M68K.d[1]);
    if (!(lo_w(M68K.d[1]) & 0x8000)) return false;
    add_m16(a0 + obX, lo_w(M68K.d[1]));
    move_w_mem(a0 + obVelX, 0);
    return true;
}

/* landing on a flat floor from the side directions */
static void land_flat(uint32_t a0)
{
    add_m16(a0 + obY, lo_w(M68K.d[1]));
    move_b_mem(a0 + obAngle, lo_b(M68K.d[3]));
    abi_Sonic_ResetOnFloor();
    move_b_mem(a0 + obAnim, ID_WALK);
    move_w_mem(a0 + obVelY, 0);
    move_mw(a0 + obInertia, a0 + obVelX);
}

/* MOD(fixbugs): the landing depth check (fall speed + a tile against d1 / d0) */
static bool deep_enough(uint32_t a0)
{
    move_b(D(2), m68k_rd8(a0 + obVelY));
    addi_b(D(2), 8);
    neg_b(D(2));
    cmp_b(M68K.d[1], M68K.d[2]);
    if ((int8_t)lo_b(M68K.d[1]) >= (int8_t)lo_b(M68K.d[2])) return true;
    cmp_b(M68K.d[0], M68K.d[2]);
    return !((int8_t)lo_b(M68K.d[0]) < (int8_t)lo_b(M68K.d[2]));
}

/* Sonic_FloorLeft / Sonic_FloorRight */
static void floor_side(uint32_t a0, bool left)
{
    if (left ? wall_left(a0) : wall_right(a0)) { move_mw(a0 + obInertia, a0 + obVelY); return; }
    abi_Sonic_FindCeiling();
    tst_w(M68K.d[1]);
    if (lo_w(M68K.d[1]) & 0x8000) {          /* bumped the ceiling */
        sub_m16(a0 + obY, lo_w(M68K.d[1]));
        uint16_t vy = m68k_rd16(a0 + obVelY);
        tst_w(vy);
        if (vy & 0x8000) move_w_mem(a0 + obVelY, 0);
        return;
    }
    uint16_t vy = m68k_rd16(a0 + obVelY);
    tst_w(vy);
    if (vy & 0x8000) return;                 /* going up */
    abi_Sonic_FindFloor();
    tst_w(M68K.d[1]);
    if (!(lo_w(M68K.d[1]) & 0x8000)) return;
    if (s1_fixbugs && !(lo_w(M68K.d[4]) & 0x4000) && !deep_enough(a0)) return;   /* MOD(fixbugs) */
    land_flat(a0);
}

static void ground_speed_from_y(uint32_t a0)  /* .noslopecap */
{
    move_mw(a0 + obInertia, a0 + obVelY);
    ccr_logic(M68K.d[3], 8);
    if (lo_b(M68K.d[3]) & 0x80) neg_m16(a0 + obInertia);   /* ascending slope */
}

static void floor_down(uint32_t a0)
{
    wall_left(a0);
    wall_right(a0);
    abi_Sonic_FindFloor();
    m68k_wr8(S1_v_unused3 + 3, lo_b(M68K.d[1]));            /* v_unused6 */
    tst_w(M68K.d[1]);
    if (!(lo_w(M68K.d[1]) & 0x8000)) return;
    if (s1_fixbugs && (lo_w(M68K.d[4]) & 0x4000)) goto landed;   /* MOD(fixbugs): fully solid */
    move_b(D(2), m68k_rd8(a0 + obVelY));     /* fall speed in pixels */
    addi_b(D(2), 8);
    neg_b(D(2));
    cmp_b(M68K.d[1], M68K.d[2]);
    if (!((int8_t)lo_b(M68K.d[1]) >= (int8_t)lo_b(M68K.d[2]))) {
        cmp_b(M68K.d[0], M68K.d[2]);
        if ((int8_t)lo_b(M68K.d[0]) < (int8_t)lo_b(M68K.d[2])) return;   /* too deep: not landed */
    }
landed:
    add_m16(a0 + obY, lo_w(M68K.d[1]));      /* .landed */
    move_b_mem(a0 + obAngle, lo_b(M68K.d[3]));
    abi_Sonic_ResetOnFloor();
    move_b_mem(a0 + obAnim, ID_WALK);
    bool steep, flat;
    if (s1_fixbugs) {                        /* MOD(fixbugs): the angle folded to a quadrant */
        move_b(D(0), lo_b(M68K.d[3]));
        if (lo_b(M68K.d[0]) & 0x80) neg_b(D(0));
        if (btst(M68K.d[0], 6)) { addi_b(D(0), 0x80); neg_b(D(0));   /* subi.b #$80 */ }
        cmp_b(M68K.d[0], 0x20);
        steep = lo_b(M68K.d[0]) >= 0x20;
        flat = !steep && lo_b(M68K.d[0]) < 0x11;
    } else {
        move_b(D(0), lo_b(M68K.d[3]));
        addi_b(D(0), 0x20);
        and_b(D(0), 0x40);
        steep = lo_b(M68K.d[0]) != 0;
        flat = false;
        if (!steep) {
            move_b(D(0), lo_b(M68K.d[3]));
            addi_b(D(0), 0x10);
            and_b(D(0), 0x20);
            flat = lo_b(M68K.d[0]) == 0;
        }
    }
    if (steep) {                             /* .steepslope */
        move_w_mem(a0 + obVelX, 0);
        uint16_t vy = m68k_rd16(a0 + obVelY);
        ccr_cmp(vy, 0xFC0, 16);
        if ((int16_t)vy > 0xFC0) move_w_mem(a0 + obVelY, 0xFC0);
        ground_speed_from_y(a0);
        return;
    }
    if (flat) {                              /* .flatsurface */
        move_w_mem(a0 + obVelY, 0);
        move_mw(a0 + obInertia, a0 + obVelX);
        return;
    }
    asr_m16(a0 + obVelY);                    /* shallow slope: half the fall speed */
    ground_speed_from_y(a0);
}

static void floor_up(uint32_t a0)
{
    wall_left(a0);
    wall_right(a0);
    abi_Sonic_FindCeiling();
    tst_w(M68K.d[1]);
    if (!(lo_w(M68K.d[1]) & 0x8000)) return;
    sub_m16(a0 + obY, lo_w(M68K.d[1]));
    move_b(D(0), lo_b(M68K.d[3]));
    addi_b(D(0), 0x20);
    and_b(D(0), 0x40);
    if (lo_b(M68K.d[0]) == 0) { move_w_mem(a0 + obVelY, 0); return; }   /* flat ceiling */
    move_b_mem(a0 + obAngle, lo_b(M68K.d[3]));   /* angled ceiling: land on it */
    abi_Sonic_ResetOnFloor();
    ground_speed_from_y(a0);
}

void abi_Sonic_Floor(void)
{
    uint32_t a0 = M68K.a[0];
    move_w(D(1), m68k_rd16(a0 + obVelX));
    move_w(D(2), m68k_rd16(a0 + obVelY));
    abi_CalcAngle();
    move_b_mem(S1_v_unused3, lo_b(M68K.d[0]));
    sub_b(D(0), 0x20);
    move_b_mem(S1_v_unused3 + 1, lo_b(M68K.d[0]));
    and_b(D(0), 0xC0);
    move_b_mem(S1_v_unused3 + 2, lo_b(M68K.d[0]));
    uint8_t q = lo_b(M68K.d[0]);
    cmp_b(q, 0x40);
    if (q == 0x40) { floor_side(a0, true); return; }
    cmp_b(q, 0x80);
    if (q == 0x80) { floor_up(a0); return; }
    cmp_b(q, 0xC0);
    if (q == 0xC0) { floor_side(a0, false); return; }
    floor_down(a0);
}

/* ---- Sonic_Hurt (routine 4), Sonic_Death (6), Sonic_ResetLevel (8) (FixBugs = 0) ------- */

enum { obRoutine = 0x24, obFrame = 0x1A, flashtime = 0x30, restartime = 0x3A };
#define GRAVITY 0x38
void abi_Sonic_RecordPosition(void);
void abi_Sonic_Animate(void);
void abi_Sonic_LoadGfx(void);
#define S1_AddPLC               0x001578u
#define S1_f_timeover           0xFFFE1Au
#define S1_f_lifecount          0xFFFE1Cu
#define S1_f_timecount          0xFFFE1Eu
#define S1_v_lives              0xFFFE12u
#define S1_v_gameovertext1      0xFFD080u
#define S1_v_gameovertext2      0xFFD0C0u
#define ID_GAMEOVERCARD 0x39
#define BGM_GAMEOVER    0x8F
#define PLCID_GAMEOVER  3

void abi_Sonic_Water(void);

/* MOD(fixbugs): debug mode entered with B from the hurt and death states */
static bool fix_debug_entry(void)
{
    if (!s1_fixbugs || !m68k_rd16(S1_f_debugmode) || !btst(m68k_rd8(S1_v_jpadpress1), 4)) return false;
    move_w_mem(S1_v_debuguse, 1);
    m68k_clr8(S1_f_lockctrl);
    ccr_logic(0, 8);
    return true;
}

void abi_Sonic_HurtStop(void)
{
    uint32_t a0 = M68K.a[0];
    move_w(D(0), m68k_rd16(S1_v_limitbtm2));
    if (s1_fixbugs) {                        /* MOD(fixbugs): the boundary while it lowers */
        move_w(D(1), m68k_rd16(S1_v_limitbtm1));
        cmp_w(M68K.d[1], M68K.d[0]);
        if (!(lo_w(M68K.d[1]) < lo_w(M68K.d[0]))) move_w(D(0), lo_w(M68K.d[1]));
    }
    add_w(D(0), 224);
    uint16_t y = m68k_rd16(a0 + obY);
    cmp_w(M68K.d[0], y);
    if (s1_fixbugs ? (int16_t)lo_w(M68K.d[0]) < (int16_t)y   /* MOD(fixbugs): blt, signed */
                   : lo_w(M68K.d[0]) < y) { abi_KillSonic(); return; }   /* blo.w: unsigned (FixBugs = 0) */
    abi_Sonic_Floor();
    if (btst(m68k_rd8(a0 + obStatus), IN_AIR)) return;
    moveq(D(0), 0);
    move_w_mem(a0 + obVelY, 0);
    move_w_mem(a0 + obVelX, 0);
    move_w_mem(a0 + obInertia, 0);
    move_b_mem(a0 + obAnim, ID_WALK);
    subi_m8(a0 + obRoutine, 2);              /* back to Sonic_Control */
    move_w_mem(a0 + flashtime, 2 * 60);
}

void abi_Sonic_Hurt(void)
{
    uint32_t a0 = M68K.a[0];
    if (fix_debug_entry()) return;
    abi_SpeedToPos();
    add_m16(a0 + obVelY, GRAVITY - 8);
    if (btst(m68k_rd8(a0 + obStatus), UNDERWATER)) sub_m16(a0 + obVelY, GRAVITY - 0x18);
    abi_Sonic_HurtStop();
    if (s1_fixbugs) abi_Sonic_Water();       /* MOD(fixbugs): water in the hurt state */
    abi_Sonic_LevelBound();
    abi_Sonic_RecordPosition();
    abi_Sonic_Animate();
    abi_Sonic_LoadGfx();
    abi_DisplaySprite();                     /* jmp */
}

static void game_over_text(uint8_t frame1, uint8_t frame2)
{
    move_w_mem(M68K.a[0] + restartime, 0);   /* no restart */
    move_b_mem(S1_v_gameovertext1, ID_GAMEOVERCARD);
    move_b_mem(S1_v_gameovertext2, ID_GAMEOVERCARD);
    if (frame1) move_b_mem(S1_v_gameovertext1 + obFrame, frame1);
    move_b_mem(S1_v_gameovertext2 + obFrame, frame2);
}

void abi_Sonic_HandleDeath(void)
{
    uint32_t a0 = M68K.a[0];
    move_w(D(0), m68k_rd16(FIX(S1_v_screenposy, S1_v_limitbtm2)));   /* MOD(fixbugs): the camera's */
    add_w(D(0), 0x100);
    uint16_t y = m68k_rd16(a0 + obY);
    cmp_w(M68K.d[0], y);
    if (s1_fixbugs ? (int16_t)lo_w(M68K.d[0]) >= (int16_t)y   /* MOD(fixbugs): bge */
                   : lo_w(M68K.d[0]) >= y) return;   /* bhs: not below the screen yet */
    move_w_mem(a0 + obVelY, (uint16_t)-GRAVITY);
    addi_m8(a0 + obRoutine, 2);              /* Sonic_ResetLevel */
    m68k_clr8(S1_f_timecount);
    ccr_logic(0, 8);
    addi_m8(S1_f_lifecount, 1);
    subi_m8(S1_v_lives, 1);
    if (M68K.sr & M68K_SR_Z) {               /* game over */
        game_over_text(0, 1);
        m68k_clr8(S1_f_timeover);
        ccr_logic(0, 8);
        if (s1_fixbugs) {                    /* MOD(fixbugs): the cards initialise again */
            m68k_clr8(S1_v_gameovertext1 + obRoutine);
            m68k_clr8(S1_v_gameovertext2 + obRoutine);
            ccr_logic(0, 8);
        }
    } else {
        move_w_mem(a0 + restartime, 60);
        uint8_t to = m68k_rd8(S1_f_timeover);
        ccr_logic(to, 8);
        if (!to) return;
        game_over_text(2, 3);                /* time over */
    }
    move_w(D(0), BGM_GAMEOVER);
    abi_QueueSound1();
    moveq(D(0), PLCID_GAMEOVER);
    call_routine(S1_AddPLC);                 /* jmp */
}

void abi_Sonic_Death(void)
{
    if (fix_debug_entry()) return;
    abi_Sonic_HandleDeath();
    abi_ObjectFall();
    abi_Sonic_RecordPosition();
    abi_Sonic_Animate();
    abi_Sonic_LoadGfx();
    abi_DisplaySprite();                     /* jmp */
}

void abi_Sonic_ResetLevel(void)
{
    uint32_t a0 = M68K.a[0];
    uint16_t t = m68k_rd16(a0 + restartime);
    tst_w(t);
    if (!t) return;                          /* game over / time over: no restart */
    sub_m16(a0 + restartime, 1);
    if (M68K.sr & M68K_SR_Z) move_w_mem(S1_f_restart, 1);
}

/* ---- Sonic_RecordPosition, Sonic_Animate, Sonic_LoadGfx (FixBugs = 0) ------------------ */

enum { obRender = 0x01, obAniFrame = 0x1B, obTimeFrame = 0x1E };
#define S1_v_trackpos      0xFFF7A8u
#define S1_v_tracksonic    0xFFCB00u
#define S1_v_sonframenum   0xFFF766u
#define S1_f_sonframechg   0xFFF767u
#define S1_v_sgfx_buffer   0xFFC800u
#define S1_Ani_Sonic       0x01421Cu
#define S1_SonAni_Walk     0x01425Au
#define S1_SonAni_Run      0x014262u
#define S1_SonAni_Roll     0x01426Au
#define S1_SonAni_Roll2    0x014272u
#define S1_SonAni_Push     0x01427Au
#define S1_SonicDynPLC     0x022310u
#define S1_Art_Sonic       0x022610u

void abi_Sonic_RecordPosition(void)
{
    uint32_t a0 = M68K.a[0];
    move_w(D(0), m68k_rd16(S1_v_trackpos));
    M68K.a[1] = sext_w(S1_v_tracksonic & 0xFFFF) + sext_w(lo_w(M68K.d[0]));
    move_w_mem(M68K.a[1], m68k_rd16(a0 + obX));
    M68K.a[1] += 2;
    move_w_mem(M68K.a[1], m68k_rd16(a0 + obY));
    M68K.a[1] += 2;
    addi_m8(S1_v_trackpos + 1, 4);           /* v_trackbyte: wraps from $FC to 0 */
}

static void andi_m8(uint32_t a, uint8_t m) { uint8_t v = (uint8_t)(m68k_rd8(a) & m); ccr_logic(v, 8); m68k_wr8(a, v); }
static void not_b(uint32_t *d) { move_b(d, (uint8_t)~lo_b(*d)); }

/* obRender's flip bits from obStatus's X flip */
static void flip_from_status(uint32_t a0)
{
    move_b(D(1), m68k_rd8(a0 + obStatus));
    and_b(D(1), 1);
    andi_m8(a0 + obRender, 0xFC);
    ori_m8(a0 + obRender, lo_b(M68K.d[1]));
}

/* .loadframe: the next frame of the script at a1 */
static void anim_loadframe(uint32_t a0)
{
    uint32_t a1 = M68K.a[1];
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a0 + obAniFrame));
    move_b(D(0), m68k_rd8(a1 + 1 + sext_w(lo_w(M68K.d[1]))));
    if (lo_b(M68K.d[0]) & 0x80) {
        addi_b(D(0), 1);
        if (lo_b(M68K.d[0]) == 0) {          /* afEnd: restart */
            move_b_mem(a0 + obAniFrame, 0);
            move_b(D(0), m68k_rd8(a1 + 1));
        } else {
            addi_b(D(0), 1);
            if (lo_b(M68K.d[0]) == 0) {      /* afBack: jump back */
                move_b(D(0), m68k_rd8(a1 + 2 + sext_w(lo_w(M68K.d[1]))));
                subi_m8(a0 + obAniFrame, lo_b(M68K.d[0]));
                sub_b(D(1), M68K.d[0]);
                move_b(D(0), m68k_rd8(a1 + 1 + sext_w(lo_w(M68K.d[1]))));
            } else {
                addi_b(D(0), 1);
                if (lo_b(M68K.d[0]) == 0)    /* afChange: another animation */
                    move_b_mem(a0 + obAnim, m68k_rd8(a1 + 2 + sext_w(lo_w(M68K.d[1]))));
                return;
            }
        }
    }
    move_b_mem(a0 + obFrame, lo_b(M68K.d[0]));          /* .next */
    addi_m8(a0 + obAniFrame, 1);
}

/* .belowmax*: frame duration from the (negated, offset) speed in d2 */
static void anim_duration(uint32_t a0, uint16_t offset, unsigned shift)
{
    add_w(D(2), offset);
    if (lo_w(M68K.d[2]) & 0x8000) moveq(D(2), 0);
    lsr_w(D(2), shift);
    move_b_mem(a0 + obTimeFrame, lo_b(M68K.d[2]));
}

static void anim_push(uint32_t a0)
{
    move_w(D(2), m68k_rd16(a0 + obInertia));
    if (!(lo_w(M68K.d[2]) & 0x8000)) neg_w(D(2));
    anim_duration(a0, 0x800, 6);
    M68K.a[1] = S1_SonAni_Push;
    flip_from_status(a0);
    anim_loadframe(a0);
}

void abi_Sonic_Animate(void)
{
    uint32_t a0 = M68K.a[0];
    M68K.a[1] = S1_Ani_Sonic;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obAnim));
    uint8_t prev = m68k_rd8(a0 + obPrevAni);
    cmp_b(M68K.d[0], prev);
    if (lo_b(M68K.d[0]) != prev) {           /* new animation: restart it */
        move_b_mem(a0 + obPrevAni, lo_b(M68K.d[0]));
        move_b_mem(a0 + obAniFrame, 0);
        move_b_mem(a0 + obTimeFrame, 0);
        if (s1_fixbugs) bclr_m8(a0 + obStatus, PUSHING);   /* MOD(fixbugs): no pushing air */
    }
    add_w(D(0), M68K.d[0]);
    M68K.a[1] += sext_w(m68k_rd16(M68K.a[1] + sext_w(lo_w(M68K.d[0]))));
    move_b(D(0), m68k_rd8(M68K.a[1]));
    if (!(lo_b(M68K.d[0]) & 0x80)) {         /* fixed frame interval */
        flip_from_status(a0);
        subi_m8(a0 + obTimeFrame, 1);
        if (!(M68K.sr & M68K_SR_N)) return;
        move_b_mem(a0 + obTimeFrame, lo_b(M68K.d[0]));
        anim_loadframe(a0);
        return;
    }
    subi_m8(a0 + obTimeFrame, 1);            /* .walkrunroll */
    if (!(M68K.sr & M68K_SR_N)) return;
    addi_b(D(0), 1);
    if (lo_b(M68K.d[0]) == 0) {              /* walking / running */
        moveq(D(1), 0);
        move_b(D(0), m68k_rd8(a0 + obAngle));
        if (s1_fixbugs && (int8_t)lo_b(M68K.d[0]) > 0) addi_b(D(0), 0xFF);   /* MOD(fixbugs): off by one (subq.b #1) */
        move_b(D(2), m68k_rd8(a0 + obStatus));
        and_b(D(2), 1);
        if (lo_b(M68K.d[2]) == 0) not_b(D(0));
        addi_b(D(0), 0x10);
        if (lo_b(M68K.d[0]) & 0x80) moveq(D(1), 3);
        andi_m8(a0 + obRender, 0xFC);
        move_b(D(2), lo_b(M68K.d[2]) ^ lo_b(M68K.d[1]));  /* eor.b d1,d2 */
        ori_m8(a0 + obRender, lo_b(M68K.d[2]));
        if (btst(m68k_rd8(a0 + obStatus), PUSHING)) { anim_push(a0); return; }
        lsr_b(D(0), 4);
        and_b(D(0), 6);
        move_w(D(2), m68k_rd16(a0 + obInertia));
        if (lo_w(M68K.d[2]) & 0x8000) neg_w(D(2));
        M68K.a[1] = S1_SonAni_Run;
        cmp_w(M68K.d[2], 0x600);
        if (lo_w(M68K.d[2]) < 0x600) {
            M68K.a[1] = S1_SonAni_Walk;
            move_b(D(1), lo_b(M68K.d[0]));
            lsr_b(D(1), 1);
            add_b(D(0), M68K.d[1]);
        }
        add_b(D(0), M68K.d[0]);
        move_b(D(3), lo_b(M68K.d[0]));
        neg_w(D(2));
        anim_duration(a0, 0x800, 8);
        anim_loadframe(a0);                  /* bsr.w .loadframe */
        uint8_t f = m68k_rd8(a0 + obFrame);  /* add.b d3,obFrame(a0) */
        ccr_add(f, lo_b(M68K.d[3]), 8);
        m68k_wr8(a0 + obFrame, (uint8_t)(f + lo_b(M68K.d[3])));
        return;
    }
    addi_b(D(0), 1);
    if (lo_b(M68K.d[0]) != 0) { anim_push(a0); return; }
    move_w(D(2), m68k_rd16(a0 + obInertia));  /* rolling / jumping */
    if (lo_w(M68K.d[2]) & 0x8000) neg_w(D(2));
    M68K.a[1] = S1_SonAni_Roll2;
    cmp_w(M68K.d[2], 0x600);
    if (lo_w(M68K.d[2]) < 0x600) M68K.a[1] = S1_SonAni_Roll;
    neg_w(D(2));
    anim_duration(a0, 0x400, 8);
    flip_from_status(a0);
    anim_loadframe(a0);
}

void abi_Sonic_LoadGfx(void)
{
    uint32_t a0 = M68K.a[0];
    if (s1_sonic_sprites && s1_sonic_sprites_loadgfx(a0)) return;   /* MOD(sonic-sprites) */
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obFrame));
    uint8_t last = m68k_rd8(S1_v_sonframenum);
    cmp_b(M68K.d[0], last);
    if (lo_b(M68K.d[0]) == last) return;     /* frame unchanged */
    move_b_mem(S1_v_sonframenum, lo_b(M68K.d[0]));
    M68K.a[2] = S1_SonicDynPLC;
    add_w(D(0), M68K.d[0]);
    M68K.a[2] += sext_w(m68k_rd16(M68K.a[2] + sext_w(lo_w(M68K.d[0]))));
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(M68K.a[2]++));
    sub_b(D(1), 1);
    if (lo_b(M68K.d[1]) & 0x80) return;      /* no entries */
    M68K.a[3] = sext_w(S1_v_sgfx_buffer & 0xFFFF);
    move_b_mem(S1_f_sonframechg, 1);         /* VBlank DMAs the buffer */
    do {
        moveq(D(2), 0);
        move_b(D(2), m68k_rd8(M68K.a[2]++));
        move_w(D(0), lo_w(M68K.d[2]));
        lsr_b(D(0), 4);                      /* tiles - 1 */
        lsl_w(D(2), 8);
        move_b(D(2), m68k_rd8(M68K.a[2]++));
        lsl_w(D(2), 5);                      /* tile offset * $20 */
        M68K.a[1] = S1_Art_Sonic + M68K.d[2];
        do {
            uint32_t *r[8] = { D(2), D(3), D(4), D(5), D(6), &M68K.a[4], &M68K.a[5], &M68K.a[6] };
            for (int i = 0; i < 8; i++) { *r[i] = m68k_rd32(M68K.a[1]); M68K.a[1] += 4; }
            for (int i = 0; i < 8; i++) m68k_wr32(M68K.a[3] + 4 * i, *r[i]);
            M68K.a[3] += 0x20;
            M68K.d[0] = (M68K.d[0] & 0xFFFF0000u) | (uint16_t)(lo_w(M68K.d[0]) - 1);
        } while (lo_w(M68K.d[0]) != 0xFFFF);
        M68K.d[1] = (M68K.d[1] & 0xFFFF0000u) | (uint16_t)(lo_w(M68K.d[1]) - 1);
    } while (lo_w(M68K.d[1]) != 0xFFFF);
}

/* ---- Sonic_Loops: GHZ / SLZ loops and roll tunnels (the looping bit of obRender) ------- */

#define S1_v_lvllayout 0xFFA400u
#define S1_v_256loop1  0xFFF7ACu
#define ID_SLZ 3
enum { LOOPING = 6 };

void abi_Sonic_Loops(void)
{
    uint32_t a0 = M68K.a[0];
    uint8_t zone = m68k_rd8(S1_v_zone);
    ccr_cmp(zone, ID_SLZ, 8);
    if (zone != ID_SLZ) {
        uint8_t z = m68k_rd8(S1_v_zone);
        ccr_logic(z, 8);
        if (z) return;                       /* no loops here */
    }
    move_w(D(0), m68k_rd16(a0 + obY));
    lsr_w(D(0), 1);
    and_w(D(0), 0x380);
    move_b(D(1), m68k_rd8(a0 + obX));        /* high byte: 256 px chunk column */
    and_w(D(1), 0x7F);
    add_w(D(0), M68K.d[1]);
    M68K.a[1] = sext_w(S1_v_lvllayout & 0xFFFF);
    move_b(D(1), m68k_rd8(M68K.a[1] + sext_w(lo_w(M68K.d[0]))));
    uint8_t chunk = lo_b(M68K.d[1]);
    uint8_t roll1 = m68k_rd8(S1_v_256loop1 + 2);
    cmp_b(chunk, roll1);
    if (chunk == roll1) { sonic_chkroll(a0); return; }  /* roll tunnel */
    uint8_t roll2 = m68k_rd8(S1_v_256loop1 + 3);
    cmp_b(chunk, roll2);
    if (chunk == roll2) { sonic_chkroll(a0); return; }
    uint8_t loop1 = m68k_rd8(S1_v_256loop1);
    cmp_b(chunk, loop1);
    bool check_left = chunk == loop1;
    if (!check_left) {
        uint8_t loop2 = m68k_rd8(S1_v_256loop1 + 1);
        cmp_b(chunk, loop2);
        if (chunk != loop2) { bclr_m8(a0 + obRender, LOOPING); return; }
        if (btst(m68k_rd8(a0 + obStatus), IN_AIR)) { bclr_m8(a0 + obRender, LOOPING); return; }
    }
    move_w(D(2), m68k_rd16(a0 + obX));       /* .chkifleft */
    cmp_b(M68K.d[2], 44);
    if (lo_b(M68K.d[2]) < 44) { bclr_m8(a0 + obRender, LOOPING); return; }
    cmp_b(M68K.d[2], 224);
    if (lo_b(M68K.d[2]) >= 224) { bset_m8(a0 + obRender, LOOPING); return; }
    if (!btst(m68k_rd8(a0 + obRender), LOOPING)) {    /* .chkangle1 */
        move_b(D(1), m68k_rd8(a0 + obAngle));
        if (lo_b(M68K.d[1]) == 0) return;
        cmp_b(M68K.d[1], 0x80);
        if (lo_b(M68K.d[1]) > 0x80) return;
        bset_m8(a0 + obRender, LOOPING);
        return;
    }
    move_b(D(1), m68k_rd8(a0 + obAngle));    /* .chkangle2 */
    cmp_b(M68K.d[1], 0x80);
    if (lo_b(M68K.d[1]) <= 0x80) return;
    bclr_m8(a0 + obRender, LOOPING);
}

/* ---- Sonic_Water: entering / leaving the water in LZ (FixBugs = 0) --------------------- */

#define S1_v_waterpos1   0xFFF646u
#define S1_v_sonicbubbles 0xFFD340u
#define S1_v_splash      0xFFD300u
#define S1_ResumeMusic   0x0147E2u
#define ID_LZ 1
#define ID_DROWNCOUNT 0x0A
#define ID_SPLASH 0x08
#define SFX_SPLASH 0xAA
enum { obSubtype = 0x28 };

static void asl_m16(uint32_t a)              /* asl.w <ea>: shift left by one */
{
    uint16_t v = m68k_rd16(a), r = (uint16_t)(v << 1);
    ccr_logic(r, 16);
    bool c = v & 0x8000;
    ccr_set(M68K_SR_C, c);
    ccr_set(M68K_SR_X, c);
    ccr_set(M68K_SR_V, ((v ^ r) & 0x8000) != 0);
    m68k_wr16(a, r);
}

static void set_speeds(uint16_t max, uint16_t acc, uint16_t dec)
{
    move_w_mem(S1_v_sonspeedmax, max);
    move_w_mem(S1_v_sonspeedacc, acc);
    move_w_mem(S1_v_sonspeeddec, dec);
}

void abi_Sonic_Water(void)
{
    uint32_t a0 = M68K.a[0];
    uint8_t zone = m68k_rd8(S1_v_zone);
    ccr_cmp(zone, ID_LZ, 8);
    if (zone != ID_LZ) return;
    move_w(D(0), m68k_rd16(S1_v_waterpos1));
    uint16_t y = m68k_rd16(a0 + obY);
    cmp_w(M68K.d[0], y);
    if ((int16_t)lo_w(M68K.d[0]) >= (int16_t)y) {        /* above the water */
        if (!bclr_m8(a0 + obStatus, UNDERWATER)) return;  /* was already out */
        call_routine(S1_ResumeMusic);
        set_speeds(0x600, 0xC, 0x80);
        if (s1_fixbugs && m68k_rd8(0xFFFE2Eu)) set_speeds(0xC00, 0x18, 0x80);   /* MOD(fixbugs): v_shoes */
        asl_m16(a0 + obVelY);
        if (M68K.sr & M68K_SR_Z) return;
        move_b_mem(S1_v_splash, ID_SPLASH);
        uint16_t vy = m68k_rd16(a0 + obVelY);
        ccr_cmp(vy, 0xF000, 16);
        if (!((int16_t)vy > -0x1000)) move_w_mem(a0 + obVelY, 0xF000);
    } else {
        if (bset_m8(a0 + obStatus, UNDERWATER)) return;   /* was already in */
        call_routine(S1_ResumeMusic);        /* replenish air */
        move_b_mem(S1_v_sonicbubbles, ID_DROWNCOUNT);
        move_b_mem(S1_v_sonicbubbles + obSubtype, 0x81);
        set_speeds(0x600 / 2, 0xC / 2, 0x80 / 2);
        if (s1_fixbugs && m68k_rd8(0xFFFE2Eu)) set_speeds(0x600, 0xC, 0x80);   /* MOD(fixbugs): v_shoes */
        asr_m16(a0 + obVelX);
        asr_m16(a0 + obVelY);
        asr_m16(a0 + obVelY);
        if (M68K.sr & M68K_SR_Z) return;
        move_b_mem(S1_v_splash, ID_SPLASH);
    }
    move_w(D(0), SFX_SPLASH);
    abi_QueueSound2();                       /* jmp */
}

/* ---- Sonic's object: entry, init, control, modes, display (FixBugs = 0) ---------------- */

#define S1_Sonic_Index  0x0132C6u
#define S1_Sonic_Modes  0x013394u
#define S1_MusicList2   0x01339Cu
#define S1_DebugMode    0x01D6E6u
#define S1_Map_Sonic    0x021CF4u
#define S1_f_debugmode  0xFFFFFAu
#define S1_v_jpadhold1  0xFFF604u
#define S1_v_jpadpress1 0xFFF605u
#define S1_v_jpadpress2 0xFFF603u
#define S1_f_lockctrl   0xFFF7CCu
#define S1_f_playerctrl 0xFFF7C8u
#define S1_f_wtunnelmode 0xFFF7C7u
#define S1_v_anglebuffer 0xFFF768u
#define S1_v_air        0xFFFE14u
#define S1_v_shoes      0xFFFE2Eu
#define SFX_JUMP     0xA0
#define BGM_SLOWDOWN 0xE3
enum { obGfx = 0x02, obMap = 0x04, obPriority = 0x18, invtime = 0x32, shoetime = 0x34 };

void abi_Sonic_CalcHeadroom(void);
void abi_Sonic_AnglePos(void);
void abi_ReactToItem(void);

/* Sonic_Jump: true when Sonic jumped (the original drops its return address, addq.l #4,sp,
 * so the rest of the calling mode is skipped) */
static bool sonic_jump(uint32_t a0)
{
    move_b(D(0), m68k_rd8(S1_v_jpadpress2));
    and_b(D(0), 0x70);
    if (lo_b(M68K.d[0]) == 0) return false;  /* A, B or C not pressed */
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obAngle));
    addi_b(D(0), 0x80);
    abi_Sonic_CalcHeadroom();
    cmp_w(M68K.d[1], 6);
    if ((int16_t)lo_w(M68K.d[1]) < 6) return false;      /* ceiling too close */
    move_w(D(2), 0x680);
    if (btst(m68k_rd8(a0 + obStatus), UNDERWATER)) move_w(D(2), 0x680 - 0x300);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obAngle));
    sub_b(D(0), 0x40);
    abi_CalcSine();
    muls_w(D(1), (int16_t)lo_w(M68K.d[2]));
    asr_l(D(1), 8);
    add_m16(a0 + obVelX, lo_w(M68K.d[1]));
    muls_w(D(0), (int16_t)lo_w(M68K.d[2]));
    asr_l(D(0), 8);
    add_m16(a0 + obVelY, lo_w(M68K.d[0]));
    bset_m8(a0 + obStatus, IN_AIR);
    bclr_m8(a0 + obStatus, PUSHING);
    move_b_mem(a0 + jumping, 1);
    m68k_clr8(a0 + sticktoconvex);           /* off the SBZ gears */
    ccr_logic(0, 8);
    move_w(D(0), SFX_JUMP);
    abi_QueueSound2();
    if (!s1_fixbugs) {                       /* MOD(fixbugs): not reset to standing size */
    move_b_mem(a0 + obHeight, 38 / 2);       /* FixBugs = 0: standing size first */
    move_b_mem(a0 + obWidth, 18 / 2);
    }
    if (btst(m68k_rd8(a0 + obStatus), ROLLING)) {
        bset_m8(a0 + obStatus, ROLLJUMPING);
        return true;
    }
    move_b_mem(a0 + obHeight, 28 / 2);
    move_b_mem(a0 + obWidth, 14 / 2);
    move_b_mem(a0 + obAnim, ID_ROLL);
    bset_m8(a0 + obStatus, ROLLING);
    add_m16(a0 + obY, 38 / 2 - 28 / 2);
    return true;
}

/*
 * MOD(spindash): Sonic 2's spin dash (s2disasm: Sonic_CheckSpindash, Sonic_UpdateSpindash),
 * on the ground in Sonic 1. Ducking (Sonic 1's duck animation) and pressing A, B or C starts
 * it; each press adds $200 to the charge (at most $800), which loses 1/32 of itself every
 * frame; letting go of down launches him rolling at $800-$C00 (by the charge's high byte),
 * the way he faces. While charging he stays (no jump, no walk), the camera back at its
 * height. Sounds: Sonic 1's roll ($BE) for each rev, its dash ($BC) at the launch.
 * The animation while charging is the roll's (Sonic 1 has no spin dash frames; the
 * Definitive's sprites mod shows its own). Its state is the mod's (not in the game's RAM):
 * dropped whenever Sonic is not charging on the ground in his normal mode.
 */
bool s1_spindash;                                        /* the switch */
static bool spindash_on;                                 /* charging */
static uint16_t spindash_charge;
static uint64_t spindash_frame;                          /* the frame it was last updated in */

bool s1_spindash_charging(void) { return spindash_on && spindash_frame + 1 >= nmd_frame_count(); }

static void spindash_camera(uint32_t a0)
{
    uint16_t ls = m68k_rd16(S1_v_lookshift);             /* back to the default height */
    if (ls != 0x60) m68k_wr16(S1_v_lookshift, (uint16_t)(ls < 0x60 ? ls + 2 : ls - 2));
    abi_Sonic_LevelBound();
    abi_Sonic_AnglePos();
    (void)a0;
}

/* true: the spin dash took this frame (the rest of Sonic_MdNormal skipped). */
static bool spindash(uint32_t a0)
{
    uint64_t now = nmd_frame_count();
    if (spindash_on && spindash_frame + 1 < now) spindash_on = false;   /* a frame elsewhere */
    uint8_t press = m68k_rd8(S1_v_jpadpress2) & 0x70, hold = m68k_rd8(S1_v_jpadhold2);
    if (!spindash_on) {
        if (m68k_rd8(a0 + obAnim) != ID_DUCK || !press) return false;
        spindash_on = true;                             /* Sonic_CheckSpindash */
        spindash_charge = 0;
        spindash_frame = now;
        m68k_wr8(a0 + obAnim, ID_ROLL);
        m68k_wr16(a0 + obInertia, 0);
        M68K.d[0] = set_w(M68K.d[0], SFX_ROLL);
        abi_QueueSound2();
        spindash_camera(a0);
        return true;
    }
    spindash_frame = now;
    if (!btst(hold, 1)) {                               /* down let go: the launch */
        static const uint16_t speeds[9] = { 0x800, 0x880, 0x900, 0x980, 0xA00, 0xA80, 0xB00, 0xB80, 0xC00 };
        spindash_on = false;
        m68k_wr8(a0 + obHeight, 28 / 2);
        m68k_wr8(a0 + obWidth, 14 / 2);
        m68k_wr8(a0 + obAnim, ID_ROLL);
        m68k_wr16(a0 + obY, (uint16_t)(m68k_rd16(a0 + obY) + 5));
        uint16_t sp = speeds[(spindash_charge >> 8) > 8 ? 8 : spindash_charge >> 8];
        if (m68k_rd8(a0 + obStatus) & 1) sp = (uint16_t)-sp;   /* facing left */
        m68k_wr16(a0 + obInertia, sp);
        bset_m8(a0 + obStatus, ROLLING);
        M68K.d[0] = set_w(M68K.d[0], 0xBC);             /* sfx_Teleport: the dash */
        abi_QueueSound2();
        spindash_camera(a0);
        return true;
    }
    if (spindash_charge) {                              /* Sonic_ChargingSpindash */
        uint16_t loss = spindash_charge >> 5;
        spindash_charge = loss > spindash_charge ? 0 : (uint16_t)(spindash_charge - loss);
    }
    if (press) {
        m68k_wr8(a0 + obAnim, ID_ROLL);
        m68k_wr8(a0 + 0x1D, 0xFF);                      /* obPrevAni: the animation restarts */
        M68K.d[0] = set_w(M68K.d[0], SFX_ROLL);
        abi_QueueSound2();
        spindash_charge = (uint16_t)(spindash_charge + 0x200 > 0x800 ? 0x800 : spindash_charge + 0x200);
    }
    m68k_wr16(a0 + obInertia, 0);
    spindash_camera(a0);
    return true;
}

void abi_Sonic_MdNormal(void)
{
    uint32_t a0 = M68K.a[0];
    if (s1_spindash && spindash(a0)) return;            /* MOD(spindash) */
    if (sonic_jump(a0)) return;
    abi_Sonic_SlopeResistWalk();
    abi_Sonic_Move();
    abi_Sonic_Roll();
    abi_Sonic_LevelBound();
    abi_SpeedToPos();
    abi_Sonic_AnglePos();
    abi_Sonic_SlopeRepel();
}

void abi_Sonic_MdRoll(void)
{
    uint32_t a0 = M68K.a[0];
    if (sonic_jump(a0)) return;
    abi_Sonic_SlopeResistRoll();
    abi_Sonic_RollSpeed();
    abi_Sonic_LevelBound();
    abi_SpeedToPos();
    abi_Sonic_AnglePos();
    abi_Sonic_SlopeRepel();
}

/* Sonic_MdJump and Sonic_MdJump2 are the same code */
static void md_air(uint32_t a0)
{
    abi_Sonic_JumpHeight();
    abi_Sonic_JumpDirection();
    abi_Sonic_LevelBound();
    abi_ObjectFall();
    if (btst(m68k_rd8(a0 + obStatus), UNDERWATER)) sub_m16(a0 + obVelY, GRAVITY - 0x10);
    abi_Sonic_JumpAngle();
    abi_Sonic_Floor();
}

void abi_Sonic_MdJump(void)  { md_air(M68K.a[0]); }
void abi_Sonic_MdJump2(void) { md_air(M68K.a[0]); }

void abi_Sonic_Display(void)
{
    uint32_t a0 = M68K.a[0];
    move_w(D(0), m68k_rd16(a0 + flashtime));
    bool show = true;
    if (lo_w(M68K.d[0]) != 0) {              /* flashing after a hit */
        sub_m16(a0 + flashtime, 1);
        lsr_w(D(0), 3);
        show = (M68K.sr & M68K_SR_C) != 0;
    }
    if (show) abi_DisplaySprite();
    uint8_t inv = m68k_rd8(S1_v_invinc);
    ccr_logic(inv, 8);
    if (inv) {
        uint16_t t = m68k_rd16(a0 + invtime);
        tst_w(t);
        if (t) {
            sub_m16(a0 + invtime, 1);
            if (M68K.sr & M68K_SR_Z) {       /* invincibility ends */
                uint8_t lock = m68k_rd8(S1_f_lockscreen);
                ccr_logic(lock, 8);
                bool music = !lock;
                if (music) {
                    uint16_t air = m68k_rd16(S1_v_air);
                    ccr_cmp(air, 12, 16);
                    music = air >= 12;       /* not while the drowning countdown runs */
                }
                if (music) {
                    moveq(D(0), 0);
                    move_b(D(0), m68k_rd8(S1_v_zone));
                    uint16_t za = m68k_rd16(S1_v_zone);
                    ccr_cmp(za, ID_LZ_ACT4, 16);
                    if (za == ID_LZ_ACT4) moveq(D(0), 5);   /* SBZ3: SBZ music */
                    M68K.a[1] = S1_MusicList2;
                    move_b(D(0), m68k_rd8(M68K.a[1] + sext_w(lo_w(M68K.d[0]))));
                    abi_QueueSound1();
                }
                move_b_mem(S1_v_invinc, 0);
            }
        }
    }
    uint8_t shoes = m68k_rd8(S1_v_shoes);
    ccr_logic(shoes, 8);
    if (!shoes) return;
    uint16_t t = m68k_rd16(a0 + shoetime);
    tst_w(t);
    if (!t) return;
    sub_m16(a0 + shoetime, 1);
    if (!(M68K.sr & M68K_SR_Z)) return;
    set_speeds(0x600, 0xC, 0x80);            /* speed shoes end */
    if (s1_fixbugs && btst(m68k_rd8(a0 + obStatus), UNDERWATER))   /* MOD(fixbugs) */
        set_speeds(0x600 / 2, 0xC / 2, 0x80 / 2);
    move_b_mem(S1_v_shoes, 0);
    move_w(D(0), BGM_SLOWDOWN);
    abi_QueueSound1();                       /* jmp */
}

void abi_Sonic_Control(void)
{
    uint32_t a0 = M68K.a[0];
    uint16_t dbg = m68k_rd16(S1_f_debugmode);
    tst_w(dbg);
    if (dbg && btst(m68k_rd8(S1_v_jpadpress1), 4)) {     /* B: debug mode next frame */
        move_w_mem(S1_v_debuguse, 1);
        m68k_clr8(S1_f_lockctrl);
        ccr_logic(0, 8);
        return;
    }
    uint8_t lock = m68k_rd8(S1_f_lockctrl);
    ccr_logic(lock, 8);
    if (!lock) move_w_mem(S1_v_jpadhold2, m68k_rd16(S1_v_jpadhold1));
    if (!btst(m68k_rd8(S1_f_playerctrl), 0)) {
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + obStatus));
        and_w(D(0), 6);                      /* in air / rolling: the mode */
        move_w(D(1), m68k_rd16(S1_Sonic_Modes + lo_w(M68K.d[0])));
        call_routine(S1_Sonic_Modes + sext_w(lo_w(M68K.d[1])));
    }
    abi_Sonic_Display();
    abi_Sonic_RecordPosition();
    abi_Sonic_Water();
    move_b_mem(a0 + angleright, m68k_rd8(S1_v_anglebuffer));
    move_b_mem(a0 + angleleft, m68k_rd8(S1_v_anglebuffer + 2));
    uint8_t wt = m68k_rd8(S1_f_wtunnelmode);
    ccr_logic(wt, 8);
    if (wt) {
        uint8_t an = m68k_rd8(a0 + obAnim);
        ccr_logic(an, 8);
        if (!an) move_b_mem(a0 + obAnim, m68k_rd8(a0 + obPrevAni));
    }
    abi_Sonic_Animate();
    uint8_t pc = m68k_rd8(S1_f_playerctrl);
    ccr_logic(pc, 8);
    if (!(pc & 0x80)) abi_ReactToItem();
    abi_Sonic_Loops();
    abi_Sonic_LoadGfx();
}

void abi_Sonic_Main(void)
{
    uint32_t a0 = M68K.a[0];
    addi_m8(a0 + obRoutine, 2);
    move_b_mem(a0 + obHeight, 38 / 2);
    move_b_mem(a0 + obWidth, 18 / 2);
    m68k_wr32(a0 + obMap, S1_Map_Sonic);
    ccr_logic(S1_Map_Sonic, 32);
    move_w_mem(a0 + obGfx, 0x780);
    move_b_mem(a0 + obPriority, 2);
    move_b_mem(a0 + obActWid, 48 / 2);
    move_b_mem(a0 + obRender, 4);            /* playfield coordinates */
    set_speeds(0x600, 0xC, 0x80);
    abi_Sonic_Control();                     /* falls through */
}

/* SonicPlayer / Sonic_Normal: the object's entry from ExecuteObjects */
void abi_SonicPlayer(void)
{
    uint32_t a0 = M68K.a[0];
    uint16_t dbg = m68k_rd16(S1_v_debuguse);
    tst_w(dbg);
    if (dbg) { call_routine(S1_DebugMode); return; }     /* jmp */
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obRoutine));
    move_w(D(1), m68k_rd16(S1_Sonic_Index + lo_w(M68K.d[0])));
    call_routine(S1_Sonic_Index + sext_w(lo_w(M68K.d[1])));   /* jmp */
}
