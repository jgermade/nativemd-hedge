/*
 * rings.c - rings (s1disasm: _incObj/25, 37 Rings.asm; FixBugs = 0) and the sound queue
 * routines they call (_inc/Queue Sound Routines.asm).
 *
 * FixBugs = 0 behaviour kept: rings are displayed and then may be deleted in the same frame;
 * every spilled ring resets the shared lost-ring timer; no 999-ring cap; spilled rings use an
 * unsigned bottom-limit test.
 */
#include "sonic1.h"
#include "ops.h"

#define D(n) (&M68K.d[n])

enum { obID = 0x00, obRender = 0x01, obGfx = 0x02, obMap = 0x04, obX = 0x08, obY = 0x0C,
       obVelX = 0x10, obVelY = 0x12, obHeight = 0x16, obWidth = 0x17, obPriority = 0x18,
       obActWid = 0x19, obFrame = 0x1A, obColType = 0x20, obRespawnNo = 0x23, obRoutine = 0x24,
       obSubtype = 0x28, ring_origX = 0x32, ring_respawnbit = 0x34 };

#define RING_GFX     (S1_ArtTile_Ring | 0x2000)  /* palette line 2 */
#define COL_RING     0x47                        /* col_12x12 | col_item */
#define SFX_RING     0xB5
#define SFX_RINGLOSS 0xC6
#define BGM_EXTRALIFE 0x88
#define RLOSS_SPREAD 0x288

/* ---- QueueSound1/2/3: move.b d0,(v_soundqueueN).w ---------------------------------- */

void abi_QueueSound1(void) { m68k_wr8(S1_v_soundqueue0, lo_b(M68K.d[0])); ccr_logic(M68K.d[0], 8); }
void abi_QueueSound2(void) { m68k_wr8(S1_v_soundqueue0 + 1, lo_b(M68K.d[0])); ccr_logic(M68K.d[0], 8); }
void abi_QueueSound3(void) { m68k_wr8(S1_v_soundqueue0 + 2, lo_b(M68K.d[0])); ccr_logic(M68K.d[0], 8); }

/* ---- CollectRing: one more ring, HUD update, extra lives at 100 and 200 ---------------- */

void abi_CollectRing(void)
{
    if (s1_fixbugs) {                        /* MOD(fixbugs): capped at 999 */
        moveq(D(0), 1);
        add_w(D(0), m68k_rd16(S1_v_rings));
        cmp_w(M68K.d[0], 999);
        if (lo_w(M68K.d[0]) >= 999) move_w(D(0), 999);
        m68k_wr16(S1_v_rings, lo_w(M68K.d[0]));
    } else
    add_m16(S1_v_rings, 1);                  /* addq.w #1,(v_rings).w (no cap) */
    ori_m8(S1_f_ringcount, 1);
    move_w(D(0), SFX_RING);
    uint16_t rings = m68k_rd16(S1_v_rings);
    cmp_w(rings, 100);
    bool life = false;
    if (rings >= 100) {
        if (!bset_m8(S1_v_lifecount, 1)) life = true;          /* first time past 100 */
        else {
            rings = m68k_rd16(S1_v_rings);
            cmp_w(rings, 200);
            if (rings >= 200 && !bset_m8(S1_v_lifecount, 2)) life = true;
        }
    }
    if (life) {
        addi_m8(S1_v_lives, 1);
        addi_m8(S1_f_lifecount, 1);
        move_w(D(0), BGM_EXTRALIFE);
    }
    abi_QueueSound2();                       /* jmp (QueueSound2).l */
}

/* ---- Rings (object $25) ------------------------------------------------------------ */

static void sparkle(void)
{
    M68K.a[1] = S1_Ani_Ring;                 /* lea (Ani_Ring).l,a1 */
    abi_AnimateSprite();
    abi_DisplaySprite();
}

