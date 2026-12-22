/*
 * probes.c - Sonic's terrain probes (s1disasm: _incObj/Sonic Collision.asm; FixBugs = 0).
 * Two-sided probes keep the first distance (on the stack in the original: move.w d1,-(sp))
 * in a C local, and FixBugs = 0 means d4 comes from the second probe.
 */
#include "sonic1.h"
#include "ops.h"

#define D(n) (&M68K.d[n])

enum { obX = 0x08, obY = 0x0C, obVelX = 0x10, obVelY = 0x12, obHeight = 0x16, obWidth = 0x17 };
#define QUICK_SIZE 10   /* sonic_quick_size */

/* lea (buffer).w,a4; movea.w #step,a3; move.w #mask,d6; moveq #bit,d5 */
static void probe_setup(uint32_t buffer, uint16_t step, uint16_t mask, int8_t bit)
{
    M68K.a[4] = sext_w(buffer & 0xFFFF);
    M68K.a[3] = sext_w(step);
    move_w(D(6), mask);
    moveq(D(5), bit);
}

/* move.w obY(a0),d2; move.w obX(a0),d3; moveq #0,d0 */
static void load_pos(uint32_t a0)
{
    move_w(D(2), m68k_rd16(a0 + obY));
    move_w(D(3), m68k_rd16(a0 + obX));
    moveq(D(0), 0);
}

/* move.b field(a0),d0; ext.w d0; add.w / sub.w d0,dN */
static void offset(uint32_t a0, unsigned field, int reg, bool add)
{
    move_b(D(0), m68k_rd8(a0 + field));
    ext_w(D(0));
    if (add) add_w(D(reg), M68K.d[0]);
    else sub_w(D(reg), M68K.d[0]);
}

/* MOD(fixbugs): the first probe's d4 (block word), kept as the original stacks it */
static uint16_t pair_d4;

/* Sonic_FindSmaller: d1 = the smaller distance, d3 = its angle (snapped to d2.b) */
static void find_smaller(void)
{
    move_b(D(3), m68k_rd8(S1_v_anglebuffer2));
    cmp_w(M68K.d[1], M68K.d[0]);
    if ((int16_t)lo_w(M68K.d[1]) > (int16_t)lo_w(M68K.d[0])) { /* ble.s .no_swap not taken */
        move_b(D(3), m68k_rd8(S1_v_anglebuffer));
        uint32_t t = M68K.d[0];              /* exg d0,d1 */
        M68K.d[0] = M68K.d[1];
        M68K.d[1] = t;
        if (s1_fixbugs) {                    /* MOD(fixbugs): exg.l d5,d4 */
            t = M68K.d[5]; M68K.d[5] = M68K.d[4]; M68K.d[4] = t;
        }
    }
    if (btst(M68K.d[3], 0)) move_b(D(3), lo_b(M68K.d[2]));
}

/* Sonic_SnapAngle: d3 = (v_anglebuffer), snapped to d2.b */
static void snap_angle(void)
{
    move_b(D(3), m68k_rd8(S1_v_anglebuffer));
    if (btst(M68K.d[3], 0)) move_b(D(3), lo_b(M68K.d[2]));
}

/* The second half of a two-sided probe: d0 = first distance, d2.b = snap angle */
static void pair_end(uint16_t first, uint8_t snap)
{
    move_w(D(0), first);                     /* move.w (sp)+,d0 */
    if (s1_fixbugs) M68K.d[5] = set_w(M68K.d[5], pair_d4);   /* MOD(fixbugs): move.w (sp)+,d5 */
    move_b(D(2), snap);
    find_smaller();
}

void abi_Sonic_FindFloor(void)
{
    uint32_t a0 = M68K.a[0];
    load_pos(a0);
    offset(a0, obHeight, 2, true);           /* bottom edge */
    offset(a0, obWidth, 3, true);            /* right edge */
    probe_setup(S1_v_anglebuffer, 0x10, 0, 0xD);
    abi_FindFloor();
    uint16_t right = lo_w(M68K.d[1]);
    pair_d4 = lo_w(M68K.d[4]);
    load_pos(a0);
    offset(a0, obHeight, 2, true);
    offset(a0, obWidth, 3, false);           /* left edge */
    probe_setup(S1_v_anglebuffer2, 0x10, 0, 0xD);
    abi_FindFloor();
    pair_end(right, 0);
}

