/*
 * loop.c - the object loop and the object loader (s1disasm: _inc/ExecuteObjects.asm,
 * _inc/ObjPosLoad.asm; FixBugs = 0).
 *
 * ExecuteObjects calls each object by its code address (jsr (a1)), so objects with C run as
 * C and the rest as original code (hybrid runs). a1 holds that address on entry to every
 * object, as in the original (SolidObject's walk-jump bug writes through it).
 */
#include "sonic1.h"
#include "ops.h"

#define D(n) (&M68K.d[n])

enum { obID = 0x00, obRender = 0x01, obX = 0x08, obY = 0x0C, obStatus = 0x22, obRespawnNo = 0x23,
       obRoutine = 0x24, obSubtype = 0x28 };
#define OBJECT_SIZE 0x40u

/* ---- ExecuteObjects ----------------------------------------------------------------------- */

/* .run_object: d7 + 1 objects from a0 */
static void run_objects(void)
{
    for (;;) {
        move_b(D(0), m68k_rd8(M68K.a[0]));   /* object ID */
        if (lo_b(M68K.d[0]) != 0) {
            add_w(D(0), M68K.d[0]);
            add_w(D(0), M68K.d[0]);
            M68K.a[1] = m68k_rd32(S1_Obj_Index - 4 + sext_w(lo_w(M68K.d[0])));
            if (s1_fixbugs && M68K.a[1] == 0x00DC40u)   /* MOD(fixbugs): NullObject deletes */
                abi_DeleteObject();
            else
            call_routine(M68K.a[1]);         /* jsr (a1) */
            moveq(D(0), 0);
        }
        M68K.a[0] += OBJECT_SIZE;            /* lea object_size(a0),a0 */
        uint16_t n = (uint16_t)(lo_w(M68K.d[7]) - 1); /* dbf d7,.run_object */
        M68K.d[7] = set_w(M68K.d[7], n);
        if (n == 0xFFFF) return;
    }
}

void abi_ExecuteObjects(void)
{
    M68K.a[0] = sext_w(S1_v_objspace & 0xFFFF);
    moveq(D(7), 0x7F);                       /* $80 objects */
    moveq(D(0), 0);
    uint8_t r = m68k_rd8(S1_v_player + obRoutine);
    cmp_b(r, 6);
    if (r < 6) { run_objects(); return; }
    /* Sonic is dying: the 32 reserved objects run, the level objects only display */
    moveq(D(7), 0x1F);
    run_objects();
    moveq(D(7), 0x5F);
    for (;;) {
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(M68K.a[0] + obID));
        if (lo_b(M68K.d[0]) != 0) {
            uint8_t render = m68k_rd8(M68K.a[0] + obRender);
            ccr_logic(render, 8);
            if (render & 0x80) abi_DisplaySprite();
        }
        M68K.a[0] += OBJECT_SIZE;
        uint16_t n = (uint16_t)(lo_w(M68K.d[7]) - 1);
        M68K.d[7] = set_w(M68K.d[7], n);
        if (n == 0xFFFF) return;
    }
}

/* ---- ObjPosLoad ----------------------------------------------------------------------------- */

#define OPL_DATA  S1_v_opl_data          /* +0 right edge, +4 left edge, +8 / +$C second list */

/* OPL_SpawnObj: Z set (d0 = 0) when the object was spawned or skipped as already loaded. */
static void opl_spawn_obj(void)
{
    uint32_t a2 = M68K.a[2];
    uint8_t id = m68k_rd8(M68K.a[0] + 4);
    ccr_logic(id, 8);
    if (id & 0x80) {                         /* remembers its state */
        bool loaded = s1_fixbugs ? btst(m68k_rd8(a2 + 2 + sext_w(lo_w(M68K.d[2]))), 7)   /* MOD(fixbugs): btst */
                                 : bset_m8(a2 + 2 + sext_w(lo_w(M68K.d[2])), 7);  /* FixBugs = 0: bset, not btst */
        if (loaded) {
            M68K.a[0] += 6;                  /* already loaded: skip it */
            moveq(D(0), 0);
            return;
        }
    }
    abi_FindFreeObj();                       /* OPL_MakeItem */
    if (!(M68K.sr & M68K_SR_Z)) return;      /* object RAM full */
    uint32_t a1 = M68K.a[1];
    m68k_wr16(a1 + obX, m68k_rd16(M68K.a[0])); M68K.a[0] += 2;
    move_w(D(0), m68k_rd16(M68K.a[0]));       M68K.a[0] += 2;
    move_w(D(1), lo_w(M68K.d[0]));
    and_w(D(0), 0xFFF);
    m68k_wr16(a1 + obY, lo_w(M68K.d[0]));
    rol_w(D(1), 2);
    and_b(D(1), 3);                          /* x / y flip */
    m68k_wr8(a1 + obRender, lo_b(M68K.d[1]));
    m68k_wr8(a1 + obStatus, lo_b(M68K.d[1]));
    move_b(D(0), m68k_rd8(M68K.a[0]));       M68K.a[0] += 1;
    if (lo_b(M68K.d[0]) & 0x80) {
        if (s1_fixbugs) bset_m8(a2 + 2 + sext_w(lo_w(M68K.d[2])), 7);   /* MOD(fixbugs): set as removed */
        and_b(D(0), 0x7F);
        m68k_wr8(a1 + obRespawnNo, lo_b(M68K.d[2]));
        ccr_logic(M68K.d[2], 8);
    }
    m68k_wr8(a1 + obID, lo_b(M68K.d[0]));
    uint8_t sub = m68k_rd8(M68K.a[0]);       M68K.a[0] += 1;
    m68k_wr8(a1 + obSubtype, sub);
    moveq(D(0), 0);
}

