/*
 * obj_swing.c - the swinging platforms (object $15; s1disasm: _incObj/15 Swinging
 * Platforms.asm, FixBugs = 0): a platform (GHZ, MZ, SLZ), the giant ball (subtype bit 4) or
 * SBZ's spiked ball hanging from a chain of links, swung by the oscillation table. The
 * chain links are separate objects whose slot numbers the parent keeps after its subtype
 * (swing_children). Also GBall_Move, the GHZ boss's wrecking ball's swing (obj_boss.c).
 * Registers, bus accesses and flags as the original; the stack words (`move.w d1,-(sp)`,
 * `move.w obX(a0),-(sp)`) are C locals.
 */
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])

enum {
    obID = 0x00, obRender = 0x01, obGfx = 0x02, obMap = 0x04, obX = 0x08, obY = 0x0C,
    obHeight = 0x16, obPriority = 0x18, obActWid = 0x19, obFrame = 0x1A, obColType = 0x20,
    obStatus = 0x22, obRoutine = 0x24, obAngle = 0x26, swing_children = 0x28,
    swing_origY = 0x38, swing_origX = 0x3A, swing_radius = 0x3C, gball_speed = 0x3E,
};

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static bool dbf(int n)
{
    uint16_t c = (uint16_t)(M68K.d[n] - 1);
    M68K.d[n] = set_w(M68K.d[n], c);
    return c != 0xFFFF;
}
static void move_l(uint32_t *d, uint32_t v) { *d = v; ccr_logic(v, 32); }
static void wr8_flags(uint32_t a, uint32_t v)  { m68k_wr8(a, (uint8_t)v); ccr_logic(v, 8); }
static void wr16_flags(uint32_t a, uint32_t v) { m68k_wr16(a, (uint16_t)v); ccr_logic(v, 16); }
static void wr32_flags(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static uint8_t rd8_post(void) { uint8_t v = m68k_rd8(M68K.a[2]); M68K.a[2] += 1; return v; }
static void wr8_post(uint32_t v) { wr8_flags(M68K.a[2], v); M68K.a[2] += 1; }

/* The slot number of an object: (address - v_objspace) >> 6 & $7F, in d5. */
static void slot_number(uint32_t addr)
{
    move_w(D(5), addr);
    sub_w(D(5), 0xD000);
    lsr_w(D(5), 6);
    and_w(D(5), 0x7F);
}

/* The slot's address from the next child number at (a2)+, into reg n and a1. */
static void child_address(int n)
{
    moveq(D(n), 0);
    move_b(D(n), rd8_post());
    lsl_w(D(n), 6);
    add_l(D(n), 0xFFD000);
    M68K.a[1] = M68K.d[n];                              /* movea.l: no flags */
}

/* Swing_UpdateSwingPosition: every child (and the parent, last) on the circle at angle d0. */
static void update_swing_position(uint32_t a0)
{
    abi_CalcSine();
    move_w(D(2), m68k_rd16(a0 + swing_origY));
    move_w(D(3), m68k_rd16(a0 + swing_origX));
    M68K.a[2] = a0 + swing_children;
    moveq(D(6), 0);
    move_b(D(6), rd8_post());
    do {
        child_address(4);
        uint32_t a1 = M68K.a[1];
        moveq(D(4), 0);
        move_b(D(4), m68k_rd8(a1 + swing_radius));
        move_l(D(5), M68K.d[4]);
        muls_w(D(4), (int16_t)lo_w(M68K.d[0]));
        asr_l(D(4), 8);
        muls_w(D(5), (int16_t)lo_w(M68K.d[1]));
        asr_l(D(5), 8);
        add_w(D(4), M68K.d[2]);
        add_w(D(5), M68K.d[3]);
        wr16_flags(a1 + obY, M68K.d[4]);
        wr16_flags(a1 + obX, M68K.d[5]);
    } while (dbf(6));
}

void s1_swing_update_position(uint32_t a0) { update_swing_position(a0); }

/* GBall_Move: swing speed +-8 a frame between $200 and -$200, then the chain at the angle. */
enum { gball_direction = 0x3D };
void abi_GBall_Move(void)
{
    uint32_t a0 = M68K.a[0];
    uint8_t dir = m68k_rd8(a0 + gball_direction);
    ccr_logic(dir, 8);
    move_w(D(0), m68k_rd16(a0 + gball_speed));
    if (!dir) {                                         /* .swingClockwise */
        add_w(D(0), 8);
        wr16_flags(a0 + gball_speed, M68K.d[0]);
        add_m16(a0 + obAngle, lo_w(M68K.d[0]));
        cmp_w(M68K.d[0], 0x200);
        if (M68K.sr & M68K_SR_Z) wr8_flags(a0 + gball_direction, 1);
    } else {
        sub_w(D(0), 8);
        wr16_flags(a0 + gball_speed, M68K.d[0]);
        add_m16(a0 + obAngle, lo_w(M68K.d[0]));
        cmp_w(M68K.d[0], (uint16_t)-0x200);
        if (M68K.sr & M68K_SR_Z) wr8_flags(a0 + gball_direction, 0);
    }
    move_b(D(0), m68k_rd8(a0 + obAngle));               /* .updateSwing */
    update_swing_position(a0);
}

static void swing_move(uint32_t a0)
{
    move_b(D(0), m68k_rd8(S1_v_oscillate + 0x1A));
    move_w(D(1), 0x40 * 2);
    if (btst(m68k_rd8(a0 + obStatus), 0)) {             /* x-flipped: the other way */
        neg_w(D(0));
        add_w(D(0), M68K.d[1]);
    }
    update_swing_position(a0);
}

static void swing_chk_del(uint32_t a0)
{
    if (!s1_out_of_range_pos(a0 + swing_origX)) {       /* FixBugs = 0: displayed before */
        if (s1_fixbugs) abi_DisplaySprite();            /* MOD(fixbugs): displayed if kept */
        return;
    }
    moveq(D(2), 0);                                     /* .deleteAll: the links and itself */
    M68K.a[2] = a0 + swing_children;
    move_b(D(2), rd8_post());
    do {
        child_address(0);
        abi_DeleteChild();
    } while (dbf(2));
}

static void create_links(uint32_t a0)
{
    move_b(D(4), m68k_rd8(a0 + obID));
    moveq(D(1), 0);
    M68K.a[2] = a0 + swing_children;
    move_b(D(1), m68k_rd8(M68K.a[2]));
    uint16_t subtype = lo_w(M68K.d[1]);                 /* move.w d1,-(sp) */
    and_w(D(1), 0x0F);                                  /* the number of links */
    wr8_post(0);
    move_w(D(3), M68K.d[1]);
    lsl_w(D(3), 4);
    add_b(D(3), 8);
    wr8_flags(a0 + swing_radius, M68K.d[3]);
    sub_b(D(3), 8);
    uint8_t f = m68k_rd8(a0 + obFrame);
    ccr_logic(f, 8);
    if (f) { add_b(D(3), 8); sub_w(D(1), 1); }
    do {                                                /* .loopMakeChain */
        if (s1_fixbugs) abi_FindNextFreeObj(); else     /* MOD(fixbugs) */
        abi_FindFreeObj();                              /* FixBugs = 0: from the start each time */
        if (!flag(M68K_SR_Z)) break;
        uint32_t a1 = M68K.a[1];
        addi_m8(a0 + swing_children, 1);
        slot_number(a1);
        wr8_post(M68K.d[5]);
        wr8_flags(a1 + obRoutine, 0x0A);                /* Swing_ChainLink */
        wr8_flags(a1 + obID, M68K.d[4]);
        wr32_flags(a1 + obMap, m68k_rd32(a0 + obMap));
        wr16_flags(a1 + obGfx, m68k_rd16(a0 + obGfx));
        bclr_m8(a1 + obGfx, 6);
        wr8_flags(a1 + obRender, 4);
        wr8_flags(a1 + obPriority, 4);
        wr8_flags(a1 + obActWid, 16 / 2);
        wr8_flags(a1 + obFrame, 1);
        wr8_flags(a1 + swing_radius, M68K.d[3]);
        sub_b(D(3), 0x10);
        if (flag(M68K_SR_C)) {                          /* the anchor */
            wr8_flags(a1 + obFrame, 2);
            wr8_flags(a1 + obPriority, 3);
            bset_m8(a1 + obGfx, 6);
        }
    } while (dbf(1));
    slot_number(a0);                                    /* .finalizeParent: itself, last */
    wr8_post(M68K.d[5]);
    wr16_flags(a0 + obAngle, 0x4080);
    wr16_flags(a0 + gball_speed, 0xFE00);
    move_w(D(1), subtype);                              /* move.w (sp)+,d1 */
    if (btst(M68K.d[1], 4)) {                           /* the giant ball */
        wr32_flags(a0 + obMap, S1_Map_GBall);
        wr16_flags(a0 + obGfx, 0x43AA);                 /* ArtTile_GHZ_Giant_Ball | Tile_Pal3 */
        wr8_flags(a0 + obFrame, 1);
        wr8_flags(a0 + obPriority, 2);
        wr8_flags(a0 + obColType, 0x81);                /* col_40x40 | col_hurt */
    }
}

static void swing_swinging(uint32_t a0)
{
    swing_move(a0);
    if (!s1_fixbugs) abi_DisplaySprite();               /* MOD(fixbugs) */
    swing_chk_del(a0);
}

static void swing_platform(uint32_t a0)
{
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a0 + obActWid));
    moveq(D(3), 0);
    move_b(D(3), m68k_rd8(a0 + obHeight));
    abi_PlatformObject_CustomHeight();
    swing_swinging(a0);
}