static void ring_animate(uint32_t a0)
{
    m68k_wr8(a0 + obFrame, m68k_rd8(S1_v_ani1_frame));
    if (s1_fixbugs) {                        /* MOD(fixbugs): deleted or displayed */
        if (s1_out_of_range_pos(a0 + ring_origX)) abi_DeleteObject();
        else abi_DisplaySprite();
        return;
    }
    abi_DisplaySprite();                     /* FixBugs = 0: displayed, then maybe deleted */
    if (s1_out_of_range_pos(a0 + ring_origX)) abi_DeleteObject(); /* bhi.s Ring_Delete */
}

/* One ring at (d2, d3) in the object at a1; d1 = its bit in the group's respawn byte. */
static void spawn_ring(uint32_t a0)
{
    uint32_t a1 = M68K.a[1];
    m68k_wr8(a1 + obID, 0x25);               /* id_Rings */
    addi_m8(a1 + obRoutine, 2);              /* Ring_Animate */
    m68k_wr16(a1 + obX, lo_w(M68K.d[2]));
    m68k_wr16(a1 + ring_origX, m68k_rd16(a0 + obX));
    m68k_wr16(a1 + obY, lo_w(M68K.d[3]));
    m68k_wr32(a1 + obMap, S1_Map_Ring);
    m68k_wr16(a1 + obGfx, RING_GFX);
    m68k_wr8(a1 + obRender, 4);
    m68k_wr8(a1 + obPriority, 2);
    m68k_wr8(a1 + obColType, COL_RING);
    m68k_wr8(a1 + obActWid, 16 / 2);
    m68k_wr8(a1 + obRespawnNo, m68k_rd8(a0 + obRespawnNo));
    m68k_wr8(a1 + ring_respawnbit, lo_b(M68K.d[1]));
    ccr_logic(M68K.d[1], 8);
}

/* Ring_Main: the group object becomes its first ring and spawns the others, skipping the
 * rings whose "collected" bit is set in the respawn table. */
static void ring_main(uint32_t a0)
{
    M68K.a[2] = sext_w(S1_v_objstate & 0xFFFF);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obRespawnNo));
    M68K.a[2] = M68K.a[2] + 2 + sext_w(lo_w(M68K.d[0])); /* lea 2(a2,d0.w),a2 */
    uint32_t a2 = M68K.a[2];
    move_b(D(4), m68k_rd8(a2));              /* collected bits */
    move_b(D(1), m68k_rd8(a0 + obSubtype));
    move_b(D(0), lo_b(M68K.d[1]));
    and_w(D(1), 7);                          /* number of rings - 1 */
    cmp_w(M68K.d[1], 7);
    if (lo_w(M68K.d[1]) == 7) moveq(D(1), 6); /* never 8: bit 7 is the group's flag */
    swap_l(D(1));
    move_w(D(1), 0);
    lsr_b(D(0), 4);                          /* spacing entry */
    add_w(D(0), M68K.d[0]);
    move_b(D(5), m68k_rd8(S1_Ring_PosData + sext_w(lo_w(M68K.d[0]))));
    ext_w(D(5));
    move_b(D(6), m68k_rd8(S1_Ring_PosData + 1 + sext_w(lo_w(M68K.d[0]))));
    ext_w(D(6));
    M68K.a[1] = a0;                          /* the first ring is this object */
    move_w(D(2), m68k_rd16(a0 + obX));
    move_w(D(3), m68k_rd16(a0 + obY));
    bool first = true;
    for (;;) {
        bool done = false;
        if (!first) swap_l(D(1));            /* Ring_MakeRings */
        lsr_b(D(4), 1);
        if (!(M68K.sr & M68K_SR_C)) {        /* not collected yet */
            bclr_m8(a2, 7);                  /* the group may spawn again */
            if (!first) {
                abi_FindFreeObj();
                if (!(M68K.sr & M68K_SR_Z)) done = true; /* object RAM full */
            }
            if (!done) spawn_ring(a0);
        }
        if (done) break;
        first = false;
        add_w(D(1), 1);                      /* Ring_NextRing */
        add_w(D(2), M68K.d[5]);
        add_w(D(3), M68K.d[6]);
        swap_l(D(1));
        uint16_t n = (uint16_t)(lo_w(M68K.d[1]) - 1); /* dbf d1,Ring_MakeRings */
        M68K.d[1] = set_w(M68K.d[1], n);
        if (n == 0xFFFF) break;
    }
    if (btst(m68k_rd8(a2), 0)) {             /* first ring already collected */
        abi_DeleteObject();                  /* bne.w DeleteObject */
        return;
    }
    ring_animate(a0);
}

