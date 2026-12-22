/*
 * solid.c - solid objects and platforms (s1disasm: _incObj/sub SolidObject.asm,
 * sub MvSonicOnPtfm.asm, sub ExitPlatform.asm; FixBugs = 0, REV01).
 *
 * The control flow of SolidObject is a web of shared tails; the C keeps the listing's labels
 * (goto) so each path can be checked against it instruction by instruction.
 *
 * FixBugs = 0 behaviour kept: the stand-on check lets Sonic go one pixel too far right
 * (blo); "walk-jump bug" (move.w #id_Run,obAnim(a1) writes obAnim and obPrevAni); Sonic is
 * pushed out from below only while moving up.
 */
#include "sonic1.h"
#include "ops.h"

#define D(n) (&M68K.d[n])

enum { obRender = 0x01, obX = 0x08, obY = 0x0C, obVelX = 0x10, obVelY = 0x12, obInertia = 0x14,
       obHeight = 0x16, obActWid = 0x19, obAnim = 0x1C, obStatus = 0x22, obRoutine = 0x24,
       obSolid = 0x25, ob2ndRout = 0x25, obAngle = 0x26, standonobject = 0x3D };
enum { IN_AIR = 1, ON_OBJECT = 3, PUSHING = 5 };   /* status bits */
#define ID_RUN 1

static void clr_b_mem(uint32_t a) { m68k_clr8(a); ccr_logic(0, 8); }

/* move.l a0,-(sp); movea.l a1,a0; jsr routine; movea.l (sp)+,a0. The saved a0 is kept in C:
 * stack accesses are outside the comparison (the oracle filters them), so the C must not
 * add any of its own. */
static void call_as_sonic(uint32_t routine)
{
    uint32_t saved = M68K.a[0];
    ccr_logic(saved, 32);                    /* move.l a0,-(sp) */
    M68K.a[0] = M68K.a[1];
    call_routine(routine);
    M68K.a[0] = saved;
}

/* ---- MvSonicOnPtfm / MvSonicOnPtfm2: Sonic stands on the platform, moves with it ------ */

static void move_with_platform(void)
{
    uint32_t a0 = M68K.a[0], a1 = M68K.a[1];
    uint8_t ctrl = m68k_rd8(S1_f_playerctrl);
    ccr_logic(ctrl, 8);
    if (ctrl & 0x80) return;                 /* object interaction disabled */
    uint8_t r = m68k_rd8(S1_v_player + obRoutine);
    cmp_b(r, 6);
    if (r >= 6) return;                      /* Sonic is dying */
    uint16_t dbg = m68k_rd16(S1_v_debuguse);
    tst_w(dbg);
    if (dbg) return;
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a1 + obHeight));
    sub_w(D(0), M68K.d[1]);
    m68k_wr16(a1 + obY, lo_w(M68K.d[0]));
    ccr_logic(M68K.d[0], 16);
    sub_w(D(2), m68k_rd16(a0 + obX));        /* platform's X movement */
    sub_m16(a1 + obX, lo_w(M68K.d[2]));
}

void abi_MvSonicOnPtfm(void)
{
    M68K.a[1] = sext_w(S1_v_player & 0xFFFF);
    move_w(D(0), m68k_rd16(M68K.a[0] + obY));
    sub_w(D(0), M68K.d[3]);                  /* custom height in d3 */
    move_with_platform();
}

void abi_MvSonicOnPtfm2(void)
{
    M68K.a[1] = sext_w(S1_v_player & 0xFFFF);
    move_w(D(0), m68k_rd16(M68K.a[0] + obY));
    sub_w(D(0), 9);                          /* fixed height of 9 px */
    move_with_platform();
}

/* ---- ExitPlatform / ExitPlatform2: Sonic walks or jumps off --------------------------- */

