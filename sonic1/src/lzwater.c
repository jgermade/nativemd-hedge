/*
 * lzwater.c - Labyrinth's water (s1disasm: _inc/LZWaterFeatures.asm, REV01, FixBugs = 0):
 * the water height (its target per act and position, the waves, the HBlank line that
 * switches to the underwater palette), the wind tunnels and the water slides.
 * Registers, bus accesses and flags as the original.
 */
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])
#define A(n) (M68K.a[n])

enum { obX = 0x08, obY = 0x0C, obVelX = 0x10, obVelY = 0x12, obInertia = 0x14, obAnim = 0x1C,
       obStatus = 0x22, obRoutine = 0x24, locktime = 0x3E };

#define F_NOBGSCROLL   0xFFF744u
#define F_WTR_STATE    0xFFF64Eu
#define V_WATERPOS1    0xFFF646u
#define V_WATERPOS2    0xFFF648u
#define V_WATERPOS3    0xFFF64Au
#define F_WATER        0xFFF64Cu
#define V_WTR_ROUTINE  0xFFF64Du
#define V_HBLANK_LINE  0xFFF625u
#define F_SWITCH       0xFFF7E0u
#define F_WTUNNELMODE  0xFFF7C7u
#define F_WTUNNELDISALLOW 0xFFF7C9u
#define F_SLIDEMODE    0xFFF7CAu
#define V_LAYOUT_FG    0xFFA400u

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static bool below(void) { return flag(M68K_SR_C); }    /* blo / bhs after a cmp */
static bool dbf(int n)
{
    uint16_t c = (uint16_t)(M68K.d[n] - 1);
    M68K.d[n] = set_w(M68K.d[n], c);
    return c != 0xFFFF;
}
static void wr8_flags(uint32_t a, uint32_t v)  { m68k_wr8(a, (uint8_t)v); ccr_logic(v, 8); }
static void wr16_flags(uint32_t a, uint32_t v) { m68k_wr16(a, (uint16_t)v); ccr_logic(v, 16); }
static uint8_t tst8(uint32_t a) { uint8_t v = m68k_rd8(a); ccr_logic(v, 8); return v; }
static void clr8(uint32_t a) { m68k_clr8(a); ccr_logic(0, 8); }
static bool cmpi_w(uint32_t a, uint16_t v) { ccr_cmp(m68k_rd16(a), v, 16); return below(); }
static bool x_below(uint16_t v) { cmp_w(M68K.d[0], v); return below(); }   /* cmpi.w #v,d0 */
static void target(void) { wr16_flags(V_WATERPOS3, M68K.d[1]); }         /* .setWaterTarget */
static void target_both(void) { target(); wr16_flags(V_WATERPOS2, M68K.d[1]); }

/* ---- LZDynamicWater: the water's target height by act and position ---------------- */
static void dynwater_lz1(void)
{
    move_w(D(0), m68k_rd16(S1_v_screenposx));
    move_b(D(2), m68k_rd8(V_WTR_ROUTINE));
    if (!flag(M68K_SR_Z)) {                             /* DynWater_LZ1_Routine1 */
        sub_b(D(2), 1);
        if (!flag(M68K_SR_Z)) return;
        if (!cmpi_w(S1_v_player + obY, 0x2E0)) return;
        move_w(D(1), 0x3A8);
        if (!x_below(0x1300)) {
            move_w(D(1), 0x108);
            wr8_flags(V_WTR_ROUTINE, 2);
        }
        target();
        return;
    }
    move_w(D(1), 0xB8);
    if (x_below(0x600)) { target(); return; }
    move_w(D(1), 0x108);
    if (cmpi_w(S1_v_player + obY, 0x200)) {             /* .secretTopPath */
        if (x_below(0xC80)) { target(); return; }
        move_w(D(1), 0xE8);
        if (x_below(0x1500)) { target(); return; }
        move_w(D(1), 0x108);
        target();
        return;
    }
    if (x_below(0xC00)) { target(); return; }
    move_w(D(1), 0x318);
    if (x_below(0x1080)) { target(); return; }
    wr8_flags(F_SWITCH + 5, 0x80);
    move_w(D(1), 0x5C8);
    if (x_below(0x1380)) { target(); return; }
    move_w(D(1), 0x3A8);
    cmp_w(M68K.d[1], m68k_rd16(V_WATERPOS2));
    if (flag(M68K_SR_Z)) wr8_flags(V_WTR_ROUTINE, 1);
    target();
}