static void ring_collect_common(uint32_t a0)
{
    addi_m8(a0 + obRoutine, 2);              /* to the sparkle */
    m68k_wr8(a0 + obColType, 0);             /* col_none */
    m68k_wr8(a0 + obPriority, 1);            /* in front of Sonic */
    abi_CollectRing();
}

void obj_Rings(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Ring_Index, obRoutine);
    if (t == S1_Ring_Main) ring_main(a0);
    else if (t == S1_Ring_Animate) ring_animate(a0);
    else if (t == S1_Ring_Collect) {
        ring_collect_common(a0);
        M68K.a[2] = sext_w(S1_v_objstate & 0xFFFF);
        moveq(D(0), 0);
        move_b(D(0), m68k_rd8(a0 + obRespawnNo));
        move_b(D(1), m68k_rd8(a0 + ring_respawnbit));
        bset_m8(M68K.a[2] + 2 + sext_w(lo_w(M68K.d[0])), M68K.d[1] & 7); /* bset d1,2(a2,d0.w) */
        sparkle();
    }
    else if (t == S1_Ring_Sparkle) sparkle();
    else if (t == S1_Ring_Delete) abi_DeleteObject();
    else jump_routine(t);
}

/* ---- RingLoss (object $37): the rings Sonic drops when hit ---------------------------- */

static void rloss_count(uint32_t a0)
{
    M68K.a[1] = a0;
    moveq(D(5), 0);
    move_w(D(5), m68k_rd16(S1_v_rings));
    moveq(D(0), 32);
    cmp_w(M68K.d[5], M68K.d[0]);
    if (lo_w(M68K.d[5]) >= 32) move_w(D(5), lo_w(M68K.d[0])); /* at most 32 rings */
    sub_w(D(5), 1);
    move_w(D(4), RLOSS_SPREAD);
    bool first = true;
    for (;;) {
        if (!first) {
            abi_FindFreeObj();
            if (!(M68K.sr & M68K_SR_Z)) break;   /* object RAM full */
        }
        first = false;
        uint32_t a1 = M68K.a[1];
        m68k_wr8(a1 + obID, 0x37);           /* id_RingLoss */
        addi_m8(a1 + obRoutine, 2);
        m68k_wr8(a1 + obHeight, 16 / 2);
        m68k_wr8(a1 + obWidth, 16 / 2);
        m68k_wr16(a1 + obX, m68k_rd16(a0 + obX));
        m68k_wr16(a1 + obY, m68k_rd16(a0 + obY));
        m68k_wr32(a1 + obMap, S1_Map_Ring);
        m68k_wr16(a1 + obGfx, RING_GFX);
        m68k_wr8(a1 + obRender, 4);
        m68k_wr8(a1 + obPriority, 3);
        m68k_wr8(a1 + obColType, COL_RING);
        m68k_wr8(a1 + obActWid, 16 / 2);
        if (!s1_fixbugs)                     /* MOD(fixbugs) */
        m68k_wr8(S1_v_ani3_time, 255);       /* FixBugs = 0: resets every ring's timer */
        tst_w(M68K.d[4]);
        if (!(lo_w(M68K.d[4]) & 0x8000)) {   /* even ring: new speeds from the angle */
            move_w(D(0), lo_w(M68K.d[4]));
            abi_CalcSine();
            move_w(D(2), lo_w(M68K.d[4]));
            lsr_w(D(2), 8);
            asl_w_reg(D(0), M68K.d[2]);      /* boost */
            asl_w_reg(D(1), M68K.d[2]);
            move_w(D(2), lo_w(M68K.d[0]));
            move_w(D(3), lo_w(M68K.d[1]));
            uint8_t b = lo_b(M68K.d[4]);     /* addi.b #$10,d4; bcc */
            add_b(D(4), 0x10);
            if (b >= 0xF0) {                 /* carry: next fan, lower boost */
                uint16_t w = lo_w(M68K.d[4]);
                sub_w(D(4), 0x80);
                if (w < 0x80) move_w(D(4), RLOSS_SPREAD);
            }
        }
        m68k_wr16(a1 + obVelX, lo_w(M68K.d[2]));
        m68k_wr16(a1 + obVelY, lo_w(M68K.d[3]));
        ccr_logic(M68K.d[3], 16);
        neg_w(D(2));                         /* the odd ring mirrors it */
        neg_w(D(4));
        uint16_t n = (uint16_t)(lo_w(M68K.d[5]) - 1); /* dbf d5,.loop */
        M68K.d[5] = set_w(M68K.d[5], n);
        if (n == 0xFFFF) break;
    }
    m68k_wr16(S1_v_rings, 0);
    m68k_wr8(S1_f_ringcount, 0x80);          /* reset the counter to 0 */
    m68k_wr8(S1_v_lifecount, 0);
    if (s1_fixbugs) {                        /* MOD(fixbugs): the ring timers */
        move_b(D(0), 255);
        m68k_wr8(a0 + 0x1F, 255);            /* obDelayAni */
        m68k_wr8(S1_v_ani3_time, 255);
    }
    move_w(D(0), SFX_RINGLOSS);
    abi_QueueSound2();
}