void abi_ExitPlatform2(void)
{
    uint32_t a0 = M68K.a[0];
    add_w(D(2), M68K.d[2]);
    uint32_t a1 = M68K.a[1] = sext_w(S1_v_player & 0xFFFF);
    bool debug = s1_fixbugs && m68k_rd16(S1_v_debuguse);   /* MOD(fixbugs): off in debug mode */
    if (!debug && !btst(m68k_rd8(a1 + obStatus), IN_AIR)) {
        move_w(D(0), m68k_rd16(a1 + obX));
        sub_w(D(0), m68k_rd16(a0 + obX));
        add_w(D(0), M68K.d[1]);
        if (!(lo_w(M68K.d[0]) & 0x8000)) {
            cmp_w(M68K.d[0], M68K.d[2]);
            if (lo_w(M68K.d[0]) < lo_w(M68K.d[2])) return; /* still on it */
        }
    }
    bclr_m8(a1 + obStatus, ON_OBJECT);
    m68k_wr8(a0 + obRoutine, 2);             /* "not stood on" routine */
    ccr_logic(2, 8);
    bclr_m8(a0 + obStatus, ON_OBJECT);
}

void abi_ExitPlatform(void)
{
    move_w(D(2), lo_w(M68K.d[1]));
    abi_ExitPlatform2();
}

/* ---- Solid_ResetFloor / Plat_NoCheck: Sonic now stands on a0 ------------------------- */

/* Both leave the object Sonic stood on before, then record a0 as the new one. They differ
 * only in what they reset in the old object: obSolid (solid objects) or ob2ndRout and a
 * routine counter of 4 -> 2 (platforms). */
static void stand_on(bool platform)
{
    uint32_t a0 = M68K.a[0], a1 = M68K.a[1];
    if (btst(m68k_rd8(a1 + obStatus), ON_OBJECT)) {
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a1 + standonobject));
        lsl_w(D(0), 6);                      /* object_size_bits */
        uint32_t d0 = M68K.d[0];
        ccr_add(d0, S1_v_objspace & 0xFFFFFF, 32); /* addi.l #(v_objspace&$FFFFFF),d0 */
        M68K.d[0] = d0 + (S1_v_objspace & 0xFFFFFF);
        uint32_t a2 = M68K.a[2] = M68K.d[0];
        bclr_m8(a2 + obStatus, ON_OBJECT);
        if (!platform) {
            clr_b_mem(a2 + obSolid);
        } else {
            clr_b_mem(a2 + ob2ndRout);
            uint8_t r = m68k_rd8(a2 + obRoutine);
            cmp_b(r, 4);
            if (r == 4) subi_m8(a2 + obRoutine, 2);   /* back to "detect" mode */
        }
    }
    move_w(D(0), lo_w(a0));                  /* move.w a0,d0: OST index of a0 */
    sub_w(D(0), S1_v_objspace & 0xFFFF);
    lsr_w(D(0), 6);
    and_w(D(0), 0x7F);
    m68k_wr8(a1 + standonobject, lo_b(M68K.d[0]));
    m68k_wr8(a1 + obAngle, 0);
    m68k_wr16(a1 + obVelY, 0);
    uint16_t vx = m68k_rd16(a1 + obVelX);
    m68k_wr16(a1 + obInertia, vx);
    ccr_logic(vx, 16);                       /* MOVE sets N and Z; only BTST/BSET follow */
    if (btst(m68k_rd8(a1 + obStatus), IN_AIR)) call_as_sonic(S1_Sonic_ResetOnFloor);
    bset_m8(M68K.a[1] + obStatus, ON_OBJECT);
    bset_m8(M68K.a[0] + obStatus, ON_OBJECT);
}

void abi_Solid_ResetFloor(void) { stand_on(false); }
void abi_Plat_NoCheck(void)     { stand_on(true); }

/* ---- SolidObject and its entry points -------------------------------------------------- */

typedef enum { ENTRY_RENDER_CHECK, ENTRY_SKIP_RENDER_CHECK, ENTRY_HEIGHTMAP } entry;

