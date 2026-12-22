/*
 * debug.c - debug mode (s1disasm: _incObj/DebugMode.asm, FixBugs = 0) and the checksum
 * error screen (sonic.asm, CheckSumError).
 *
 * DebugMode runs in place of Sonic's object while v_debuguse is set (Sonic jumps to it;
 * so does the special stage's Sonic): the D-pad moves the item (speed builds up while
 * held), A / A+C cycle the zone's item list, C places the item as an object, B leaves.
 * FixBugs = 0: the vertical wrap on entry in every zone, the absolute 0 / $7FF bounds, the
 * initial speed of 1, no right bound, no reset of Sonic's state. Registers, bus accesses
 * and flags as the original.
 */
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])

enum {
    obRender = 0x01, obGfx = 0x02, obMap = 0x04, obX = 0x08, obSubpixelX = 0x0A, obY = 0x0C,
    obSubpixelY = 0x0E, obFrame = 0x1A, obAnim = 0x1C, obStatus = 0x22, obSubtype = 0x28,
};

#define V_PLAYER            0xFFD000u
#define V_GAMEMODE          0xFFF600u
#define V_JPADHOLD1         0xFFF604u
#define V_JPADPRESS1        0xFFF605u
#define V_SCREENPOSY        0xFFF704u
#define V_BGSCREENPOSY      0xFFF70Cu
#define V_LIMITBTM1         0xFFF726u
#define V_LIMITTOP2         0xFFF72Cu
#define V_SSANGLE           0xFFF780u
#define V_SSROTATE          0xFFF782u
#define V_DEBUGITEM         0xFFFE06u
#define V_DEBUGUSE          0xFFFE08u
#define V_DEBUGSPEEDTIMER   0xFFFE0Au
#define V_DEBUGSPEED        0xFFFE0Bu
#define V_ZONE              0xFFFE10u
#define V_LIMITTOPDB        0xFFFEF0u
#define V_LIMITBTMDB        0xFFFEF2u
#define ID_SPECIAL          0x10u
#define ID_ENDZ             6
#define MAP_SONIC           0x021CF4u
#define ARTTILE_SONIC       0x0780u
#define SS_ROTATESPEED      0x0040u

#define VDP_DATA            0xC00000u
#define VDP_CTRL            0xC00004u

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static void wr8_flags(uint32_t a, uint32_t v)  { m68k_wr8(a, (uint8_t)v); ccr_logic(v, 8); }
static void wr16_flags(uint32_t a, uint32_t v) { m68k_wr16(a, (uint16_t)v); ccr_logic(v, 16); }
static void wr32_flags(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static void move_l(uint32_t *d, uint32_t v)    { *d = v; ccr_logic(v, 32); }
static bool btst_m8(uint32_t a, unsigned bit)  { return btst(m68k_rd8(a), bit); }

/* andi.w #m,(a): read, and, write; flags as a logic operation. */
static void andi_m16(uint32_t a, uint16_t m) { wr16_flags(a, m68k_rd16(a) & m); }

/* lea (DebugList).l,a2; add.w d0,d0; adda.w (a2,d0.w),a2; move.w (a2)+,d6 */
static void load_debug_list(void)
{
    uint32_t a2 = S1_DebugList;
    add_w(D(0), M68K.d[0]);
    a2 += sext_w(m68k_rd16(a2 + sext_w(M68K.d[0])));
    move_w(D(6), m68k_rd16(a2));
    M68K.a[2] = a2 + 2;
}

/* Zone's list (the ending's for the special stage) into d0 (moveq / move.b). */
static void debug_list_zone(void)
{
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(V_ZONE));
}

static void debug_show_item(uint32_t a0)
{
    uint32_t a2 = M68K.a[2];
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(V_DEBUGITEM));
    lsl_w(D(0), 3);
    uint32_t e = a2 + sext_w(M68K.d[0]);
    wr32_flags(a0 + obMap, m68k_rd32(e));
    wr16_flags(a0 + obGfx, m68k_rd16(e + 6));
    if (s1_fixbugs) {                                   /* MOD(fixbugs): the lists' art tiles */
        uint8_t id = m68k_rd8(e);
        uint16_t g = m68k_rd16(e + 6);
        if (id == 0x62 && g == 0x443E) wr16_flags(a0 + obGfx, 0x42E9);   /* Gargoyle */
        if (id == 0x52 && g == 0x02B8) wr16_flags(a0 + obGfx, 0x42B8);   /* MovingBlock */
        if (id == 0x53 && g == 0x62B8) wr16_flags(a0 + obGfx, 0x42B8);   /* CollapseFloor */
    }
    wr8_flags(a0 + obFrame, m68k_rd8(e + 5));
}

