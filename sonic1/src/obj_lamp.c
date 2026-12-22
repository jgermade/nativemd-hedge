/*
 * obj_lamp.c - the lamppost (object $79; s1disasm: _incObj/79 Lamppost.asm): blue until
 * Sonic passes it, then the red ball twirls and the game's state is stored
 * (Lamp_StoreInfo); a restart from it loads that state (Lamp_LoadInfo, from
 * LevelSizeLoad). Registers, bus accesses and flags as the original.
 */
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])

enum {
    obID = 0x00, obRender = 0x01, obGfx = 0x02, obMap = 0x04, obX = 0x08, obY = 0x0C,
    obPriority = 0x18, obActWid = 0x19, obFrame = 0x1A, obRespawnNo = 0x23, obRoutine = 0x24,
    obAngle = 0x26, obSubtype = 0x28, lamp_origX = 0x30, lamp_origY = 0x32, lamp_time = 0x36,
};

#define V_TIMESEC  0xFFFE24u
#define V_TIMECENT 0xFFFE25u

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static void wr8_flags(uint32_t a, uint32_t v)  { m68k_wr8(a, (uint8_t)v); ccr_logic(v, 8); }
static void wr16_flags(uint32_t a, uint32_t v) { m68k_wr16(a, (uint16_t)v); ccr_logic(v, 16); }
static void wr32_flags(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static void copy8(uint32_t from, uint32_t to)  { wr8_flags(to, m68k_rd8(from)); }
static void copy16(uint32_t from, uint32_t to) { wr16_flags(to, m68k_rd16(from)); }
static void copy32(uint32_t from, uint32_t to) { wr32_flags(to, m68k_rd32(from)); }

/* The object's respawn entry: lea (v_objstate).w,a2; moveq #0,d0; move.b obRespawnNo(a0),d0;
 * the address of 2(a2,d0.w). */
static uint32_t respawn_entry(uint32_t a0)
{
    M68K.a[2] = sext_w(S1_v_objstate & 0xFFFF);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(a0 + obRespawnNo));
    return M68K.a[2] + sext_w(M68K.d[0]) + 2;
}

/* The last lamppost's number against this one's (bit 7 cleared in both): true when this
 * one is new (a higher number). */
static bool lamp_is_new(uint32_t a0)
{
    move_b(D(1), m68k_rd8(S1_v_lastlamp));
    and_b(D(1), 0x7F);
    move_b(D(2), m68k_rd8(a0 + obSubtype));
    and_b(D(2), 0x7F);
    cmp_b(M68K.d[1], M68K.d[2]);
    return flag(M68K_SR_C);
}

static void lamp_red(uint32_t a0, uint32_t entry)      /* already hit: the red post */
{
    bset_m8(entry, 0);
    wr8_flags(a0 + obRoutine, 4);                       /* Lamp_Finish */
    wr8_flags(a0 + obFrame, 3);
}

/* ---- Lamp_StoreInfo / Lamp_LoadInfo ---------------------------------------------------- */
static void lamp_store_info(uint32_t a0)
{
    copy8(a0 + obSubtype, S1_v_lastlamp);
    copy8(S1_v_lastlamp, S1_v_lastlamp + 1);
    copy16(a0 + obX, S1_v_lamp_xpos);
    copy16(a0 + obY, S1_v_lamp_ypos);
    copy16(S1_v_rings, S1_v_lamp_rings);
    copy8(S1_v_lifecount, S1_v_lamp_lives);
    copy32(S1_v_time, S1_v_lamp_time);
    copy8(S1_v_dle_routine, S1_v_lamp_dle);
    copy16(S1_v_limitbtm2, S1_v_lamp_limitbtm);
    copy16(S1_v_screenposx, S1_v_lamp_scrx);
    copy16(S1_v_screenposy, S1_v_lamp_scry);
    copy16(S1_v_bgscreenposx, S1_v_lamp_bgscrx);
    copy16(S1_v_bgscreenposy, S1_v_lamp_bgscry);
    copy16(S1_v_bg2screenposx, S1_v_lamp_bg2scrx);
    copy16(S1_v_bg2screenposy, S1_v_lamp_bg2scry);
    copy16(S1_v_bg3screenposx, S1_v_lamp_bg3scrx);
    copy16(S1_v_bg3screenposy, S1_v_lamp_bg3scry);
    copy16(S1_v_waterpos2, S1_v_lamp_wtrpos);
    copy8(S1_v_wtr_routine, S1_v_lamp_wtrrout);
    copy8(S1_f_wtr_state, S1_v_lamp_wtrstat);
}

