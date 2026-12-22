/*
 * probes.c - Sonic 2's terrain probes (s2disasm: CalcRoomInFront .. ObjCheckLeftWallDist),
 * the callers of FindFloor / FindWall (common/collide.c).
 *
 * Not Sonic 1's (sonic1/src/probes.c): the solidity bit comes from the object
 * (top_solid_bit / lrb_solid_bit), which also picks the primary or secondary collision
 * index (Collision_addr); the flip masks are $800 / $400; the two-sided probes set d5 once.
 * Every register and the flags reach the callers, so each instruction is written with the
 * flags it sets (ops.h). Two-sided probes keep the first distance (move.w d1,-(sp) in the
 * original) in a C local.
 */
#include "sonic2.h"
#include "ops.h"

#define D(n) (&M68K.d[n])

enum { x_pos = 0x08, y_pos = 0x0C, x_vel = 0x10, y_vel = 0x12, y_radius = 0x16, x_radius = 0x17,
       top_solid_bit = 0x3E, lrb_solid_bit = 0x3F };
#define COLLISION_ADDR      0xFFF796u
#define PRIMARY_COLLISION   0xFFFFD600u
#define SECONDARY_COLLISION 0xFFFFD900u
#define PRIMARY_ANGLE       0xFFFFF768u
#define SECONDARY_ANGLE     0xFFFFF76Au

/* move.l #Primary_Collision,(Collision_addr).w; cmpi.b #bit,field(obj); beq.s +;
 * move.l #Secondary_Collision,(Collision_addr).w */
static void select_index(uint32_t obj, unsigned field, uint8_t primary)
{
    m68k_wr32(COLLISION_ADDR, PRIMARY_COLLISION);
    ccr_logic(PRIMARY_COLLISION, 32);
    uint8_t bit = m68k_rd8(obj + field);
    cmp_b(bit, primary);
    if (bit != primary) {
        m68k_wr32(COLLISION_ADDR, SECONDARY_COLLISION);
        ccr_logic(SECONDARY_COLLISION, 32);
    }
}

/* lea (angle).w,a4; movea.w #step,a3; move.w #mask,d6 */
static void setup(uint32_t angle, uint16_t step, uint16_t mask)
{
    M68K.a[4] = angle;
    M68K.a[3] = sext_w(step);
    move_w(D(6), mask);
}

/* lea (Primary_Angle).w,a4; move.b #0,(a4) */
static void clear_angle(void)
{
    M68K.a[4] = PRIMARY_ANGLE;
    m68k_wr8(PRIMARY_ANGLE, 0);
    ccr_logic(0, 8);
}

/* move.b field(obj),d0; ext.w d0; add.w / sub.w d0,dN */
static void offset(uint32_t obj, unsigned field, int reg, bool add)
{
    move_b(D(0), m68k_rd8(obj + field));
    ext_w(D(0));
    if (add) add_w(D(reg), M68K.d[0]);
    else sub_w(D(reg), M68K.d[0]);
}

/* move.w y_pos(a0),d2; move.w x_pos(a0),d3; moveq #0,d0 */
static void load_pos(uint32_t a0)
{
    move_w(D(2), m68k_rd16(a0 + y_pos));
    move_w(D(3), m68k_rd16(a0 + x_pos));
    moveq(D(0), 0);
}

/* loc_1ECC6: d1 = the smaller distance, d3 = its angle (d2.b if odd) */
static void find_smaller(void)
{
    move_b(D(3), m68k_rd8(SECONDARY_ANGLE));
    cmp_w(M68K.d[1], M68K.d[0]);
    if ((int16_t)lo_w(M68K.d[1]) > (int16_t)lo_w(M68K.d[0])) {    /* ble.s not taken */
        move_b(D(3), m68k_rd8(PRIMARY_ANGLE));
        uint32_t t = M68K.d[0];                                    /* exg d0,d1 */
        M68K.d[0] = M68K.d[1];
        M68K.d[1] = t;
    }
    if (btst(M68K.d[3], 0)) move_b(D(3), lo_b(M68K.d[2]));
}