/* tst.b off(a0): the remember-state bit of an entry */
static bool remembers(int off)
{
    uint8_t v = m68k_rd8(M68K.a[0] + (uint32_t)off);
    ccr_logic(v, 8);
    return (v & 0x80) != 0;
}

static void opl_moved_right(void)
{
    uint32_t a2 = M68K.a[2];
    m68k_wr16(S1_v_opl_screen, lo_w(M68K.d[6]));
    ccr_logic(M68K.d[6], 16);
    M68K.a[0] = m68k_rd32(OPL_DATA);
    add_w(D(6), 320 + 320);                  /* right edge of the spawn window */
    for (;;) {
        uint16_t x = m68k_rd16(M68K.a[0]);
        cmp_w(M68K.d[6], x);
        if (lo_w(M68K.d[6]) <= x) break;     /* bls: outside the window */
        if (remembers(4)) {
            move_b(D(2), m68k_rd8(a2));
            addi_m8(a2, 1);
        }
        opl_spawn_obj();
        if (!(M68K.sr & M68K_SR_Z)) {        /* FixBugs = 0: counter not moved back */
            if (s1_fixbugs && remembers(4)) subi_m8(a2, 1);   /* MOD(fixbugs) */
            break;
        }
    }
    m68k_wr32(OPL_DATA, M68K.a[0]);
    ccr_logic(M68K.a[0], 32);
    M68K.a[0] = m68k_rd32(OPL_DATA + 4);
    uint16_t d6 = lo_w(M68K.d[6]);
    sub_w(D(6), 320 + 320 + 128);
    if (d6 >= 320 + 320 + 128) {             /* bcs.s .found_left not taken */
        for (;;) {
            uint16_t x = m68k_rd16(M68K.a[0]);
            cmp_w(M68K.d[6], x);
            if (lo_w(M68K.d[6]) <= x) break;
            if (remembers(4)) addi_m8(a2 + 1, 1);
            M68K.a[0] += 6;
        }
    }
    m68k_wr32(OPL_DATA + 4, M68K.a[0]);
    ccr_logic(M68K.a[0], 32);
}

static void opl_moved_left(void)
{
    uint32_t a2 = M68K.a[2];
    m68k_wr16(S1_v_opl_screen, lo_w(M68K.d[6]));
    ccr_logic(M68K.d[6], 16);
    M68K.a[0] = m68k_rd32(OPL_DATA + 4);
    uint16_t d6 = lo_w(M68K.d[6]);
    sub_w(D(6), 128);
    if (d6 >= 128) {                         /* bcs.s .found_left not taken */
        for (;;) {
            uint16_t x = m68k_rd16(M68K.a[0] - 6);
            cmp_w(M68K.d[6], x);
            if ((int16_t)lo_w(M68K.d[6]) >= (int16_t)x) break;  /* bge: outside */
            M68K.a[0] -= 6;
            if (remembers(4)) {
                subi_m8(a2 + 1, 1);
                move_b(D(2), m68k_rd8(a2 + 1));
            }
            opl_spawn_obj();
            if (!(M68K.sr & M68K_SR_Z)) {    /* .failed_to_spawn */
                if (remembers(4)) addi_m8(a2 + 1, 1);
                M68K.a[0] += 6;
                break;
            }
            M68K.a[0] -= 6;
        }
    }
    m68k_wr32(OPL_DATA + 4, M68K.a[0]);      /* .found_left */
    ccr_logic(M68K.a[0], 32);
    M68K.a[0] = m68k_rd32(OPL_DATA);
    add_w(D(6), 128 + 320 + 320);
    for (;;) {
        uint16_t x = m68k_rd16(M68K.a[0] - 6);
        cmp_w(M68K.d[6], x);
        if ((int16_t)lo_w(M68K.d[6]) > (int16_t)x) break;      /* bgt: inside */
        if (remembers(-2)) subi_m8(a2, 1);
        M68K.a[0] -= 6;
    }
    m68k_wr32(OPL_DATA, M68K.a[0]);
    ccr_logic(M68K.a[0], 32);
}