static void dynwater_lz2(void)
{
    move_w(D(0), m68k_rd16(S1_v_screenposx));
    move_w(D(1), 0x328);
    if (!x_below(0x500)) {
        move_w(D(1), 0x3C8);
        if (!x_below(0xB00)) move_w(D(1), 0x428);
    }
    target();
}

static void dynwater_lz3(void)
{
    move_w(D(0), m68k_rd16(S1_v_screenposx));
    move_b(D(2), m68k_rd8(V_WTR_ROUTINE));
    if (flag(M68K_SR_Z)) {                              /* Routine0 */
        move_w(D(1), 0x900);
        if (!x_below(0x600) && !cmpi_w(S1_v_player + obY, 0x3C0) && cmpi_w(S1_v_player + obY, 0x600)) {
            move_w(D(1), 0x4C8);
            wr8_flags(V_LAYOUT_FG + 0x100 + 6, 0x4B);   /* the rumbling: a new chunk */
            wr8_flags(V_WTR_ROUTINE, 1);
            move_w(D(0), 0xB7);                         /* sfx_Rumbling */
            abi_QueueSound2();
        }
        target_both();
        return;
    }
    sub_b(D(2), 1);
    if (flag(M68K_SR_Z)) {                              /* Routine1 */
        move_w(D(1), 0x4C8);
        if (x_below(0x770)) { target(); return; }
        move_w(D(1), 0x308);
        if (x_below(0x1400)) { target(); return; }
        bool end = false;
        ccr_cmp(m68k_rd16(V_WATERPOS3), 0x508, 16);
        if (flag(M68K_SR_Z)) end = true;
        else if (!cmpi_w(S1_v_player + obY, 0x600)) end = true;
        else if (cmpi_w(S1_v_player + obY, 0x280)) end = true;
        if (!end) { target(); return; }
        move_w(D(1), 0x508);                            /* .checkEndArea */
        wr16_flags(V_WATERPOS2, M68K.d[1]);
        if (!x_below(0x1770)) wr8_flags(V_WTR_ROUTINE, 2);
        target();
        return;
    }
    sub_b(D(2), 1);
    if (flag(M68K_SR_Z)) {                              /* Routine2 */
        move_w(D(1), 0x508);
        if (x_below(0x1860)) { target(); return; }
        move_w(D(1), 0x188);
        bool advance = !x_below(0x1AF0);
        if (!advance) {
            cmp_w(M68K.d[1], m68k_rd16(V_WATERPOS2));
            advance = flag(M68K_SR_Z);
        }
        if (advance) wr8_flags(V_WTR_ROUTINE, 3);
        target();
        return;
    }
    sub_b(D(2), 1);
    if (flag(M68K_SR_Z)) {                              /* Routine3 */
        move_w(D(1), 0x188);
        if (x_below(0x1AF0)) { target_both(); return; }
        move_w(D(1), 0x900);
        if (x_below(0x1BC0)) { target_both(); return; }
        wr8_flags(V_WTR_ROUTINE, 4);
        wr16_flags(V_WATERPOS3, 0x608);
        wr16_flags(V_WATERPOS2, 0x7C0);
        wr8_flags(F_SWITCH + 8, 1);
        return;
    }
    if (x_below(FIX(0x1DA0, 0x1E00))) return;           /* Routine4 (FixBugs = 0: $1E00; MOD(fixbugs)) */
    wr16_flags(V_WATERPOS3, 0x128);
}

static void dynwater_sbz3(void)
{
    move_w(D(1), 0x228);
    if (!cmpi_w(S1_v_screenposx, 0xF00)) move_w(D(1), 0x4C8);
    target();
}

static void lz_dynamic_water(void)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(S1_v_act));
    add_w(D(0), M68K.d[0]);
    move_w(D(0), m68k_rd16(S1_DynWater_Index + sext_w(M68K.d[0])));
    uint32_t t = S1_DynWater_Index + sext_w(M68K.d[0]);   /* jsr DynWater_Index(pc,d0.w) */
    if (t == S1_DynWater_LZ1) dynwater_lz1();
    else if (t == S1_DynWater_LZ2) dynwater_lz2();
    else if (t == S1_DynWater_LZ3) dynwater_lz3();
    else if (t == S1_DynWater_SBZ3) dynwater_sbz3();
    else call_routine(t);
    moveq(D(1), 0);                                     /* the water moves 1 px toward it */
    move_b(D(1), m68k_rd8(F_WATER));
    move_w(D(0), m68k_rd16(V_WATERPOS3));
    sub_w(D(0), m68k_rd16(V_WATERPOS2));
    if (flag(M68K_SR_Z)) return;
    if (flag(M68K_SR_C)) neg_w(D(1));
    add_m16(V_WATERPOS2, lo_w(M68K.d[1]));
}