/* loc_1ECFE: d3 = (Primary_Angle), d2.b if odd */
static void snap_angle(void)
{
    move_b(D(3), m68k_rd8(PRIMARY_ANGLE));
    if (btst(M68K.d[3], 0)) move_b(D(3), lo_b(M68K.d[2]));
}

/* move.b (Primary_Angle).w,d3; btst #0,d3; beq.s +; move.b #snap,d3 */
static void obj_snap(uint8_t snap)
{
    move_b(D(3), m68k_rd8(PRIMARY_ANGLE));
    if (btst(M68K.d[3], 0)) move_b(D(3), snap);
}

/* The second half of a two-sided probe: move.w (sp)+,d0; move.b #snap,d2; bra loc_1ECC6 */
static void pair_end(uint16_t first, uint8_t snap)
{
    move_w(D(0), first);
    move_b(D(2), snap);
    find_smaller();
}

/* ---- Two-sided probes (Sonic's feet, head, sides on walls and ceilings) ------------ */

void abi_Sonic_CheckFloor(void)
{
    uint32_t a0 = M68K.a[0];
    select_index(a0, top_solid_bit, 0xC);
    move_b(D(5), m68k_rd8(a0 + top_solid_bit));
    load_pos(a0);
    offset(a0, y_radius, 2, true);
    offset(a0, x_radius, 3, true);
    setup(PRIMARY_ANGLE, 0x10, 0);
    abi_FindFloor();
    uint16_t first = lo_w(M68K.d[1]);
    load_pos(a0);
    offset(a0, y_radius, 2, true);
    offset(a0, x_radius, 3, false);
    setup(SECONDARY_ANGLE, 0x10, 0);
    abi_FindFloor();
    pair_end(first, 0);
}

void abi_CheckRightCeilingDist(void)
{
    uint32_t a0 = M68K.a[0];
    load_pos(a0);
    offset(a0, x_radius, 2, false);
    offset(a0, y_radius, 3, true);
    setup(PRIMARY_ANGLE, 0x10, 0);
    abi_FindWall();
    uint16_t first = lo_w(M68K.d[1]);
    load_pos(a0);
    offset(a0, x_radius, 2, true);
    offset(a0, y_radius, 3, true);
    setup(SECONDARY_ANGLE, 0x10, 0);
    abi_FindWall();
    pair_end(first, 0xC0);
}

void abi_Sonic_CheckCeiling(void)
{
    uint32_t a0 = M68K.a[0];
    load_pos(a0);
    offset(a0, y_radius, 2, false);
    eor_w(D(2), 0xF);
    offset(a0, x_radius, 3, true);
    setup(PRIMARY_ANGLE, 0xFFF0, 0x800);
    abi_FindFloor();
    uint16_t first = lo_w(M68K.d[1]);
    load_pos(a0);
    offset(a0, y_radius, 2, false);
    eor_w(D(2), 0xF);
    offset(a0, x_radius, 3, false);
    setup(SECONDARY_ANGLE, 0xFFF0, 0x800);
    abi_FindFloor();
    pair_end(first, 0x80);
}

void abi_CheckLeftCeilingDist(void)
{
    uint32_t a0 = M68K.a[0];
    load_pos(a0);
    offset(a0, x_radius, 2, false);
    offset(a0, y_radius, 3, false);
    eor_w(D(3), 0xF);
    setup(PRIMARY_ANGLE, 0xFFF0, 0x400);
    abi_FindWall();
    uint16_t first = lo_w(M68K.d[1]);
    load_pos(a0);
    offset(a0, x_radius, 2, true);
    offset(a0, y_radius, 3, false);
    eor_w(D(3), 0xF);
    setup(SECONDARY_ANGLE, 0xFFF0, 0x400);
    abi_FindWall();
    pair_end(first, 0x40);
}

/* ---- One-sided probes from d2 / d3 (CalcRoomInFront's) ------------------------------ */

void abi_CheckFloorDist_Part2(void)
{
    add_w(D(2), 0xA);
    setup(PRIMARY_ANGLE, 0x10, 0);
    abi_FindFloor();
    move_b(D(2), 0);
    snap_angle();
}

void abi_CheckRightWallDist_Part2(void)
{
    add_w(D(3), 0xA);
    setup(PRIMARY_ANGLE, 0x10, 0);
    abi_FindWall();
    move_b(D(2), 0xC0);
    snap_angle();
}

