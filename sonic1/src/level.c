/*
 * level.c - per-frame routines of the level main loop (s1disasm: sonic.asm Level_MainLoop
 * and the subroutines it calls; _inc/Oscillatory Routines.asm).
 * Same register interface and bus accesses as the original, one for one; flags as the
 * original leaves them at RTS.
 */
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])

enum { obRoutine = 0x24 };

static bool dbf(int n)
{
    uint16_t c = (uint16_t)(M68K.d[n] - 1);
    M68K.d[n] = set_w(M68K.d[n], c);
    return c != 0xFFFF;
}

/* andi.b #m,(ea) / move.b #v,(ea): read-modify-write / write, logic flags. */
static void andi_m8(uint32_t a, uint8_t m)
{
    uint8_t v = (uint8_t)(m68k_rd8(a) & m);
    ccr_logic(v, 8);
    m68k_wr8(a, v);
}
static void move_m8(uint32_t a, uint8_t v)
{
    ccr_logic(v, 8);
    m68k_wr8(a, v);
}

/* ---- OscillateNumDo: advance the 16 oscillating values (v_oscillate) --------------------- */
void abi_OscillateNumDo(void)
{
    ccr_cmp(m68k_rd8(S1_v_player + obRoutine), 6, 8);   /* cmpi.b #6,(v_player+obRoutine).w */
    if (!(M68K.sr & M68K_SR_C)) return;                 /* bhs.s .end: Sonic has died */
    uint32_t a1 = sext_w(S1_v_oscillate & 0xFFFF), a2 = S1_OscillateNumDo_settings;  /* lea (v_oscillate).w */
    move_w(D(3), m68k_rd16(a1));                        /* move.w (a1)+,d3 */
    a1 += 2;
    moveq(D(1), 15);
    for (;;) {
        move_w(D(2), m68k_rd16(a2)); a2 += 2;           /* frequency */
        move_w(D(4), m68k_rd16(a2)); a2 += 2;           /* middle value */
        unsigned bit = M68K.d[1] & 31;
        bool down = btst(M68K.d[3], bit);
        move_w(D(0), m68k_rd16(a1 + 2));                /* rate */
        if (down) sub_w(D(0), M68K.d[2]);
        else add_w(D(0), M68K.d[2]);
        m68k_wr16(a1 + 2, (uint16_t)M68K.d[0]);
        ccr_logic(M68K.d[0], 16);                       /* move.w d0,2(a1) */
        add_m16(a1, (uint16_t)M68K.d[0]);               /* add.w d0,0(a1) */
        cmp_b(M68K.d[4], m68k_rd8(a1));                 /* cmp.b 0(a1),d4 */
        bool c = M68K.sr & M68K_SR_C, z = M68K.sr & M68K_SR_Z;
        if (!down && (c || z)) {                        /* bhi.s .next not taken: bset d1,d3 */
            ccr_set(M68K_SR_Z, !((M68K.d[3] >> bit) & 1));
            M68K.d[3] |= 1u << bit;
        } else if (down && !(c || z)) {                 /* bls.s .next not taken: bclr d1,d3 */
            ccr_set(M68K_SR_Z, !((M68K.d[3] >> bit) & 1));
            M68K.d[3] &= ~(1u << bit);
        }
        a1 += 4;
        uint16_t n = (uint16_t)(M68K.d[1] - 1);         /* dbf d1,.loop */
        M68K.d[1] = set_w(M68K.d[1], n);
        if (n == 0xFFFF) break;
    }
    m68k_wr16(S1_v_oscillate, (uint16_t)M68K.d[3]);
    ccr_logic(M68K.d[3], 16);                           /* move.w d3,(v_oscillate).w */
    M68K.a[1] = a1;
    M68K.a[2] = a2;
}

