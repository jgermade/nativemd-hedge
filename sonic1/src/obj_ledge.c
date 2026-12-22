/*
 * obj_ledge.c - Green Hill's collapsing ledge (object $1A; s1disasm: _incObj/1A, 53
 * Collapsing Ledges and Floors.asm, FixBugs = 0): a sloped platform that breaks into 25
 * falling pieces after Sonic has stood on it, with FragmentatePlatform and
 * SlopeObject_AssumeStoodOn; the collapsing floors ($53: MZ, SLZ, SBZ), 8 pieces.
 * Registers, bus accesses and flags as the original.
 */
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])

enum {
    obID = 0x00, obRender = 0x01, obGfx = 0x02, obMap = 0x04, obX = 0x08, obY = 0x0C,
    obHeight = 0x16, obPriority = 0x18, obActWid = 0x19, obFrame = 0x1A, obPrevAni = 0x1D,
    obStatus = 0x22, obRoutine = 0x24, obSubtype = 0x28,
    collapsible_timedelay = 0x38, collapsible_flag = 0x3A,
};

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static bool dbf(int n)
{
    uint16_t c = (uint16_t)(M68K.d[n] - 1);
    M68K.d[n] = set_w(M68K.d[n], c);
    return c != 0xFFFF;
}
static void wr8_flags(uint32_t a, uint32_t v)  { m68k_wr8(a, (uint8_t)v); ccr_logic(v, 8); }
static void wr16_flags(uint32_t a, uint32_t v) { m68k_wr16(a, (uint16_t)v); ccr_logic(v, 16); }
static void wr32_flags(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static uint8_t tst8(uint32_t a) { uint8_t v = m68k_rd8(a); ccr_logic(v, 8); return v; }

/* ---- SlopeObject_AssumeStoodOn: keep Sonic on the slope as the ledge moves ------------- */
static void slope_assume_stood_on(uint32_t a0)        /* d1 = half width, a2 = slope, d2 = old X */
{
    uint32_t a1 = sext_w(S1_v_player & 0xFFFF);
    M68K.a[1] = a1;
    if (!btst(m68k_rd8(a1 + obStatus), 3)) return;
    move_w(D(0), m68k_rd16(a1 + obX));
    sub_w(D(0), m68k_rd16(a0 + obX));
    add_w(D(0), M68K.d[1]);
    lsr_w(D(0), 1);
    if (btst(m68k_rd8(a0 + obRender), 0)) {             /* mirrored */
        move_w(D(0), (uint16_t)~lo_w(M68K.d[0]));       /* not.w d0 */
        add_w(D(0), M68K.d[1]);
    }
    moveq(D(1), 0);                                     /* .alignSonic */
    move_b(D(1), m68k_rd8(M68K.a[2] + sext_w(M68K.d[0])));
    move_w(D(0), m68k_rd16(a0 + obY));
    sub_w(D(0), M68K.d[1]);
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a1 + obHeight));
    sub_w(D(0), M68K.d[1]);
    wr16_flags(a1 + obY, M68K.d[0]);
    sub_w(D(2), m68k_rd16(a0 + obX));
    sub_m16(a1 + obX, lo_w(M68K.d[2]));
}

/* SlopeObject_AssumeStoodOn as a routine (MZ's grassy platforms call it). */
void abi_SlopeObject_AssumeStoodOn(void) { slope_assume_stood_on(M68K.a[0]); }

/* ---- FragmentatePlatform: the object becomes d1 + 1 pieces, delays from a4 -------------- */
static void fragmentate(uint32_t a0)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obFrame));
    add_w(D(0), M68K.d[0]);
    M68K.a[3] = m68k_rd32(a0 + obMap);                  /* movea: no flags */
    M68K.a[3] += sext_w(m68k_rd16(M68K.a[3] + sext_w(M68K.d[0])));   /* the frame's pieces */
    M68K.a[3] += 1;                                     /* past the piece count */
    bset_m8(a0 + obRender, 5);                          /* sprite_rawmappings_bit */
    move_b(D(4), m68k_rd8(a0 + obID));
    move_b(D(5), m68k_rd8(a0 + obRender));
    M68K.a[1] = a0;                                     /* the first piece is the object itself */
    bool first = true;
    do {
        if (!first) {                                   /* .loopFragments */
            if (s1_fixbugs) abi_FindNextFreeObj(); else /* MOD(fixbugs) */
            abi_FindFreeObj();                          /* FixBugs = 0: from the start each time */
            if (!flag(M68K_SR_Z)) break;
            M68K.a[3] += 5;                             /* the next sprite piece */
        }
        first = false;
        uint32_t a1 = M68K.a[1];                        /* .firstFragment */
        wr8_flags(a1 + obRoutine, 6);
        wr8_flags(a1 + obID, M68K.d[4]);
        wr32_flags(a1 + obMap, M68K.a[3]);
        wr8_flags(a1 + obRender, M68K.d[5]);
        wr16_flags(a1 + obX, m68k_rd16(a0 + obX));
        wr16_flags(a1 + obY, m68k_rd16(a0 + obY));
        wr16_flags(a1 + obGfx, m68k_rd16(a0 + obGfx));
        wr8_flags(a1 + obPriority, m68k_rd8(a0 + obPriority));
        wr8_flags(a1 + obActWid, m68k_rd8(a0 + obActWid));
        if (s1_fixbugs) wr8_flags(a1 + obHeight, m68k_rd8(a0 + obHeight));   /* MOD(fixbugs) */
        wr8_flags(a1 + collapsible_timedelay, m68k_rd8(M68K.a[4]));
        M68K.a[4] += 1;
        if (!s1_fixbugs) {                              /* MOD(fixbugs) */
        ccr_cmp(a1, a0, 32);                            /* cmpa.l a0,a1 */
        if (flag(M68K_SR_C)) abi_DisplaySprite2();      /* before the first: show it this frame */
        }
    } while (dbf(1));
    abi_DisplaySprite();                                /* .fragmentationDone */
    move_w(D(0), 0xB9);                                 /* sfx_Collapse */
    abi_QueueSound2();
}

