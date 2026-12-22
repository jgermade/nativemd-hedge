/*
 * obj_slz.c - Star Light Zone's objects (s1disasm: _incObj/59 SLZ Elevators.asm,
 * 5A SLZ Circling Platform.asm, 5B SLZ Staircase.asm, 5C SLZ Foreground Pylon.asm,
 * 5D SLZ Fan.asm, 5E SLZ Seesaw.asm, 5F Badnik - Walking Bomb.asm; REV01, FixBugs = 0).
 * Registers, bus accesses and flags as the original; stack words are C locals.
 */
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])

void abi_FindFreeObj(void);
void abi_FindNextFreeObj(void);
void abi_QueueSound2(void);
void abi_AnimateSprite(void);
void abi_SlopeObject_AssumeStoodOn(void);

enum {
    obID = 0x00, obRender = 0x01, obGfx = 0x02, obMap = 0x04, obX = 0x08, obSubpixelX = 0x0A,
    obY = 0x0C, obSubpixelY = 0x0E, obVelX = 0x10, obVelY = 0x12, obPriority = 0x18,
    obActWid = 0x19, obFrame = 0x1A, obAniFrame = 0x1B, obAnim = 0x1C, obTimeFrame = 0x1E,
    obColType = 0x20, obStatus = 0x22, obRoutine = 0x24, ob2ndRout = 0x25, obSolid = 0x25,
    obSubtype = 0x28, jumping = 0x3C,
};

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static bool lt(void) { return flag(M68K_SR_N) != flag(M68K_SR_V); }
static bool gt(void) { return !flag(M68K_SR_Z) && !lt(); }
static bool dbf(int n)
{
    uint16_t c = (uint16_t)(M68K.d[n] - 1);
    M68K.d[n] = set_w(M68K.d[n], c);
    return c != 0xFFFF;
}
static void wr8_flags(uint32_t a, uint32_t v)  { m68k_wr8(a, (uint8_t)v); ccr_logic(v, 8); }
static void wr16_flags(uint32_t a, uint32_t v) { m68k_wr16(a, (uint16_t)v); ccr_logic(v, 16); }
static void wr32_flags(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static void clr8(uint32_t a) { m68k_clr8(a); ccr_logic(0, 8); }
static void clr16(uint32_t a) { m68k_clr16(a); ccr_logic(0, 16); }
static uint8_t tst8(uint32_t a) { uint8_t v = m68k_rd8(a); ccr_logic(v, 8); return v; }
static uint16_t tst16(uint32_t a) { uint16_t v = m68k_rd16(a); ccr_logic(v, 16); return v; }
static void move_l(uint32_t *d, uint32_t v) { *d = v; ccr_logic(v, 32); }
static void ori_m8_(uint32_t a, uint8_t m) { ori_m8(a, m); }
static void neg_b(uint32_t *d) { ccr_sub(0, lo_b(*d), 8); *d = set_b(*d, (uint8_t)(0u - lo_b(*d))); }
static void lsr_l1(uint32_t *d)                 /* LSR.L #1: X = C = bit 0 */
{
    uint32_t v = *d;
    *d = v >> 1;
    ccr_logic(*d, 32);
    ccr_set(M68K_SR_C, v & 1);
    ccr_set(M68K_SR_X, v & 1);
}
static void exg(uint32_t *a, uint32_t *b) { uint32_t t = *a; *a = *b; *b = t; }

/* ---- Elevator ($59): platforms that rise, sink or move diagonally once stood on; the
 * spawner makes rising ones that vanish at the top -------------------------------------- */
enum { elev_origY = 0x30, elev_origX = 0x32, elev_moved = 0x34, elev_accel = 0x38,
       elev_slowing = 0x3A, elev_half = 0x3C, elev_delay = 0x3C, elev_delaybase = 0x3E };

static void elev_move(uint32_t a0)                     /* Elev_Move */
{
    move_w(D(0), m68k_rd16(a0 + elev_accel));
    if (tst8(a0 + elev_slowing)) {
        tst_w(M68K.d[0]);
        if (!flag(M68K_SR_Z)) sub_w(D(0), 0x10);
    } else {
        cmp_w(M68K.d[0], 0x800);
        if (flag(M68K_SR_C)) add_w(D(0), 0x10);
    }
    wr16_flags(a0 + elev_accel, M68K.d[0]);             /* .movePlatform */
    ext_l(D(0));
    asl_l(D(0), 8);
    add_l(D(0), m68k_rd32(a0 + elev_moved));
    wr32_flags(a0 + elev_moved, M68K.d[0]);
    swap_l(D(0));
    move_w(D(2), m68k_rd16(a0 + elev_half));
    cmp_w(M68K.d[0], M68K.d[2]);
    if (!(flag(M68K_SR_C) || flag(M68K_SR_Z))) wr8_flags(a0 + elev_slowing, 1);
    add_w(D(2), M68K.d[2]);                             /* .checkFinalDestination */
    cmp_w(M68K.d[0], M68K.d[2]);
    if (flag(M68K_SR_Z)) clr8(a0 + obSubtype);
}

/* d0 = the moved distance (halved, negated as asked) + the origin: the new position. */
static void elev_set(uint32_t a0, uint32_t pos, uint32_t orig, bool half, bool neg)
{
    move_w(D(0), m68k_rd16(a0 + elev_moved));
    if (half) asr_w(D(0), 1);
    if (neg) neg_w(D(0));
    add_w(D(0), m68k_rd16(a0 + orig));
    wr16_flags(a0 + pos, M68K.d[0]);
}

static void elev_types(uint32_t a0)                    /* Elev_Types */
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obSubtype));
    and_w(D(0), 0xF);
    add_w(D(0), M68K.d[0]);
    move_w(D(1), m68k_rd16(S1_Elev_TypeIndex + sext_w(M68K.d[0])));
    uint32_t t = S1_Elev_TypeIndex + sext_w(M68K.d[1]);    /* jmp */
    if (t == S1_Elev_Stationary) return;
    if (t == S1_Elev_NextOnTouch) {
        ccr_cmp(m68k_rd8(a0 + obRoutine), 4, 8);
        if (flag(M68K_SR_Z)) addi_m8(a0 + obSubtype, 1);
    } else if (t == S1_Elev_Rising) { elev_move(a0); elev_set(a0, obY, elev_origY, false, true); }
    else if (t == S1_Elev_Descending) { elev_move(a0); elev_set(a0, obY, elev_origY, false, false); }
    else if (t == S1_Elev_RiseRight) {
        elev_move(a0);
        elev_set(a0, obY, elev_origY, true, true);
        elev_set(a0, obX, elev_origX, false, false);
    } else if (t == S1_Elev_DescendLeft) {
        elev_move(a0);
        elev_set(a0, obY, elev_origY, true, false);
        elev_set(a0, obX, elev_origX, false, true);
    } else if (t == S1_Elev_FromSpawner) {
        elev_move(a0);
        elev_set(a0, obY, elev_origY, false, true);
        if (tst8(a0 + obSubtype)) return;
        if (btst(m68k_rd8(a0 + obStatus), 3)) {         /* .vanishPlatform: Sonic on it */
            uint32_t a1 = M68K.a[1];
            bset_m8(a1 + obStatus, 1);
            bclr_m8(a1 + obStatus, 3);
            wr8_flags(a1 + obRoutine, 2);
        }
        abi_DeleteObject();                             /* .delete */
    } else jump_routine(t);
}