static void debug_exit(uint32_t a0)
{
    if (!btst_m8(V_JPADPRESS1, 4)) return;              /* bitB not pressed */
    moveq(D(0), 0);
    wr16_flags(V_DEBUGUSE, M68K.d[0]);
    wr32_flags(V_PLAYER + obMap, MAP_SONIC);
    wr16_flags(V_PLAYER + obGfx, ARTTILE_SONIC);
    wr8_flags(V_PLAYER + obAnim, M68K.d[0]);
    wr16_flags(a0 + obSubpixelX, M68K.d[0]);
    wr16_flags(a0 + obSubpixelY, M68K.d[0]);
    wr16_flags(V_LIMITTOP2, m68k_rd16(V_LIMITTOPDB));
    wr16_flags(V_LIMITBTM1, m68k_rd16(V_LIMITBTMDB));
    cmp_b(m68k_rd8(V_GAMEMODE), ID_SPECIAL);
    if (!flag(M68K_SR_Z)) return;
    m68k_clr16(V_SSANGLE);
    ccr_logic(0, 16);
    wr16_flags(V_SSROTATE, SS_ROTATESPEED);
    wr32_flags(V_PLAYER + obMap, MAP_SONIC);
    wr16_flags(V_PLAYER + obGfx, ARTTILE_SONIC);
    wr8_flags(V_PLAYER + obAnim, 2);                    /* id_Roll */
    bset_m8(V_PLAYER + obStatus, 2);
    bset_m8(V_PLAYER + obStatus, 1);
}

/* Debug_ChgItem: A held + C: previous item; A pressed: next; C: place; B: leave. */
static void debug_chg_item(uint32_t a0)
{
    uint32_t a2 = M68K.a[2];
    if (btst_m8(V_JPADHOLD1, 6)) {
        if (btst_m8(V_JPADPRESS1, 5)) {
            subi_m8(V_DEBUGITEM, 1);
            if (flag(M68K_SR_C)) addi_m8(V_DEBUGITEM, lo_b(M68K.d[6]));
            debug_show_item(a0);
            return;
        }
        if (btst_m8(V_JPADPRESS1, 6)) {
            addi_m8(V_DEBUGITEM, 1);
            cmp_b(M68K.d[6], m68k_rd8(V_DEBUGITEM));
            if (flag(M68K_SR_C) || flag(M68K_SR_Z)) wr8_flags(V_DEBUGITEM, 0);   /* bhi */
            debug_show_item(a0);
            return;
        }
    }
    if (!btst_m8(V_JPADPRESS1, 5)) { debug_exit(a0); return; }   /* .checkCreateItem */
    abi_FindFreeObj();
    if (!flag(M68K_SR_Z)) { debug_exit(a0); return; }
    uint32_t a1 = M68K.a[1];
    if (s1_fixbugs) m68k_clr8(0xFFFC00u + 2);           /* MOD(fixbugs): clr.b (v_objstate+2).w */
    wr16_flags(a1 + obX, m68k_rd16(a0 + obX));
    wr16_flags(a1 + obY, m68k_rd16(a0 + obY));
    wr8_flags(a1, m68k_rd8(a0 + obMap));                /* the ID: the mappings' top byte */
    wr8_flags(a1 + obRender, m68k_rd8(a0 + obRender));
    wr8_flags(a1 + obStatus, m68k_rd8(a0 + obRender));
    wr8_flags(a1 + obStatus, m68k_rd8(a1 + obStatus) & 0x7F);
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(V_DEBUGITEM));
    lsl_w(D(0), 3);
    wr8_flags(a1 + obSubtype, m68k_rd8(a2 + 4 + sext_w(M68K.d[0])));
}