/* ---- LZWindTunnels ------------------------------------------------------------------- */
static void lz_wind_tunnels(void)
{
    uint16_t dbg = m68k_rd16(S1_v_debuguse);
    tst_w(dbg);
    if (dbg) return;
    A(2) = S1_LZWind_Data + 8;
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(S1_v_act));
    lsl_w(D(0), 3);
    A(2) += sext_w(M68K.d[0]);
    moveq(D(1), 0);
    if (!tst8(S1_v_act)) {                              /* act 1: two tunnels */
        moveq(D(1), 1);
        A(2) -= 8;
    }
    uint32_t a1 = sext_w(S1_v_player & 0xFFFF);
    A(1) = a1;
    do {                                                /* .loopWindTunnelSets */
        move_w(D(0), m68k_rd16(a1 + obX));
        cmp_w(M68K.d[0], m68k_rd16(A(2)));
        if (below()) continue;
        cmp_w(M68K.d[0], m68k_rd16(A(2) + 4));
        if (!below()) continue;
        move_w(D(2), m68k_rd16(a1 + obY));
        cmp_w(M68K.d[2], m68k_rd16(A(2) + 2));
        if (below()) continue;
        cmp_w(M68K.d[2], m68k_rd16(A(2) + 6));
        if (!below()) continue;
        move_b(D(0), m68k_rd8(S1_v_vblank_byte));       /* in the tunnel */
        and_b(D(0), 0x3F);
        if (flag(M68K_SR_Z)) {
            move_w(D(0), 0xD0);                         /* sfx_Waterfall */
            abi_QueueSound2();
        }
        if (tst8(F_WTUNNELDISALLOW)) return;            /* .skipSound */
        ccr_cmp(m68k_rd8(a1 + obRoutine), 4, 8);
        if (!below()) { clr8(F_WTUNNELMODE); return; }  /* .disableTunnel */
        wr8_flags(F_WTUNNELMODE, 1);
        if (s1_fixbugs) move_w(D(0), m68k_rd16(a1 + obX));   /* MOD(fixbugs): Sonic's X again */
        sub_w(D(0), 128);                               /* FixBugs = 0: d0 is not Sonic's X */
        cmp_w(M68K.d[0], m68k_rd16(A(2)));
        if (below()) {
            moveq(D(0), 2);                             /* the tunnel's mouth: pulled in */
            ccr_cmp(m68k_rd8(S1_v_act), 1, 8);
            if (flag(M68K_SR_Z)) neg_w(D(0));
            add_m16(a1 + obY, lo_w(M68K.d[0]));         /* .suck */
        }
        add_m16(a1 + obX, 4);                           /* .moveSonic */
        wr16_flags(a1 + obVelX, 0x400);
        wr16_flags(a1 + obVelY, 0);
        wr8_flags(a1 + obAnim, 0x0F);                   /* id_Float2 */
        bset_m8(a1 + obStatus, 1);
        if (s1_fixbugs) bclr_m8(a1 + obStatus, 4);      /* MOD(fixbugs): status_rolljumping */
        if (btst(m68k_rd8(S1_v_jpadhold2), 0)) {        /* .chkUp */
            bool top = false;
            if (s1_fixbugs) {                           /* MOD(fixbugs): not above the tunnel */
                move_w(D(2), m68k_rd16(a1 + obY));
                cmp_w(M68K.d[2], m68k_rd16(A(2) + 2));
                top = lo_w(M68K.d[2]) <= m68k_rd16(A(2) + 2);
            }
            if (!top) sub_m16(a1 + obY, 1);
        }
        if (btst(m68k_rd8(S1_v_jpadhold2), 1)) add_m16(a1 + obY, 1);   /* .chkDown */
        return;
    } while ((A(2) += 8, dbf(1)));                      /* .notInTunnel */
    if (!tst8(F_WTUNNELMODE)) return;
    wr8_flags(a1 + obAnim, 0);                          /* id_Walk */
    clr8(F_WTUNNELMODE);
}