static void fragmentate_ghz_ledge(uint32_t a0, bool reset)
{
    if (reset) wr8_flags(a0 + collapsible_flag, 0);
    M68K.a[4] = S1_CollapseData_GHZLedge;
    moveq(D(1), 25 - 1);
    addi_m8(a0 + obFrame, 2);
    fragmentate(a0);
}

static void ledge_walk_off(uint32_t a0)                /* Ledge_WalkOff (routine $A) */
{
    move_w(D(1), 96 / 2);
    abi_ExitPlatform();
    move_w(D(1), 96 / 2);
    M68K.a[2] = S1_Ledge_SlopeData;
    move_w(D(2), m68k_rd16(a0 + obX));
    slope_assume_stood_on(a0);
    abi_RememberState();
}

void obj_CollapseLedge(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Ledge_Index, obRoutine);
    if (t == S1_Ledge_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr32_flags(a0 + obMap, S1_Map_Ledge);
        wr16_flags(a0 + obGfx, 0x4000);                 /* ArtTile_Level | Tile_Pal3 */
        ori_m8(a0 + obRender, 4);
        wr8_flags(a0 + obPriority, 4);
        wr8_flags(a0 + collapsible_timedelay, 7);
        wr8_flags(a0 + obActWid, FIX(96 / 2, 200 / 2)); /* FixBugs = 0 (MOD(fixbugs)) */
        wr8_flags(a0 + obFrame, m68k_rd8(a0 + obSubtype));
        wr8_flags(a0 + obHeight, 112 / 2);
        bset_m8(a0 + obRender, 4);                      /* sprite_customheight_bit */
        t = S1_Ledge_ChkTouch;
    }
    if (t == S1_Ledge_ChkTouch) {
        if (tst8(a0 + collapsible_flag)) {
            if (!tst8(a0 + collapsible_timedelay)) { fragmentate_ghz_ledge(a0, true); return; }
            subi_m8(a0 + collapsible_timedelay, 1);
        }
        move_w(D(1), 96 / 2);                           /* .chkTouch */
        M68K.a[2] = S1_Ledge_SlopeData;
        abi_SlopeObject();
        abi_RememberState();
    } else if (t == S1_Ledge_OnPlatform) {
        if (!tst8(a0 + collapsible_timedelay)) { fragmentate_ghz_ledge(a0, false); return; }
        wr8_flags(a0 + collapsible_flag, 1);
        subi_m8(a0 + collapsible_timedelay, 1);
        ledge_walk_off(a0);
    } else if (t == S1_Ledge_WalkOff) ledge_walk_off(a0);
    else if (t == S1_Ledge_FragmentPiece) {
        if (!tst8(a0 + collapsible_timedelay)) {        /* .fragmentFall */
            abi_ObjectFall();
            s1_display_chkdel(s1_offscreen, a0);   /* Ledge_Delete (MOD(fixbugs)) */
            return;
        }
        if (!tst8(a0 + collapsible_flag)) {
            subi_m8(a0 + collapsible_timedelay, 1);
            abi_DisplaySprite();
            return;
        }
        subi_m8(a0 + collapsible_timedelay, 1);         /* .delayCollapse */
        ledge_walk_off(a0);
        uint32_t a1 = sext_w(S1_v_player & 0xFFFF);
        M68K.a[1] = a1;
        if (btst(m68k_rd8(a1 + obStatus), 3)) {
            if (tst8(a0 + collapsible_timedelay)) return;
            bclr_m8(a1 + obStatus, 3);
            bclr_m8(a1 + obStatus, 5);
            wr8_flags(a1 + obPrevAni, 1);               /* id_Run: restart the animation */
        }
        wr8_flags(a0 + collapsible_flag, 0);            /* .startCollapse */
        wr8_flags(a0 + obRoutine, 6);
    } else if (t == S1_Ledge_Delete) abi_DeleteObject();
    else jump_routine(t);
}