static void swing_main(uint32_t a0)
{
    addi_m8(a0 + obRoutine, 2);
    wr32_flags(a0 + obMap, S1_Map_Swing_GHZ);
    wr16_flags(a0 + obGfx, 0x4380);                     /* ArtTile_GHZ_MZ_Swing | Tile_Pal3 */
    wr8_flags(a0 + obRender, 4);
    wr8_flags(a0 + obPriority, 3);
    wr8_flags(a0 + obActWid, 48 / 2);
    wr8_flags(a0 + obHeight, 16 / 2);
    wr16_flags(a0 + swing_origY, m68k_rd16(a0 + obY));
    wr16_flags(a0 + swing_origX, m68k_rd16(a0 + obX));
    ccr_cmp(m68k_rd8(S1_v_zone), 3, 8);                 /* id_SLZ */
    if (flag(M68K_SR_Z)) {
        wr32_flags(a0 + obMap, S1_Map_Swing_SLZ);
        wr16_flags(a0 + obGfx, 0x43DC);                 /* ArtTile_SLZ_Swing | Tile_Pal3 */
        wr8_flags(a0 + obActWid, 64 / 2);
        wr8_flags(a0 + obHeight, 32 / 2);
        wr8_flags(a0 + obColType, 0x99);                /* col_64x16 | col_hurt */
    }
    ccr_cmp(m68k_rd8(S1_v_zone), 5, 8);                 /* id_SBZ: the spiked ball */
    if (flag(M68K_SR_Z)) {
        wr32_flags(a0 + obMap, S1_Map_BBall);
        wr16_flags(a0 + obGfx, 0x0391);                 /* ArtTile_SBZ_Swing */
        wr8_flags(a0 + obActWid, 48 / 2);
        wr8_flags(a0 + obHeight, 48 / 2);
        wr8_flags(a0 + obColType, 0x86);                /* col_32x32 | col_hurt */
        wr8_flags(a0 + obRoutine, 0x0C);
    }
    create_links(a0);
    ccr_cmp(m68k_rd8(S1_v_zone), 5, 8);
    if (flag(M68K_SR_Z)) swing_swinging(a0);
    else swing_platform(a0);
}

static void swing_stood_on(uint32_t a0)
{
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a0 + obActWid));
    abi_ExitPlatform();
    uint16_t x = m68k_rd16(a0 + obX);                   /* move.w obX(a0),-(sp) */
    swing_move(a0);
    move_w(D(2), x);
    moveq(D(3), 0);
    move_b(D(3), m68k_rd8(a0 + obHeight));
    add_b(D(3), 1);
    abi_MvSonicOnPtfm();
    if (!s1_fixbugs) abi_DisplaySprite();               /* MOD(fixbugs) */
    swing_chk_del(a0);
}

void obj_SwingingPlatform(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Swing_Index, obRoutine);
    if (t == S1_Swing_Main) swing_main(a0);
    else if (t == S1_Swing_Platform) swing_platform(a0);
    else if (t == S1_Swing_StoodOn) swing_stood_on(a0);
    else if (t == S1_Swing_Delete) abi_DeleteObject();
    else if (t == S1_Swing_ChainLink) abi_DisplaySprite();
    else if (t == S1_Swing_Swinging) swing_swinging(a0);
    else jump_routine(t);
}