/* ---- SynchroAnimate: the shared animation timers (spiked log, rings, lost rings) --------- */
void abi_SynchroAnimate(void)
{
    subi_m8(S1_v_ani0_time, 1);                         /* Sync1: GHZ spiked log */
    if (M68K.sr & M68K_SR_N) {
        move_m8(S1_v_ani0_time, 12 - 1);
        subi_m8(S1_v_ani0_frame, 1);
        andi_m8(S1_v_ani0_frame, 7);
    }
    subi_m8(S1_v_ani1_time, 1);                         /* Sync2: rings, giant rings */
    if (M68K.sr & M68K_SR_N) {
        move_m8(S1_v_ani1_time, 8 - 1);
        addi_m8(S1_v_ani1_frame, 1);
        andi_m8(S1_v_ani1_frame, 3);
    }
    subi_m8(S1_v_ani2_time, 1);                         /* Sync3: unused */
    if (M68K.sr & M68K_SR_N) {
        move_m8(S1_v_ani2_time, 8 - 1);
        addi_m8(S1_v_ani2_frame, 1);
        ccr_cmp(m68k_rd8(S1_v_ani2_frame), 6, 8);
        if (!(M68K.sr & M68K_SR_C)) move_m8(S1_v_ani2_frame, 0);
    }
    uint8_t t = m68k_rd8(S1_v_ani3_time);               /* Sync4: lost rings */
    ccr_logic(t, 8);
    if (t == 0) return;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(S1_v_ani3_time));
    uint16_t buf = m68k_rd16(S1_v_ani3_buf);
    add_w(D(0), buf);
    m68k_wr16(S1_v_ani3_buf, (uint16_t)M68K.d[0]);
    ccr_logic(M68K.d[0], 16);
    rol_w(D(0), 7);
    and_w(D(0), 3);
    move_m8(S1_v_ani3_frame, (uint8_t)M68K.d[0]);
    subi_m8(S1_v_ani3_time, 1);
}

/* ---- SignpostArtLoad: near the end of acts 1-2, lock the left boundary, load the sign -- */
void abi_SignpostArtLoad(void)
{
    uint16_t debug = m68k_rd16(S1_v_debuguse);
    tst_w(debug);
    if (debug) return;
    ccr_cmp(m68k_rd8(S1_v_act), 2, 8);                  /* cmpi.b #act3,(v_act).w */
    if (M68K.sr & M68K_SR_Z) return;
    move_w(D(0), m68k_rd16(S1_v_screenposx));
    move_w(D(1), m68k_rd16(S1_v_limitright2));
    sub_w(D(1), 0x100);
    cmp_w(M68K.d[0], M68K.d[1]);
    bool n = M68K.sr & M68K_SR_N, v = M68K.sr & M68K_SR_V;
    if (n != v) return;                                 /* blt.s .return */
    uint8_t tc = m68k_rd8(S1_f_timecount);
    ccr_logic(tc, 8);
    if (tc == 0) return;
    cmp_w(M68K.d[1], m68k_rd16(S1_v_limitleft2));       /* cmp.w (v_limitleft2).w,d1 */
    if (M68K.sr & M68K_SR_Z) return;
    m68k_wr16(S1_v_limitleft2, (uint16_t)M68K.d[1]);
    ccr_logic(M68K.d[1], 16);
    moveq(D(0), 0x12);                                  /* plcid_Signpost */
    jump_routine(S1_NewPLC);                            /* bra.w NewPLC */
}

/* ---- PaletteCycle: the zone's palette cycle (jump table by v_zone) ---------------------- */
static void pcyc_ghz_go(uint32_t a0)
{
    M68K.a[0] = a0;
    sub_m16(S1_v_pcyc_time, 1);                         /* subq.w #1,(v_pcyc_time).w */
    if (!(M68K.sr & M68K_SR_N)) return;                 /* bpl.s .return */
    m68k_wr16(S1_v_pcyc_time, 6 - 1);
    ccr_logic(6 - 1, 16);
    move_w(D(0), m68k_rd16(S1_v_pcyc_num));
    add_m16(S1_v_pcyc_num, 1);                          /* addq.w #1,(v_pcyc_num).w */
    and_w(D(0), 3);
    lsl_w(D(0), 3);
    uint32_t a1 = sext_w((S1_v_palette_line_3 + 8 * 2) & 0xFFFF);
    uint32_t src = a0 + sext_w(M68K.d[0] & 0xFFFF);
    uint32_t c = m68k_rd32(src);                        /* move.l (a0,d0.w),(a1)+ */
    m68k_wr32(a1, c);
    a1 += 4;
    c = m68k_rd32(src + 4);                             /* move.l 4(a0,d0.w),(a1) */
    m68k_wr32(a1, c);
    ccr_logic(c, 32);
    M68K.a[1] = a1;
}

void abi_PalCycle_Title(void) { pcyc_ghz_go(S1_Pal_TitleCyc_Water); }
void abi_PalCycle_GHZ(void)   { pcyc_ghz_go(S1_Pal_GHZCyc_Water); }