/* Sonic already standing on the object: does he stay on it? */
static void solid_standing(bool bls)
{
    uint32_t a0 = M68K.a[0];
    move_w(D(2), lo_w(M68K.d[1]));
    add_w(D(2), M68K.d[2]);
    uint32_t a1 = M68K.a[1] = sext_w(S1_v_player & 0xFFFF);
    if (!btst(m68k_rd8(a1 + obStatus), IN_AIR)) {
        move_w(D(0), m68k_rd16(a1 + obX));
        sub_w(D(0), m68k_rd16(a0 + obX));
        add_w(D(0), M68K.d[1]);
        if (!(lo_w(M68K.d[0]) & 0x8000)) {
            cmp_w(M68K.d[0], M68K.d[2]);
            if (bls ? lo_w(M68K.d[0]) <= lo_w(M68K.d[2])   /* MOD(fixbugs): bls */
                    : lo_w(M68K.d[0]) < lo_w(M68K.d[2])) {  /* .stand (FixBugs = 0: blo) */
                move_w(D(2), lo_w(M68K.d[4]));
                abi_MvSonicOnPtfm();
                moveq(D(4), 0);
                return;
            }
        }
    }
    bclr_m8(a1 + obStatus, ON_OBJECT);       /* .leave */
    bclr_m8(a0 + obStatus, ON_OBJECT);
    clr_b_mem(a0 + obSolid);
    moveq(D(4), 0);
}

