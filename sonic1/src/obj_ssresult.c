/*
 * obj_ssresult.c - the special stage results screen: its text (object $7E: "CHAOS
 * EMERALDS" / "SPECIAL STAGE", the ring bonus, the continue icon) and the emeralds got so
 * far (object $7F) (s1disasm: _incObj/7E, 7F Special Stage Results and Chaos Emeralds.asm;
 * REV01, FixBugs = 0). Registers, bus accesses and flags as the original.
 */
#include "sonic1.h"

#include "ops.h"

#define D(n) (&M68K.d[n])

enum { obID = 0x00, obRender = 0x01, obGfx = 0x02, obMap = 0x04, obX = 0x08, obScreenY = 0x0A,
       obFrame = 0x1A, obAnim = 0x1C, obTimeFrame = 0x1E, obRoutine = 0x24, ssr_mainX = 0x30 };

#define MAP_SSR          0x00D328u
#define MAP_SSRC         0x00D482u
#define V_SSRESEMERALDS  0xFFD800u
#define V_SSRESCONTINUE  0xFFD6C0u

static bool flag(uint16_t f) { return (M68K.sr & f) != 0; }
static bool dbf(int n)
{
    uint16_t c = (uint16_t)(M68K.d[n] - 1);
    M68K.d[n] = set_w(M68K.d[n], c);
    return c != 0xFFFF;
}
static void wr8_flags(uint32_t a, uint32_t v)  { m68k_wr8(a, (uint8_t)v); ccr_logic(v & 0xFF, 8); }
static void wr16_flags(uint32_t a, uint32_t v) { m68k_wr16(a, (uint16_t)v); ccr_logic(v & 0xFFFF, 16); }
static void wr32_flags(uint32_t a, uint32_t v) { m68k_wr32(a, v); ccr_logic(v, 32); }
static bool continue_rings(void)                       /* cmpi.w #ss_continue_rings,(v_rings).w: >= 50 */
{
    ccr_cmp(m68k_rd16(S1_v_rings), 50, 16);
    return !flag(M68K_SR_C);
}

/* ---- SSResult ---------------------------------------------------------------------------- */
static void ssr_wait(uint32_t a0)
{
    sub_m16(a0 + obTimeFrame, 1);
    if (flag(M68K_SR_Z)) addi_m8(a0 + obRoutine, 2);
    abi_DisplaySprite();
}

static void ssr_move(uint32_t a0)                      /* slide to ssr_mainX, 16 pixels a frame */
{
    moveq(D(1), 0x10);
    move_w(D(0), m68k_rd16(a0 + ssr_mainX));
    cmp_w(M68K.d[0], m68k_rd16(a0 + obX));
    if (flag(M68K_SR_Z)) {                              /* .reachedXTarget */
        ccr_cmp(m68k_rd8(a0 + obFrame), 2, 8);
        if (flag(M68K_SR_Z)) {                          /* the ring bonus line: the emeralds */
            addi_m8(a0 + obRoutine, 2);
            wr16_flags(a0 + obTimeFrame, 3 * 60);
            wr8_flags(V_SSRESEMERALDS, 0x7F);           /* id_SSRChaos */
            ssr_wait(a0);
            return;
        }
    } else {
        bool ge = flag(M68K_SR_N) == flag(M68K_SR_V);
        if (!ge) neg_w(D(1));
        add_m16(a0 + obX, lo_w(M68K.d[1]));
    }
    move_w(D(0), m68k_rd16(a0 + obX));                  /* .checkOffScreen */
    if (flag(M68K_SR_N)) return;
    cmp_w(M68K.d[0], 0x80 + 320 + 64);
    if (s1_fixbugs) {                                   /* MOD(fixbugs): $50 < X <= $200 */
        if ((int16_t)lo_w(M68K.d[0]) > 0x80 + 320 + 64) return;
        cmp_w(M68K.d[0], 0x80 - 64 + 16);
        if ((int16_t)lo_w(M68K.d[0]) > 0x80 - 64 + 16) abi_DisplaySprite();
        return;
    }
    if (!flag(M68K_SR_C)) return;                       /* FixBugs = 0: no left check */
    abi_DisplaySprite();
}

