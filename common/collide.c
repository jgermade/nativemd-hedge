/*
 * collide.c - the level collision probes Sonic 1 and Sonic 2 share, the same 68000 code in
 * both ROMs (s1disasm _incObj/sub FindFloor.asm & FindWall.asm; s2disasm FindFloor,
 * FindFloor2, Ring_FindFloor, FindWall, FindWall2). What differs is in game_addrs.h: the
 * block-id mask ($7FF / $3FF), the flip bits (X $B / $A, Y the next one), the angle and
 * height tables, and the routine that finds the block under (d3, d2) (Sonic 1's
 * FindNearestTile, Sonic 2's Find_Tile, each in its game).
 *
 * Every register these routines write reaches their callers (Sonic's movement code keeps
 * d4 and a1, objects keep d3...), so each instruction is written with the flags it sets
 * (ops.h), in the order of the listing.
 *
 * Kept as in the originals (Sonic 1: FixBugs = 0): FindFloor2 / FindWall2 overwrite d4,
 * which FindFloor / FindWall return. Sonic 1's FixBugs mod keeps it (GA_FIXBUGS).
 */
#include "game_addrs.h"
#include "collide.h"
#include "ccr.h"
#include "ops.h"

#define D(n) (&M68K.d[n])
#define XFLIP GA_COL_XFLIP_BIT
#define YFLIP (GA_COL_XFLIP_BIT + 1)

void GA_FIND_TILE(void);

/* ---- FindFloor / FindWall and their second probes -------------------------------- */

/* The two directions differ only in which coordinate indexes the height map, which flip
 * bit comes first and which coordinate steps to the next block. */
typedef struct {
    int along;          /* register indexing the height map: d3 (floor) / d2 (wall)   */
    int across;         /* register measured and stepped:    d2 (floor) / d3 (wall)   */
    bool floor;
    unsigned flip;      /* flip bit of the height direction: Y (floor) / X (wall)      */
    uint32_t heights;   /* the vertical (floor) / horizontal (wall) height map         */
} axis;

static const axis FLOOR = { 3, 2, true,  YFLIP, GA_COL_HEIGHTS_V };
static const axis WALL  = { 2, 3, false, XFLIP, GA_COL_HEIGHTS_H };

static void yflip_angle(uint32_t a4)
{
    addi_m8(a4, 0x40);
    neg_m8(a4);
    subi_m8(a4, 0x40);
}

/* d1 = $F - (coordinate & $F): the distance across an empty block. */
static void blank_distance(const axis *ax)
{
    move_w(D(1), 0xF);
    move_w(D(0), lo_w(M68K.d[ax->across]));
    and_w(D(0), 0xF);
    sub_w(D(1), M68K.d[0]);
}

/*
 * Common part after the block entry is in d0/d4 and found solid: angle into (a4), height
 * from the map into d0. Returns false if the block has no height map (id 0).
 */
static bool read_height(const axis *ax)
{
    uint32_t a4 = M68K.a[4];
    M68K.a[2] = m68k_rd32(GA_COL_INDEX);                       /* movea.l (collision index).w,a2 */
    move_b(D(0), m68k_rd8(M68K.a[2] + sext_w(lo_w(M68K.d[0]))));
    and_w(D(0), 0xFF);
    if (lo_w(M68K.d[0]) == 0) return false;
    M68K.a[2] = GA_COL_ANGLE_MAP;
    uint8_t angle = m68k_rd8(M68K.a[2] + sext_w(lo_w(M68K.d[0])));
    m68k_wr8(a4, angle);                                       /* move.b (a2,d0.w),(a4) */
    ccr_logic(angle, 8);
    lsl_w(D(0), 4);
    move_w(D(1), lo_w(M68K.d[ax->along]));
    if (ax->floor) {
        if (btst(M68K.d[4], XFLIP)) { not_w(D(1)); neg_m8(a4); }
        if (btst(M68K.d[4], YFLIP)) yflip_angle(a4);
    } else {
        if (btst(M68K.d[4], YFLIP)) { not_w(D(1)); yflip_angle(a4); }
        if (btst(M68K.d[4], XFLIP)) neg_m8(a4);
    }
    and_w(D(1), 0xF);
    add_w(D(1), M68K.d[0]);
    M68K.a[2] = ax->heights;
    move_b(D(0), m68k_rd8(M68K.a[2] + sext_w(lo_w(M68K.d[1]))));
    ext_w(D(0));
    move_w(D(4), lo_w(M68K.d[4]) ^ lo_w(M68K.d[6]));          /* eor.w d6,d4 */
    if (btst(M68K.d[4], ax->flip)) neg_w(D(0));
    tst_w(M68K.d[0]);
    return true;
}