void abi_CheckCeilingDist_Part2(void)
{
    sub_w(D(2), 0xA);
    eor_w(D(2), 0xF);
    setup(PRIMARY_ANGLE, 0xFFF0, 0x800);
    abi_FindFloor();
    move_b(D(2), 0x80);
    snap_angle();
}

void abi_CheckLeftWallDist_Part2(void)
{
    sub_w(D(3), 0xA);
    eor_w(D(3), 0xF);
    setup(PRIMARY_ANGLE, 0xFFF0, 0x400);
    abi_FindWall();
    move_b(D(2), 0x40);
    snap_angle();
}

static void use_pos(void)
{
    move_w(D(2), m68k_rd16(M68K.a[0] + y_pos));
    move_w(D(3), m68k_rd16(M68K.a[0] + x_pos));
}
void abi_CheckRightWallDist(void) { use_pos(); abi_CheckRightWallDist_Part2(); }
void abi_CheckLeftWallDist(void)  { use_pos(); abi_CheckLeftWallDist_Part2(); }

/* ---- Which probe for an angle ------------------------------------------------------- */

/* CalcRoomInFront: d1 = room ahead at next frame's position, in the direction of d0.b */
void abi_CalcRoomInFront(void)
{
    uint32_t a0 = M68K.a[0];
    select_index(a0, top_solid_bit, 0xC);
    move_b(D(5), m68k_rd8(a0 + lrb_solid_bit));
    M68K.d[3] = m68k_rd32(a0 + x_pos);
    ccr_logic(M68K.d[3], 32);
    M68K.d[2] = m68k_rd32(a0 + y_pos);
    ccr_logic(M68K.d[2], 32);
    move_w(D(1), m68k_rd16(a0 + x_vel));
    ext_l(D(1));
    asl_l(D(1), 8);
    add_l(D(3), M68K.d[1]);
    move_w(D(1), m68k_rd16(a0 + y_vel));
    ext_l(D(1));
    asl_l(D(1), 8);
    add_l(D(2), M68K.d[1]);
    swap_l(D(2));
    swap_l(D(3));
    m68k_wr8(PRIMARY_ANGLE, lo_b(M68K.d[0]));
    ccr_logic(M68K.d[0], 8);
    m68k_wr8(SECONDARY_ANGLE, lo_b(M68K.d[0]));
    ccr_logic(M68K.d[0], 8);
    move_b(D(1), lo_b(M68K.d[0]));
    addi_b(D(0), 0x20);
    if (lo_b(M68K.d[0]) & 0x80) {
        move_b(D(0), lo_b(M68K.d[1]));
        if (lo_b(M68K.d[0]) & 0x80) sub_b(D(0), 1);
        addi_b(D(0), 0x20);
    } else {                                                       /* loc_1EBDC */
        move_b(D(0), lo_b(M68K.d[1]));
        if (lo_b(M68K.d[0]) & 0x80) addi_b(D(0), 1);
        addi_b(D(0), 0x1F);
    }
    and_b(D(0), 0xC0);                                             /* loc_1EBE6 */
    if (lo_b(M68K.d[0]) == 0) { abi_CheckFloorDist_Part2(); return; }
    cmp_b(M68K.d[0], 0x80);
    if (lo_b(M68K.d[0]) == 0x80) { abi_CheckCeilingDist_Part2(); return; }
    and_b(D(1), 0x38);
    if (lo_b(M68K.d[1]) == 0) add_w(D(2), 8);
    cmp_b(M68K.d[0], 0x40);
    if (lo_b(M68K.d[0]) == 0x40) abi_CheckLeftWallDist_Part2();
    else abi_CheckRightWallDist_Part2();
}