void abi_Sonic_FindWallRight(void)
{
    uint32_t a0 = M68K.a[0];
    load_pos(a0);
    offset(a0, obWidth, 2, false);
    offset(a0, obHeight, 3, true);
    probe_setup(S1_v_anglebuffer, 0x10, 0, 0xE);
    abi_FindWall();
    uint16_t first = lo_w(M68K.d[1]);
    pair_d4 = lo_w(M68K.d[4]);
    load_pos(a0);
    offset(a0, obWidth, 2, true);
    offset(a0, obHeight, 3, true);
    probe_setup(S1_v_anglebuffer2, 0x10, 0, 0xE);
    abi_FindWall();
    pair_end(first, 0xC0);
}

void abi_Sonic_FindCeiling(void)
{
    uint32_t a0 = M68K.a[0];
    load_pos(a0);
    offset(a0, obHeight, 2, false);          /* top edge */
    eor_w(D(2), 0xF);
    offset(a0, obWidth, 3, true);
    probe_setup(S1_v_anglebuffer, 0xFFF0, 0x1000, 0xE);
    abi_FindFloor();
    uint16_t first = lo_w(M68K.d[1]);
    pair_d4 = lo_w(M68K.d[4]);
    load_pos(a0);
    offset(a0, obHeight, 2, false);
    eor_w(D(2), 0xF);
    offset(a0, obWidth, 3, false);
    probe_setup(S1_v_anglebuffer2, 0xFFF0, 0x1000, 0xE);
    abi_FindFloor();
    pair_end(first, 0x80);
}

void abi_Sonic_FindWallLeft(void)
{
    uint32_t a0 = M68K.a[0];
    load_pos(a0);
    offset(a0, obWidth, 2, false);
    offset(a0, obHeight, 3, false);
    eor_w(D(3), 0xF);
    probe_setup(S1_v_anglebuffer, 0xFFF0, 0x800, 0xE);
    abi_FindWall();
    uint16_t first = lo_w(M68K.d[1]);
    pair_d4 = lo_w(M68K.d[4]);
    load_pos(a0);
    offset(a0, obWidth, 2, true);
    offset(a0, obHeight, 3, false);
    eor_w(D(3), 0xF);
    probe_setup(S1_v_anglebuffer2, 0xFFF0, 0x800, 0xE);
    abi_FindWall();
    pair_end(first, 0x40);
}

/* ---- Quick probes: position already in d2 / d3 ---------------------------------------- */

void abi_Sonic_FindFloor_Quick(void)
{
    add_w(D(2), QUICK_SIZE);
    probe_setup(S1_v_anglebuffer, 0x10, 0, 0xE);
    abi_FindFloor();
    move_b(D(2), 0);
    snap_angle();
}

void abi_Sonic_FindWallRight_Quick(void)
{
    add_w(D(3), QUICK_SIZE);
    probe_setup(S1_v_anglebuffer, 0x10, 0, 0xE);
    abi_FindWall();
    move_b(D(2), 0xC0);
    snap_angle();
}

void abi_Sonic_FindCeiling_Quick(void)
{
    sub_w(D(2), QUICK_SIZE);
    eor_w(D(2), 0xF);
    probe_setup(S1_v_anglebuffer, 0xFFF0, 0x1000, 0xE);
    abi_FindFloor();
    move_b(D(2), 0x80);
    snap_angle();
}

void abi_Sonic_FindWallLeft_Quick(void)
{
    sub_w(D(3), QUICK_SIZE);
    eor_w(D(3), 0xF);
    probe_setup(S1_v_anglebuffer, 0xFFF0, 0x800, 0xE);
    abi_FindWall();
    move_b(D(2), 0x40);
    snap_angle();
}

static void use_pos(void) { move_w(D(2), m68k_rd16(M68K.a[0] + obY)); move_w(D(3), m68k_rd16(M68K.a[0] + obX)); }
void abi_Sonic_FindFloor_Quick_UsePos(void)     { use_pos(); abi_Sonic_FindFloor_Quick(); }
void abi_Sonic_FindWallRight_Quick_UsePos(void) { use_pos(); abi_Sonic_FindWallRight_Quick(); }
void abi_Sonic_FindCeiling_Quick_UsePos(void)   { use_pos(); abi_Sonic_FindCeiling_Quick(); }
void abi_Sonic_FindWallLeft_Quick_UsePos(void)  { use_pos(); abi_Sonic_FindWallLeft_Quick(); }