/* false: Elev_Main's / Elev_Spawner's addq.l #4,sp (out of Elevator at once). */
static bool elev_act(uint32_t a0)
{
    uint32_t t = s1_routine_target(S1_Elev_Index, obRoutine);   /* jsr */
    if (t == S1_Elev_Main) {
        addi_m8(a0 + obRoutine, 2);
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + obSubtype));
        if (flag(M68K_SR_N)) {                          /* .spawner */
            addi_m8(a0 + obRoutine, 4);
            and_w(D(0), 0x7F);
            M68K.d[0] = (uint32_t)lo_w(M68K.d[0]) * 6u;     /* mulu.w #6,d0 */
            ccr_logic(M68K.d[0], 32);
            wr16_flags(a0 + elev_delay, M68K.d[0]);
            wr16_flags(a0 + elev_delaybase, M68K.d[0]);
            return false;
        }
        lsr_w(D(0), 3);                                 /* .normalPlatform */
        and_w(D(0), 0x1E);
        M68K.a[2] = S1_Elev_Var1 + sext_w(M68K.d[0]);
        wr8_flags(a0 + obActWid, m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
        wr8_flags(a0 + obFrame, m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + obSubtype));
        add_w(D(0), M68K.d[0]);
        and_w(D(0), 0x1E);
        M68K.a[2] = S1_Elev_Var2 + sext_w(M68K.d[0]);
        move_b(D(0), m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
        lsl_w(D(0), 2);
        wr16_flags(a0 + elev_half, M68K.d[0]);
        wr8_flags(a0 + obSubtype, m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
        wr32_flags(a0 + obMap, S1_Map_Elev);
        wr16_flags(a0 + obGfx, 0x4000);                 /* ArtTile_Level | Tile_Pal3 */
        wr8_flags(a0 + obRender, 4);
        wr8_flags(a0 + obPriority, 4);
        wr16_flags(a0 + elev_origX, m68k_rd16(a0 + obX));
        wr16_flags(a0 + elev_origY, m68k_rd16(a0 + obY));
        t = S1_Elev_Platform;
    }
    if (t == S1_Elev_Platform) {
        moveq(D(1), 0);
        move_b(D(1), m68k_rd8(a0 + obActWid));
        abi_PlatformObject();
        elev_types(a0);
    } else if (t == S1_Elev_StoodOn) {
        moveq(D(1), 0);
        move_b(D(1), m68k_rd8(a0 + obActWid));
        abi_ExitPlatform();
        uint16_t x = m68k_rd16(a0 + obX);               /* move.w obX(a0),-(sp) */
        elev_types(a0);
        move_w(D(2), x);
        if (tst8(a0 + obID)) abi_MvSonicOnPtfm2();      /* deleted: rts (FixBugs = 0) */
        else if (s1_fixbugs) return false;              /* MOD(fixbugs): addq.l #4,sp */
    } else if (t == S1_Elev_Spawner) {
        sub_m16(a0 + elev_delay, 1);
        if (flag(M68K_SR_Z)) {
            wr16_flags(a0 + elev_delay, m68k_rd16(a0 + elev_delaybase));
            abi_FindFreeObj();
            if (flag(M68K_SR_Z)) {
                uint32_t a1 = M68K.a[1];
                wr8_flags(a1 + obID, 0x59);             /* id_Elevator */
                wr16_flags(a1 + obX, m68k_rd16(a0 + obX));
                wr16_flags(a1 + obY, m68k_rd16(a0 + obY));
                wr8_flags(a1 + obSubtype, 0xE);
            }
        }
        if (s1_out_of_range(a0)) abi_DeleteObject();    /* .chkdel, after addq.l #4,sp */
        return false;
    } else call_routine(t);
    return true;
}