static void solid(entry e)
{
    uint32_t a0 = M68K.a[0], a1;

    if (e == ENTRY_HEIGHTMAP) {
        a1 = M68K.a[1] = sext_w(S1_v_player & 0xFFFF);
        uint8_t render = m68k_rd8(a0 + obRender);
        ccr_logic(render, 8);
        if (!(render & 0x80)) goto no_collision;
        move_w(D(0), m68k_rd16(a1 + obX));
        sub_w(D(0), m68k_rd16(a0 + obX));
        add_w(D(0), M68K.d[1]);
        if (lo_w(M68K.d[0]) & 0x8000) goto no_collision;
        move_w(D(3), lo_w(M68K.d[1]));
        add_w(D(3), M68K.d[3]);
        cmp_w(M68K.d[0], M68K.d[3]);
        if (lo_w(M68K.d[0]) > lo_w(M68K.d[3])) goto no_collision;
        move_w(D(5), lo_w(M68K.d[0]));
        if (btst(m68k_rd8(a0 + obRender), 0)) {   /* x-flipped */
            not_w(D(5));
            add_w(D(5), M68K.d[3]);
        }
        lsr_w(D(5), 1);
        moveq(D(3), 0);
        uint32_t a2 = M68K.a[2];
        move_b(D(3), m68k_rd8(a2 + sext_w(lo_w(M68K.d[5]))));
        sub_b(D(3), m68k_rd8(a2));           /* minus the baseline */
        move_w(D(5), m68k_rd16(a0 + obY));
        sub_w(D(5), M68K.d[3]);
        move_b(D(3), m68k_rd8(a1 + obHeight));
        ext_w(D(3));
        add_w(D(2), M68K.d[3]);
        move_w(D(3), m68k_rd16(a1 + obY));
        sub_w(D(3), M68K.d[5]);
        add_w(D(3), 4);
        add_w(D(3), M68K.d[2]);
        if (lo_w(M68K.d[3]) & 0x8000) goto no_collision;
        move_w(D(4), lo_w(M68K.d[2]));
        add_w(D(4), M68K.d[4]);
        cmp_w(M68K.d[3], M68K.d[4]);
        if (lo_w(M68K.d[3]) >= lo_w(M68K.d[4])) goto no_collision;
        goto collision;
    }

    if (e == ENTRY_RENDER_CHECK) {           /* Solid_ChkCollision */
        uint8_t render = m68k_rd8(a0 + obRender);
        ccr_logic(render, 8);
        if (!(render & 0x80)) { a1 = M68K.a[1]; goto no_collision; }
    }
    /* Solid_SkipRenderChk */
    a1 = M68K.a[1] = sext_w(S1_v_player & 0xFFFF);
    move_w(D(0), m68k_rd16(a1 + obX));
    sub_w(D(0), m68k_rd16(a0 + obX));
    add_w(D(0), M68K.d[1]);
    if (lo_w(M68K.d[0]) & 0x8000) goto no_collision;   /* left of the object */
    move_w(D(3), lo_w(M68K.d[1]));
    add_w(D(3), M68K.d[3]);
    cmp_w(M68K.d[0], M68K.d[3]);
    if (lo_w(M68K.d[0]) > lo_w(M68K.d[3])) goto no_collision; /* right of it */
    move_b(D(3), m68k_rd8(a1 + obHeight));
    ext_w(D(3));
    add_w(D(2), M68K.d[3]);                  /* Sonic + object half heights */
    move_w(D(3), m68k_rd16(a1 + obY));
    sub_w(D(3), m68k_rd16(a0 + obY));
    add_w(D(3), 4);
    add_w(D(3), M68K.d[2]);
    if (lo_w(M68K.d[3]) & 0x8000) goto no_collision;   /* above */
    move_w(D(4), lo_w(M68K.d[2]));
    add_w(D(4), M68K.d[4]);
    cmp_w(M68K.d[3], M68K.d[4]);
    if (lo_w(M68K.d[3]) >= lo_w(M68K.d[4])) goto no_collision; /* below */

collision: {                                 /* Solid_Collision */
    uint8_t ctrl = m68k_rd8(S1_f_playerctrl);
    ccr_logic(ctrl, 8);
    if (ctrl & 0x80) goto no_collision;
    uint8_t r = m68k_rd8(S1_v_player + obRoutine);
    cmp_b(r, 6);
    if (r >= 6) goto debug;                  /* dying (REV01: Solid_Debug) */
    uint16_t dbg = m68k_rd16(S1_v_debuguse);
    tst_w(dbg);
    if (dbg) goto debug;
    move_w(D(5), lo_w(M68K.d[0]));
    cmp_w(M68K.d[1], M68K.d[0]);
    if (lo_w(M68K.d[1]) < lo_w(M68K.d[0])) { /* right half */
        add_w(D(1), M68K.d[1]);
        sub_w(D(0), M68K.d[1]);
        move_w(D(5), lo_w(M68K.d[0]));
        neg_w(D(5));
    }
    move_w(D(1), lo_w(M68K.d[3]));           /* .sonic_left */
    cmp_w(M68K.d[2], M68K.d[3]);
    if (lo_w(M68K.d[2]) < lo_w(M68K.d[3])) { /* bottom half */
        sub_w(D(3), 4);
        sub_w(D(3), M68K.d[4]);
        move_w(D(1), lo_w(M68K.d[3]));
        neg_w(D(1));
    }
    cmp_w(M68K.d[5], M68K.d[1]);             /* .sonic_top */
    if (lo_w(M68K.d[5]) > lo_w(M68K.d[1])) goto top_bottom;
    cmp_w(M68K.d[1], 4);
    if (lo_w(M68K.d[1]) <= 4) goto side_air;
    tst_w(M68K.d[0]);
    if (lo_w(M68K.d[0]) == 0) goto align_to_side;
    if (lo_w(M68K.d[0]) & 0x8000) {          /* Solid_OnRight */
        uint16_t vx = m68k_rd16(a1 + obVelX);
        tst_w(vx);
        if (!(vx & 0x8000)) goto align_to_side;
    } else {
        uint16_t vx = m68k_rd16(a1 + obVelX);
        tst_w(vx);
        if (vx & 0x8000) goto align_to_side;
    }
    m68k_wr16(a1 + obInertia, 0);            /* Solid_StopX */
    m68k_wr16(a1 + obVelX, 0);
    ccr_logic(0, 16);
align_to_side:
    sub_m16(a1 + obX, lo_w(M68K.d[0]));
    if (btst(m68k_rd8(a1 + obStatus), IN_AIR)) goto side_air;
    bset_m8(a1 + obStatus, PUSHING);
    bset_m8(a0 + obStatus, PUSHING);
    moveq(D(4), 1);
    return;
}

side_air:
    bclr_m8(a0 + obStatus, PUSHING);         /* bsr.s Solid_NotPushing */
    bclr_m8(a1 + obStatus, PUSHING);
    moveq(D(4), 0);                          /* ...falls into Solid_Debug, returns */
    moveq(D(4), 1);
    return;

top_bottom:
    tst_w(M68K.d[3]);
    if (lo_w(M68K.d[3]) & 0x8000) {          /* Solid_Below */
        uint16_t vy = m68k_rd16(a1 + obVelY);
        tst_w(vy);
        if (vy == 0) {                       /* Solid_Squash */
            if (!btst(m68k_rd8(a1 + obStatus), IN_AIR)) call_as_sonic(S1_KillSonic);
            moveq(D(4), -1);
            return;
        }
        bool stop = (vy & 0x8000) != 0;      /* moving up */
        if (stop) {
            tst_w(M68K.d[3]);
            stop = (lo_w(M68K.d[3]) & 0x8000) != 0;
        }
        if (stop) {
            if (!s1_fixbugs)
            sub_m16(a1 + obY, lo_w(M68K.d[3]));  /* FixBugs = 0: only while moving up */
            m68k_wr16(a1 + obVelY, 0);
        }
        if (s1_fixbugs) sub_m16(a1 + obY, lo_w(M68K.d[3]));   /* MOD(fixbugs): Solid_TopBtmAir */
        moveq(D(4), -1);
        return;
    }
    cmp_w(M68K.d[3], 0x10);
    if (lo_w(M68K.d[3]) >= 0x10) goto no_collision;
    /* Solid_Landed */
    sub_w(D(3), 4);
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(a0 + obActWid));
    move_w(D(2), lo_w(M68K.d[1]));
    add_w(D(2), M68K.d[2]);
    add_w(D(1), m68k_rd16(a1 + obX));
    sub_w(D(1), m68k_rd16(a0 + obX));
    if (lo_w(M68K.d[1]) & 0x8000) { moveq(D(4), 0); return; }  /* Solid_Miss */
    cmp_w(M68K.d[1], M68K.d[2]);
    if (lo_w(M68K.d[1]) >= lo_w(M68K.d[2])) { moveq(D(4), 0); return; }
    {
        uint16_t vy = m68k_rd16(a1 + obVelY);
        tst_w(vy);
        if (vy & 0x8000) { moveq(D(4), 0); return; }   /* moving up */
    }
    sub_m16(a1 + obY, lo_w(M68K.d[3]));
    sub_m16(a1 + obY, 1);
    abi_Solid_ResetFloor();
    m68k_wr8(M68K.a[0] + obSolid, 2);        /* Sonic stands on it */
    ccr_logic(2, 8);
    bset_m8(M68K.a[0] + obStatus, ON_OBJECT);
    moveq(D(4), -1);
    return;