static void debug_control(uint32_t a0)
{
    moveq(D(4), 0);
    move_w(D(1), 1);
    move_b(D(4), m68k_rd8(V_JPADPRESS1));
    and_w(D(4), 0x0F);                                  /* btnDir */
    bool directions = !flag(M68K_SR_Z);
    bool move = directions;
    if (!directions) {
        move_b(D(0), m68k_rd8(V_JPADHOLD1));
        and_w(D(0), 0x0F);
        if (flag(M68K_SR_Z)) {                          /* nothing held: no move */
            wr8_flags(V_DEBUGSPEEDTIMER, 12);
            wr8_flags(V_DEBUGSPEED, 15);
            debug_chg_item(a0);
            return;
        }
        subi_m8(V_DEBUGSPEEDTIMER, 1);                  /* Debug_Move_Delay */
        if (flag(M68K_SR_Z)) {
            wr8_flags(V_DEBUGSPEEDTIMER, 1);
            addi_m8(V_DEBUGSPEED, 1);
            if (flag(M68K_SR_Z)) wr8_flags(V_DEBUGSPEED, 0xFF);
            directions = true;
        }
        move = true;
    }
    if (directions) move_b(D(4), m68k_rd8(V_JPADHOLD1));    /* Debug_Move_GetDirections */
    if (move) {                                         /* Debug_Move */
        moveq(D(1), 0);
        move_b(D(1), m68k_rd8(V_DEBUGSPEED));
        add_w(D(1), 1);
        swap_l(D(1));
        asr_l(D(1), 4);
        move_l(D(2), m68k_rd32(a0 + obY));
        move_l(D(3), m68k_rd32(a0 + obX));
        uint32_t d4 = M68K.d[4], d1 = M68K.d[1];
        if (s1_fixbugs) {                               /* MOD(fixbugs): within the level's limits */
            if (btst(d4, 0)) {
                sub_l(D(2), d1);
                int32_t lim = (int32_t)((uint32_t)m68k_rd16(S1_v_limittop2) << 16);
                if (!((int32_t)M68K.d[2] >= lim)) M68K.d[2] = (uint32_t)lim;
            }
            if (btst(d4, 1)) {
                add_l(D(2), d1);
                int32_t lim = (int32_t)((uint32_t)(uint16_t)(m68k_rd16(S1_v_limitbtm2) + 224 - 1) << 16);
                if (!((int32_t)M68K.d[2] < lim)) M68K.d[2] = (uint32_t)lim;
            }
            if (btst(d4, 2)) {
                sub_l(D(3), d1);
                int32_t lim = (int32_t)((uint32_t)m68k_rd16(S1_v_limitleft2) << 16);
                if (!((int32_t)M68K.d[3] >= lim)) M68K.d[3] = (uint32_t)lim;
            }
            if (btst(d4, 3)) {
                add_l(D(3), d1);
                int32_t lim = (int32_t)((uint32_t)(uint16_t)(m68k_rd16(S1_v_limitright2) + 320 - 1) << 16);
                if (!((int32_t)M68K.d[3] < lim)) M68K.d[3] = (uint32_t)lim;
            }
        } else {
        if (btst(d4, 0)) {                              /* up */
            sub_l(D(2), d1);
            if (flag(M68K_SR_C)) moveq(D(2), 0);
        }
        if (btst(d4, 1)) {                              /* down */
            add_l(D(2), d1);
            ccr_cmp(M68K.d[2], 0x07FF0000u, 32);
            if (!flag(M68K_SR_C)) move_l(D(2), 0x07FF0000u);
        }
        if (btst(d4, 2)) {                              /* left */
            sub_l(D(3), d1);
            if (flag(M68K_SR_C)) moveq(D(3), 0);
        }
        if (btst(d4, 3)) add_l(D(3), d1);               /* right: no bound */
        }
        wr32_flags(a0 + obY, M68K.d[2]);
        wr32_flags(a0 + obX, M68K.d[3]);
    }
    debug_chg_item(a0);
}

static void debug_action(uint32_t a0)
{
    moveq(D(0), ID_ENDZ);
    cmp_b(m68k_rd8(V_GAMEMODE), ID_SPECIAL);
    if (!flag(M68K_SR_Z)) debug_list_zone();
    load_debug_list();
    debug_control(a0);
    abi_DisplaySprite();                                /* jmp */
}