void abi_Lamp_LoadInfo(void)
{
    copy8(S1_v_lastlamp + 1, S1_v_lastlamp);
    copy16(S1_v_lamp_xpos, S1_v_player + obX);
    copy16(S1_v_lamp_ypos, S1_v_player + obY);
    copy16(S1_v_lamp_rings, S1_v_rings);                /* (useless: cleared next) */
    copy8(S1_v_lamp_lives, S1_v_lifecount);
    m68k_clr16(S1_v_rings);
    ccr_logic(0, 16);
    m68k_clr8(S1_v_lifecount);
    ccr_logic(0, 8);
    copy32(S1_v_lamp_time, S1_v_time);
    wr8_flags(V_TIMECENT, 60 - 1);
    subi_m8(V_TIMESEC, 1);                              /* a second back */
    copy8(S1_v_lamp_dle, S1_v_dle_routine);
    copy8(S1_v_lamp_wtrrout, S1_v_wtr_routine);
    copy16(S1_v_lamp_limitbtm, S1_v_limitbtm2);
    copy16(S1_v_lamp_limitbtm, S1_v_limitbtm1);
    copy16(S1_v_lamp_scrx, S1_v_screenposx);
    copy16(S1_v_lamp_scry, S1_v_screenposy);
    copy16(S1_v_lamp_bgscrx, S1_v_bgscreenposx);
    copy16(S1_v_lamp_bgscry, S1_v_bgscreenposy);
    copy16(S1_v_lamp_bg2scrx, S1_v_bg2screenposx);
    copy16(S1_v_lamp_bg2scry, S1_v_bg2screenposy);
    copy16(S1_v_lamp_bg3scrx, S1_v_bg3screenposx);
    copy16(S1_v_lamp_bg3scry, S1_v_bg3screenposy);
    ccr_cmp(m68k_rd8(S1_v_zone), 1, 8);                 /* id_LZ */
    if (flag(M68K_SR_Z)) {
        copy16(S1_v_lamp_wtrpos, S1_v_waterpos2);
        copy8(S1_v_lamp_wtrrout, S1_v_wtr_routine);
        copy8(S1_v_lamp_wtrstat, S1_f_wtr_state);
    }
    uint8_t l = m68k_rd8(S1_v_lastlamp);                /* bit 7: a left boundary (never set) */
    ccr_logic(l, 8);
    if (!(l & 0x80)) return;
    move_w(D(0), m68k_rd16(S1_v_lamp_xpos));
    sub_w(D(0), 320 / 2);
    wr16_flags(S1_v_limitleft2, M68K.d[0]);
}

/* ---- Lamppost ------------------------------------------------------------------------- */
static void lamp_blue(uint32_t a0);

static void lamp_main(uint32_t a0)
{
    addi_m8(a0 + obRoutine, 2);
    wr32_flags(a0 + obMap, S1_Map_Lamp);
    wr16_flags(a0 + obGfx, 0x07A0);                     /* ArtTile_Lamppost */
    wr8_flags(a0 + obRender, 4);
    wr8_flags(a0 + obActWid, 16 / 2);
    wr8_flags(a0 + obPriority, 5);
    uint32_t entry = respawn_entry(a0);
    bclr_m8(entry, 7);
    if (!btst(m68k_rd8(entry), 0) && lamp_is_new(a0)) { lamp_blue(a0); return; }   /* blo.s Lamp_Blue */
    lamp_red(a0, entry);
}