/* ---- Probes for any object (d3 = x offset for the walls) -------------------------------- */

/* move.b (v_anglebuffer).w,d3; btst #0,d3; beq; move.b #snap,d3 */
static void obj_snap(uint8_t snap)
{
    move_b(D(3), m68k_rd8(S1_v_anglebuffer));
    if (btst(M68K.d[3], 0)) move_b(D(3), snap);
}

static void clear_angle(void)
{
    M68K.a[4] = sext_w(S1_v_anglebuffer & 0xFFFF);
    m68k_wr8(M68K.a[4], 0);                  /* move.b #0,(a4) */
    ccr_logic(0, 8);
}

void abi_ObjHitWallRight(void)
{
    uint32_t a0 = M68K.a[0];
    add_w(D(3), m68k_rd16(a0 + obX));
    move_w(D(2), m68k_rd16(a0 + obY));
    clear_angle();
    M68K.a[3] = 0x10;
    move_w(D(6), 0);
    moveq(D(5), 0xE);
    abi_FindWall();
    obj_snap(0xC0);
}

void abi_ObjHitWallLeft(void)
{
    uint32_t a0 = M68K.a[0];
    add_w(D(3), m68k_rd16(a0 + obX));
    move_w(D(2), m68k_rd16(a0 + obY));       /* FixBugs = 0: no eori.w #$F,d3 */
    if (s1_fixbugs) eor_w(D(3), 0xF);        /* MOD(fixbugs) */
    clear_angle();
    M68K.a[3] = 0xFFFFFFF0;
    move_w(D(6), 0x800);
    moveq(D(5), 0xE);
    abi_FindWall();
    obj_snap(0x40);
}

void abi_ObjHitCeiling(void)
{
    uint32_t a0 = M68K.a[0];
    load_pos(a0);
    offset(a0, obHeight, 2, false);
    eor_w(D(2), 0xF);
    probe_setup(S1_v_anglebuffer, 0xFFF0, 0x1000, 0xE);
    abi_FindFloor();
    obj_snap(0x80);
}

/* ---- Which probe for an angle ------------------------------------------------------------ */

void abi_Sonic_CalcRoomAhead(void)
{
    uint32_t a0 = M68K.a[0];
    M68K.d[3] = m68k_rd32(a0 + obX);         /* predicted position next frame */
    ccr_logic(M68K.d[3], 32);
    M68K.d[2] = m68k_rd32(a0 + obY);
    ccr_logic(M68K.d[2], 32);
    move_w(D(1), m68k_rd16(a0 + obVelX));
    ext_l(D(1));
    asl_l(D(1), 8);
    add_l(D(3), M68K.d[1]);
    move_w(D(1), m68k_rd16(a0 + obVelY));
    ext_l(D(1));
    asl_l(D(1), 8);
    add_l(D(2), M68K.d[1]);
    swap_l(D(2));
    swap_l(D(3));
    m68k_wr8(S1_v_anglebuffer, lo_b(M68K.d[0]));
    m68k_wr8(S1_v_anglebuffer2, lo_b(M68K.d[0]));
    move_b(D(1), lo_b(M68K.d[0]));
    addi_b(D(0), 0x20);
    if (lo_b(M68K.d[0]) & 0x80) {
        move_b(D(0), lo_b(M68K.d[1]));
        if (lo_b(M68K.d[0]) & 0x80) sub_b(D(0), 1);
        addi_b(D(0), 0x20);
    } else {                                 /* .floor_or_left */
        move_b(D(0), lo_b(M68K.d[1]));
        if (lo_b(M68K.d[0]) & 0x80) addi_b(D(0), 1);
        addi_b(D(0), 0x1F);
    }
    and_b(D(0), 0xC0);                       /* .find_wall */
    if (lo_b(M68K.d[0]) == 0) { abi_Sonic_FindFloor_Quick(); return; }
    cmp_b(M68K.d[0], 0x80);
    if (lo_b(M68K.d[0]) == 0x80) { abi_Sonic_FindCeiling_Quick(); return; }
    and_b(D(1), 0x38);
    if (lo_b(M68K.d[1]) == 0) {
        add_w(D(2), 8);                      /* FixBugs = 0: same height when rolling */
        if (s1_fixbugs && btst(m68k_rd8(M68K.a[0] + 0x22), 2)) sub_w(D(2), 5);   /* MOD(fixbugs) */
    }
    cmp_b(M68K.d[0], 0x40);
    if (lo_b(M68K.d[0]) == 0x40) abi_Sonic_FindWallLeft_Quick();
    else abi_Sonic_FindWallRight_Quick();
}