void obj_Elevator(void)
{
    uint32_t a0 = M68K.a[0];
    if (!elev_act(a0)) return;
    if (s1_out_of_range_pos(a0 + elev_origX)) abi_DeleteObject();
    else abi_DisplaySprite();
}

/* ---- Circling platform ($5A): circles on oscillators $22 / $26, radius $50 ----------- */
enum { circ_origY = 0x30, circ_origX = 0x32 };

static void circ_types(uint32_t a0)                    /* Circ_Types */
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obSubtype));
    and_w(D(0), 0xC);
    lsr_w(D(0), 1);
    move_w(D(1), m68k_rd16(S1_Circ_TypeIndex + sext_w(M68K.d[0])));
    uint32_t t = S1_Circ_TypeIndex + sext_w(M68K.d[1]);     /* jmp */
    if (t != S1_Circ_Counterclockwise && t != S1_Circ_Clockwise) { jump_routine(t); return; }
    move_b(D(1), m68k_rd8(S1_v_oscillate + 0x22));
    sub_b(D(1), 0x50);
    ext_w(D(1));
    move_b(D(2), m68k_rd8(S1_v_oscillate + 0x26));
    sub_b(D(2), 0x50);
    ext_w(D(2));
    if (btst(m68k_rd8(a0 + obSubtype), 0)) { neg_w(D(1)); neg_w(D(2)); }   /* 180 degrees */
    if (btst(m68k_rd8(a0 + obSubtype), 1)) { neg_w(D(1)); exg(D(1), D(2)); }   /* 90 degrees */
    if (t == S1_Circ_Clockwise) neg_w(D(1));
    add_w(D(1), m68k_rd16(a0 + circ_origX));
    wr16_flags(a0 + obX, M68K.d[1]);
    add_w(D(2), m68k_rd16(a0 + circ_origY));
    wr16_flags(a0 + obY, M68K.d[2]);
}

void obj_CirclingPlatform(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Circ_Index, obRoutine);   /* jsr */
    if (t == S1_Circ_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr32_flags(a0 + obMap, S1_Map_Circ);
        wr16_flags(a0 + obGfx, 0x4000);                 /* ArtTile_Level | Tile_Pal3 */
        wr8_flags(a0 + obRender, 4);
        wr8_flags(a0 + obPriority, 4);
        wr8_flags(a0 + obActWid, 48 / 2);
        wr16_flags(a0 + circ_origX, m68k_rd16(a0 + obX));
        wr16_flags(a0 + circ_origY, m68k_rd16(a0 + obY));
        t = S1_Circ_ChkTouch;
    }
    if (t == S1_Circ_ChkTouch) {
        moveq(D(1), 0);
        move_b(D(1), m68k_rd8(a0 + obActWid));
        abi_PlatformObject();
        circ_types(a0);
    } else if (t == S1_Circ_OnPlatform) {
        moveq(D(1), 0);
        move_b(D(1), m68k_rd8(a0 + obActWid));
        abi_ExitPlatform();
        uint16_t x = m68k_rd16(a0 + obX);               /* move.w obX(a0),-(sp) */
        circ_types(a0);
        move_w(D(2), x);
        abi_MvSonicOnPtfm2();
    } else call_routine(t);
    if (s1_out_of_range_pos(a0 + circ_origX)) abi_DeleteObject();
    else abi_DisplaySprite();
}

/* ---- Staircase ($5B): four blocks; touched, they rise or sink into steps ------------- */
enum { stair_origX = 0x30, stair_origY = 0x32, stair_delay = 0x34, stair_touch = 0x36,
       stair_yindex = 0x37, stair_childrenY = 0x38, stair_parent = 0x3C };

static void stair_move(uint32_t a0)                    /* Stair_Move: the parent's type */
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obSubtype));
    and_w(D(0), 7);
    add_w(D(0), M68K.d[0]);
    move_w(D(1), m68k_rd16(S1_Stair_TypeIndex + sext_w(M68K.d[0])));
    uint32_t t = S1_Stair_TypeIndex + sext_w(M68K.d[1]);    /* jsr */
    if (t == S1_Stair_Type00 || t == S1_Stair_Type02) {
        bool t2 = t == S1_Stair_Type02;
        if (tst16(a0 + stair_delay)) {                  /* .delayMove */
            sub_m16(a0 + stair_delay, 1);
            if (flag(M68K_SR_Z)) { addi_m8(a0 + obSubtype, 1); return; }
            if (!t2) return;
            M68K.a[1] = a0 + stair_childrenY;           /* .wobbleStairs */
            move_w(D(0), m68k_rd16(a0 + stair_delay));
            lsr_b(D(0), 2);
            and_b(D(0), 1);
            for (int i = 0; i < 4; i++) {
                if (i) move_b(D(0), lo_b(M68K.d[0]) ^ 1u);   /* eori.b #1,d0 */
                wr8_flags(M68K.a[1], M68K.d[0]); M68K.a[1] += 1;
            }
            return;
        }
        if (!t2) {
            ccr_cmp(m68k_rd8(a0 + stair_touch), 1, 8);
            if (flag(M68K_SR_Z)) wr16_flags(a0 + stair_delay, 30);
        } else if (tst8(a0 + stair_touch) & 0x80) wr16_flags(a0 + stair_delay, 60);
    } else if (t == S1_Stair_Type01) {
        uint32_t a1 = M68K.a[1] = a0 + stair_childrenY;
        ccr_cmp(m68k_rd8(a1), 128, 8);
        if (flag(M68K_SR_Z)) return;
        addi_m8(a1, 1);
        moveq(D(1), 0);
        move_b(D(1), m68k_rd8(a1)); M68K.a[1] += 1;
        swap_l(D(1));
        lsr_l1(D(1));
        move_l(D(2), M68K.d[1]);
        lsr_l1(D(1));
        move_l(D(3), M68K.d[1]);
        add_l(D(3), M68K.d[2]);
        swap_l(D(1));
        swap_l(D(2));
        swap_l(D(3));
        wr8_flags(M68K.a[1], M68K.d[3]); M68K.a[1] += 1;
        wr8_flags(M68K.a[1], M68K.d[2]); M68K.a[1] += 1;
        wr8_flags(M68K.a[1], M68K.d[1]); M68K.a[1] += 1;
    } else call_routine(t);
}