void abi_PaletteCycle(void)
{
    if (s1_fixbugs && m68k_rd16(S1_f_restart)) return;      /* MOD(fixbugs): not while restarting */
    moveq(D(2), 0);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(S1_v_zone));
    add_w(D(0), M68K.d[0]);
    uint16_t off = m68k_rd16(S1_PalCycle_Index + sext_w(M68K.d[0] & 0xFFFF));
    M68K.d[0] = set_w(M68K.d[0], off);                  /* move.w PalCycle_Index(pc,d0.w),d0 */
    ccr_logic(off, 16);
    uint32_t t = (S1_PalCycle_Index + sext_w(off)) & 0xFFFFFF;
    if (t == S1_PalCycle_GHZ) abi_PalCycle_GHZ();       /* jmp PalCycle_Index(pc,d0.w) */
    else if (t == S1_PalCycle_LZ) abi_PalCycle_LZ();
    else if (t == S1_PalCycle_MZ) return;               /* PalCycle_MZ: rts */
    else if (t == S1_PalCycle_SYZ) abi_PalCycle_SYZ();
    else if (t == S1_PalCycle_SLZ) abi_PalCycle_SLZ();
    else if (t == S1_PalCycle_SBZ) abi_PalCycle_SBZ();
    else jump_routine(t);
}

/* ---- PalCycle_LZ: the waterfalls (SBZ 3's own) and the conveyor belts' lights, both in the
 * normal and the underwater palette ---------------------------------------------------- */
static void pcyc_copy(uint32_t from, uint32_t to, bool word_last)   /* (a0,d0.w), 4(a0,d0.w) */
{
    M68K.a[0] = from;
    M68K.a[1] = to;
    uint32_t src = M68K.a[0] + sext_w(M68K.d[0]);
    uint32_t v = m68k_rd32(src);
    m68k_wr32(M68K.a[1], v); ccr_logic(v, 32);
    M68K.a[1] += 4;
    if (word_last) { uint16_t w = m68k_rd16(src + 4); m68k_wr16(M68K.a[1], w); ccr_logic(w, 16); }
    else { v = m68k_rd32(src + 4); m68k_wr32(M68K.a[1], v); ccr_logic(v, 32); }
}

void abi_PalCycle_LZ(void)
{
    sub_m16(S1_v_pcyc_time, 1);
    if (M68K.sr & M68K_SR_N) {                          /* the waterfalls */
        m68k_wr16(S1_v_pcyc_time, 3 - 1); ccr_logic(2, 16);
        move_w(D(0), m68k_rd16(S1_v_pcyc_num));
        add_m16(S1_v_pcyc_num, 1);
        and_w(D(0), 3);
        lsl_w(D(0), 3);
        uint32_t pal = S1_Pal_LZCyc_Waterfall;
        ccr_cmp(m68k_rd8(S1_v_act), 3, 8);
        if (M68K.sr & M68K_SR_Z) pal = S1_Pal_SBZ3Cyc_Waterfall;
        M68K.a[0] = pal;
        pcyc_copy(pal, 0xFFFFFB56u, false);             /* v_palette_line_3 + $B * 2 */
        pcyc_copy(pal, 0xFFFFFAD6u, false);             /* v_palette_water_line_3 + $B * 2 */
    }
    move_w(D(0), m68k_rd16(S1_v_framecount));           /* .conveyorBelts */
    and_w(D(0), 7);
    move_b(D(0), m68k_rd8(S1_PCycLZ_ConveyorSequence + sext_w(M68K.d[0])));
    if (M68K.sr & M68K_SR_Z) return;
    moveq(D(1), 1);
    uint8_t rev = m68k_rd8(S1_f_conveyrev);
    ccr_logic(rev, 8);
    if (rev) neg_w(D(1));                               /* the switch reversed them */
    move_w(D(0), m68k_rd16(S1_v_pal_buffer));           /* .cycleConveyors */
    and_w(D(0), 3);
    add_w(D(0), M68K.d[1]);
    cmp_w(M68K.d[0], 3);
    if (!(M68K.sr & M68K_SR_C)) {                       /* wrap: 3 -> 0, -1 -> 2 */
        move_w(D(1), M68K.d[0]);
        moveq(D(0), 0);
        tst_w(M68K.d[1]);
        if (M68K.sr & M68K_SR_N) moveq(D(0), 2);
    }
    m68k_wr16(S1_v_pal_buffer, lo_w(M68K.d[0]));        /* .writeConveyors */
    ccr_logic(lo_w(M68K.d[0]), 16);
    add_w(D(0), M68K.d[0]);
    move_w(D(1), M68K.d[0]);
    add_w(D(0), M68K.d[0]);
    add_w(D(0), M68K.d[1]);
    pcyc_copy(S1_Pal_LZCyc_Conveyor, 0xFFFFFB76u, true);     /* v_palette_line_4 + $B * 2 */
    pcyc_copy(S1_Pal_LZCyc_ConveyorUW, 0xFFFFFAF6u, true);   /* v_palette_water_line_4 + $B * 2 */
}