/* ---- LZWaterSlides ------------------------------------------------------------------- */
static void lz_water_slides(void)
{
    uint32_t a1 = sext_w(S1_v_player & 0xFFFF);
    A(1) = a1;
    if (!btst(m68k_rd8(a1 + obStatus), 1)) {            /* on the ground: a slide chunk? */
        move_w(D(0), m68k_rd16(a1 + obY));
        lsr_w(D(0), 1);
        and_w(D(0), 0x380);
        move_b(D(1), m68k_rd8(a1 + obX));
        and_w(D(1), 0x7F);
        add_w(D(0), M68K.d[1]);
        A(2) = sext_w(V_LAYOUT_FG & 0xFFFF);
        move_b(D(0), m68k_rd8(A(2) + sext_w(M68K.d[0])));
        A(2) = S1_Slide_Chunks_End;
        moveq(D(1), 7 - 1);
        for (;;) {                                      /* cmp.b -(a2),d0; dbeq d1 */
            A(2) -= 1;
            cmp_b(M68K.d[0], m68k_rd8(A(2)));
            if (flag(M68K_SR_Z)) break;
            if (!dbf(1)) break;
        }
        if (flag(M68K_SR_Z)) {                          /* LZSlide_Move */
            cmp_w(M68K.d[1], 3);                        /* (then a nop either way) */
            bclr_m8(a1 + obStatus, 0);
            move_b(D(0), m68k_rd8(S1_Slide_Speeds + sext_w(M68K.d[1])));
            wr8_flags(a1 + obInertia, M68K.d[0]);
            if (flag(M68K_SR_N)) bset_m8(a1 + obStatus, 0);
            clr8(a1 + obInertia + 1);                   /* .setAnimation */
            wr8_flags(a1 + obAnim, 0x1B);               /* id_Slide */
            wr8_flags(F_SLIDEMODE, 1);
            move_b(D(0), m68k_rd8(S1_v_vblank_byte));
            and_b(D(0), 0x1F);
            if (!flag(M68K_SR_Z)) return;
            move_w(D(0), 0xD0);                         /* sfx_Waterfall */
            abi_QueueSound2();
            return;
        }
    }
    if (!tst8(F_SLIDEMODE)) return;                     /* .exitWaterSlide */
    wr16_flags(a1 + locktime, 5);
    clr8(F_SLIDEMODE);
}

/* ---- LZWaterFeatures ----------------------------------------------------------------- */
void abi_LZWaterFeatures(void)
{
    ccr_cmp(m68k_rd8(S1_v_zone), 1, 8);                 /* id_LZ */
    if (!flag(M68K_SR_Z)) return;
    if (!tst8(F_NOBGSCROLL)) {                          /* REV01 */
        ccr_cmp(m68k_rd8(S1_v_player + obRoutine), 6, 8);
        if (below()) {                                  /* Sonic alive */
            lz_wind_tunnels();
            lz_water_slides();
            lz_dynamic_water();
        }
    }
    clr8(F_WTR_STATE);                                  /* .setWaterHeight */
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(S1_v_oscillate + 2));         /* the waves */
    lsr_w(D(0), 1);
    add_w(D(0), m68k_rd16(V_WATERPOS2));
    wr16_flags(V_WATERPOS1, M68K.d[0]);
    move_w(D(0), m68k_rd16(V_WATERPOS1));
    sub_w(D(0), m68k_rd16(S1_v_screenposy));
    if (below()) {
        tst_w(M68K.d[0]);
        if (flag(M68K_SR_N)) {                          /* above the screen: all underwater */
            wr8_flags(V_HBLANK_LINE, 223);
            wr8_flags(F_WTR_STATE, 1);
        }
    }
    cmp_w(M68K.d[0], 223);                              /* .checkWaterVisible */
    if (!below()) move_w(D(0), 223);
    wr8_flags(V_HBLANK_LINE, M68K.d[0]);
}

/* ---- ResumeMusic: the air back to 30 seconds; the level's music again if the drowning
 * music played (12 seconds or less) ---------------------------------------------------- */
void abi_ResumeMusic(void)
{
    ccr_cmp(m68k_rd16(S1_v_air), 12, 16);
    if (flag(M68K_SR_C) || flag(M68K_SR_Z)) {           /* bhi .replenishAir: more than 12 left */
        move_w(D(0), 0x82);                             /* bgm_LZ */
        ccr_cmp(m68k_rd16(S1_v_zone), 0x0103, 16);      /* id_LZ_act4: SBZ 3 */
        if (flag(M68K_SR_Z)) move_w(D(0), 0x86);        /* bgm_SBZ */
        if (tst8(S1_v_invinc)) move_w(D(0), 0x87);      /* .notSBZ: bgm_Invincible */
        if (tst8(S1_f_lockscreen)) move_w(D(0), 0x8C);  /* .notInvincible: bgm_Boss */
        abi_QueueSound1();                              /* .playselected */
    }
    wr16_flags(S1_v_air, 30);                           /* .replenishAir */
    clr8(0xFFD372u);                                    /* v_sonicbubbles + bub_time */
}