static void stair_solid(uint32_t a0)                   /* Stair_Solid */
{
    uint32_t a2 = M68K.a[2] = m68k_rd32(a0 + stair_parent);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + stair_yindex));
    move_b(D(0), m68k_rd8(a2 + sext_w(M68K.d[0])));
    add_w(D(0), m68k_rd16(a0 + stair_origY));
    wr16_flags(a0 + obY, M68K.d[0]);
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a0 + obActWid));
    add_w(D(1), 0xB);                                   /* sonic_solid_width */
    move_w(D(2), 32 / 2);
    move_w(D(3), 34 / 2);
    move_w(D(4), m68k_rd16(a0 + obX));
    abi_SolidObject();
    a2 = M68K.a[2];
    ccr_logic(lo_b(M68K.d[4]), 8);                      /* tst.b d4 */
    if (flag(M68K_SR_N)) wr8_flags(a2 + stair_touch, M68K.d[4]);
    if (btst(m68k_rd8(a0 + obStatus), 3)) wr8_flags(a2 + stair_touch, 1);
}

void obj_Staircase(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Stair_Index, obRoutine);  /* jsr */
    if (t == S1_Stair_Main) {
        addi_m8(a0 + obRoutine, 2);
        moveq(D(3), stair_childrenY);
        moveq(D(4), 1);
        if (btst(m68k_rd8(a0 + obStatus), 0)) {
            moveq(D(3), stair_childrenY + 3);
            moveq(D(4), -1);
        }
        move_w(D(2), m68k_rd16(a0 + obX));              /* .writeFirst */
        M68K.a[1] = a0;
        moveq(D(1), 4 - 1);
        bool first = true;
        do {
            if (!first) {                               /* .loop */
                abi_FindNextFreeObj();
                if (!flag(M68K_SR_Z)) break;            /* bne.w Stair_Move */
                wr8_flags(M68K.a[1] + obRoutine, 4);
            }
            first = false;
            uint32_t a1 = M68K.a[1];                    /* .makeblocks */
            wr8_flags(a1 + obID, 0x5B);                 /* id_Staircase */
            wr32_flags(a1 + obMap, S1_Map_Stair);
            wr16_flags(a1 + obGfx, 0x4000);
            wr8_flags(a1 + obRender, 4);
            wr8_flags(a1 + obPriority, 3);
            wr8_flags(a1 + obActWid, 32 / 2);
            wr8_flags(a1 + obSubtype, m68k_rd8(a0 + obSubtype));
            wr16_flags(a1 + obX, M68K.d[2]);
            wr16_flags(a1 + obY, m68k_rd16(a0 + obY));
            wr16_flags(a1 + stair_origX, m68k_rd16(a0 + obX));
            wr16_flags(a1 + stair_origY, m68k_rd16(a1 + obY));
            add_w(D(2), 32);
            wr8_flags(a1 + stair_yindex, M68K.d[3]);
            wr32_flags(a1 + stair_parent, a0);
            add_b(D(3), M68K.d[4]);
        } while (dbf(1));
        t = S1_Stair_Move;
    }
    if (t == S1_Stair_Move) { stair_move(a0); stair_solid(a0); }
    else if (t == S1_Stair_Solid) stair_solid(a0);
    else call_routine(t);
    if (s1_out_of_range_pos(a0 + stair_origX)) abi_DeleteObject();
    else abi_DisplaySprite();
}

/* ---- Pylon ($5C): foreground pylons at twice the camera's speed ------------------------ */
void obj_Pylon(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Pyl_Index, obRoutine);
    if (t == S1_Pyl_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr32_flags(a0 + obMap, S1_Map_Pylon);
        wr16_flags(a0 + obGfx, 0x83CC);                 /* ArtTile_SLZ_Pylon | Tile_Prio */
        wr8_flags(a0 + obActWid, 32 / 2);
        if (s1_fixbugs) wr8_flags(a0 + obRender, 0);    /* MOD(fixbugs): sprite_cam_screen */
    } else if (t != S1_Pyl_Display) { jump_routine(t); return; }
    move_l(D(1), m68k_rd32(S1_v_screenposx));
    add_l(D(1), M68K.d[1]);
    swap_l(D(1));
    neg_w(D(1));
    wr16_flags(a0 + obX, M68K.d[1]);
    move_l(D(1), m68k_rd32(S1_v_screenposy));
    add_l(D(1), M68K.d[1]);
    swap_l(D(1));
    and_w(D(1), 0x3F);
    neg_w(D(1));
    add_w(D(1), 0x100);
    wr16_flags(a0 + obSubpixelX, M68K.d[1]);            /* obScreenY */
    abi_DisplaySprite();
}