/* move.w (a1),d0; move.w d0,d4; andi.w #mask,d0; beq blank; btst d5,d4; bne solid */
static bool block_is_solid(void)
{
    move_w(D(0), m68k_rd16(M68K.a[1]));
    move_w(D(4), lo_w(M68K.d[0]));
    and_w(D(0), GA_COL_BLOCK_MASK);
    if (lo_w(M68K.d[0]) == 0) return false;
    return btst(M68K.d[4], M68K.d[5] & 31);
}

/* d1 = coordinate & $F, d0 += d1 (positive or negative height inside the block) */
static void add_offset(const axis *ax)
{
    move_w(D(1), lo_w(M68K.d[ax->across]));
    and_w(D(1), 0xF);
    add_w(D(0), M68K.d[1]);
}

/* FindFloor2 / FindWall2: the neighbouring block. */
static void probe2(const axis *ax)
{
    uint16_t d4 = lo_w(M68K.d[4]);          /* MOD(fixbugs): a blank block keeps the caller's d4 */
    GA_FIND_TILE();
    if (!block_is_solid() || !read_height(ax) || lo_w(M68K.d[0]) == 0) {
        blank_distance(ax);
        if (GA_FIXBUGS) M68K.d[4] = set_w(M68K.d[4], d4);
        return;
    }
    if (lo_w(M68K.d[0]) & 0x8000) {                            /* .negfloor */
        add_offset(ax);
        if (!(lo_w(M68K.d[0]) & 0x8000)) {
            blank_distance(ax);
            if (GA_FIXBUGS) M68K.d[4] = set_w(M68K.d[4], d4);
            return;
        }
        not_w(D(1));
        return;
    }
    add_offset(ax);
    move_w(D(1), 0xF);
    sub_w(D(1), M68K.d[0]);
}

/* add.w a3,dN / sub.w a3,dN: word-sized ADD/SUB with an address register source. */
static void step(const axis *ax, bool forward)
{
    if (forward) add_w(D(ax->across), M68K.a[3]);
    else sub_w(D(ax->across), M68K.a[3]);
}

/* FindFloor / FindWall: d1 = distance to the surface, (a4) = its angle. */
static void blank_next(const axis *ax, bool ring)
{
    if (ring) {                                                /* Ring_FindFloor: d1 = $10 */
        move_w(D(1), 0x10);
        return;
    }
    step(ax, true);                                            /* .isblank: next block */
    probe2(ax);
    step(ax, false);
    add_w(D(1), 0x10);
}

static void probe(const axis *ax, bool ring)
{
    GA_FIND_TILE();
    if (!block_is_solid() || !read_height(ax) || lo_w(M68K.d[0]) == 0) {
        blank_next(ax, ring);
        return;
    }
    if (lo_w(M68K.d[0]) & 0x8000) {                            /* .negfloor */
        add_offset(ax);
        if (!(lo_w(M68K.d[0]) & 0x8000)) {                     /* bpl.w .isblank */
            blank_next(ax, ring);
            return;
        }
    } else {
        cmp_b(M68K.d[0], 0x10);
        if (lo_b(M68K.d[0]) != 0x10) {
            add_offset(ax);
            move_w(D(1), 0xF);
            sub_w(D(1), M68K.d[0]);
            return;
        }
    }
    step(ax, false);                                           /* .maxfloor: block before */
    probe2(ax);
    step(ax, true);
    sub_w(D(1), 0x10);
}

void abi_FindFloor(void)     { probe(&FLOOR, false); }
void abi_FindFloor2(void)    { probe2(&FLOOR); }
void abi_FindWall(void)      { probe(&WALL, false); }
void abi_FindWall2(void)     { probe2(&WALL); }
void abi_RingFindFloor(void) { probe(&FLOOR, true); }