/* ---- PalCycle_SYZ: every 6 frames, the black / yellow lights (line 4, colours 7-A) and
 * the red / white ones (colours B and D) ---------------------------------------------- */
void abi_PalCycle_SYZ(void)
{
    sub_m16(S1_v_pcyc_time, 1);
    if (!(M68K.sr & M68K_SR_N)) return;
    m68k_wr16(S1_v_pcyc_time, 6 - 1); ccr_logic(6 - 1, 16);
    move_w(D(0), m68k_rd16(S1_v_pcyc_num));
    add_m16(S1_v_pcyc_num, 1);
    and_w(D(0), 3);
    lsl_w(D(0), 2);
    move_w(D(1), M68K.d[0]);
    add_w(D(0), M68K.d[0]);
    pcyc_copy(S1_Pal_SYZCyc_BlackYellow, 0xFFFFFB6Eu, false);   /* v_palette_line_4 + 7 * 2 */
    M68K.a[0] = S1_Pal_SYZCyc_RedWhite;
    M68K.a[1] = 0xFFFFFB76u;                            /* v_palette_line_4 + $B * 2 */
    uint32_t src = M68K.a[0] + sext_w(M68K.d[1]);
    uint16_t w = m68k_rd16(src);
    m68k_wr16(M68K.a[1], w); ccr_logic(w, 16);
    w = m68k_rd16(src + 2);
    m68k_wr16(M68K.a[1] + 4, w); ccr_logic(w, 16);
}

/* ---- PalCycle_SLZ: every 8 frames, one of six steps of the lights (line 3, colours B, D, E) */
void abi_PalCycle_SLZ(void)
{
    sub_m16(S1_v_pcyc_time, 1);
    if (!(M68K.sr & M68K_SR_N)) return;
    m68k_wr16(S1_v_pcyc_time, 8 - 1); ccr_logic(8 - 1, 16);
    move_w(D(0), m68k_rd16(S1_v_pcyc_num));
    add_w(D(0), 1);
    cmp_w(M68K.d[0], 6);
    if (!(M68K.sr & M68K_SR_C)) moveq(D(0), 0);
    m68k_wr16(S1_v_pcyc_num, lo_w(M68K.d[0])); ccr_logic(lo_w(M68K.d[0]), 16);   /* .writeCycle */
    move_w(D(1), M68K.d[0]);
    add_w(D(1), M68K.d[1]);
    add_w(D(0), M68K.d[1]);
    add_w(D(0), M68K.d[0]);
    M68K.a[0] = S1_Pal_SLZCyc_Lights;
    M68K.a[1] = 0xFFFFFB56u;                            /* v_palette_line_3 + $B * 2 */
    uint32_t src = M68K.a[0] + sext_w(M68K.d[0]);
    uint16_t w = m68k_rd16(src);
    m68k_wr16(M68K.a[1], w); ccr_logic(w, 16);
    uint32_t l = m68k_rd32(src + 2);
    m68k_wr32(M68K.a[1] + 4, l); ccr_logic(l, 32);
}

/* ---- PalCycle_SBZ: the act's script (one timer and colour index per entry, in
 * v_pal_buffer), then the conveyor belts' colours, either way ------------------------- */