/* ---- Fan ($5D): on 3 s, off 2 s (types 2 / 3 always on); pushes Sonic in front of it -- */
enum { fan_time = 0x30, fan_switch = 0x32 };

void obj_Fan(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Fan_Index, obRoutine);
    if (t == S1_Fan_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr32_flags(a0 + obMap, S1_Map_Fan);
        wr16_flags(a0 + obGfx, 0x43A0);                 /* ArtTile_SLZ_Fan | Tile_Pal3 */
        ori_m8_(a0 + obRender, 4);
        wr8_flags(a0 + obActWid, 32 / 2);
        wr8_flags(a0 + obPriority, 4);
    } else if (t != S1_Fan_Action) { jump_routine(t); return; }
    if (!btst(m68k_rd8(a0 + obSubtype), 1)) {
        sub_m16(a0 + fan_time, 1);
        if (flag(M68K_SR_N)) {
            wr16_flags(a0 + fan_time, 2 * 60);
            if (bchg_m8(a0 + fan_switch, 0)) wr16_flags(a0 + fan_time, 3 * 60);
        }
    }
    if (!tst8(a0 + fan_switch)) {                       /* .blow: on */
        bool push = false;
        if (s1_fixbugs && m68k_rd16(S1_v_debuguse)) goto fan_animate;   /* MOD(fixbugs) */
        uint32_t a1 = M68K.a[1] = sext_w(S1_v_player & 0xFFFF);
        move_w(D(0), m68k_rd16(a1 + obX));
        sub_w(D(0), m68k_rd16(a0 + obX));
        if (!btst(m68k_rd8(a0 + obStatus), 0)) neg_w(D(0));
        add_w(D(0), 0x50);                              /* .chksonic */
        cmp_w(M68K.d[0], 0xA0 + 0x50);
        if (flag(M68K_SR_C)) {
            move_w(D(1), m68k_rd16(a1 + obY));
            add_w(D(1), 0x60);
            sub_w(D(1), m68k_rd16(a0 + obY));
            if (!flag(M68K_SR_C)) {
                cmp_w(M68K.d[1], 0x10 + 0x60);
                push = flag(M68K_SR_C);
            }
        }
        if (push) {
            sub_w(D(0), 0x50);
            if (flag(M68K_SR_C)) { not_w(D(0)); add_w(D(0), M68K.d[0]); }
            add_w(D(0), 0x60);                          /* .faraway */
            if (!btst(m68k_rd8(a0 + obStatus), 0)) neg_w(D(0));
            neg_b(D(0));                                /* .right */
            asr_w(D(0), 4);
            if (btst(m68k_rd8(a0 + obSubtype), 0)) neg_w(D(0));
            add_m16(a1 + obX, lo_w(M68K.d[0]));         /* .movesonic */
        }
    fan_animate:
        subi_m8(a0 + obTimeFrame, 1);                   /* .animate */
        if (flag(M68K_SR_N)) {
            wr8_flags(a0 + obTimeFrame, 0);
            addi_m8(a0 + obAniFrame, 1);
            ccr_cmp(m68k_rd8(a0 + obAniFrame), 3, 8);
            if (!flag(M68K_SR_C)) wr8_flags(a0 + obAniFrame, 0);
            moveq(D(0), 0);                             /* .noreset */
            if (btst(m68k_rd8(a0 + obSubtype), 0)) moveq(D(0), 2);
            add_b(D(0), m68k_rd8(a0 + obAniFrame));     /* .noflip */
            wr8_flags(a0 + obFrame, M68K.d[0]);
        }
    }
    abi_DisplaySprite();                                /* .chkdel (FixBugs = 0) */
    if (s1_out_of_range(a0)) abi_DeleteObject();
}

/* ---- Seesaw ($5E) and its spikeball: the ball is catapulted when Sonic lands on the other
 * end, and launches Sonic when it lands on his end ------------------------------------- */
enum { see_origX = 0x30, see_origY = 0x34, see_landspeed = 0x38, see_state = 0x3A, see_parent = 0x3C };

static void see_chg_frame(uint32_t a0)                 /* See_ChgFrame: towards d1 */
{
    move_b(D(0), m68k_rd8(a0 + obFrame));
    cmp_b(M68K.d[0], M68K.d[1]);
    if (flag(M68K_SR_Z)) return;
    if (flag(M68K_SR_C)) add_b(D(0), 2);
    sub_b(D(0), 1);                                     /* .setNewSeeFrame */
    wr8_flags(a0 + obFrame, M68K.d[0]);
    wr8_flags(a0 + see_state, M68K.d[1]);
    bclr_m8(a0 + obRender, 0);
    if (btst(m68k_rd8(a0 + obFrame), 1)) bset_m8(a0 + obRender, 0);
}

static void see_slope_data(uint32_t a0)
{
    M68K.a[2] = S1_See_DataSlope;
    if (btst(m68k_rd8(a0 + obFrame), 0)) M68K.a[2] = S1_See_DataFlat;
}

/* The ball's Y at its end of the seesaw: d0 = the seesaw's frame (+2 on the left), doubled. */
static void see_ball_y(uint32_t a1)
{
    M68K.a[2] = S1_See_Spikeball_YOffsets;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a1 + obFrame));
}