static void rloss_bounce(uint32_t a0)
{
    m68k_wr8(a0 + obFrame, m68k_rd8(S1_v_ani3_frame));
    abi_SpeedToPos();
    add_m16(a0 + obVelY, 0x18);
    if (!(M68K.sr & M68K_SR_N)) {            /* falling: floor check every 4th frame */
        move_b(D(0), m68k_rd8(S1_v_vblank_byte));
        add_b(D(0), M68K.d[7]);              /* + object index */
        and_b(D(0), 3);
        if (lo_b(M68K.d[0]) == 0) {
            abi_ObjFloorDist();
            uint16_t d1 = lo_w(M68K.d[1]);
            tst_w(d1);
            if (d1 & 0x8000) {               /* hit the floor: bounce */
                add_m16(a0 + obY, d1);
                move_w(D(0), m68k_rd16(a0 + obVelY));
                asr_w(D(0), 2);
                sub_m16(a0 + obVelY, lo_w(M68K.d[0]));
                neg_m16(a0 + obVelY);
            }
        }
    }
    if (s1_fixbugs) {                        /* MOD(fixbugs): each ring's own timer */
        subi_m8(a0 + 0x1F, 1);
        if (M68K.sr & M68K_SR_Z) { abi_DeleteObject(); return; }
    } else {
    uint8_t time = m68k_rd8(S1_v_ani3_time);
    ccr_logic(time, 8);
    if (time == 0) { abi_DeleteObject(); return; }
    }
    move_w(D(0), m68k_rd16(S1_v_limitbtm2));
    add_w(D(0), 224);
    uint16_t y = m68k_rd16(a0 + obY);
    cmp_w(M68K.d[0], y);
    if (s1_fixbugs ? (int16_t)lo_w(M68K.d[0]) < (int16_t)y   /* MOD(fixbugs): blt */
                   : lo_w(M68K.d[0]) < y) { abi_DeleteObject(); return; } /* blo: unsigned (FixBugs = 0) */
    abi_DisplaySprite();
}

void obj_RingLoss(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_RLoss_Index, obRoutine);
    if (t == S1_RLoss_Count) { rloss_count(a0); rloss_bounce(a0); }
    else if (t == S1_RLoss_Bounce) rloss_bounce(a0);
    else if (t == S1_RLoss_Collect) { ring_collect_common(a0); sparkle(); }
    else if (t == S1_RLoss_Sparkle) sparkle();
    else if (t == S1_RLoss_Delete) abi_DeleteObject();
    else jump_routine(t);
}