static void lamp_blue(uint32_t a0)                     /* routine 2 */
{
    uint16_t dbg = m68k_rd16(S1_v_debuguse);
    ccr_logic(dbg, 16);
    if (dbg) return;
    uint8_t pc = m68k_rd8(S1_f_playerctrl);
    ccr_logic(pc, 8);
    if (pc & 0x80) return;
    if (!lamp_is_new(a0)) { lamp_red(a0, respawn_entry(a0)); return; }
    move_w(D(0), m68k_rd16(S1_v_player + obX));         /* .chkhit */
    sub_w(D(0), m68k_rd16(a0 + obX));
    add_w(D(0), 8);
    cmp_w(M68K.d[0], 8 + 8);
    if (!flag(M68K_SR_C)) return;                       /* not within X */
    move_w(D(0), m68k_rd16(S1_v_player + obY));
    sub_w(D(0), m68k_rd16(a0 + obY));
    add_w(D(0), 0x40);
    cmp_w(M68K.d[0], 0x28 + 0x40);
    if (!flag(M68K_SR_C)) return;                       /* not within Y */
    move_w(D(0), 0xA1);                                 /* sfx_Lamppost */
    abi_QueueSound2();
    addi_m8(a0 + obRoutine, 2);
    abi_FindFreeObj();
    if (flag(M68K_SR_Z)) {                              /* the twirling ball */
        uint32_t a1 = M68K.a[1];
        wr8_flags(a1 + obID, 0x79);                     /* id_Lamppost */
        wr8_flags(a1 + obRoutine, 6);                   /* Lamp_Twirl */
        copy16(a0 + obX, a1 + lamp_origX);
        copy16(a0 + obY, a1 + lamp_origY);
        sub_m16(a1 + lamp_origY, 0x18);
        wr32_flags(a1 + obMap, S1_Map_Lamp);
        wr16_flags(a1 + obGfx, 0x07A0);
        wr8_flags(a1 + obRender, 4);
        wr8_flags(a1 + obActWid, 16 / 2);
        wr8_flags(a1 + obPriority, 4);
        wr8_flags(a1 + obFrame, 2);
        wr16_flags(a1 + lamp_time, 32);
    }
    wr8_flags(a0 + obFrame, 1);                         /* .storeInfo: the post only */
    lamp_store_info(a0);
    bset_m8(respawn_entry(a0), 0);
}

static void lamp_twirl(uint32_t a0)                    /* routine 6 */
{
    sub_m16(a0 + lamp_time, 1);
    if (flag(M68K_SR_N)) wr8_flags(a0 + obRoutine, 4);
    move_b(D(0), m68k_rd8(a0 + obAngle));               /* .twirl */
    subi_m8(a0 + obAngle, 0x10);
    sub_b(D(0), 0x40);
    abi_CalcSine();
    muls_w(D(1), 0x0C00);
    swap_l(D(1));
    add_w(D(1), m68k_rd16(a0 + lamp_origX));
    wr16_flags(a0 + obX, M68K.d[1]);
    muls_w(D(0), 0x0C00);
    swap_l(D(0));
    add_w(D(0), m68k_rd16(a0 + lamp_origY));
    wr16_flags(a0 + obY, M68K.d[0]);
}

void obj_Lamppost(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_Lamp_Index, obRoutine);   /* jsr Lamp_Index(pc,d1.w) */
    if (t == S1_Lamp_Main) lamp_main(a0);
    else if (t == S1_Lamp_Blue) lamp_blue(a0);
    else if (t == S1_Lamp_Finish) {}
    else if (t == S1_Lamp_Twirl) lamp_twirl(a0);
    else call_routine(t);
    abi_RememberState();                                /* jmp (RememberState).l */
}