static void see_ball_in_air(uint32_t a0)               /* See_Spikeball_InAir */
{
    if (!(tst16(a0 + obVelY) & 0x8000)) {               /* falling down */
        abi_ObjectFall();
        uint32_t a1 = M68K.a[1] = m68k_rd32(a0 + see_parent);
        see_ball_y(a1);
        move_w(D(1), m68k_rd16(a0 + obX));
        sub_w(D(1), m68k_rd16(a0 + see_origX));
        if (flag(M68K_SR_C)) add_w(D(0), 2);
        add_w(D(0), M68K.d[0]);                         /* .checkLanded */
        move_w(D(1), m68k_rd16(a0 + see_origY));
        add_w(D(1), m68k_rd16(M68K.a[2] + sext_w(M68K.d[0])));
        cmp_w(M68K.d[1], m68k_rd16(a0 + obY));
        if (gt()) return;
        a1 = M68K.a[1] = m68k_rd32(a0 + see_parent);
        moveq(D(1), 2);
        if (!(tst16(a0 + obVelX) & 0x8000)) moveq(D(1), 0);
        wr8_flags(a1 + see_state, M68K.d[1]);           /* .checkBounce */
        wr8_flags(a0 + see_state, M68K.d[1]);
        cmp_b(M68K.d[1], m68k_rd8(a1 + obFrame));
        if (!flag(M68K_SR_Z) && bclr_m8(a1 + obStatus, 3)) {   /* Sonic on the other end */
            clr8(a1 + obSolid);
            wr8_flags(a1 + obRoutine, 2);
            uint32_t a2 = M68K.a[2] = sext_w(S1_v_player & 0xFFFF);
            wr16_flags(a2 + obVelY, m68k_rd16(a0 + obVelY));
            neg_m16(a2 + obVelY);
            bset_m8(a2 + obStatus, 1);
            bclr_m8(a2 + obStatus, 3);
            clr8(a2 + jumping);
            wr8_flags(a2 + obAnim, 0x10);               /* id_Spring */
            wr8_flags(a2 + obRoutine, 2);
            move_w(D(0), 0xCC);                         /* sfx_Spring */
            abi_QueueSound2();
        }
        clr16(a0 + obVelX);                             /* .resetBall */
        clr16(a0 + obVelY);
        subi_m8(a0 + obRoutine, 2);
        return;
    }
    abi_ObjectFall();
    move_w(D(0), m68k_rd16(a0 + see_origY));
    sub_w(D(0), 47);
    cmp_w(M68K.d[0], m68k_rd16(a0 + obY));
    if (gt()) return;
    abi_ObjectFall();
}

static void see_ball_action(uint32_t a0)               /* See_Spikeball_Action */
{
    uint32_t a1 = M68K.a[1] = m68k_rd32(a0 + see_parent);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + see_state));
    sub_b(D(0), m68k_rd8(a1 + see_state));
    if (flag(M68K_SR_Z)) {                              /* See_Spikeball_Action_Align */
        see_ball_y(a1);
        move_w(D(2), 40);
        move_w(D(1), m68k_rd16(a0 + obX));
        sub_w(D(1), m68k_rd16(a0 + see_origX));
        if (flag(M68K_SR_C)) { neg_w(D(2)); add_w(D(0), 2); }
        add_w(D(0), M68K.d[0]);                         /* .doAlign */
        move_w(D(1), m68k_rd16(a0 + see_origY));
        add_w(D(1), m68k_rd16(M68K.a[2] + sext_w(M68K.d[0])));
        wr16_flags(a0 + obY, M68K.d[1]);
        add_w(D(2), m68k_rd16(a0 + see_origX));
        wr16_flags(a0 + obX, M68K.d[2]);
        clr16(a0 + obSubpixelY);
        clr16(a0 + obSubpixelX);
        return;
    }
    if (flag(M68K_SR_C)) neg_b(D(0));
    move_w(D(1), 0xF7E8);                               /* .getCatapultSpeed: -$818 */
    move_w(D(2), 0xFEEC);                               /* -$114 */
    cmp_b(M68K.d[0], 1);
    if (!flag(M68K_SR_Z)) {
        move_w(D(1), 0xF510);                           /* -$AF0 */
        move_w(D(2), 0xFF34);                           /* -$CC */
        ccr_cmp(m68k_rd16(a1 + see_landspeed), 0xA00, 16);
        if (!lt()) {
            move_w(D(1), 0xF200);                       /* -$E00 */
            move_w(D(2), 0xFF60);                       /* -$A0 */
        }
    }
    wr16_flags(a0 + obVelY, M68K.d[1]);                 /* .catapultBall */
    wr16_flags(a0 + obVelX, M68K.d[2]);
    move_w(D(0), m68k_rd16(a0 + obX));
    sub_w(D(0), m68k_rd16(a0 + see_origX));
    if (flag(M68K_SR_C)) neg_m16(a0 + obVelX);
    addi_m8(a0 + obRoutine, 2);                         /* .setInAir */
    see_ball_in_air(a0);
}