/* CalcRoomOverHead: the room above Sonic for the angle d0.b (falls into Sonic_CheckFloor) */
void abi_CalcRoomOverHead(void)
{
    uint32_t a0 = M68K.a[0];
    select_index(a0, top_solid_bit, 0xC);
    move_b(D(5), m68k_rd8(a0 + lrb_solid_bit));
    m68k_wr8(PRIMARY_ANGLE, lo_b(M68K.d[0]));
    ccr_logic(M68K.d[0], 8);
    m68k_wr8(SECONDARY_ANGLE, lo_b(M68K.d[0]));
    ccr_logic(M68K.d[0], 8);
    addi_b(D(0), 0x20);
    and_b(D(0), 0xC0);
    uint8_t q = lo_b(M68K.d[0]);
    cmp_b(q, 0x40);
    if (q == 0x40) { abi_CheckLeftCeilingDist(); return; }
    cmp_b(q, 0x80);
    if (q == 0x80) { abi_Sonic_CheckCeiling(); return; }
    cmp_b(q, 0xC0);
    if (q == 0xC0) { abi_CheckRightCeilingDist(); return; }
    abi_Sonic_CheckFloor();
}

/* ---- Probes for any object ---------------------------------------------------------- */

/* ChkFloorEdge_Part2 / ChkFloorEdge2: the floor under obj (x already in d3) */
static void floor_edge(uint32_t obj)
{
    move_w(D(2), m68k_rd16(obj + y_pos));
    moveq(D(0), 0);
    offset(obj, y_radius, 2, true);
    select_index(obj, top_solid_bit, 0xC);
    clear_angle();
    M68K.a[3] = 0x10;
    move_w(D(6), 0);
    move_b(D(5), m68k_rd8(obj + top_solid_bit));
    abi_FindFloor();
    obj_snap(0);
}

void abi_ChkFloorEdge_Part2(void) { floor_edge(M68K.a[0]); }
void abi_ChkFloorEdge(void)       { move_w(D(3), m68k_rd16(M68K.a[0] + x_pos)); floor_edge(M68K.a[0]); }
void abi_ChkFloorEdge2(void)      { move_w(D(3), m68k_rd16(M68K.a[1] + x_pos)); floor_edge(M68K.a[1]); }

/* ObjCheckFloorDist / FireCheckFloorDist / RingCheckFloorDist: d5 = $C, the current index */
static void obj_floor_setup(uint32_t obj)
{
    move_w(D(3), m68k_rd16(obj + x_pos));
    move_w(D(2), m68k_rd16(obj + y_pos));
    offset(obj, y_radius, 2, true);
    clear_angle();
    M68K.a[3] = 0x10;
    move_w(D(6), 0);
    moveq(D(5), 0xC);
}

void abi_ObjCheckFloorDist(void)   { obj_floor_setup(M68K.a[0]); abi_FindFloor(); obj_snap(0); }
void abi_FireCheckFloorDist(void)  { obj_floor_setup(M68K.a[1]); abi_FindFloor(); }
void abi_RingCheckFloorDist(void)  { obj_floor_setup(M68K.a[0]); abi_RingFindFloor(); }

void abi_ObjCheckRightWallDist(void)
{
    uint32_t a0 = M68K.a[0];
    add_w(D(3), m68k_rd16(a0 + x_pos));
    move_w(D(2), m68k_rd16(a0 + y_pos));
    clear_angle();
    M68K.a[3] = 0x10;
    move_w(D(6), 0);
    moveq(D(5), 0xD);
    abi_FindWall();
    obj_snap(0xC0);
}

void abi_ObjCheckCeilingDist(void)
{
    uint32_t a0 = M68K.a[0];
    load_pos(a0);
    offset(a0, y_radius, 2, false);
    eor_w(D(2), 0xF);
    setup(PRIMARY_ANGLE, 0xFFF0, 0x800);
    moveq(D(5), 0xD);
    abi_FindFloor();
    obj_snap(0x80);
}

void abi_ObjCheckLeftWallDist(void)
{
    uint32_t a0 = M68K.a[0];
    add_w(D(3), m68k_rd16(a0 + x_pos));
    move_w(D(2), m68k_rd16(a0 + y_pos));
    clear_angle();
    M68K.a[3] = 0xFFFFFFF0;
    move_w(D(6), 0x400);
    moveq(D(5), 0xD);
    abi_FindWall();
    obj_snap(0x40);
}

/* ---- AnglePos: keep Sonic on the floor, walls or ceiling while walking ---------------- */

enum { prev_anim = 0x1D, status = 0x22, angle = 0x26, stick_to_convex = 0x38 };