void abi_Sonic_CalcHeadroom(void)
{
    m68k_wr8(S1_v_anglebuffer, lo_b(M68K.d[0]));
    m68k_wr8(S1_v_anglebuffer2, lo_b(M68K.d[0]));
    addi_b(D(0), 0x20);
    and_b(D(0), 0xC0);
    uint8_t q = lo_b(M68K.d[0]);
    cmp_b(q, 0x40);
    if (q == 0x40) { abi_Sonic_FindWallLeft(); return; }
    cmp_b(q, 0x80);
    if (q == 0x80) { abi_Sonic_FindCeiling(); return; }
    cmp_b(q, 0xC0);
    if (q == 0xC0) { abi_Sonic_FindWallRight(); return; }
    abi_Sonic_FindFloor();                   /* falls through into Sonic_FindFloor */
}

/* ---- Sonic_AnglePos (_incObj/Sonic AnglePos.asm): stick to the floor, walls, ceiling ------ */

enum { obAngle = 0x26, obPrevAni = 0x1D, obStatus = 0x22, sticktoconvex = 0x38 };

/* Sonic_Angle: d1 = nearer of d0 (first side) and d1 (second side), obAngle from its sensor */
void abi_Sonic_Angle(void)
{
    uint32_t a0 = M68K.a[0];
    move_b(D(2), m68k_rd8(S1_v_anglebuffer2));
    cmp_w(M68K.d[1], M68K.d[0]);
    if ((int16_t)lo_w(M68K.d[1]) > (int16_t)lo_w(M68K.d[0])) {
        move_b(D(2), m68k_rd8(S1_v_anglebuffer));
        move_w(D(1), lo_w(M68K.d[0]));
    }
    if (!btst(M68K.d[2], 0)) {
        m68k_wr8(a0 + obAngle, lo_b(M68K.d[2]));
        ccr_logic(M68K.d[2], 8);
        return;
    }
    move_b(D(2), m68k_rd8(a0 + obAngle));    /* snap to the nearest 90 degrees */
    addi_b(D(2), 0x20);
    and_b(D(2), 0xC0);
    m68k_wr8(a0 + obAngle, lo_b(M68K.d[2]));
    ccr_logic(M68K.d[2], 8);
}

/* The common tail: within 14 px, align obX / obY by d1 (add or sub); further out, Sonic
 * leaves the surface unless he is on an SBZ disc. */
static void align(uint32_t a0, unsigned field, bool add)
{
    uint16_t d1 = lo_w(M68K.d[1]);
    tst_w(d1);
    if (d1 == 0) return;
    if (d1 & 0x8000) {
        cmp_w(d1, 0xFFF2);
        if ((int16_t)d1 < -0xE) return;      /* Sonic_BelowFloor / Sonic_InsideWall: rts */
    } else {
        cmp_w(d1, 0x000E);
        if ((int16_t)d1 > 0xE) {             /* .in_air */
            uint8_t disc = m68k_rd8(a0 + sticktoconvex);
            ccr_logic(disc, 8);
            if (!disc) {
                bset_m8(a0 + obStatus, 1);
                bclr_m8(a0 + obStatus, 5);
                m68k_wr8(a0 + obPrevAni, 1); /* id_Run: restart the animation */
                ccr_logic(1, 8);
                return;
            }
        }
    }
    if (add) add_m16(a0 + field, d1);
    else sub_m16(a0 + field, d1);
}

/* neg.w d0; add.w d0,dN (AnglePos uses this instead of sub.w for some edges) */
static void neg_add(int reg)
{
    neg_w(D(0));
    add_w(D(reg), M68K.d[0]);
}

void abi_Sonic_WalkVertR(void)
{
    uint32_t a0 = M68K.a[0];
    load_pos(a0);
    move_b(D(0), m68k_rd8(a0 + obWidth));
    ext_w(D(0));
    neg_add(2);
    offset(a0, obHeight, 3, true);
    probe_setup(S1_v_anglebuffer, 0x10, 0, 0xD);
    abi_FindWall();
    uint16_t first = lo_w(M68K.d[1]);
    load_pos(a0);
    offset(a0, obWidth, 2, true);
    offset(a0, obHeight, 3, true);
    probe_setup(S1_v_anglebuffer2, 0x10, 0, 0xD);
    abi_FindWall();
    move_w(D(0), first);
    abi_Sonic_Angle();
    align(a0, obX, true);
}