/* ---- Collapsing floors ($53: MZ, SLZ, SBZ): a flat platform that breaks into 8 pieces
 * (shuffled or left to right) after Sonic has stood on it; subtype bit 7: the sprite
 * faces the side Sonic stands on ------------------------------------------------------ */
static void fragmentate_8x2_floor(uint32_t a0, bool reset)
{
    if (reset) wr8_flags(a0 + collapsible_flag, 0);
    M68K.a[4] = S1_CollapseData_8x2_Swipe;
    if (btst(m68k_rd8(a0 + obSubtype), 0)) M68K.a[4] = S1_CollapseData_8x2_Shuffle;
    moveq(D(1), 8 - 1);                                 /* .setupFrag */
    addi_m8(a0 + obFrame, 1);
    fragmentate(a0);
}

static void cflo_walk_off(uint32_t a0)                 /* CFlo_WalkOff (routine $A) */
{
    move_w(D(1), 64 / 2);
    abi_ExitPlatform();
    move_w(D(2), m68k_rd16(a0 + obX));
    abi_MvSonicOnPtfm2();
    abi_RememberState();
}

void obj_CollapseFloor(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_CFlo_Index, obRoutine);
    if (t == S1_CFlo_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr32_flags(a0 + obMap, S1_Map_CFlo);
        wr16_flags(a0 + obGfx, 0x42B8);                 /* ArtTile_MZ_Block | Tile_Pal3 */
        ccr_cmp(m68k_rd8(S1_v_zone), 3, 8);             /* id_SLZ */
        if (flag(M68K_SR_Z)) {
            wr16_flags(a0 + obGfx, 0x44E0);             /* ArtTile_SLZ_Collapsing_Floor | Tile_Pal3 */
            addi_m8(a0 + obFrame, 2);
        }
        ccr_cmp(m68k_rd8(S1_v_zone), 5, 8);             /* .notSLZ: id_SBZ */
        if (flag(M68K_SR_Z)) wr16_flags(a0 + obGfx, 0x43F5);   /* ArtTile_SBZ_Collapsing_Floor | Tile_Pal3 */
        ori_m8(a0 + obRender, 4);                       /* .notSBZ */
        wr8_flags(a0 + obPriority, 4);
        wr8_flags(a0 + collapsible_timedelay, 7);
        wr8_flags(a0 + obActWid, 136 / 2);
        t = S1_CFlo_ChkTouch;
    }
    if (t == S1_CFlo_ChkTouch) {
        if (tst8(a0 + collapsible_flag)) {
            if (!tst8(a0 + collapsible_timedelay)) { fragmentate_8x2_floor(a0, true); return; }
            subi_m8(a0 + collapsible_timedelay, 1);
        }
        move_w(D(1), 64 / 2);                           /* .solid */
        abi_PlatformObject();
        if (tst8(a0 + obSubtype) & 0x80) {
            uint32_t a1 = M68K.a[1];
            if (btst(m68k_rd8(a1 + obStatus), 3)) {
                bclr_m8(a0 + obRender, 0);
                move_w(D(0), m68k_rd16(a1 + obX));
                sub_w(D(0), m68k_rd16(a0 + obX));
                if (flag(M68K_SR_C)) bset_m8(a0 + obRender, 0);   /* Sonic on the left */
            }
        }
        abi_RememberState();                            /* .display */
    } else if (t == S1_CFlo_OnPlatform) {
        if (!tst8(a0 + collapsible_timedelay)) { fragmentate_8x2_floor(a0, false); return; }
        wr8_flags(a0 + collapsible_flag, 1);
        subi_m8(a0 + collapsible_timedelay, 1);
        cflo_walk_off(a0);
    } else if (t == S1_CFlo_WalkOff) cflo_walk_off(a0);
    else if (t == S1_CFlo_FragmentPiece) {
        if (!tst8(a0 + collapsible_timedelay)) {        /* .fragmentFall */
            abi_ObjectFall();
            s1_display_chkdel(s1_offscreen, a0);   /* CFlo_Delete (FixBugs = 0; MOD(fixbugs)) */
            return;
        }
        if (!tst8(a0 + collapsible_flag)) {
            subi_m8(a0 + collapsible_timedelay, 1);
            abi_DisplaySprite();
            return;
        }
        subi_m8(a0 + collapsible_timedelay, 1);         /* .delayCollapse */
        cflo_walk_off(a0);
        uint32_t a1 = sext_w(S1_v_player & 0xFFFF);
        M68K.a[1] = a1;
        if (btst(m68k_rd8(a1 + obStatus), 3)) {
            if (tst8(a0 + collapsible_timedelay)) return;
            bclr_m8(a1 + obStatus, 3);
            bclr_m8(a1 + obStatus, 5);
            wr8_flags(a1 + obPrevAni, 1);               /* id_Run */
        }
        wr8_flags(a0 + collapsible_flag, 0);            /* .startCollapse */
        wr8_flags(a0 + obRoutine, 6);
    } else if (t == S1_CFlo_Delete) abi_DeleteObject();
    else jump_routine(t);
}