/* neg.b d0 */
static void neg_b(uint32_t *d)
{
    uint8_t v = lo_b(*d);
    ccr_sub(0, v, 8);
    *d = set_b(*d, (uint8_t)(0u - v));
}

/* Sonic_Angle: d1 = the nearer distance; angle = its sensor's angle, or snapped to the
 * nearest quarter if that angle is odd (no height map) or $20 or more away from the last. */
void abi_Sonic_Angle(void)
{
    uint32_t a0 = M68K.a[0];
    move_b(D(2), m68k_rd8(SECONDARY_ANGLE));
    cmp_w(M68K.d[1], M68K.d[0]);
    if ((int16_t)lo_w(M68K.d[1]) > (int16_t)lo_w(M68K.d[0])) {
        move_b(D(2), m68k_rd8(PRIMARY_ANGLE));
        move_w(D(1), lo_w(M68K.d[0]));
    }
    if (!btst(M68K.d[2], 0)) {
        move_b(D(0), lo_b(M68K.d[2]));
        sub_b(D(0), m68k_rd8(a0 + angle));
        if (lo_b(M68K.d[0]) & 0x80) neg_b(D(0));
        cmp_b(M68K.d[0], 0x20);
        if (lo_b(M68K.d[0]) < 0x20) {
            m68k_wr8(a0 + angle, lo_b(M68K.d[2]));
            ccr_logic(M68K.d[2], 8);
            return;
        }
    }
    move_b(D(2), m68k_rd8(a0 + angle));                           /* loc_1E380 */
    addi_b(D(2), 0x20);
    and_b(D(2), 0xC0);
    m68k_wr8(a0 + angle, lo_b(M68K.d[2]));
    ccr_logic(M68K.d[2], 8);
}

/* The common tail: d1 below -$E: nothing; up to min(|speed byte| + 4, $E): align the
 * position by d1 (add or sub); further: Sonic leaves the surface (unless stick_to_convex). */
static void align(uint32_t a0, unsigned field, unsigned vel, bool add)
{
    uint16_t d1 = lo_w(M68K.d[1]);
    tst_w(d1);
    if (d1 == 0) return;
    if (d1 & 0x8000) {
        cmp_w(d1, 0xFFF2);
        if ((int16_t)d1 < -0xE) return;
    } else {
        move_b(D(0), m68k_rd8(a0 + vel));                         /* mvabs.b vel(a0),d0 */
        if (lo_b(M68K.d[0]) & 0x80) neg_b(D(0));
        add_b(D(0), 4);
        cmp_b(M68K.d[0], 0xE);
        if (lo_b(M68K.d[0]) >= 0xE) move_b(D(0), 0xE);
        cmp_b(M68K.d[1], M68K.d[0]);
        if ((int8_t)lo_b(M68K.d[1]) > (int8_t)lo_b(M68K.d[0])) {
            uint8_t disc = m68k_rd8(a0 + stick_to_convex);
            ccr_logic(disc, 8);
            if (!disc) {
                bset_m8(a0 + status, 1);                          /* in the air */
                bclr_m8(a0 + status, 5);                          /* not pushing */
                m68k_wr8(a0 + prev_anim, 1);                      /* AniIDSonAni_Run */
                ccr_logic(1, 8);
                return;
            }
        }
    }
    if (add) add_m16(a0 + field, d1);
    else sub_m16(a0 + field, d1);
}

/* neg.w d0; add.w d0,dN */
static void neg_add(int reg)
{
    neg_w(D(0));
    add_w(D(reg), M68K.d[0]);
}

void abi_Sonic_WalkVertR(void)
{
    uint32_t a0 = M68K.a[0];
    load_pos(a0);
    move_b(D(0), m68k_rd8(a0 + x_radius));
    ext_w(D(0));
    neg_add(2);
    offset(a0, y_radius, 3, true);
    setup(PRIMARY_ANGLE, 0x10, 0);
    abi_FindWall();
    uint16_t first = lo_w(M68K.d[1]);
    load_pos(a0);
    offset(a0, x_radius, 2, true);
    offset(a0, y_radius, 3, true);
    setup(SECONDARY_ANGLE, 0x10, 0);
    abi_FindWall();
    move_w(D(0), first);
    abi_Sonic_Angle();
    align(a0, x_pos, y_vel, true);
}