no_collision:                                /* Solid_NoCollision */
    if (btst(m68k_rd8(a0 + obStatus), PUSHING)) {
        if (!s1_fixbugs) {                   /* MOD(fixbugs) */
        m68k_wr16(a1 + obAnim, ID_RUN);      /* FixBugs = 0: the walk-jump bug */
        ccr_logic(ID_RUN, 16);
        }
        bclr_m8(a0 + obStatus, PUSHING);     /* Solid_NotPushing */
        bclr_m8(a1 + obStatus, PUSHING);
    }
debug:                                       /* Solid_Debug */
    moveq(D(4), 0);
}

void abi_SolidObject(void)
{
    uint8_t s = m68k_rd8(M68K.a[0] + obSolid);
    ccr_logic(s, 8);
    if (s) solid_standing(s1_fixbugs);
    else solid(ENTRY_RENDER_CHECK);
}

void abi_SolidObject_NoRenderChk(void)
{
    uint8_t s = m68k_rd8(M68K.a[0] + obSolid);
    ccr_logic(s, 8);
    if (s) solid_standing(false);
    else solid(ENTRY_SKIP_RENDER_CHECK);
}

void abi_SolidObject_Heightmap(void) { solid(ENTRY_HEIGHTMAP); }
void abi_Solid_ChkCollision(void) { solid(ENTRY_RENDER_CHECK); }   /* called directly (MZ push blocks) */