void obj_Seesaw(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_See_Index, obRoutine);    /* jsr */
    if (t == S1_See_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr32_flags(a0 + obMap, S1_Map_Seesaw);
        wr16_flags(a0 + obGfx, 0x374);                  /* ArtTile_SLZ_Seesaw */
        ori_m8_(a0 + obRender, 4);
        wr8_flags(a0 + obPriority, 4);
        wr8_flags(a0 + obActWid, 96 / 2);
        wr16_flags(a0 + see_origX, m68k_rd16(a0 + obX));
        if (!tst8(a0 + obSubtype)) {                    /* with a spikeball */
            abi_FindNextFreeObj();
            if (flag(M68K_SR_Z)) {
                uint32_t a1 = M68K.a[1];
                wr8_flags(a1 + obID, 0x5E);             /* id_Seesaw */
                addi_m8(a1 + obRoutine, 6);
                wr16_flags(a1 + obX, m68k_rd16(a0 + obX));
                wr16_flags(a1 + obY, m68k_rd16(a0 + obY));
                wr8_flags(a1 + obStatus, m68k_rd8(a0 + obStatus));
                wr32_flags(a1 + see_parent, a0);
            }
        }
        if (btst(m68k_rd8(a0 + obStatus), 0)) wr8_flags(a0 + obFrame, 2);   /* .checkXFlip */
        wr8_flags(a0 + see_state, m68k_rd8(a0 + obFrame));  /* .setState */
        t = S1_See_Seesaw_Platform;
    }
    if (t == S1_See_Seesaw_Platform) {
        move_b(D(1), m68k_rd8(a0 + see_state));
        see_chg_frame(a0);
        see_slope_data(a0);
        uint32_t a1 = M68K.a[1] = sext_w(S1_v_player & 0xFFFF);   /* .slopeObject */
        wr16_flags(a0 + see_landspeed, m68k_rd16(a1 + obVelY));
        move_w(D(1), 96 / 2);
        abi_SlopeObject();
    } else if (t == S1_See_Seesaw_StoodOn) {
        moveq(D(1), 2);                                 /* See_ChkSide */
        uint32_t a1 = M68K.a[1] = sext_w(S1_v_player & 0xFFFF);
        move_w(D(0), m68k_rd16(a0 + obX));
        sub_w(D(0), m68k_rd16(a1 + obX));
        if (flag(M68K_SR_C)) { neg_w(D(0)); moveq(D(1), 0); }
        cmp_w(M68K.d[0], 8);                            /* .checkCenter */
        if (flag(M68K_SR_C)) moveq(D(1), 1);
        see_chg_frame(a0);
        see_slope_data(a0);
        move_w(D(1), 96 / 2);                           /* .slopeObject */
        abi_ExitPlatform();
        move_w(D(1), 96 / 2);
        move_w(D(2), m68k_rd16(a0 + obX));
        abi_SlopeObject_AssumeStoodOn();
    } else if (t == S1_See_Spikeball_Setup) {
        addi_m8(a0 + obRoutine, 2);
        wr32_flags(a0 + obMap, S1_Map_SSawBall);
        wr16_flags(a0 + obGfx, 0x4F0);                  /* ArtTile_SLZ_Spikeball */
        ori_m8_(a0 + obRender, 4);
        wr8_flags(a0 + obPriority, 4);
        wr8_flags(a0 + obColType, 0x8B);                /* col_16x16 | col_hurt */
        wr8_flags(a0 + obActWid, 24 / 2);
        wr16_flags(a0 + see_origX, m68k_rd16(a0 + obX));
        add_m16(a0 + obX, 40);
        wr16_flags(a0 + see_origY, m68k_rd16(a0 + obY));
        wr8_flags(a0 + obFrame, 1);
        if (btst(m68k_rd8(a0 + obStatus), 0)) {
            sub_m16(a0 + obX, 40 * 2);
            wr8_flags(a0 + see_state, 2);
        }
        see_ball_action(a0);
    } else if (t == S1_See_Spikeball_Action) see_ball_action(a0);
    else if (t == S1_See_Spikeball_InAir) see_ball_in_air(a0);
    else call_routine(t);
    move_w(D(0), m68k_rd16(a0 + see_origX));            /* out_of_range.w ...,see_origX(a0),1 */
    and_w(D(0), 0xFF80);
    move_w(D(1), m68k_rd16(S1_v_screenposx));
    sub_w(D(1), 128);
    and_w(D(1), 0xFF80);
    sub_w(D(0), M68K.d[1]);
    if (flag(M68K_SR_N)) { abi_DeleteObject(); return; }
    cmp_w(M68K.d[0], 128 + 320 + 192);
    if (!(flag(M68K_SR_C) || flag(M68K_SR_Z))) abi_DeleteObject();
    else abi_DisplaySprite();
}

/* ---- Walking bomb ($5F): walks, waits; near Sonic it lights its fuse and bursts into
 * four shrapnel pieces ------------------------------------------------------------------ */
enum { bom_time = 0x30, bom_origY = 0x34, bom_parent = 0x3C };

static void bom_check_start_fuse(uint32_t a0)          /* Bom_CheckStartFuse */
{
    move_w(D(0), m68k_rd16(S1_v_player + obX));
    sub_w(D(0), m68k_rd16(a0 + obX));
    if (flag(M68K_SR_C)) neg_w(D(0));
    cmp_w(M68K.d[0], 96);                               /* .chkX */
    if (!flag(M68K_SR_C)) return;
    move_w(D(0), m68k_rd16(S1_v_player + obY));
    sub_w(D(0), m68k_rd16(a0 + obY));
    if (flag(M68K_SR_C)) neg_w(D(0));
    cmp_w(M68K.d[0], 96);                               /* .chkY */
    if (!flag(M68K_SR_C)) return;
    if (tst16(S1_v_debuguse)) return;
    wr8_flags(a0 + ob2ndRout, 4);
    wr16_flags(a0 + bom_time, 2 * 60 + 24 - 1);
    clr16(a0 + obVelX);
    wr8_flags(a0 + obAnim, 2);
    abi_FindNextFreeObj();
    if (!flag(M68K_SR_Z)) return;
    uint32_t a1 = M68K.a[1];                            /* the fuse */
    wr8_flags(a1 + obID, 0x5F);                         /* id_Bomb */
    wr16_flags(a1 + obX, m68k_rd16(a0 + obX));
    wr16_flags(a1 + obY, m68k_rd16(a0 + obY));
    wr16_flags(a1 + bom_origY, m68k_rd16(a0 + obY));
    wr8_flags(a1 + obStatus, m68k_rd8(a0 + obStatus));
    wr8_flags(a1 + obSubtype, 4);
    wr8_flags(a1 + obAnim, 3);
    wr16_flags(a1 + obVelY, 0x10);
    if (btst(m68k_rd8(a0 + obStatus), 1)) neg_m16(a1 + obVelY);
    wr16_flags(a1 + bom_time, 2 * 60 + 24 - 1);         /* .finishFuse */
    wr32_flags(a1 + bom_parent, a0);
}