void abi_Sonic_WalkCeiling(void)
{
    uint32_t a0 = M68K.a[0];
    load_pos(a0);
    offset(a0, y_radius, 2, false);
    eor_w(D(2), 0xF);
    offset(a0, x_radius, 3, true);
    setup(PRIMARY_ANGLE, 0xFFF0, 0x800);
    abi_FindFloor();
    uint16_t first = lo_w(M68K.d[1]);
    load_pos(a0);
    offset(a0, y_radius, 2, false);
    eor_w(D(2), 0xF);
    offset(a0, x_radius, 3, false);
    setup(SECONDARY_ANGLE, 0xFFF0, 0x800);
    abi_FindFloor();
    move_w(D(0), first);
    abi_Sonic_Angle();
    align(a0, y_pos, x_vel, false);
}

void abi_Sonic_WalkVertL(void)
{
    uint32_t a0 = M68K.a[0];
    load_pos(a0);
    offset(a0, x_radius, 2, false);
    offset(a0, y_radius, 3, false);
    eor_w(D(3), 0xF);
    setup(PRIMARY_ANGLE, 0xFFF0, 0x400);
    abi_FindWall();
    uint16_t first = lo_w(M68K.d[1]);
    load_pos(a0);
    offset(a0, x_radius, 2, true);
    offset(a0, y_radius, 3, false);
    eor_w(D(3), 0xF);
    setup(SECONDARY_ANGLE, 0xFFF0, 0x400);
    abi_FindWall();
    move_w(D(0), first);
    abi_Sonic_Angle();
    align(a0, x_pos, y_vel, false);
}

void abi_AnglePos(void)
{
    uint32_t a0 = M68K.a[0];
    select_index(a0, top_solid_bit, 0xC);
    move_b(D(5), m68k_rd8(a0 + top_solid_bit));
    if (btst(m68k_rd8(a0 + status), 3)) {                        /* on an object */
        moveq(D(0), 0);
        m68k_wr8(PRIMARY_ANGLE, 0);
        m68k_wr8(SECONDARY_ANGLE, 0);
        ccr_logic(0, 8);
        return;
    }
    moveq(D(0), 3);
    m68k_wr8(PRIMARY_ANGLE, 3);
    m68k_wr8(SECONDARY_ANGLE, 3);
    ccr_logic(3, 8);
    move_b(D(0), m68k_rd8(a0 + angle));
    addi_b(D(0), 0x20);
    if (lo_b(M68K.d[0]) & 0x80) {
        move_b(D(0), m68k_rd8(a0 + angle));
        if (lo_b(M68K.d[0]) & 0x80) sub_b(D(0), 1);
        addi_b(D(0), 0x20);
    } else {                                                       /* loc_1E286 */
        move_b(D(0), m68k_rd8(a0 + angle));
        if (lo_b(M68K.d[0]) & 0x80) addi_b(D(0), 1);
        addi_b(D(0), 0x1F);
    }
    and_b(D(0), 0xC0);                                             /* loc_1E292 */
    uint8_t q = lo_b(M68K.d[0]);
    cmp_b(q, 0x40);
    if (q == 0x40) { abi_Sonic_WalkVertL(); return; }
    cmp_b(q, 0x80);
    if (q == 0x80) { abi_Sonic_WalkCeiling(); return; }
    cmp_b(q, 0xC0);
    if (q == 0xC0) { abi_Sonic_WalkVertR(); return; }
    load_pos(a0);                                                  /* the floor */
    offset(a0, y_radius, 2, true);
    offset(a0, x_radius, 3, true);
    setup(PRIMARY_ANGLE, 0x10, 0);
    abi_FindFloor();
    uint16_t first = lo_w(M68K.d[1]);
    load_pos(a0);
    offset(a0, y_radius, 2, true);
    move_b(D(0), m68k_rd8(a0 + x_radius));
    ext_w(D(0));
    neg_add(3);
    setup(SECONDARY_ANGLE, 0x10, 0);
    abi_FindFloor();
    move_w(D(0), first);
    abi_Sonic_Angle();
    align(a0, y_pos, x_vel, true);
}