static void opl_next(void)
{
    M68K.a[2] = sext_w(S1_v_objstate & 0xFFFF);
    moveq(D(2), 0);
    move_w(D(6), m68k_rd16(S1_v_screenposx));
    and_w(D(6), 0xFF80);
    uint16_t prev = m68k_rd16(S1_v_opl_screen);
    cmp_w(M68K.d[6], prev);
    if (lo_w(M68K.d[6]) == prev) return;     /* OPL_NoMove */
    if ((int16_t)lo_w(M68K.d[6]) >= (int16_t)prev) opl_moved_right();
    else opl_moved_left();
}

static void opl_main(void)
{
    addi_m8(S1_v_opl_routine, 2);
    move_w(D(0), m68k_rd16(S1_v_zone));      /* zone / act -> index * 4 */
    lsl_b(D(0), 6);
    lsr_w(D(0), 4);
    M68K.a[0] = S1_ObjPos_Index;
    M68K.a[1] = M68K.a[0];
    M68K.a[0] += sext_w(m68k_rd16(M68K.a[0] + sext_w(lo_w(M68K.d[0]))));
    m68k_wr32(OPL_DATA, M68K.a[0]);
    m68k_wr32(OPL_DATA + 4, M68K.a[0]);
    M68K.a[1] += sext_w(m68k_rd16(M68K.a[1] + 2 + sext_w(lo_w(M68K.d[0]))));
    m68k_wr32(OPL_DATA + 8, M68K.a[1]);
    m68k_wr32(OPL_DATA + 0xC, M68K.a[1]);
    ccr_logic(M68K.a[1], 32);
    M68K.a[2] = sext_w(S1_v_objstate & 0xFFFF);
    m68k_wr16(M68K.a[2], 0x101);             /* respawn counters start at 1 */
    M68K.a[2] += 2;
    move_w(D(0), FIX((S1_v_objstate_end - S1_v_objstate - 2) / 4 - 1,   /* MOD(fixbugs) */
                     (S1_v_objstate_end - S1_v_objstate - 2) / 2 - 1)); /* FixBugs = 0: words */
    for (;;) {                               /* clr.l (a2)+: twice the list ($17C bytes) */
        m68k_clr32(M68K.a[2]);
        ccr_logic(0, 32);
        M68K.a[2] += 4;
        uint16_t n = (uint16_t)(lo_w(M68K.d[0]) - 1);
        M68K.d[0] = set_w(M68K.d[0], n);
        if (n == 0xFFFF) break;
    }
    if (s1_fixbugs && ((S1_v_objstate_end - S1_v_objstate - 2) & 2)) {   /* MOD(fixbugs): clr.w (a2)+ */
        m68k_clr16(M68K.a[2]);
        M68K.a[2] += 2;
    }
    uint32_t a2 = M68K.a[2] = sext_w(S1_v_objstate & 0xFFFF);
    moveq(D(2), 0);
    move_w(D(6), m68k_rd16(S1_v_screenposx));
    uint16_t d6 = lo_w(M68K.d[6]);
    sub_w(D(6), 128);
    if (d6 < 128) moveq(D(6), 0);            /* camera near the left boundary */
    and_w(D(6), 0xFF80);
    M68K.a[0] = m68k_rd32(OPL_DATA);
    for (;;) {                               /* skip what is left of the window */
        uint16_t x = m68k_rd16(M68K.a[0]);
        cmp_w(M68K.d[6], x);
        if (lo_w(M68K.d[6]) <= x) break;
        if (remembers(4)) {
            move_b(D(2), m68k_rd8(a2));
            addi_m8(a2, 1);
        }
        M68K.a[0] += 6;
    }
    m68k_wr32(OPL_DATA, M68K.a[0]);
    ccr_logic(M68K.a[0], 32);
    M68K.a[0] = m68k_rd32(OPL_DATA + 4);
    d6 = lo_w(M68K.d[6]);
    sub_w(D(6), 128);
    if (d6 >= 128) {
        for (;;) {
            uint16_t x = m68k_rd16(M68K.a[0]);
            cmp_w(M68K.d[6], x);
            if (lo_w(M68K.d[6]) <= x) break;
            if (remembers(4)) addi_m8(a2 + 1, 1);
            M68K.a[0] += 6;
        }
    }
    m68k_wr32(OPL_DATA + 4, M68K.a[0]);      /* .found_left */
    m68k_wr16(S1_v_opl_screen, 0xFFFF);      /* -1: OPL_Next sees a move to the right */
    ccr_logic(0xFFFF, 16);
    opl_next();
}

void abi_ObjPosLoad(void)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(S1_v_opl_routine));
    uint16_t off = m68k_rd16(S1_OPL_Index + sext_w(lo_w(M68K.d[0])));
    move_w(D(0), off);
    uint32_t t = (S1_OPL_Index + sext_w(off)) & 0xFFFFFF;   /* jmp OPL_Index(pc,d0.w) */
    if (t == S1_OPL_Main) opl_main();
    else if (t == S1_OPL_Next) opl_next();
    else jump_routine(t);
}