void obj_SSResult(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_SSR_Index, obRoutine);
    if (t == S1_SSR_ChkPLC) {
        uint32_t p = m68k_rd32(S1_v_plc_buffer);
        ccr_logic(p, 32);
        if (p) return;
        M68K.a[1] = a0;                                 /* SSR_Main: the text lines */
        M68K.a[2] = S1_SSR_ItemData;
        moveq(D(1), 4 - 1);
        if (continue_rings()) add_w(D(1), 1);           /* and the continue icon */
        do {
            uint32_t a1 = M68K.a[1];
            wr8_flags(a1 + obID, 0x7E);
            wr16_flags(a1 + obX, m68k_rd16(M68K.a[2])); M68K.a[2] += 2;
            wr16_flags(a1 + ssr_mainX, m68k_rd16(M68K.a[2])); M68K.a[2] += 2;
            wr16_flags(a1 + obScreenY, m68k_rd16(M68K.a[2])); M68K.a[2] += 2;
            wr8_flags(a1 + obRoutine, m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
            wr8_flags(a1 + obFrame, m68k_rd8(M68K.a[2])); M68K.a[2] += 1;
            wr32_flags(a1 + obMap, MAP_SSR);
            wr16_flags(a1 + obGfx, 0x8580);             /* ArtTile_Title_Card | Tile_Prio */
            wr8_flags(a1 + obRender, 0);                /* sprite_cam_screen */
            M68K.a[1] += 0x40;
        } while (dbf(1));
        moveq(D(0), 7);                                 /* "SPECIAL STAGE" */
        move_b(D(1), m68k_rd8(S1_v_emeralds));
        if (!flag(M68K_SR_Z)) {
            moveq(D(0), 0);                             /* "CHAOS EMERALDS" */
            cmp_b(M68K.d[1], 6);
            if (flag(M68K_SR_Z)) {                      /* all six: "SONIC GOT THEM ALL" */
                moveq(D(0), 8);
                wr16_flags(a0 + obX, 0x18);
                wr16_flags(a0 + ssr_mainX, 0x118);
            }
        }
        wr8_flags(a0 + obFrame, M68K.d[0]);             /* .setFrame */
        ssr_move(a0);
    } else if (t == S1_SSR_Move) {
        ssr_move(a0);
    } else if (t == S1_SSR_Wait) {
        ssr_wait(a0);
    } else if (t == S1_SSR_RingBonus) {
        abi_DisplaySprite();
        wr8_flags(S1_f_endactbonus, 1);
        uint16_t b = m68k_rd16(S1_v_ringbonus);
        ccr_logic(b, 16);
        if (b) {
            sub_m16(S1_v_ringbonus, 10);
            moveq(D(0), 10);
            abi_AddPoints();
            move_b(D(0), m68k_rd8(S1_v_vblank_byte));
            and_b(D(0), 3);
            if (!flag(M68K_SR_Z)) return;
            move_w(D(0), 0xCD);                         /* sfx_Switch */
            abi_QueueSound2();
            return;
        }
        move_w(D(0), 0xC5);                             /* .finished: sfx_Cash */
        abi_QueueSound2();
        addi_m8(a0 + obRoutine, 2);
        wr16_flags(a0 + obTimeFrame, 3 * 60);
        if (!continue_rings()) return;
        wr16_flags(a0 + obTimeFrame, 1 * 60);
        addi_m8(a0 + obRoutine, 4);                     /* to SSR_Continue */
    } else if (t == S1_SSR_Exit) {
        wr16_flags(S1_f_restart, 1);
        abi_DisplaySprite();
    } else if (t == S1_SSR_Continue) {
        wr8_flags(V_SSRESCONTINUE + obFrame, 4);
        wr8_flags(V_SSRESCONTINUE + obRoutine, 0x14);   /* SSR_ContAni */
        move_w(D(0), 0xBF);                             /* sfx_Continue */
        abi_QueueSound2();
        addi_m8(a0 + obRoutine, 2);
        wr16_flags(a0 + obTimeFrame, 6 * 60);
        abi_DisplaySprite();
    } else if (t == S1_SSR_ContAni) {
        move_b(D(0), m68k_rd8(S1_v_vblank_byte));
        and_b(D(0), 0xF);
        if (flag(M68K_SR_Z)) bchg_m8(a0 + obFrame, 0);
        abi_DisplaySprite();
    } else {
        jump_routine(t);
    }
}

/* ---- SSRChaos ---------------------------------------------------------------------------- */
static void ssrc_flash(uint32_t a0)                    /* every other frame: frame 6 (blank) */
{
    move_b(D(0), m68k_rd8(a0 + obFrame));
    wr8_flags(a0 + obFrame, 6);
    cmp_b(M68K.d[0], 6);
    if (flag(M68K_SR_Z)) wr8_flags(a0 + obFrame, m68k_rd8(a0 + obAnim));
    abi_DisplaySprite();
}

void obj_SSRChaos(void)
{
    uint32_t a0 = M68K.a[0];
    uint32_t t = s1_routine_target(S1_SSRC_Index, obRoutine);
    if (t == S1_SSRC_Main) {
        M68K.a[1] = a0;
        M68K.a[2] = S1_SSRC_PosData;
        moveq(D(2), 0);
        moveq(D(1), 0);
        move_b(D(1), m68k_rd8(S1_v_emeralds));
        sub_b(D(1), 1);
        if (flag(M68K_SR_C)) { abi_DeleteObject(); return; }   /* none */
        do {
            uint32_t a1 = M68K.a[1];
            wr8_flags(a1 + obID, 0x7F);
            wr16_flags(a1 + obX, m68k_rd16(M68K.a[2])); M68K.a[2] += 2;
            wr16_flags(a1 + obScreenY, 0xF0);
            M68K.a[3] = sext_w(S1_v_emldlist & 0xFFFF);
            move_b(D(3), m68k_rd8(M68K.a[3] + sext_w(M68K.d[2])));
            wr8_flags(a1 + obFrame, M68K.d[3]);
            wr8_flags(a1 + obAnim, M68K.d[3]);
            add_b(D(2), 1);
            addi_m8(a1 + obRoutine, 2);
            wr32_flags(a1 + obMap, MAP_SSRC);
            wr16_flags(a1 + obGfx, 0x8541);             /* ArtTile_SS_Results_Emeralds | Tile_Prio */
            wr8_flags(a1 + obRender, 0);
            M68K.a[1] += 0x40;
        } while (dbf(1));
        ssrc_flash(a0);
    } else if (t == S1_SSRC_Flash) {
        ssrc_flash(a0);
    } else {
        jump_routine(t);
    }
}