void abi_Sonic_WalkCeiling(void)
{
    uint32_t a0 = M68K.a[0];
    load_pos(a0);
    offset(a0, obHeight, 2, false);
    eor_w(D(2), 0xF);
    offset(a0, obWidth, 3, true);
    probe_setup(S1_v_anglebuffer, 0xFFF0, 0x1000, 0xD);
    abi_FindFloor();
    uint16_t first = lo_w(M68K.d[1]);
    load_pos(a0);
    offset(a0, obHeight, 2, false);
    eor_w(D(2), 0xF);
    offset(a0, obWidth, 3, false);
    probe_setup(S1_v_anglebuffer2, 0xFFF0, 0x1000, 0xD);
    abi_FindFloor();
    move_w(D(0), first);
    abi_Sonic_Angle();
    align(a0, obY, false);
}

void abi_Sonic_WalkVertL(void)
{
    uint32_t a0 = M68K.a[0];
    load_pos(a0);
    offset(a0, obWidth, 2, false);
    offset(a0, obHeight, 3, false);
    eor_w(D(3), 0xF);
    probe_setup(S1_v_anglebuffer, 0xFFF0, 0x800, 0xD);
    abi_FindWall();
    uint16_t first = lo_w(M68K.d[1]);
    load_pos(a0);
    offset(a0, obWidth, 2, true);
    offset(a0, obHeight, 3, false);
    eor_w(D(3), 0xF);
    probe_setup(S1_v_anglebuffer2, 0xFFF0, 0x800, 0xD);
    abi_FindWall();
    move_w(D(0), first);
    abi_Sonic_Angle();
    align(a0, obX, false);
}

void abi_Sonic_AnglePos(void)
{
    uint32_t a0 = M68K.a[0];
    if (btst(m68k_rd8(a0 + obStatus), 3)) {  /* on an object: no terrain */
        moveq(D(0), 0);
        m68k_wr8(S1_v_anglebuffer, 0);
        m68k_wr8(S1_v_anglebuffer2, 0);
        ccr_logic(0, 8);
        return;
    }
    moveq(D(0), 3);
    m68k_wr8(S1_v_anglebuffer, 3);
    m68k_wr8(S1_v_anglebuffer2, 3);
    move_b(D(0), m68k_rd8(a0 + obAngle));
    addi_b(D(0), 0x20);
    if (lo_b(M68K.d[0]) & 0x80) {
        move_b(D(0), m68k_rd8(a0 + obAngle));
        if (lo_b(M68K.d[0]) & 0x80) sub_b(D(0), 1);
        addi_b(D(0), 0x20);
    } else {
        move_b(D(0), m68k_rd8(a0 + obAngle));
        if (lo_b(M68K.d[0]) & 0x80) addi_b(D(0), 1);
        addi_b(D(0), 0x1F);
    }
    and_b(D(0), 0xC0);                       /* .chk_surface */
    uint8_t q = lo_b(M68K.d[0]);
    cmp_b(q, 0x40);
    if (q == 0x40) { abi_Sonic_WalkVertL(); return; }
    cmp_b(q, 0x80);
    if (q == 0x80) { abi_Sonic_WalkCeiling(); return; }
    cmp_b(q, 0xC0);
    if (q == 0xC0) { abi_Sonic_WalkVertR(); return; }
    load_pos(a0);                            /* the floor */
    offset(a0, obHeight, 2, true);
    offset(a0, obWidth, 3, true);
    probe_setup(S1_v_anglebuffer, 0x10, 0, 0xD);
    abi_FindFloor();
    uint16_t first = lo_w(M68K.d[1]);
    load_pos(a0);
    offset(a0, obHeight, 2, true);
    move_b(D(0), m68k_rd8(a0 + obWidth));
    ext_w(D(0));
    neg_add(3);
    probe_setup(S1_v_anglebuffer2, 0x10, 0, 0xD);
    abi_FindFloor();
    move_w(D(0), first);
    abi_Sonic_Angle();
    align(a0, obY, true);
}