void abi_PalCycle_SBZ(void)
{
    M68K.a[2] = S1_Pal_SBZCycList_Act1;
    uint8_t act = m68k_rd8(S1_v_act);
    ccr_logic(act, 8);
    if (act) M68K.a[2] = S1_Pal_SBZCycList_Act2FZ;
    M68K.a[1] = sext_w(S1_v_pal_buffer & 0xFFFF);       /* .executeCycleScripts */
    move_w(D(1), m68k_rd16(M68K.a[2])); M68K.a[2] += 2;
    do {                                                /* .sbzLoop */
        subi_m8(M68K.a[1], 1);
        if (!(M68K.sr & M68K_SR_N)) { M68K.a[1] += 2; M68K.a[2] += 6; continue; }
        uint8_t t = m68k_rd8(M68K.a[2]); M68K.a[2] += 1;   /* .updateColor */
        m68k_wr8(M68K.a[1], t); ccr_logic(t, 8); M68K.a[1] += 1;
        move_b(D(0), m68k_rd8(M68K.a[1]));
        add_b(D(0), 1);
        cmp_b(M68K.d[0], m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
        if (!(M68K.sr & M68K_SR_C)) moveq(D(0), 0);
        m68k_wr8(M68K.a[1], lo_b(M68K.d[0])); ccr_logic(lo_b(M68K.d[0]), 8); M68K.a[1] += 1;   /* .writeColor */
        and_w(D(0), 0xF);
        add_w(D(0), M68K.d[0]);
        M68K.a[0] = sext_w(m68k_rd16(M68K.a[2])); M68K.a[2] += 2;
        M68K.a[3] = sext_w(m68k_rd16(M68K.a[2])); M68K.a[2] += 2;
        uint16_t c = m68k_rd16(M68K.a[0] + sext_w(M68K.d[0]));
        m68k_wr16(M68K.a[3], c); ccr_logic(c, 16);
    } while (dbf(1));                                   /* .sbzNext */
    sub_m16(S1_v_pcyc_time, 1);
    if (!(M68K.sr & M68K_SR_N)) return;
    M68K.a[0] = S1_Pal_SBZCyc_ConveyAct1;
    m68k_wr16(S1_v_pcyc_time, 2 - 1); ccr_logic(1, 16);
    act = m68k_rd8(S1_v_act);
    ccr_logic(act, 8);
    if (act) {
        M68K.a[0] = S1_Pal_SBZCyc_ConveyAct2;
        m68k_wr16(S1_v_pcyc_time, 0); ccr_logic(0, 16);
    }
    moveq(D(1), -1);                                    /* .conveyorDirection */
    uint8_t rev = m68k_rd8(S1_f_conveyrev);
    ccr_logic(rev, 8);
    if (rev) neg_w(D(1));
    move_w(D(0), m68k_rd16(S1_v_pcyc_num));             /* .cycleConveyors */
    and_w(D(0), 3);
    add_w(D(0), M68K.d[1]);
    cmp_w(M68K.d[0], 3);
    if (!(M68K.sr & M68K_SR_C)) {
        move_w(D(1), M68K.d[0]);
        moveq(D(0), 0);
        tst_w(M68K.d[1]);
        if (M68K.sr & M68K_SR_N) moveq(D(0), 2);
    }
    m68k_wr16(S1_v_pcyc_num, lo_w(M68K.d[0])); ccr_logic(lo_w(M68K.d[0]), 16);   /* .writeConveyors */
    add_w(D(0), M68K.d[0]);
    M68K.a[1] = 0xFFFFFB58u;                            /* v_palette_line_3 + $C * 2 */
    uint32_t src = M68K.a[0] + sext_w(M68K.d[0]);
    uint32_t l = m68k_rd32(src);
    m68k_wr32(M68K.a[1], l); ccr_logic(l, 32); M68K.a[1] += 4;
    uint16_t w = m68k_rd16(src + 4);
    m68k_wr16(M68K.a[1], w); ccr_logic(w, 16);
}

/* ---- OscillateNumInit: the oscillating values' baselines (level start) ------------------- */
void abi_OscillateNumInit(void)
{
    M68K.a[1] = sext_w(S1_v_oscillate & 0xFFFF);        /* lea (v_oscillate).w,a1 */
    M68K.a[2] = S1_OscillateNumInit_baselines;
    moveq(D(1), 0x20);                                  /* 33 words */
    do {
        uint16_t v = m68k_rd16(M68K.a[2]);
        M68K.a[2] += 2;
        m68k_wr16(M68K.a[1], v);
        ccr_logic(v, 16);
        M68K.a[1] += 2;
        uint16_t n = (uint16_t)(M68K.d[1] - 1);         /* dbf d1,.loop */
        M68K.d[1] = set_w(M68K.d[1], n);
        if (n == 0xFFFF) break;
    } while (true);
}