static void debug_init(uint32_t a0)
{
    addi_m8(V_DEBUGUSE, 2);
    wr16_flags(V_LIMITTOPDB, m68k_rd16(V_LIMITTOP2));
    wr16_flags(V_LIMITBTMDB, m68k_rd16(V_LIMITBTM1));
    if (!s1_fixbugs || m68k_rd8(V_GAMEMODE) != ID_SPECIAL) {   /* MOD(fixbugs): not in the special stage */
    wr16_flags(V_LIMITTOP2, 0);
    wr16_flags(V_LIMITBTM1, 0x800 - 224);
    andi_m16(V_PLAYER + obY, 0x7FF);                    /* LZ3 and SBZ2's vertical wrap */
    andi_m16(V_SCREENPOSY, 0x7FF);
    andi_m16(V_BGSCREENPOSY, 0x3FF);
    }
    wr8_flags(a0 + obFrame, 0);                         /* fr_Null */
    wr8_flags(a0 + obAnim, 0);                          /* id_Walk */
    if (s1_fixbugs) {                                   /* MOD(fixbugs): Sonic's state reset */
        bset_m8(a0 + 0x22, 1);
        wr8_flags(a0 + 0x24, 2);
        wr16_flags(S1_v_lookshift, 0x60);
        moveq(D(0), 0);
        wr8_flags(S1_f_playerctrl, 0);
        wr8_flags(S1_f_nobgscroll, 0);
        wr16_flags(a0 + 0x10, 0);
        wr16_flags(a0 + 0x12, 0);
        wr16_flags(a0 + 0x14, 0);
        wr8_flags(a0 + 0x26, 0);
        wr8_flags(a0 + 0x3C, 0);
        wr8_flags(a0 + 0x38, 0);
        if (btst(m68k_rd8(a0 + 0x22), 3)) {
            bclr_m8(a0 + 0x22, 3);
            move_b(D(0), m68k_rd8(a0 + 0x3D));
            wr8_flags(a0 + 0x3D, 0);
            lsl_w(D(0), 6);
            add_l(D(0), 0xFFD000u);
            M68K.a[2] = M68K.d[0];
            bclr_m8(M68K.a[2] + 0x22, 3);
            wr8_flags(M68K.a[2] + 0x25, 0);
        }
        if (bclr_m8(a0 + 0x22, 6)) {
            call_routine(0x0147E2u);                    /* ResumeMusic */
            wr16_flags(S1_v_sonspeedmax, 0x600);
            wr16_flags(S1_v_sonspeedacc, 0xC);
            wr16_flags(S1_v_sonspeeddec, 0x80);
        }
    }
    cmp_b(m68k_rd8(V_GAMEMODE), ID_SPECIAL);
    if (flag(M68K_SR_Z)) {
        wr16_flags(V_SSROTATE, 0);
        wr16_flags(V_SSANGLE, 0);
        moveq(D(0), ID_ENDZ);
    } else debug_list_zone();
    load_debug_list();
    cmp_b(M68K.d[6], m68k_rd8(V_DEBUGITEM));
    if (flag(M68K_SR_C) || flag(M68K_SR_Z)) wr8_flags(V_DEBUGITEM, 0);   /* bhi */
    debug_show_item(a0);
    wr8_flags(V_DEBUGSPEEDTIMER, 12);
    wr8_flags(V_DEBUGSPEED, FIX(15, 1));                /* FixBugs = 0: 1, not 15 (MOD(fixbugs)) */
    debug_action(a0);
}

void abi_DebugMode(void)
{
    uint32_t a0 = M68K.a[0];
    moveq(D(0), 0);
    move_b(D(0), m68k_rd8(V_DEBUGUSE));
    move_w(D(1), m68k_rd16(S1_Debug_Index + sext_w(M68K.d[0])));
    uint32_t t = S1_Debug_Index + sext_w(M68K.d[1]);
    if (t == S1_Debug_Init) debug_init(a0);
    else if (t == S1_Debug_Action) debug_action(a0);
    else jump_routine(t);
}

/* ---- CheckSumError: the red screen, for ever -------------------------------------------- */
void abi_CheckSumError(void)
{
    abi_VDPSetupGame();
    wr32_flags(VDP_CTRL, 0xC0000000u);                  /* CRAM write */
    moveq(D(7), 0x40 - 1);
    do {
        wr16_flags(VDP_DATA, 0x000E);                   /* cRed */
        M68K.d[7] = set_w(M68K.d[7], lo_w(M68K.d[7]) - 1u);   /* dbf */
    } while (lo_w(M68K.d[7]) != 0xFFFF);
    for (;;) wait_vblank();                             /* bra.s * (interrupts masked) */
}