static void bom_shrapnel(uint32_t a0)                  /* Bom_Shrapnel */
{
    abi_SpeedToPos();
    add_m16(a0 + obVelY, 0x18);
    M68K.a[1] = S1_Ani_Bomb;
    abi_AnimateSprite();
    if (!(tst8(a0 + obRender) & 0x80)) abi_DeleteObject();
    else abi_DisplaySprite();
}

static bool bom_burn_fuse(uint32_t a0)                 /* Bom_BurnFuseAndExplode: true when it */
{                                                      /* exploded (MOD(fixbugs): not back to Bom_Fuse) */
    sub_m16(a0 + bom_time, 1);
    if (!flag(M68K_SR_N)) { abi_SpeedToPos(); return false; }
    clr16(a0 + bom_time);                               /* .fuseExpired */
    clr8(a0 + obRoutine);
    wr16_flags(a0 + obY, m68k_rd16(a0 + bom_origY));
    moveq(D(1), 4 - 1);
    M68K.a[1] = a0;
    M68K.a[2] = S1_Bom_ShrSpeed;
    bool first = true;
    do {
        if (!first) {                                   /* .loopShrapnel */
            abi_FindNextFreeObj();
            if (!flag(M68K_SR_Z)) continue;             /* .nextShrapnel */
        }
        first = false;
        uint32_t a1 = M68K.a[1];                        /* .firstShrapnel */
        wr8_flags(a1 + obID, 0x5F);
        wr16_flags(a1 + obX, m68k_rd16(a0 + obX));
        wr16_flags(a1 + obY, m68k_rd16(a0 + obY));
        wr8_flags(a1 + obSubtype, 6);
        wr8_flags(a1 + obAnim, 4);
        wr16_flags(a1 + obVelX, m68k_rd16(M68K.a[2])); M68K.a[2] += 2;
        wr16_flags(a1 + obVelY, m68k_rd16(M68K.a[2])); M68K.a[2] += 2;
        wr8_flags(a1 + obColType, 0x98);                /* col_8x8 | col_hurt */
        bset_m8(a1 + obRender, 7);
    } while (dbf(1));
    wr8_flags(a0 + obRoutine, 6);
    bom_shrapnel(a0);                                   /* falls into Bom_Shrapnel (FixBugs = 0) */
    return true;
}

void obj_Bomb(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Bom_Index, obRoutine);
    if (t == S1_Bom_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr32_flags(a0 + obMap, S1_Map_Bomb);
        wr16_flags(a0 + obGfx, 0x400);                  /* ArtTile_Bomb */
        ori_m8_(a0 + obRender, 4);
        wr8_flags(a0 + obPriority, 3);
        wr8_flags(a0 + obActWid, 24 / 2);
        move_b(D(0), m68k_rd8(a0 + obSubtype));
        if (!flag(M68K_SR_Z)) { wr8_flags(a0 + obRoutine, M68K.d[0]); return; }
        wr8_flags(a0 + obColType, 0x9A);                /* col_24x24 | col_hurt */
        bchg_m8(a0 + obStatus, 0);
        t = S1_Bom_Action;
    }
    if (t == S1_Bom_Action) {
        uint32_t s = s1_routine_target(S1_Bom_ActIndex, ob2ndRout);   /* jsr */
        if (s == S1_Bom_Action_Waiting) {
            bom_check_start_fuse(a0);
            sub_m16(a0 + bom_time, 1);
            if (flag(M68K_SR_N)) {
                addi_m8(a0 + ob2ndRout, 2);
                wr16_flags(a0 + bom_time, 25 * 60 + 36 - 1);
                wr16_flags(a0 + obVelX, 0x10);
                wr8_flags(a0 + obAnim, 1);
                if (bchg_m8(a0 + obStatus, 0)) neg_m16(a0 + obVelX);
            }
        } else if (s == S1_Bom_Action_Walking) {
            bom_check_start_fuse(a0);
            sub_m16(a0 + bom_time, 1);
            if (!flag(M68K_SR_N)) abi_SpeedToPos();
            else {                                      /* .stopWalking */
                subi_m8(a0 + ob2ndRout, 2);
                wr16_flags(a0 + bom_time, 3 * 60 - 1);
                clr16(a0 + obVelX);
                wr8_flags(a0 + obAnim, 0);
            }
        } else if (s == S1_Bom_Action_WaitAndExplode) {
            sub_m16(a0 + bom_time, 1);
            if (flag(M68K_SR_N)) {
                wr8_flags(a0 + obID, 0x3F);             /* id_Explosion */
                wr8_flags(a0 + obRoutine, 0);
            }
        } else call_routine(s);
    } else if (t == S1_Bom_Fuse) { if (bom_burn_fuse(a0) && s1_fixbugs) return; }
    else if (t == S1_Bom_Shrapnel) { bom_shrapnel(a0); return; }
    else { jump_routine(t); return; }
    M68K.a[1] = S1_Ani_Bomb;
    abi_AnimateSprite();
    abi_RememberState();
}
