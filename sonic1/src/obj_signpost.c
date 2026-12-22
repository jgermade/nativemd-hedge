/*
 * obj_signpost.c - the signpost at the end of an act (object $0D; s1disasm: _incObj/0D
 * Signpost.asm, FixBugs = 0): it spins when Sonic passes it, with ring sparkles, then locks
 * the controls and starts the end of act (GotThroughAct: the results card, the time and
 * ring bonuses; also called by the prison capsule). Registers, bus accesses and flags as
 * the original.
 */
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])

enum {
    obID = 0x00, obRender = 0x01, obGfx = 0x02, obMap = 0x04, obX = 0x08, obY = 0x0C,
    obPriority = 0x18, obActWid = 0x19, obAnim = 0x1C, obStatus = 0x22, obRoutine = 0x24,
    spintime = 0x30, sparkletime = 0x32, sparkle_id = 0x34,
};

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static void wr8_flags(uint32_t a, uint32_t v)  { m68k_wr8(a, (uint8_t)v); ccr_logic(v, 8); }
static void wr16_flags(uint32_t a, uint32_t v) { m68k_wr16(a, (uint16_t)v); ccr_logic(v, 16); }
static void wr32_flags(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static void clr8(uint32_t a) { m68k_clr8(a); ccr_logic(0, 8); }
static void andi_m8(uint32_t a, uint8_t m) { wr8_flags(a, m68k_rd8(a) & m); }
static void mulu_w(uint32_t *d, uint16_t s) { *d = (uint32_t)lo_w(*d) * s; ccr_logic(*d, 32); }
static void divu_w(uint32_t *d, uint16_t s)            /* no overflow: the dividend is < 15 * $10000 */
{
    uint32_t q = *d / s, r = *d % s;
    *d = (r << 16) | q;
    ccr_logic(q, 16);
}

void abi_GotThroughAct(void)
{
    uint8_t e = m68k_rd8(S1_v_endcard);
    ccr_logic(e, 8);
    if (e) return;                                      /* the cards are already loaded */
    wr16_flags(S1_v_limitleft2, m68k_rd16(S1_v_limitright2));
    clr8(S1_v_invinc);
    clr8(S1_f_timecount);
    wr8_flags(S1_v_endcard, 0x3A);                      /* id_GotThroughCard */
    moveq(D(0), 0x10);                                  /* plcid_TitleCard */
    abi_NewPLC();
    wr8_flags(S1_f_endactbonus, 1);
    if (!s1_fixbugs || !m68k_rd16(S1_f_debugmode)) {    /* MOD(fixbugs): none in debug mode */
    moveq(D(0), 0);                                     /* the time bonus */
    move_b(D(0), m68k_rd8(S1_v_timemin));
    mulu_w(D(0), 60);
    moveq(D(1), 0);
    move_b(D(1), m68k_rd8(S1_v_timesec));
    add_w(D(0), M68K.d[1]);
    divu_w(D(0), 15);
    moveq(D(1), 20);                                    /* NoTimeBonus: 5 minutes or more */
    cmp_w(M68K.d[0], M68K.d[1]);
    if (!flag(M68K_SR_C)) move_w(D(0), M68K.d[1]);
    add_w(D(0), M68K.d[0]);
    wr16_flags(S1_v_timebonus, m68k_rd16(S1_TimeBonuses + sext_w(M68K.d[0])));
    }
    move_w(D(0), m68k_rd16(S1_v_rings));                /* the ring bonus */
    mulu_w(D(0), 10);
    wr16_flags(S1_v_ringbonus, M68K.d[0]);
    move_w(D(0), 0x8E);                                 /* bgm_GotThrough */
    abi_QueueSound2();
}

static void sign_touch(uint32_t a0)
{
    move_w(D(0), m68k_rd16(S1_v_player + obX));
    sub_w(D(0), m68k_rd16(a0 + obX));
    if (flag(M68K_SR_C)) return;                        /* left of the signpost */
    cmp_w(M68K.d[0], 32);
    if (!flag(M68K_SR_C)) return;
    move_w(D(0), 0xCF);                                 /* sfx_Signpost */
    abi_QueueSound1();
    clr8(S1_f_timecount);
    wr16_flags(S1_v_limitleft2, m68k_rd16(S1_v_limitright2));
    addi_m8(a0 + obRoutine, 2);
}

static void sign_spin(uint32_t a0)
{
    sub_m16(a0 + spintime, 1);
    if (flag(M68K_SR_N)) {
        wr16_flags(a0 + spintime, 60);
        addi_m8(a0 + obAnim, 1);
        ccr_cmp(m68k_rd8(a0 + obAnim), 3, 8);
        if (flag(M68K_SR_Z)) addi_m8(a0 + obRoutine, 2);
    }
    sub_m16(a0 + sparkletime, 1);                       /* .chksparkle */
    if (!flag(M68K_SR_N)) return;
    wr16_flags(a0 + sparkletime, 12 - 1);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + sparkle_id));
    addi_m8(a0 + sparkle_id, 2);
    andi_m8(a0 + sparkle_id, 0x0E);
    M68K.a[2] = S1_Sign_SparkPos + sext_w(M68K.d[0]);
    abi_FindFreeObj();
    if (!flag(M68K_SR_Z)) return;
    uint32_t a1 = M68K.a[1];
    wr8_flags(a1 + obID, 0x25);                         /* id_Rings: the sparkle */
    wr8_flags(a1 + obRoutine, 6);                       /* Ring_Sparkle */
    move_b(D(0), m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
    ext_w(D(0));
    add_w(D(0), m68k_rd16(a0 + obX));
    wr16_flags(a1 + obX, M68K.d[0]);
    move_b(D(0), m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
    ext_w(D(0));
    add_w(D(0), m68k_rd16(a0 + obY));
    wr16_flags(a1 + obY, M68K.d[0]);
    wr32_flags(a1 + obMap, S1_Map_Ring);
    wr16_flags(a1 + obGfx, 0x27B2);                     /* ArtTile_Ring | Tile_Pal2 */
    wr8_flags(a1 + obRender, 4);
    wr8_flags(a1 + obPriority, 2);
    wr8_flags(a1 + obActWid, 8);
}

static void sign_sonic_run(uint32_t a0)
{
    uint16_t dbg = m68k_rd16(S1_v_debuguse);
    tst_w(dbg);
    if (dbg) return;
    uint8_t id;
    if (s1_fixbugs) {                                   /* MOD(fixbugs): airborne: wait */
        id = m68k_rd8(S1_v_player + obID);
        ccr_logic(id, 8);
        if (id) {
            if (btst(m68k_rd8(S1_v_player + obStatus), 1)) return;
            wr8_flags(S1_f_lockctrl, 1);
            wr16_flags(S1_v_jpadhold2, 0x0800);
        }
    } else {
    if (!btst(m68k_rd8(S1_v_player + obStatus), 1)) {   /* on the ground: lock the controls */
        wr8_flags(S1_f_lockctrl, 1);
        wr16_flags(S1_v_jpadhold2, 0x0800);             /* btnR << 8: run right */
    }
    id = m68k_rd8(S1_v_player + obID);                  /* .airborne */
    ccr_logic(id, 8);
    }
    if (id) {                                           /* (deleted: into the giant ring) */
        move_w(D(0), m68k_rd16(S1_v_player + obX));
        move_w(D(1), m68k_rd16(S1_v_limitright2));
        add_w(D(1), 320 - 24);
        cmp_w(M68K.d[0], M68K.d[1]);
        if (flag(M68K_SR_C)) return;                    /* not past the right side yet */
    }
    addi_m8(a0 + obRoutine, 2);                         /* Sign_LoadEndCards */
    abi_GotThroughAct();
}

void obj_Signpost(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Sign_Index, obRoutine);   /* jsr Sign_Index(pc,d1.w) */
    if (t == S1_Sign_Main) {
        addi_m8(a0 + obRoutine, 2);
        wr32_flags(a0 + obMap, S1_Map_Sign);
        wr16_flags(a0 + obGfx, 0x0680);                 /* ArtTile_Signpost */
        wr8_flags(a0 + obRender, 4);
        wr8_flags(a0 + obActWid, 48 / 2);
        wr8_flags(a0 + obPriority, 4);
        sign_touch(a0);
    } else if (t == S1_Sign_Touch) sign_touch(a0);
    else if (t == S1_Sign_Spin) sign_spin(a0);
    else if (t == S1_Sign_SonicRun) sign_sonic_run(a0);
    else if (t == S1_Sign_Exit) {}
    else call_routine(t);
    M68K.a[1] = S1_Ani_Sign;
    abi_AnimateSprite();
    s1_display_chkdel(s1_out_of_range, a0);             /* FixBugs = 0: then maybe deleted */
}
